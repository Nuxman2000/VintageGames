/* Taken from Tuner by Jacob Sabella, https://github.com/jacob-sabella/mpc-vst-tuner (MIT, see LICENSE-screendraw.txt).
 * Changes for Screen Test: made to compile as C++17, 64-bit mmap offsets, does nothing outside Linux,
 * AUTO leaves MPC's own buffer when what is drawn there does not reach the screen (MPC Live III, see stale());
 * a canvas that is not a rectangle and a second small picture (scr_shape_t),
 * AUTO after leaving MPC's buffer draws into both, so that the picture is already there when MPC brings its own buffer to the screen.
 * Changes for Piano Coach: MPC's buffer is never touched through MPC's own mapping. MPC takes that away whenever it likes, and writing
 * there at that moment crashed the MPC. Now the same buffer is mapped a second time (own_mapping()): that one stays valid until we
 * let it go. Where this is not possible only the screen is drawn into.
 * Changes for Vintage Games Test 0.2.2 (flicker while a Q-Link is turned): the game is painted by a thread of its own, so that this one
 * is always free to cover what MPC has painted; the screen comes before MPC's buffer; copies run the way the panel shows the lines. */
/* screendraw: see screendraw.h. Landscape coordinates throughout (MPC's 1280x800 UI); a portrait buffer (the panel
 * of a Gen1 MPC) is turned a quarter, so a landscape column is one contiguous run of a buffer row.
 *
 * Two targets:
 * - SOURCE: the buffer MPC itself draws its UI into, found among this process's own DRM mappings (a plugin runs inside
 *   MPC). MPC repaints only what changes there, and copies it to the screen each frame, so pixels written into it
 *   reach the screen with MPC's own frames: no race with page flips.
 * - SCREEN: the framebuffer on screen, followed through page flips with our own DRM file (GETFB2 + MAP_DUMB). MPC
 *   copies its whole UI into the next buffer before each flip, so this has to redraw right after every flip.
 * AUTO uses SOURCE when the canvas is found there. */
#if defined(__linux__) || defined(SCREENDRAW_TEST)
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "screendraw.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

/* ---- the few DRM/KMS ioctls used, from the Linux uapi (drm.h, drm_mode.h): stable kernel ABI ---- */
struct drm_mode_card_res {
    uint64_t fb_id_ptr, crtc_id_ptr, connector_id_ptr, encoder_id_ptr;
    uint32_t count_fbs, count_crtcs, count_connectors, count_encoders;
    uint32_t min_width, max_width, min_height, max_height;
};
struct drm_mode_modeinfo {
    uint32_t clock;
    uint16_t hdisplay, hsync_start, hsync_end, htotal, hskew;
    uint16_t vdisplay, vsync_start, vsync_end, vtotal, vscan;
    uint32_t vrefresh, flags, type;
    char name[32];
};
struct drm_mode_crtc {
    uint64_t set_connectors_ptr;
    uint32_t count_connectors;
    uint32_t crtc_id, fb_id, x, y, gamma_size, mode_valid;
    struct drm_mode_modeinfo mode;
};
struct drm_mode_fb_cmd2 {
    uint32_t fb_id, width, height, pixel_format, flags;
    uint32_t handles[4], pitches[4], offsets[4];
    uint64_t modifier[4];
};
struct drm_mode_map_dumb { uint32_t handle, pad; uint64_t offset; };
struct drm_gem_close { uint32_t handle, pad; };
#define DRM_IOCTL_GEM_CLOSE         _IOW('d', 0x09, struct drm_gem_close)
#define DRM_IOCTL_DROP_MASTER       _IO('d', 0x1f)
#define DRM_IOCTL_MODE_GETRESOURCES _IOWR('d', 0xA0, struct drm_mode_card_res)
#define DRM_IOCTL_MODE_GETCRTC      _IOWR('d', 0xA1, struct drm_mode_crtc)
#define DRM_IOCTL_MODE_MAP_DUMB     _IOWR('d', 0xB3, struct drm_mode_map_dumb)
#define DRM_IOCTL_MODE_GETFB2       _IOWR('d', 0xCE, struct drm_mode_fb_cmd2)
#define DRM_MODE_FB_MODIFIERS (1 << 1)
#define FOURCC(a, b, c, d) ((uint32_t)(a) | ((uint32_t)(b) << 8) | ((uint32_t)(c) << 16) | ((uint32_t)(d) << 24))

#define TICK_US 1000                 /* how often the screen is checked for a flip */
#define TICK_HOT_US 500              /* the same while MPC paints into the canvas */
#define LOOK_NS 2000000LL            /* its buffer is looked at this often then */
#define NMAPS 4
#define REMAP_NS 2000000000LL        /* framebuffer ids can be reused: drop the mappings this often */
#define RESCAN_NS 250000000LL        /* while the canvas isn't found, look for it this often */
#define CHECK_NS 100000000LL         /* with no flip and no frame due, look at the buffer this often */
#define STILL_NS 120000000LL         /* a still picture in MPC's buffer has to be on screen after this time */
#define CELL 16                      /* the canvas in squares: which of them lie under a panel of MPC */
#define HOT_NS 700000000LL           /* so long after a panel was seen, MPC's buffer is watched at every tick */
#define MIN_RUN 64                   /* the shortest marker run taken for a canvas edge */
#define WIT_X 16                     /* witnesses: a WIT_X x WIT_Y grid of pixels written one bit off the canvas (invisible), */
#define WIT_Y 12                     /* so any repaint by MPC, even with the canvas's own colours, shows as a change */

/* A 32-bit XRGB buffer seen in landscape. turn 90: landscape x runs up the buffer's rows, y along a row. */
typedef struct { uint8_t *base; size_t len; uint32_t pitch; int turn, lw, lh; } surf_t;

/* A buffer drawn into, and what was last written there: shadow holds the canvas as copied (valid while it still
 * matches the buffer), svis the rows visible then. Only the difference from it is copied. */
struct fbmap {
    uint32_t fb_id;
    surf_t s;
    uint64_t serial;
    uint32_t *shadow;
    uint8_t *svis;
    int valid, turn;                 /* turn: which columns the next copy renews in full */
    uint32_t wit[WIT_X * WIT_Y];
    uint32_t pserial;                /* the patch as last written here, 0: not there */
};

enum { T_AUTO, T_SCREEN, T_SOURCE };

struct state_t {
    pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;             /* everything below */
    pthread_t thread;
    int running;
    void *owner[8];
    scr_draw_fn fn[8];
    int nowners;
    int fps = 30, want;                   /* want: T_AUTO / T_SCREEN / T_SOURCE */

    int fd = -1;                     /* our own file on the display card */
    uint32_t crtc;
    struct fbmap maps[NMAPS];        /* SCREEN: the framebuffers seen on screen */
    int nmaps;
    long long mapped_at;
    struct fbmap src;                /* SOURCE: MPC's buffer, through a mapping of our own */
    unsigned long src_at;            /* where MPC itself has it mapped, and which buffer it is: only to see whether MPC still uses it */
    unsigned long long src_off;
    char src_path[64];
    int src_fd = -1, src_there;      /* MPC's file on the card (never closed by us) */
    long long src_checked, still_at; /* still_at, stale(): since when the picture in MPC's buffer has been standing still */
    int use_src;
    int src_bad;                     /* AUTO: drawing into MPC's buffer did not reach the screen, use SCREEN */
    uint32_t seen_scr, seen_src;     /* stale(): what the samples were last time */
    int src_moves;                   /* stale(): changes drawn since the screen last changed */
    int src_new, scr_new;            /* stale(): pictures drawn, pictures that reached the screen */
    int hidden;                      /* some of the canvas's markers are covered: a panel of MPC lies over it (Q-Links) */
    uint8_t shut[128][64];           /* the squares under that panel: not ours for now */
    long long hot;                   /* until then: watch closely */
    int both;                        /* AUTO after src_bad: MPC's buffer gets every picture too */
    int lw, lh;                      /* the screen, landscape */

    int found;                       /* the canvas: drawable area at (cx, cy), cw x ch, markers at cx-1 and cx+cw */
    int cx, cy, cw, ch;
    long long scanned_at;
    uint8_t *vis;                    /* per canvas row: both markers there */
    int nvis;
    uint32_t *col;
    scr_canvas_t c;
    const scr_shape_t *shape;
    uint64_t serial;                 /* frames drawn */
    /* Three pictures: c.px belongs to the painter, pic is the finished one that is copied, spare the one in between. Only the painter
     * makes them and swaps them, and it does so under mtx. */
    pthread_t painter;
    uint32_t *pic, *spare;
    int pw, ph, renew, painting;

    char err[64];
    char seen[2][420];               /* for scr_report(): what the last search met, on the screen and in MPC's buffers */
    int cards, why;                  /* for the log: files of MPC open on the card, and why its buffer could not be mapped */
    long long gap, late;             /* for the log: longest time between two looks at the screen, and until a new picture of MPC was covered */
    int ew, eh;                      /* the size the canvas must have; 0: any */
    int bufs, tried, mapfail, starts, calls, last;
    long long stat_at;
    int frames, blits, repaints, flips, flipped, aborts;
    double blit_ns, draw_ns;
    uint32_t last_fb;
};
static state_t S = {};
static char *volatile g_step;       /* the flight recorder: one letter for what the thread is doing */
static inline void step(char c) { char *p = g_step; if (p) *(volatile char *)p = c; }

static long long now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long)t.tv_sec * 1000000000LL + t.tv_nsec;
}

static long long cpu_ns(void)          /* this thread's CPU time: what drawing and copying cost, not time preempted */
{
    struct timespec t;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
    return (long long)t.tv_sec * 1000000000LL + t.tv_nsec;
}

/* ---- buffers ---- */

static void set_geometry(surf_t *s, uint32_t w, uint32_t h, uint32_t pitch)
{
    s->pitch = pitch;
    s->turn = h > w ? 90 : 0;
    s->lw = (int)(h > w ? h : w);
    s->lh = (int)(h > w ? w : h);
}

static inline uint32_t *at(const surf_t *s, int x, int y)
{
    if (s->turn) return (uint32_t *)(s->base + (size_t)(s->lw - 1 - x) * s->pitch) + y;
    return (uint32_t *)(s->base + (size_t)y * s->pitch) + x;
}

/* Rows y0..y0+n-1 of landscape column x, into out (one burst read where it's contiguous: buffers are uncached). */
static void read_col(const surf_t *s, int x, int y0, int n, uint32_t *out)
{
    if (s->turn) { memcpy(out, at(s, x, y0), (size_t)n * 4); return; }
    for (int i = 0; i < n; i++) out[i] = *at(s, x, y0 + i);
}

static void write_col(const surf_t *s, int x, int y0, int n, const uint32_t *in)
{
    if (s->turn) { memcpy(at(s, x, y0), in, (size_t)n * 4); return; }
    for (int i = 0; i < n; i++) *at(s, x, y0 + i) = in[i];
}

static void forget(struct fbmap *m)
{
    free(m->shadow);
    free(m->svis);
    m->shadow = NULL;
    m->svis = NULL;
    m->valid = 0;
}

static void unmap(struct fbmap *m)
{
    forget(m);
    munmap(m->s.base, m->s.len);
}

static void unmap_all(void)
{
    for (int i = 0; i < S.nmaps; i++) unmap(&S.maps[i]);
    S.nmaps = 0;
}

/* Our mapping of MPC's buffer. */
static void drop_src(void)
{
    if (S.src.s.base) unmap(&S.src);
    S.src = fbmap();
    S.src_there = 0;
}

static void close_display(const char *why)
{
    unmap_all();
    if (S.fd >= 0) close(S.fd);
    S.fd = -1;
    S.found = 0;
    snprintf(S.err, sizeof S.err, "%s", why);
}

#ifdef SCREENDRAW_TEST
static volatile int scr_test_flip;   /* the test counts it up when it brings a new picture to its screen */
/* Tests only: SCREENDRAW_FAKE_FB="file,width,height" is the display (XRGB8888, pitch = width * 4). */
static int fake_fb(struct fbmap *m)
{
    const char *spec = getenv("SCREENDRAW_FAKE_FB");
    char path[256];
    unsigned w, h;
    if (!spec || sscanf(spec, "%255[^,],%u,%u", path, &w, &h) != 3) return -1;
    int fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0) return -1;
    size_t len = (size_t)w * h * 4;
    void *p = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (p == MAP_FAILED) return -1;
    *m = fbmap(); m->fb_id = 1; m->s.base = (uint8_t *)p; m->s.len = len;
    set_geometry(&m->s, w, h, w * 4);
    return 0;
}
#endif

static int open_display(void)
{
    for (int i = 0; i < 8; i++) {
        char p[32];
        snprintf(p, sizeof p, "/dev/dri/card%d", i);
        int fd = open(p, O_RDWR | O_CLOEXEC);
        if (fd < 0) continue;
        /* A card with no master makes its first opener master, which would keep MPC from taking the display. MPC is
         * master by the time a plugin loads, so this fails harmlessly; it's here in case it ever isn't. */
        ioctl(fd, DRM_IOCTL_DROP_MASTER, 0);
        uint32_t ids[16];
        struct drm_mode_card_res r = {}; r.crtc_id_ptr = (uint64_t)(uintptr_t)ids; r.count_crtcs = 16;
        if (ioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &r) == 0) {
            uint32_t n = r.count_crtcs < 16 ? r.count_crtcs : 16;
            for (uint32_t k = 0; k < n; k++) {
                struct drm_mode_crtc c = {}; c.crtc_id = ids[k];
                if (ioctl(fd, DRM_IOCTL_MODE_GETCRTC, &c) == 0 && c.fb_id && c.mode_valid) {
                    S.fd = fd;
                    S.crtc = ids[k];
                    return 0;
                }
            }
        }
        close(fd);
    }
    snprintf(S.err, sizeof S.err, "no lit display");
    return -1;
}

static int map_fb(uint32_t fb_id, struct fbmap *m)
{
    struct drm_mode_fb_cmd2 f = {}; f.fb_id = fb_id;
    if (ioctl(S.fd, DRM_IOCTL_MODE_GETFB2, &f)) { snprintf(S.err, sizeof S.err, "GETFB2 failed"); return -1; }
    for (int i = 1; i < 4; i++)
        if (f.handles[i] && f.handles[i] != f.handles[0]) {
            struct drm_gem_close gc = {}; gc.handle = f.handles[i];
            ioctl(S.fd, DRM_IOCTL_GEM_CLOSE, &gc);
        }
    int rc = 0;
    if (!f.handles[0]) { snprintf(S.err, sizeof S.err, "no buffer handle (needs root)"); return -1; }
    if (f.pixel_format != FOURCC('X', 'R', '2', '4') && f.pixel_format != FOURCC('A', 'R', '2', '4')) rc = -1;
    if ((f.flags & DRM_MODE_FB_MODIFIERS) && f.modifier[0]) rc = -1;
    if (f.offsets[0] || f.pitches[0] < f.width * 4) rc = -1;
    if (rc) snprintf(S.err, sizeof S.err, "unsupported framebuffer format");
    struct drm_mode_map_dumb md = {}; md.handle = f.handles[0];
    void *p = MAP_FAILED;
    size_t len = (size_t)f.pitches[0] * f.height;
    if (!rc && ioctl(S.fd, DRM_IOCTL_MODE_MAP_DUMB, &md) == 0)
        p = mmap64(NULL, len, PROT_READ | PROT_WRITE, MAP_SHARED, S.fd, (off64_t)md.offset);
    struct drm_gem_close gc = {}; gc.handle = f.handles[0];   /* the mapping keeps the buffer alive */
    ioctl(S.fd, DRM_IOCTL_GEM_CLOSE, &gc);
    if (rc) return -1;
    if (p == MAP_FAILED) { snprintf(S.err, sizeof S.err, "can't map the framebuffer"); return -1; }
    *m = fbmap(); m->fb_id = fb_id; m->s.base = (uint8_t *)p; m->s.len = len;
    set_geometry(&m->s, f.width, f.height, f.pitches[0]);
    return 0;
}

/* SCREEN: the framebuffer on screen now, mapped. */
static struct fbmap *front(void)
{
#ifdef SCREENDRAW_TEST
    if (getenv("SCREENDRAW_FAKE_FB")) {
        if (!S.nmaps && fake_fb(&S.maps[0]) == 0) S.nmaps = 1;
        static int seen; if (seen != scr_test_flip) { seen = scr_test_flip; S.flips++; S.flipped = 1; }
        return S.nmaps ? &S.maps[0] : NULL;
    }
#endif
    if (S.fd < 0 && open_display()) return NULL;
    struct drm_mode_crtc c = {}; c.crtc_id = S.crtc;
    if (ioctl(S.fd, DRM_IOCTL_MODE_GETCRTC, &c) || !c.fb_id || !c.mode_valid) {
        close_display("display went away");
        return NULL;
    }
    if (c.fb_id != S.last_fb) { S.flips++; S.flipped = 1; S.last_fb = c.fb_id; }
    long long t = now_ns();
    if (t - S.mapped_at > REMAP_NS) { unmap_all(); S.mapped_at = t; }
    for (int i = 0; i < S.nmaps; i++)
        if (S.maps[i].fb_id == c.fb_id) return &S.maps[i];
    if (S.nmaps == NMAPS) {
        unmap(&S.maps[0]);
        memmove(&S.maps[0], &S.maps[1], sizeof S.maps[0] * (NMAPS - 1));
        S.nmaps--;
    }
    if (map_fb(c.fb_id, &S.maps[S.nmaps])) return NULL;
    return &S.maps[S.nmaps++];
}

/* ---- finding the canvas ---- */

static inline int near(uint32_t px, uint32_t want)
{
    for (int s = 0; s < 24; s += 8) {
        int d = (int)(px >> s & 255) - (int)(want >> s & 255);
        if (d < -6 || d > 6) return 0;
    }
    return 1;
}

/* The longest run in col[0..n) alternating a, b, a, ... (starting on a): its start and length. */
static int marker_run(const uint32_t *col, int n, uint32_t a, uint32_t b, int *start)
{
    int best = 0, len = 0;
    for (int y = 0; y < n; y++) {
        if (len && near(col[y], len & 1 ? b : a)) len++;
        else len = near(col[y], a) ? 1 : 0;
        if (len > best) { best = len; *start = y - len + 1; }
    }
    return best;
}

/* Look for the canvas's marker edges in a buffer. Sets cx, cy, cw, ch and returns 1 if found. */
static int find_canvas_(const surf_t *s, int *best)
{
    uint32_t *col = (uint32_t *)malloc((size_t)s->lh * 4);
    if (!col) return 0;
    int lx = -1, ly = 0, ln = 0, ok = 0;
    for (int x = 0; x < s->lw && !ok; x++) {
        read_col(s, x, 0, s->lh, col);
        int st = 0, n;
        if (lx < 0) {
            if ((n = marker_run(col, s->lh, SCR_MARK_L_A, SCR_MARK_L_B, &st)) >= MIN_RUN) { lx = x; ly = st; ln = n; }
            if (n > best[2]) { best[0] = x; best[1] = st; best[2] = n; }
        } else if (S.ew) {
            /* The size is known. Something of MPC may lie over a part of either edge (the One+ has a strip at the left of the screen):
             * the two together must give the full height, otherwise nothing is taken and the search goes on. */
            if (x - lx - 1 != S.ew || (n = marker_run(col, s->lh, SCR_MARK_R_A, SCR_MARK_R_B, &st)) < MIN_RUN) continue;
            int y0 = st < ly ? st : ly, y1 = st + n > ly + ln ? st + n : ly + ln;
            if (y1 - y0 - 2 != S.eh) break;
            S.cx = lx + 1; S.cw = S.ew; S.cy = y0 + 1; S.ch = S.eh;
            ok = 1;
        } else if ((n = marker_run(col, s->lh, SCR_MARK_R_A, SCR_MARK_R_B, &st)) >= MIN_RUN && abs(st - ly) <= 1) {
            /* the rows both edges share; the first and last of them are the canvas's top and bottom lines */
            int y0 = st > ly ? st : ly, y1 = (st + n < ly + ln ? st + n : ly + ln);
            S.cx = lx + 1; S.cw = x - lx - 1;
            S.cy = y0 + 1; S.ch = y1 - y0 - 2;
            ok = S.cw > 8 && S.ch > 8;
        }
        if (lx >= 0 && x > lx) { int e = 0, k = marker_run(col, s->lh, SCR_MARK_R_A, SCR_MARK_R_B, &e); if (k > best[5]) { best[3] = x; best[4] = e; best[5] = k; } }
    }
    free(col);
    return ok;
}

/* Only for the log: where the canvas's colour begins and ends on a row and a column of the screen, and the colours just outside it. */
static void describe(const surf_t *s, int ok, const int *b, char *out, int n)
{
    int x0 = -1, x1 = -1, y0 = -1, y1 = -1;
    const int row = s->lh / 2, col = s->lw * 2 / 5;
    for (int x = 0; x < s->lw; x++) if (near(*at(s, x, row), SCR_CANVAS_BG)) { if (x0 < 0) x0 = x; x1 = x; }
    for (int y = 0; y < s->lh; y++) if (near(*at(s, col, y), SCR_CANVAS_BG)) { if (y0 < 0) y0 = y; y1 = y; }
    int k = snprintf(out, (size_t)n, "%s %dx%d turn %d pitch %u, left run x%d y%d n%d, right run x%d y%d n%d, ground x%d-%d y%d-%d", ok ? "FOUND" : "no", s->lw, s->lh, s->turn, s->pitch, b[0], b[1], b[2], b[3], b[4], b[5], x0, x1, y0, y1);
    const int px[2] = { x0 - 1, x1 + 1 };
    for (int e = 0; e < 2; e++)
        for (int y = row; y < row + 4 && k > 0 && k < n - 10; y++) if (px[e] >= 0 && px[e] < s->lw) k += snprintf(out + k, (size_t)(n - k), "%s%06x", y == row ? (e ? ", R " : ", L ") : " ", *at(s, px[e], y) & 0xFFFFFF);
}
static int find_canvas(const surf_t *s)
{
    int b[6] = { -1, -1, 0, -1, -1, 0 };
    const int ok = find_canvas_(s, b);
    const int where = S.tried > 0;   /* the search in MPC's buffers counts them */
    if (!where || ok || b[2] > 8) describe(s, ok, b, S.seen[where], sizeof S.seen[0]);
    return ok;
}

/* One line of /proc/self/maps: a DRM buffer mapped rw and shared? Its place, its number on the card and the card's name. */
static int drm_line(const char *line, unsigned long *a, unsigned long *e, unsigned long long *off, char *path, size_t n)
{
    char perms[8];
    const char *pat = "/dev/dri/";
#ifdef SCREENDRAW_TEST
    if (getenv("SCREENDRAW_FAKE_SRC")) pat = getenv("SCREENDRAW_FAKE_SRC");   /* a file the test maps as MPC would */
#endif
    const char *at_path = strstr(line, pat);
    if (!at_path || sscanf(line, "%lx-%lx %7s %llx", a, e, perms, off) != 4) return 0;
    if (perms[0] != 'r' || perms[1] != 'w' || perms[3] != 's') return 0;
    snprintf(path, n, "%s", at_path);
    path[strcspn(path, " \r\n")] = 0;
    return 1;
}

/* Is this file number open on that card? (never our own file: a buffer belongs to the file that made it) */
static int is_card(int fd, const char *path)
{
    char link[40], to[80];
    if (fd < 0 || fd == S.fd) return 0;
    snprintf(link, sizeof link, "/proc/self/fd/%d", fd);
    ssize_t n = readlink(link, to, sizeof to - 1);
    if (n <= 0) return 0;
    to[n] = 0;
    return strcmp(to, path) == 0;
}

/* The same buffer once more, mapped by us through MPC's own file. The kernel keeps it alive until we unmap it, whatever MPC does.
 * If MPC has let it go in the meantime mmap just fails. */
static void *own_mapping(const char *path, size_t len, unsigned long long off)
{
#ifdef TEST_OWN_MAPS
    (void)path; (void)len; (void)off;
    return secondMap();
#else
    if (is_card(S.src_fd, path)) {
        void *p = mmap64(NULL, len, PROT_READ | PROT_WRITE, MAP_SHARED, S.src_fd, (off64_t)off);
        if (p != MAP_FAILED) return p;
    }
    for (int fd = 0; fd < 1024; fd++) {
        if (fd == S.src_fd || !is_card(fd, path)) continue;
        S.cards++;
        void *p = mmap64(NULL, len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, (off64_t)off);
        if (p != MAP_FAILED) { S.src_fd = fd; return p; }
        S.why = errno;
    }
    return MAP_FAILED;
#endif
}

/* SOURCE: the DRM buffers MPC has mapped (rw, shared, large enough, not ours), each mapped by us as well and tried in both
 * orientations of the screen's size; the first holding the canvas becomes the target. Returns 1 if found. */
static int find_source(void)
{
    if (!S.lw) return 0;             /* the screen's size, from the display, comes first */
    step('a');
    drop_src();
    S.bufs = S.tried = S.mapfail = S.cards = 0;
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return 0;
    char line[512];
    int ok = 0;
    while (!ok && fgets(line, sizeof line, f)) {
        unsigned long a, e;
        unsigned long long off;
        char path[64];
        if (!drm_line(line, &a, &e, &off, path, sizeof path) || e - a < (size_t)S.lw * S.lh * 4) continue;
        int ours = 0;
        for (int i = 0; i < S.nmaps; i++) ours |= (unsigned long)(uintptr_t)S.maps[i].s.base == a;
        if (ours) continue;
        S.bufs++;
        void *p = own_mapping(path, e - a, off);
        if (p == MAP_FAILED) { S.mapfail++; continue; }
        S.tried++;
        for (int g = 0; g < 2 && !ok; g++) {
            surf_t s = surf_t(); s.base = (uint8_t *)p; s.len = e - a;
            if (g == 0) set_geometry(&s, (uint32_t)S.lw, (uint32_t)S.lh, (uint32_t)S.lw * 4);   /* landscape */
            else set_geometry(&s, (uint32_t)S.lh, (uint32_t)S.lw, (uint32_t)S.lh * 4);          /* portrait */
            if (find_canvas(&s)) {
                S.src.s = s;
                S.src_at = a; S.src_off = off; S.src_there = 1; S.src_checked = now_ns();
                snprintf(S.src_path, sizeof S.src_path, "%s", path);
                ok = 1;
            }
        }
        if (!ok) munmap(p, e - a);
    }
    fclose(f);
    S.last = S.tried;
    S.tried = 0;
    return ok;
}

/* Does MPC still use this buffer? Looked up a few times a second only: drawing into it is safe either way, just useless then. */
static int src_alive(void)
{
    if (!S.src.s.base) return 0;
    long long t = now_ns();
    if (t - S.src_checked < RESCAN_NS) return S.src_there;
    S.src_checked = t;
    S.src_there = 0;
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return 0;
    char line[512], path[64];
    unsigned long a, e;
    unsigned long long off;
    while (!S.src_there && fgets(line, sizeof line, f))
        S.src_there = drm_line(line, &a, &e, &off, path, sizeof path) && a == S.src_at && off == S.src_off && !strcmp(path, S.src_path);
    fclose(f);
    return S.src_there;
}

static void adopt_canvas(void)
{
    free(S.vis); free(S.col);
    S.vis = (uint8_t *)calloc((size_t)S.ch, 1);
    S.col = (uint32_t *)malloc((size_t)(S.ch + S.cw + 2) * 4);
    if (!S.vis || !S.col) { S.found = 0; snprintf(S.err, sizeof S.err, "out of memory"); return; }
    S.renew = 1;                     /* the painter starts from an empty picture; until it is ready the last one is shown */
    for (int i = 0; i < S.nmaps; i++) forget(&S.maps[i]);
    S.found = 1;
    S.serial++;                      /* the blank canvas counts as a frame: drawn wherever it's missing */
}

/* Look for the canvas: in MPC's own buffer (unless SCREEN is asked for), else on screen. */
static void scan(struct fbmap *m)
{
    S.found = 0;
    S.use_src = 0;
    S.scanned_at = now_ns();
    if (m) { S.lw = m->s.lw; S.lh = m->s.lh; }
    S.src_moves = S.src_new = S.scr_new = S.both = 0;
    S.still_at = now_ns();
    if (S.want == T_AUTO && S.src_bad && m) {
        int src = find_source(), x = S.cx, y = S.cy, w = S.cw, h = S.ch;
        if (find_canvas(&m->s)) S.both = src && x == S.cx && y == S.cy && w == S.cw && h == S.ch;
        else { snprintf(S.err, sizeof S.err, "canvas not on screen"); return; }
    }
    else if (S.want != T_SCREEN && !(S.want == T_AUTO && S.src_bad) && find_source()) S.use_src = 1;
    else if (S.want != T_SOURCE && m && find_canvas(&m->s)) S.use_src = 0;
    else { snprintf(S.err, sizeof S.err, "canvas not on screen"); return; }
    adopt_canvas();
}

/* Which canvas rows have both markers in this buffer. Returns how many do. */
static int visible(const surf_t *s)
{
    uint32_t *l = S.col;
    int n = S.ch + 2, y0 = S.cy - 1, cnt = 0;      /* the marker columns include the top and bottom lines */
    read_col(s, S.cx - 1, y0, n, l);
    for (int i = 1; i <= S.ch; i++) S.vis[i - 1] = near(l[i], i & 1 ? SCR_MARK_L_B : SCR_MARK_L_A);   /* row 0 is a */
    read_col(s, S.cx + S.cw, y0, n, l);
    S.hidden = 0;
    for (int i = 1; i <= S.ch; i++) {
        int right = near(l[i], i & 1 ? SCR_MARK_R_B : SCR_MARK_R_A);
        S.hidden |= right != S.vis[i - 1];
        S.vis[i - 1] |= right;       /* one marker is enough: a panel can lie over the other one */
    }
    for (int i = 0; i < S.ch; i++) cnt += S.vis[i];
    return cnt;
}

static inline int shut_at(int x, int y) { return S.hidden && S.shut[x / CELL][y / CELL]; }

/* Which squares lie under a panel? Ours are the points that hold what was written there last, or the bare canvas (MPC has just
 * painted it anew). Everything else is MPC's. Looked at in MPC's own buffer if we have it. Returns 1 if something changed. */
static int panel(const struct fbmap *m)
{
    static int was;
    int changed = S.hidden != was;
    was = S.hidden;
    if (!S.hidden) { if (changed) memset(S.shut, 0, sizeof S.shut); return changed; }
    for (int cx = 0; cx * CELL < S.cw && cx < 128; cx++)
        for (int cy = 0; cy * CELL < S.ch && cy < 64; cy++) {
            uint8_t no = 0;
            for (int k = 0; k < 5 && !no; k++) {
                static const int px[5] = { 8, 1, 14, 1, 14 }, py[5] = { 8, 1, 1, 14, 14 };
                int x = cx * CELL + px[k], y = cy * CELL + py[k];
                if (x >= S.cw || y >= S.ch) continue;
                uint32_t v = *at(&m->s, S.cx + x, S.cy + y) & 0xFFFFFE;
                no = !(near(v, SCR_CANVAS_BG) || (m->shadow && v == (m->shadow[(size_t)x * S.ch + y] & 0xFFFFFE)));
            }
            if (S.shut[cx][cy] != no) { S.shut[cx][cy] = no; changed = 1; }
        }
    return changed;
}

static inline int wit_x(int i) { return (S.cw - 1) * i / (WIT_X - 1); }
static const scr_shape_t *shape_now(void) { return S.shape && S.shape->w == S.cw && S.shape->h == S.ch ? S.shape : NULL; }
static inline int first_row(int x) { const scr_shape_t *s = shape_now(); return s ? s->lo[x] : 0; }
static inline int last_row(int x) { const scr_shape_t *s = shape_now(); return s ? s->hi[x] : S.ch - 1; }
static inline int wit_y(int i, int j) { int x = wit_x(i), a = first_row(x), b = last_row(x); return a + (b - a) * j / (WIT_Y - 1); }

/* Has MPC painted over what was last copied into this buffer? Witnesses on rows visible then and now. */
static int intact(const struct fbmap *m, int close)
{
    if (!m->valid) return 0;
    /* While a panel is about, MPC paints narrow strips beside it that fit between two witnesses: every eighth column is looked at */
    if (close)
        for (int x = 4; x < S.cw; x += 8)
            for (int k = 1; k < 6; k += 2) {
                int y = first_row(x) + (last_row(x) - first_row(x)) * k / 6;
                if (S.vis[y] && m->svis[y] && !shut_at(x, y) && ((*at(&m->s, S.cx + x, S.cy + y) ^ m->shadow[(size_t)x * S.ch + y]) & 0xFFFFFE)) return 0;
            }
    for (int i = 0; i < WIT_X; i++)
        for (int j = 0; j < WIT_Y; j++) {
            int x = wit_x(i), y = wit_y(i, j);
            if (S.vis[y] && m->svis[y] && !shut_at(x, y) && (*at(&m->s, S.cx + x, S.cy + y) & 0xFFFFFF) != m->wit[i * WIT_Y + j]) return 0;
        }
    return 1;
}

/* The same for the right edge alone, cheap enough for every tick: that is where the Q-Link panel comes in. */
static int edge_intact(const struct fbmap *m)
{
    if (!m->valid) return 1;
    for (int j = 0; j < WIT_Y; j++) {
        int x = wit_x(WIT_X - 1), y = wit_y(WIT_X - 1, j);
        if (S.vis[y] && m->svis[y] && !shut_at(x, y) && (*at(&m->s, S.cx + x, S.cy + y) & 0xFFFFFF) != m->wit[(WIT_X - 1) * WIT_Y + j]) return 0;
    }
    return 1;
}

static uint32_t samples(const surf_t *s)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < WIT_X; i++)
        for (int j = 0; j < WIT_Y; j++) h = (h ^ (*at(s, S.cx + wit_x(i), S.cy + wit_y(i, j)) & 0xFFFFFF)) * 16777619u;
    return h;
}

/* Drawing into MPC's own buffer only shows if MPC brings that buffer to the screen. A Live III does so only when
 * something in its own UI changes, so the picture stood still. Called after each copy into MPC's buffer: true when
 * several different pictures went in there while the screen kept showing the same one, or when a picture that stands
 * still (the title of a piece) has not arrived after STILL_NS. */
static int stale(const struct fbmap *scr)
{
    if (!scr) return 0;
    uint32_t a = samples(&scr->s), b = samples(&S.src.s);
    long long t = now_ns();
    if (b != S.seen_src || a == b) S.still_at = t;
    if (b != S.seen_src) S.src_new++;
    if (a != S.seen_scr) { S.src_moves = 0; S.scr_new++; }
    else if (b != S.seen_src) S.src_moves++;
    S.seen_scr = a;
    S.seen_src = b;
    if (S.src_moves >= 6 || t - S.still_at > STILL_NS) return 1;
    if (S.src_new < 40) return 0;
    int slow = S.scr_new * 5 < S.src_new * 4;      /* MPC shows some of the pictures only (its meters move, the game moves more) */
    S.src_new = S.scr_new = 0;
    return slow;
}

/* Are the canvas's markers still in this buffer? Two pixels: the left marker at the first visible row and the
 * right one at the last. MPC opening another page paints over them, so this is checked before every column. */
static int still_ours(const surf_t *s, int vy0, int vy1)
{
    int l = near(*at(s, S.cx - 1, S.cy + vy0), (vy0 + 1) & 1 ? SCR_MARK_L_B : SCR_MARK_L_A);
    if (l && !S.hidden) return near(*at(s, S.cx + S.cw, S.cy + vy1), (vy1 + 1) & 1 ? SCR_MARK_R_B : SCR_MARK_R_A);
    if (!S.hidden) return 0;
    return l || near(*at(s, S.cx - 1, S.cy + vy1), (vy1 + 1) & 1 ? SCR_MARK_L_B : SCR_MARK_L_A) ||
           near(*at(s, S.cx + S.cw, S.cy + vy0), (vy0 + 1) & 1 ? SCR_MARK_R_B : SCR_MARK_R_A) || near(*at(s, S.cx + S.cw, S.cy + vy1), (vy1 + 1) & 1 ? SCR_MARK_R_B : SCR_MARK_R_A);
}

/* A buffer that lies as the picture does (landscape): row by row from the top, 16 rows (one square) at a time. */
static int blit_rows(struct fbmap *m, int full, int vy0, int vy1)
{
    uint32_t *row = S.col;
    int wrote = -1;
    for (int y0 = 0; y0 < S.ch; y0 += CELL) {
        int y1 = y0 + CELL < S.ch ? y0 + CELL : S.ch, a = 0, b = S.cw - 1;
        if (!full && (y0 / CELL & 7) != m->turn) {
            size_t n = (size_t)(y1 - y0) * 4;
            while (a <= b && !memcmp(S.pic + (size_t)a * S.ch + y0, m->shadow + (size_t)a * S.ch + y0, n)) a++;
            while (b >= a && !memcmp(S.pic + (size_t)b * S.ch + y0, m->shadow + (size_t)b * S.ch + y0, n)) b--;
            if (a > b) continue;
        }
        for (int y = y0; y < y1; y++) {
            if (!S.vis[y]) continue;
            if (!(y & 3) && !still_ours(&m->s, vy0, vy1)) {
                if (wrote >= 0 && wrote + 1 < S.ch) memcpy(at(&m->s, S.cx, S.cy + wrote), at(&m->s, S.cx, S.cy + wrote + 1), (size_t)S.cw * 4);
                return 0;
            }
            for (int x = a; x <= b;) {
                if (y < first_row(x) || y > last_row(x) || shut_at(x, y)) { x++; continue; }
                int e = x;
                while (e <= b && y >= first_row(e) && y <= last_row(e) && !shut_at(e, y)) e++;
                const uint32_t *p = S.pic + (size_t)x * S.ch + y;
                for (int i = 0; i < e - x; i++, p += S.ch) row[i] = *p | 0xFF000000u;
                memcpy(at(&m->s, S.cx + x, S.cy + y), row, (size_t)(e - x) * 4);
                x = e;
            }
            wrote = y;
        }
        for (int x = a; x <= b; x++) memcpy(m->shadow + (size_t)x * S.ch + y0, S.pic + (size_t)x * S.ch + y0, (size_t)(y1 - y0) * 4);
    }
    return 1;
}

/* Copy the canvas into a buffer: in full, or only each column's changed span since the last copy into it.
 * In MPC's own buffer (SOURCE) MPC may paint another page while this runs: the copy stops at the first column whose
 * check finds the markers gone, and the column written just before is covered with its neighbour from MPC's new
 * page, so at most one column of ours could linger, hidden in MPC's own pixels. */
static void blit(struct fbmap *m, int full)
{
    long long t0 = cpu_ns();
    if (!m->shadow) {
        m->shadow = (uint32_t *)malloc((size_t)S.cw * S.ch * 4);
        m->svis = (uint8_t *)malloc((size_t)S.ch);
        if (!m->shadow || !m->svis) { forget(m); return; }
        full = 1;
    }
    if (!m->valid || memcmp(m->svis, S.vis, (size_t)S.ch)) full = 1;   /* rows came into view: they need everything */
    m->turn = (m->turn + 1) & 7;     /* every copy renews one column of eight in full: whatever MPC painted between the witnesses is gone soon */
    uint32_t *row = S.col;
    int vy0 = 0, vy1 = S.ch - 1, wrote = -1;
    while (vy0 < S.ch && !S.vis[vy0]) vy0++;
    while (vy1 >= 0 && !S.vis[vy1]) vy1--;
    if (vy0 > vy1) return;
    if (!m->s.turn && !blit_rows(m, full, vy0, vy1)) { m->valid = 0; S.aborts++; return; }
    /* A turned buffer: its first line is the right edge of the picture, so the copy runs from right to left */
    if (m->s.turn) for (int x = S.cw - 1; x >= 0; x--) {
        if (!still_ours(&m->s, vy0, vy1)) {
            if (wrote > 0) {
                read_col(&m->s, S.cx + wrote - 1, S.cy, S.ch, row);
                write_col(&m->s, S.cx + wrote, S.cy, S.ch, row);
            }
            m->valid = 0;
            S.aborts++;
            return;
        }
        const uint32_t *src = S.pic + (size_t)x * S.ch;
        uint32_t *sh = m->shadow + (size_t)x * S.ch;
        int lo = first_row(x), hi = last_row(x);
        if (!full && (x >> 3 & 7) != m->turn) {
            while (lo <= hi && src[lo] == sh[lo]) lo++;
            while (hi >= lo && src[hi] == sh[hi]) hi--;
            if (lo > hi) continue;
        }
        for (int y = lo; y <= hi;) {
            if (!S.vis[y] || shut_at(x, y)) { y++; continue; }
            int e = y;
            while (e <= hi && S.vis[e] && !shut_at(x, e)) e++;
            for (int i = y; i < e; i++) row[i - y] = src[i] | 0xFF000000u;
            write_col(&m->s, S.cx + x, S.cy + y, e - y, row);
            wrote = x;
            y = e;
        }
        memcpy(sh + lo, src + lo, (size_t)(hi - lo + 1) * 4);
    }
    if (!still_ours(&m->s, vy0, vy1)) { m->valid = 0; S.aborts++; return; }   /* gone at the last moment */
    for (int i = 0; i < WIT_X; i++)
        for (int j = 0; j < WIT_Y; j++) {
            int x = wit_x(i), y = wit_y(i, j);
            uint32_t v = (S.pic[(size_t)x * S.ch + y] ^ 1) & 0xFFFFFF;
            m->wit[i * WIT_Y + j] = v;
            if (S.vis[y] && !shut_at(x, y)) *at(&m->s, S.cx + x, S.cy + y) = v | 0xFF000000u;
        }
    memcpy(m->svis, S.vis, (size_t)S.ch);
    m->valid = 1;
    m->serial = S.serial;
    S.blits++;
    S.blit_ns += (double)(cpu_ns() - t0);
}

/* The second picture (the label of the cartridge). A few of its pixels are written one bit off, as above, so that
 * a repaint by MPC is noticed. */
static void patch(struct fbmap *m)
{
    const scr_shape_t *s = shape_now();
    const scr_patch_t *p = s ? s->patch : NULL;
    if (!p || !p->serial) return;
    int x0 = S.cx + p->dx, y0 = S.cy + p->dy;
    if (x0 < 0 || y0 < 0 || x0 + p->w > m->s.lw || y0 + p->h > m->s.lh) return;
    for (int i = 0; i < p->nprobe; i++) {
        int x = S.cx + p->probe[i].x, y = S.cy + p->probe[i].y;
        if (x < 0 || y < 0 || x >= m->s.lw || y >= m->s.lh || !near(*at(&m->s, x, y), p->probe[i].col)) { m->pserial = 0; return; }
    }
    const int n = p->w * p->h, step = n / 37 | 1;
    if (m->pserial == p->serial) {
        int same = 1;
        for (int i = step / 2; i < n && same; i += step)
            if (p->px[i] >> 24) same = (*at(&m->s, x0 + i / p->h, y0 + i % p->h) & 0xFFFFFF) == ((p->px[i] ^ 1) & 0xFFFFFF);
        if (same) return;
    }
    for (int x = 0; x < p->w; x++) {
        const uint32_t *c = p->px + x * p->h;
        for (int y = 0; y < p->h;) {
            if (!(c[y] >> 24)) { y++; continue; }
            int e = y;
            while (e < p->h && c[e] >> 24) e++;
            write_col(&m->s, x0 + x, y0 + y, e - y, c + y);
            y = e;
        }
    }
    for (int i = step / 2; i < n; i += step)
        if (p->px[i] >> 24) *at(&m->s, x0 + i / p->h, y0 + i % p->h) = p->px[i] ^ 1;
    m->pserial = p->serial;
}

/* ---- the painter: draws the game, whatever MPC does meanwhile ---- */

static void *paint_run(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "gamepaint");
    long long next = 0;              /* as important as MPC's own picture; the music is calculated with much less */
    pthread_mutex_lock(&S.mtx);
    while (S.running) {
        long long t = now_ns();
        if (S.found && S.nvis && S.nowners && t >= next) {
            next = t + 1000000000LL / S.fps;
            size_t n = (size_t)S.cw * S.ch;
            if (S.pw != S.cw || S.ph != S.ch) {
                free(S.c.px); free(S.pic); free(S.spare);
                S.c.px = (uint32_t *)malloc(n * 4); S.pic = (uint32_t *)malloc(n * 4); S.spare = (uint32_t *)malloc(n * 4);
                S.pw = S.ph = 0;
                if (S.c.px && S.pic && S.spare) { S.pw = S.cw; S.ph = S.ch; for (size_t i = 0; i < n; i++) S.pic[i] = SCR_CANVAS_BG; }
                S.renew = 1;
            }
            if (S.pw) {
                S.c.w = S.pw; S.c.h = S.ph;
                if (S.renew) { for (size_t i = 0; i < n; i++) S.c.px[i] = SCR_CANVAS_BG; S.c.blank++; S.renew = 0; }
                scr_draw_fn fn = S.fn[S.nowners - 1];
                void *owner = S.owner[S.nowners - 1];
                S.painting = 1;
                pthread_mutex_unlock(&S.mtx);
                long long d0 = cpu_ns();
                S.calls++;
                int fresh = fn(owner, &S.c);
                if (fresh) memcpy(S.spare, S.c.px, n * 4);
                double took = (double)(cpu_ns() - d0);
                pthread_mutex_lock(&S.mtx);
                S.painting = 0;
                S.draw_ns += took;
                if (fresh) { uint32_t *p = S.pic; S.pic = S.spare; S.spare = p; S.serial++; S.frames++; }
            }
        }
        pthread_mutex_unlock(&S.mtx);
        usleep(TICK_US);
        pthread_mutex_lock(&S.mtx);
    }
    pthread_mutex_unlock(&S.mtx);
    return NULL;
}

/* ---- the thread ---- */

/* Bring the picture into this buffer, if it is missing there, damaged or old. S.vis has to belong to it. */
static void cover(struct fbmap *m)
{
    if (!intact(m, now_ns() < S.hot)) {
        if (m->valid) S.repaints++;
        m->valid = 0;
        blit(m, 1);
    } else if (m->serial != S.serial) blit(m, 0);
    patch(m);
}

static void *run(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "screendraw");
    long long next_frame = 0, checked_at = 0, looked_at = 0, before = now_ns();
    /* It has little to do, but that at once: what MPC has painted over must be covered before the screen shows it */
    setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), -10);
    S.stat_at = now_ns();
    pthread_mutex_lock(&S.mtx);
    while (S.running) {
        /* Every tick asks only which framebuffer is on screen (one ioctl). The buffer itself (uncached memory, slow
         * to read) is looked at when MPC flips (SCREEN), when a frame is due, and every CHECK_NS otherwise. */
        long long t = now_ns();
        if (t - before > S.gap) S.gap = t - before;
        S.flipped = 0;
        step('f');
        struct fbmap *m = front();
        step('l');
        if (S.found && S.use_src && !src_alive()) S.found = 0;   /* MPC let its buffer go: look again */
        struct fbmap *dst = S.found ? (S.use_src ? &S.src : m) : NULL;
        if (!S.found) {
            if (t - S.scanned_at > RESCAN_NS) scan(m);
        } else if (dst) {
            int due = S.nowners && t >= next_frame;
            const int ready = S.pw == S.cw && S.ph == S.ch;
            if (due) next_frame = t + 1000000000LL / S.fps;
            /* MPC has just brought a new picture of its whole UI to the screen: cover the canvas there first, everything else can wait */
            if (ready && S.flipped && !S.use_src && !S.hidden) {
                S.nvis = visible(&dst->s);
                if (S.nvis && !S.hidden) { cover(dst); long long l = now_ns() - before; if (l > S.late) S.late = l; }
                else S.hidden = 0;
            }
            int hot = 0;             /* MPC paints the bare canvas anew: that has to be covered before it is shown */
            if ((S.both || S.use_src) && t - looked_at >= LOOK_NS && src_alive()) { looked_at = t; hot = t < S.hot ? !intact(&S.src, 1) : !edge_intact(&S.src); }
            if (hot) S.hot = t + HOT_NS;
            if ((S.flipped && !S.use_src) || hot || due || dst->serial != S.serial || t - checked_at >= CHECK_NS) {
                checked_at = t;
                const struct fbmap *own = S.both && src_alive() ? &S.src : dst;
                S.nvis = visible(&own->s);
                if (panel(own)) { for (int i = 0; i < S.nmaps; i++) S.maps[i].valid = 0; S.src.valid = 0; S.hot = t + HOT_NS; }
                if (S.hidden) S.hot = t + HOT_NS;
                if (own != dst) { int h = S.hidden; S.nvis = visible(&dst->s); S.hidden |= h; }
                if (!S.nvis) {
                    if (t - S.scanned_at > RESCAN_NS) scan(m);   /* not there: maybe it moved */
                } else if (ready) {
                    step(S.use_src ? 'm' : 's');
                    cover(dst);
                    if (S.both && !src_alive()) S.both = 0;
                    if (S.both) {
                        step('m');
                        int h = S.hidden, seen = S.nvis, there = visible(&S.src.s);
                        S.hidden |= h;
                        if (there) cover(&S.src);
                        S.nvis = seen;
                    }
                    if (S.use_src && due && S.want == T_AUTO && stale(m)) {
                        S.src_bad = 1;
                        scan(m);         /* finds the canvas on the screen itself */
                    }
                }
            }
        }
        if (t - S.stat_at >= 1000000000LL) {
            double s = (double)(t - S.stat_at) / 1e9;
            S.c.fps = (float)(S.frames / s);
            S.c.blit_ms = S.blits ? (float)(S.blit_ns / S.blits / 1e6) : 0;
            S.c.draw_ms = S.frames ? (float)(S.draw_ns / S.frames / 1e6) : 0;
            S.c.repaints_s = (int)(S.repaints / s + 0.5);
            S.c.flips_s = (int)(S.flips / s + 0.5);
            S.c.source = S.found && S.use_src;
            S.frames = S.blits = S.repaints = S.flips = 0;
            S.blit_ns = S.draw_ns = 0;
            S.stat_at = t;
        }
        before = now_ns();
        pthread_mutex_unlock(&S.mtx);
        step('w');
        usleep(t < S.hot ? TICK_HOT_US : TICK_US);
        pthread_mutex_lock(&S.mtx);
    }
    pthread_mutex_unlock(&S.mtx);
    pthread_join(S.painter, NULL);
    pthread_mutex_lock(&S.mtx);
    close_display("stopped");
    drop_src();
    S.src_fd = -1;
    step('e');
    free(S.c.px); free(S.pic); free(S.spare); free(S.vis); free(S.col);
    S.c.px = S.pic = S.spare = NULL; S.pw = S.ph = 0; S.vis = NULL; S.col = NULL;
    pthread_mutex_unlock(&S.mtx);
    return NULL;
}

void scr_attach(void *owner, scr_draw_fn fn)
{
    pthread_mutex_lock(&S.mtx);
    if (S.nowners < 8) {
        S.owner[S.nowners] = owner;
        S.fn[S.nowners++] = fn;
    }
    if (!S.running) {
        S.running = 1;
        S.err[0] = 0;
        S.scanned_at = 0;
        if (pthread_create(&S.painter, NULL, paint_run, NULL)) { S.running = 0; snprintf(S.err, sizeof S.err, "no thread for the painter"); }
        else if (pthread_create(&S.thread, NULL, run, NULL)) {
            S.running = 0;
            snprintf(S.err, sizeof S.err, "no thread for the screen");
            pthread_mutex_unlock(&S.mtx);
            pthread_join(S.painter, NULL);
            pthread_mutex_lock(&S.mtx);
        }
    }
    pthread_mutex_unlock(&S.mtx);
}

void scr_detach(void *owner)
{
    pthread_mutex_lock(&S.mtx);
    for (int i = 0; i < S.nowners; i++)
        if (S.owner[i] == owner) {
            memmove(&S.owner[i], &S.owner[i + 1], sizeof S.owner[0] * (size_t)(S.nowners - i - 1));
            memmove(&S.fn[i], &S.fn[i + 1], sizeof S.fn[0] * (size_t)(S.nowners - i - 1));
            S.nowners--;
            break;
        }
    int stop = S.running && !S.nowners;
    if (stop) S.running = 0;
    while (S.painting) { pthread_mutex_unlock(&S.mtx); usleep(500); pthread_mutex_lock(&S.mtx); }   /* it may be painting for this owner */
    pthread_mutex_unlock(&S.mtx);
    if (stop) pthread_join(S.thread, NULL);
}

void scr_set_size(int w, int h)
{
    pthread_mutex_lock(&S.mtx);
    S.ew = w; S.eh = h;
    pthread_mutex_unlock(&S.mtx);
}

void scr_set_shape(const scr_shape_t *shape)
{
    pthread_mutex_lock(&S.mtx);
    S.shape = shape;
    pthread_mutex_unlock(&S.mtx);
}

void scr_set_step(char *letter) { g_step = letter; }

void scr_set_fps(int fps)
{
    pthread_mutex_lock(&S.mtx);
    S.fps = fps < 1 ? 1 : fps > 60 ? 60 : fps;
    pthread_mutex_unlock(&S.mtx);
}

void scr_set_target(int target)
{
    pthread_mutex_lock(&S.mtx);
    int w = target == 1 ? T_SCREEN : target == 2 ? T_SOURCE : T_AUTO;
    if (w != S.want) { S.want = w; S.found = 0; S.scanned_at = 0; S.src_bad = 0; }   /* look again, for the new target */
    pthread_mutex_unlock(&S.mtx);
}

int scr_status(char *buf, int n)
{
    pthread_mutex_lock(&S.mtx);
    int r;
    if (!S.found) r = snprintf(buf, n, "%s", S.err[0] ? S.err : "starting");
    else if (!S.nvis) r = snprintf(buf, n, "%dx%d, not on screen", S.cw, S.ch);
    else r = snprintf(buf, n, "%s %dx%d  %.0f fps  draw %.2f ms  copy %.2f ms  %d flips/s",
                      S.use_src ? "SOURCE" : "SCREEN", S.cw, S.ch, S.c.fps, S.c.draw_ms, S.c.blit_ms, S.c.flips_s);
    pthread_mutex_unlock(&S.mtx);
    return r;
}

/* Everything at once, for a log. */
int scr_report(char *buf, int n)
{
    pthread_mutex_lock(&S.mtx);
    int shut = 0;
    for (int x = 0; x < 128; x++) for (int y = 0; y < 64; y++) shut += S.shut[x][y];
    int r = snprintf(buf, (size_t)n, "run %d owners %d fd %d err '%s' | found %d at %d %d size %dx%d src %d both %d bad %d hidden %d shut %d nvis %d | picture %dx%d calls %d serial %u, fps %.0f draw %.1f copy %.1f repaints %d flips %d aborts %d | screen maps %d, MPC buffers %d looked at %d not mapped %d (files %d, error %d) | longest gap %.1f ms, covered after %.1f ms at most\n   screen: %s\n   buffer: %s",
        S.running, S.nowners, S.fd, S.err, S.found, S.cx, S.cy, S.cw, S.ch, S.use_src, S.both, S.src_bad, S.hidden, shut, S.nvis, S.pw, S.ph, S.calls, (unsigned)S.serial, S.c.fps, S.c.draw_ms, S.c.blit_ms, S.c.repaints_s, S.c.flips_s, S.aborts, S.nmaps, S.bufs, S.last, S.mapfail, S.cards, S.why, (double)S.gap / 1e6, (double)S.late / 1e6, S.seen[0], S.seen[1]);
    S.gap = S.late = 0;
    pthread_mutex_unlock(&S.mtx);
    return r;
}

#else   /* the computer: nothing to draw into */
#include "screendraw.h"
#include <stdio.h>
void scr_attach(void *, scr_draw_fn) {}
void scr_detach(void *) {}
void scr_set_shape(const scr_shape_t *) {}
void scr_set_size(int, int) {}
void scr_set_step(char *) {}
void scr_set_fps(int) {}
void scr_set_target(int) {}
int scr_status(char *buf, int n) { return snprintf(buf, (size_t)n, "only on the MPC"); }
int scr_report(char *buf, int n) { return scr_status(buf, n); }
#endif
