"""Builds the two PDF manuals: python make.py CHROME.EXE PICTURES OUT WORK
PICTURES: folder with start.png, help.png and one picture for each game (made with test/preview_game.py); WORK: folder for temporary files."""
import os
import re
import subprocess
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
sys.dont_write_bytecode = True
from content import GAMES, T  # noqa: E402
import breakout_extras as extras  # noqa: E402
from breakout_draft import S  # noqa: E402
import arcade_tile as arcade  # noqa: E402

chrome, pics, out, work = [os.path.abspath(a) for a in sys.argv[1:5]]
os.makedirs(work, exist_ok=True)
FONTS = os.path.join(PROJECT, "..", "..", "tools", "fonts").replace("\\", "/")

CSS = "".join('@font-face{font-family:Tit;font-weight:%d;src:url("file:///%s/TitilliumWeb-%s.ttf")}' % (n, os.path.abspath(FONTS).replace("\\", "/").replace(" ", "%20"), f)
              for n, f in ((400, "Regular"), (600, "SemiBold"), (700, "Bold"), (900, "Black"))) + """
@page { size: A4; margin: 13mm 14mm 15mm; @bottom-center { content: "Vintage Games  ·  " counter(page); font: 8.5pt Tit; color: #7a6aa8; } }
@page cover { margin: 0; @bottom-center { content: none; } }
* { box-sizing: border-box; -webkit-print-color-adjust: exact; print-color-adjust: exact; }
html { font: 10pt/1.4 Tit, "Segoe UI", sans-serif; color: #21183f; } body { margin: 0; } img { display: block; } a { color: #6b2fd6; }
p { margin: 0 0 2.4mm; } ul, ol { margin: 0 0 2mm; padding-left: 5.5mm; } li { margin-bottom: 1.3mm; }
code { font: 600 9.4pt Consolas, monospace; background: #efeafb; padding: 0 1mm; border-radius: 1mm; }
h2 { font-weight: 900; font-size: 22pt; line-height: 1.1; margin: 0 0 4mm; color: #3a1a86; text-transform: uppercase; font-style: italic; }
h3 { font-weight: 700; font-size: 13pt; margin: 4.5mm 0 1.6mm; color: #3a1a86; break-after: avoid; } .brk { break-before: page; }
.cover { page: cover; height: 296.5mm; break-after: page; overflow: hidden; text-align: center; color: #fff; padding-top: 14mm;
  background: url(cover.jpg) center / cover; }
.cover .t { height: 62mm; }
.cover .s { font-weight: 700; font-size: 24pt; margin: 2mm 0 10mm; text-shadow: 0 .6mm 1mm #14063a; } .cover img { width: 184mm; margin: 0 auto 14mm; border-radius: 3mm; box-shadow: 0 0 0 1mm #28dcff, 0 6mm 14mm rgba(0,0,0,.6); }
.cover .c { font-weight: 700; font-size: 19pt; text-shadow: 0 .6mm 1mm #14063a; } .cover .v { font-size: 12pt; font-weight: 600; color: #fff; margin-top: 3mm; }
.lead { font-size: 11.6pt; line-height: 1.38; } .grid { display: grid; grid-template-columns: repeat(4, 1fr); gap: 4mm; margin: 4mm 0; }
.grid a { text-decoration: none; color: #21183f; } .grid img { width: 100%; border-radius: 1.6mm; } .grid b { display: block; font-size: 11.5pt; margin-top: 1mm; } .grid span { font-size: 9pt; color: #6a5d92; }
.box { background: #f3eefd; border-left: 1.6mm solid var(--c, #ff4f93); border-radius: 1mm; padding: 2.6mm 4mm 1mm; margin: 4mm 0 0; break-inside: avoid; } .box h3 { margin: 0 0 1mm; } .box p { margin-bottom: 1.8mm; }
.band { display: grid; grid-template-columns: 1fr 47mm; align-items: center; gap: 5mm; background: linear-gradient(100deg, #1d0c4a, #3b1280); border-bottom: 1.4mm solid var(--c); border-radius: 2mm; padding: 3mm 3mm 3mm 6mm; color: #fff; margin-bottom: 4mm; break-inside: avoid; }
.band h2 { color: #fff; margin: 0; font-size: 25pt; } .band p { margin: 1.5mm 0 0; font-size: 10.6pt; line-height: 1.32; } .band img { width: 47mm; border-radius: 1.4mm; }
.shot { position: relative; margin: 0 0 3.5mm; break-inside: avoid; } .shot img { width: 100%; border-radius: 1.6mm; }
.n { display: inline-block; width: 5.2mm; height: 5.2mm; border-radius: 50%; background: #ffe14d; color: #21183f; font-weight: 700; font-size: 9pt; line-height: 5.1mm; text-align: center; box-shadow: 0 0 0 .4mm #21183f; }
.shot.small { width: 84%; margin-left: auto; margin-right: auto; }
.shot .n { position: absolute; transform: translate(-50%, -50%); }
dl { display: grid; grid-template-columns: 36mm 1fr; gap: 1.5mm 4mm; margin: 0 0 3mm; } dt { font-weight: 700; color: var(--c, #3a1a86); line-height: 1.25; padding-top: .3mm; } dd { margin: 0; }
.set { display: grid; grid-template-columns: 74mm 1fr; gap: 6mm; break-inside: avoid; } .set h3 { margin-top: 1mm; }
.q { display: grid; grid-template-columns: repeat(4, 1fr); gap: 1.4mm; background: #221a3a; border-radius: 2mm; padding: 2mm; } .q div { height: 12mm; text-align: center; font-weight: 600; font-size: 7.4pt; line-height: 1.05; color: #d9d0f5; }
.q i { display: block; width: 6.9mm; height: 6.9mm; border-radius: 50%; margin: .3mm auto .8mm; background: #4a4066; position: relative; } .q i::after { content: ""; position: absolute; left: 50%; top: .8mm; width: .6mm; height: 2.4mm; background: #fff; margin-left: -.3mm; }
.q .off i { background: #342a50; } .q .off i::after { background: #544879; } .q .hot { color: #fff; font-weight: 700; } .q .hot i { background: var(--c); box-shadow: 0 0 0 .5mm #ffe14d; }
table { border-collapse: collapse; width: 100%; font-size: 9.3pt; line-height: 1.28; } td { padding: 1.15mm 1.5mm; border-bottom: .25mm solid #d9cff3; vertical-align: top; } td:first-child { white-space: nowrap; font-weight: 700; padding-left: 0; }
.ex { display: grid; grid-template-columns: repeat(7, 1fr); gap: 2mm; margin: 1mm 0 3mm; text-align: center; font-size: 8.4pt; line-height: 1.2; break-inside: avoid; } .ex img { width: 20mm; margin: 0 auto 1mm; }
.marks { padding-left: 1mm; display: grid; grid-template-columns: 1fr 1fr; gap: 2mm 6mm; margin-bottom: 3mm; font-size: 9.6pt; line-height: 1.32; } .marks div { display: grid; grid-template-columns: 7mm 1fr; break-inside: avoid; }
.side { display: grid; grid-template-columns: 1fr 44mm; gap: 6mm; align-items: center; } .side img { width: 100%; border-radius: 1.4mm; }
.faq { display: block; } .faq dt { margin-top: 2.4mm; font-size: 11pt; } .faq dd { break-inside: avoid; } .legal { font-size: 8.6pt; color: #6a5d92; margin-top: 7mm; border-top: .25mm solid #d9cff3; padding-top: 2.4mm; }
"""


def undouble(raw):
    """Chrome writes the outline title of a heading at the start of a page twice; halve it, same byte length."""
    def lit(m):
        t = m.group(1)
        h = len(t) // 2
        return b"/Title (" + t[:h] + b")" + b" " * h if h and len(t) % 2 == 0 and t[:h] == t[h:] else m.group(0)
    new = re.sub(rb"/Title \(([^()\\]*)\)", lit, raw)
    assert len(new) == len(raw)
    return new


def jpg(im, name):
    im.convert("RGB").save(os.path.join(work, name), quality=90, subsampling=0)
    return name


start = Image.open(os.path.join(pics, "start.png"))
front = arcade.backdrop(1240, 1756, 620, 830, 560)
arcade.title(front, 620, 200, "VINTAGE", 200, ((255, 244, 150), (255, 150, 30)), 1230)
arcade.title(front, 620, 370, "GAMES", 200, ((255, 170, 210), (255, 60, 150)), 1230)
jpg(front, "cover.jpg")
jpg(start, "start.jpg")
jpg(Image.open(os.path.join(pics, "help.png")), "help.jpg")
shutil_tile = Image.open(os.path.join(PROJECT, "browser_images", "soundsmode.png")).convert("RGBA")
shutil_tile.save(os.path.join(work, "tile.png"))
for g in GAMES:
    im = Image.open(os.path.join(pics, g["key"] + ".png"))
    assert im.size == (1280, 628), g["key"]
    jpg(im, g["key"] + ".jpg")
    x, y = 14 + 316 * g["tile"][0] + 158 * g["tile"][1], 100 + 265 * g["tile"][1]
    jpg(start.crop((x, y, x + 306, y + 256)), g["key"] + "_tile.jpg")
    if "figures" in g:
        x, y, w, h = g["figures"]
        jpg(im.crop((x, y, x + w, y + h)), g["key"] + "_figures.jpg")
for n, kind in enumerate(extras.ORDER):
    p = Image.new("RGB", (70 * S, 36 * S), (255, 255, 255))
    extras.capsule(p, 1, 1, kind)
    p.save(os.path.join(work, "extra%d.png" % n))


def build(k):
    t = {a: b[k] for a, b in T.items()}
    li = lambda items, tag="ul": "<%s>%s</%s>" % (tag, "".join("<li>%s</li>" % i for i in items), tag)
    dl = lambda items, c="": "<dl class='%s'>%s</dl>" % (c, "".join("<dt>%s</dt><dd>%s</dd>" % i for i in items))
    o = ["<!doctype html><html lang=%s><meta charset=utf-8><title>Vintage Games - %s</title><style>%s</style>" % (("de", "en")[k], t["sub"], CSS)]
    o.append("<div class=cover><div class=t></div><div class=s>%s</div><img src=start.jpg><div class=c>%s</div><div class=v>%s</div></div>" % (t["sub"], t["claim"], t["ver"]))
    o.append("<h2>%s</h2><p class=lead>%s</p><h3>%s</h3><div class=grid>%s</div>" % (t["hello"], t["hellot"], t["games"], "".join(
        "<a href='#%s'><img src='%s_tile.jpg'><b>%s</b><span>%s: %s</span></a>" % (g["key"], g["key"], g["name"], t["players"], g["players"]) for g in GAMES)))
    o.append("<div class=box><h3>%s</h3><p>%s</p></div>" % (t["beat"], t["beatt"]))
    o.append("<h2 class=brk>%s</h2><h3>%s</h3>%s<h3>%s</h3>%s<img src=tile.png style='width:72mm;margin:3mm 0 1mm 5.5mm'><div class=box><h3>%s</h3><p>%s</p></div><div class=box><h3>%s</h3><p>%s</p></div>" % (
        t["inst"], t["need"], li(t["needl"]), t["steps"], li(t["stepl"], "ol"), t["wait"], t["waitt"], t["pre"], t["pret"]))
    o.append("<h2 class=brk>%s</h2>%s<div class=shot><img src=help.jpg></div><h3>%s</h3>%s" % (t["home"], li(t["homel"]), t["ctl"], dl(t["ctlt"])))
    for g in GAMES:
        o.append("<section class=brk id=%s style='--c:%s'><div class=band><div><h2>%s</h2><p>%s</p></div><img src='%s_tile.jpg'></div>" % (g["key"], g["colour"], g["name"], g["lead"][k], g["key"]))
        marks = g.get("marks", [])
        o.append("<div class='shot%s'><img src='%s.jpg'>%s</div>" % (" small" if "figures" in g else "", g["key"], "".join(
            "<span class=n style='left:%.2f%%;top:%.2f%%'>%d</span>" % (m[0][0] / 12.8, m[0][1] / 6.28, i) for i, m in enumerate(marks, 1))))
        text = dl(g["text"][k])
        o.append("<div class=side>%s<img src='%s_figures.jpg'></div>" % (text, g["key"]) if "figures" in g else text)
        if marks:
            o.append("<div class=marks>%s</div>" % "".join("<div><span class=n>%d</span><span><b>%s:</b> %s</span></div>" % ((i,) + m[1 + 2 * k:3 + 2 * k]) for i, m in enumerate(marks, 1)))
            o.append("<h2 class=brk>%s</h2>%s<p>%s</p>" % (g["layersh"][k], li(g["layers"][k]), g["after"][k]))
        if "extras" in g:
            o.append("<div class=ex>%s</div>" % "".join("<div><img src=extra%d.png>%s</div>" % e for e in enumerate(g["extras"][k])).replace(" s<", "&nbsp;s<"))
        names = [n for row in g["q"] for n in row]
        o.append("<div class=set><div><h3>%s</h3><div class=q>%s</div></div><div><h3>%s</h3><table>%s</table><div class=box><p><b>%s:</b> %s</p></div></div></div></section>" % (
            t["q"], "".join("<div class='%s'><i></i>%s</div>" % ("off" if not n else "hot" if n in g["hot"] else "", n) for n in names),
            t["set"], "".join("<tr><td>%s<td>%s</tr>" % (c[0], c[1 + k]) for c in g["ctl"]), t["tip"], g["tip"][k]))
    o.append("<h2 class=brk>%s</h2>%s<div class=box><h3>%s</h3><p>%s</p></div><p class=legal>%s</p>" % (t["faq"], dl(t["faql"], "faq"), t["ask"], t["askt"], t["legal"]))
    src = os.path.join(work, "manual_%d.html" % k)
    with open(src, "w", encoding="utf-8") as f:
        f.write("\n".join(o))
    pdf = os.path.join(out, t["file"])
    if os.path.exists(pdf):
        os.remove(pdf)
    subprocess.run([chrome, "--headless=new", "--disable-gpu", "--no-first-run", "--disable-background-networking", "--disable-component-update", "--disable-sync",
                    "--allow-file-access-from-files", "--user-data-dir=" + os.path.join(work, "chrome%d" % k), "--no-pdf-header-footer", "--generate-pdf-document-outline",
                    "--print-to-pdf=" + pdf, "file:///" + src.replace("\\", "/").replace(" ", "%20")], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=120)
    with open(pdf, "rb") as f:
        raw = undouble(f.read())
    with open(pdf, "wb") as f:
        f.write(raw)
    print(t["file"], len(raw) // 1024, "KB")


for k in (0, 1):
    build(k)
