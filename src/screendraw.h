/* Taken from Tuner by Jacob Sabella, https://github.com/jacob-sabella/mpc-vst-tuner (MIT, see LICENSE-screendraw.txt).
 * Changes for Screen Test: made to compile as C++17, 64-bit mmap offsets, does nothing outside Linux. */
/* screendraw: a plugin drawing its own pixels onto MPC's screen, beside the skin (proof of concept).
 *
 * One background thread per process draws into MPC's display buffers: into the buffer MPC draws its UI into (SOURCE,
 * found among the process's own mappings), or into the framebuffer on screen, followed through page flips (SCREEN).
 * screendraw.c says how each works.
 *
 * The skin reserves the area: a placed image (canvas.png, from make_canvas.py) whose left and right edge columns
 * carry two alternating colour patterns. The thread finds them on screen, so nothing about the header height,
 * the device or the rotation is hard-coded, and it draws a row only while both of that row's markers are on screen:
 * another page, a menu over the canvas or a different plugin hides them, and the thread leaves those rows alone.
 * It copies a frame when it has a new one, or when MPC has painted over the canvas (a few sampled columns no longer
 * hold what it drew), so a quiet screen costs a few small reads per tick.
 *
 * Instances attach and detach; the last one attached draws. The thread starts with the first and stops with the
 * last. The draw callback runs on that thread, never on MPC's audio or screen thread. */
#pragma once
#include <stdint.h>

/* Marker colours (0xRRGGBB). make_canvas.py reads these lines; keep the format. */
#define SCR_MARK_L_A 0x08243C
#define SCR_MARK_L_B 0x140808
#define SCR_MARK_R_A 0x30101C
#define SCR_MARK_R_B 0x08100C
#define SCR_CANVAS_BG 0x0B0E14
#define SCR_CANVAS_LINE 0x26303E

typedef struct {
    int w, h;            /* the drawable area, inside the markers */
    uint32_t *px;        /* column-major: pixel (x, y) is px[x * h + y], 0xRRGGBB */
    float fps;           /* frames drawn per second, measured */
    float blit_ms;       /* mean time of one copy to the screen */
    float draw_ms;       /* mean time of one draw callback */
    int repaints_s;      /* copies a second forced by MPC painting over the canvas */
    int flips_s;         /* page flips a second seen */
    uint32_t blank;      /* counts up whenever px was emptied: everything has to be drawn again */
    int source;          /* drawing into MPC's own buffer (else the framebuffer on screen) */
} scr_canvas_t;

/* Retro Room: the canvas need not be a rectangle, and a second small picture beside it can be drawn.
 * lo, hi: first and last row of each column that is drawn; the rest stays as the skin shows it. Counts only for a canvas of w x h.
 * The patch lies at (dx, dy) from the drawable area. Its probes are points of the skin around it: only while all of them are
 * on screen it is drawn (another page, a menu over it, or the skin showing something else there: left alone). */
typedef struct { int x, y; uint32_t col; } scr_probe_t;
typedef struct {
    int dx, dy, w, h;
    const uint32_t *px;          /* column-major, 0xAARRGGBB; AA = 0: this pixel is left alone */
    const scr_probe_t *probe;    /* places against the drawable area, colours of the skin */
    int nprobe;
    uint32_t serial;             /* 0: nothing to draw; changed whenever px has changed (by the draw callback only) */
} scr_patch_t;
typedef struct { int w, h; const int16_t *lo, *hi; const scr_patch_t *patch; } scr_shape_t;

/* Draw the next frame into c. Return 0 if nothing changed (no copy is made). */
typedef int (*scr_draw_fn)(void *owner, scr_canvas_t *c);

void scr_attach(void *owner, scr_draw_fn fn);
void scr_detach(void *owner);          /* waits for a draw in progress; stops the thread after the last one */
void scr_set_shape(const scr_shape_t *shape);   /* before scr_attach; must stay valid until detached; NULL: a full rectangle */
/* The flight recorder: one letter that always says what the drawing thread is doing. Set before scr_attach, taken back (NULL) after
 * scr_detach. f asks for the framebuffer, l looks at it, a searches MPC's buffer, p draws the picture, m copies to MPC's buffer,
 * s copies to the screen, w waits, e has ended. */
void scr_set_step(char *letter);
void scr_set_size(int w, int h);       /* before scr_attach: the drawable area has exactly this size; anything else is not taken for the canvas */
void scr_set_fps(int fps);             /* 1..60, default 30 */
void scr_set_target(int target);       /* 0 auto (MPC's own buffer if the canvas is there), 1 screen, 2 MPC's buffer */
int  scr_status(char *buf, int n);     /* one line for a readout */
int  scr_report(char *buf, int n);     /* all of it, for a log */

static inline void scr_px(scr_canvas_t *c, int x, int y, uint32_t col)
{
    if ((unsigned)x < (unsigned)c->w && (unsigned)y < (unsigned)c->h) c->px[x * c->h + y] = col;
}
