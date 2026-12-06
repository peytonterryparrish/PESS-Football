"""v0.18 anim-new board films: today's take next to each candidate, from anim18_film.sh runs (same scenes, one run each).

  python -I Tools/coupe/anim18_board.py <out_dir> <name> <row|grid> <w1>x<h1> <scene> [--dy=N] [--frames=A:B] [--q=Q] [--still=K] [--ms=M] [--slow4=S]
                                         today=<run> a=<run> b=<run> c=<run>

Per scene index: <out_dir>/<name>_1x.webp (camera C: the match camera's zoom, a w1 x h1 crop round the spot, as the game
draws it) and <name>_4x.webp (camera B at 4x zoom, the same spot 4 w1 x 4 h1), the panels side by side (row) or 2 x 2
(grid), each labelled; 15 frames a second like the game time filmed; a shorter run holds its last frame. --dy moves the
crop down by N match-size pixels (4 N at 4x); --frames keeps only frames A..B-1. Also <name>_4x.png, a still of the
middle frame (--still=K: frame K of the kept ones). --ms: milliseconds a frame (default 67, a run filmed at 15 a second;
33 for -pfreelfps=30); --slow4=S plays the 4x film S times slower."""
import os, sys
from PIL import Image, ImageDraw, ImageFont


def frames(run, sc, cam):
    fs = sorted(f for f in os.listdir(run) if f.startswith("gkr_%04d_%s_" % (sc, cam)) and f.endswith(".png"))
    return [os.path.join(run, f) for f in fs]


def crop(path, w, h, dy):
    im = Image.open(path).convert("RGB")
    cx, cy = im.width // 2, im.height // 2 + dy
    return im.crop((cx - w // 2, cy - h // 2, cx - w // 2 + w, cy - h // 2 + h))


def font(px):
    try: return ImageFont.load_default(size=px)
    except TypeError: return ImageFont.load_default()


def panel_sheet(panels, layout, w, h, labels, fpx):
    n = len(panels)
    cols = n if layout == "row" else 2
    rows = -(-n // cols)
    g = 4
    sheet = Image.new("RGB", (cols * w + (cols - 1) * g, rows * h + (rows - 1) * g), (20, 20, 20))
    d = ImageDraw.Draw(sheet); f = font(fpx)
    for i, (im, lab) in enumerate(zip(panels, labels)):
        x, y = (i % cols) * (w + g), (i // cols) * (h + g)
        sheet.paste(im, (x, y))
        tb = d.textbbox((0, 0), lab, font=f)
        d.rectangle((x, y, x + tb[2] + 8, y + tb[3] + 6), fill=(0, 0, 0)); d.text((x + 4, y + 2), lab, font=f, fill=(255, 255, 255))
    return sheet


def film(runs, sc, cam, w, h, dy, layout, out, fpx, rng, q, still=None, ms=67):
    seqs = [(lab, frames(run, sc, cam)) for lab, run in runs]
    seqs = [(lab, fs[rng[0]:rng[1]] or fs[-1:]) for lab, fs in seqs if fs]
    if not seqs: print("no frames", sc, cam); return None
    n = max(len(fs) for _, fs in seqs)
    imgs = []
    for k in range(n):
        panels = [crop(fs[min(k, len(fs) - 1)], w, h, dy) for _, fs in seqs]
        imgs.append(panel_sheet(panels, layout, w, h, [lab for lab, _ in seqs], fpx))
    imgs[0].save(out, save_all=True, append_images=imgs[1:], duration=ms, loop=0, quality=q, method=6)
    print(out, imgs[0].size, n, "frames", os.path.getsize(out) // 1024, "KB", flush=True)
    return imgs[min(len(imgs) - 1, still) if still is not None else len(imgs) // 2]


def main():
    av = sys.argv[1:]
    opt = {a.split("=", 1)[0][2:]: a.split("=", 1)[1] for a in av if a.startswith("--")}
    av = [a for a in av if not a.startswith("--")]
    out, name, layout, size, sc = av[:5]
    w1, h1 = (int(v) for v in size.split("x"))
    dy = int(opt.get("dy", 0)); q = int(opt.get("q", 72))
    rng = tuple(int(v) if v else None for v in opt.get("frames", ":").split(":"))
    LAB = {"today": "today", "a": "new A", "b": "new B", "c": "new C"}
    runs = [(LAB.get(l, l), r) for l, r in (tuple(a.split("=", 1)) for a in av[5:])]
    os.makedirs(out, exist_ok=True)
    sc = int(sc)
    ms = int(opt.get("ms", 67)); slow = float(opt.get("slow4", 1))
    film(runs, sc, "C", w1, h1, dy, layout, os.path.join(out, name + "_1x.webp"), 11, rng, min(95, q + 15), ms=ms)
    mid = film(runs, sc, "B", 4 * w1, 4 * h1, 4 * dy, layout, os.path.join(out, name + "_4x.webp"), 28, rng, q,
               int(opt["still"]) if "still" in opt else None, ms=int(round(ms * slow)))
    if mid is not None: mid.save(os.path.join(out, name + "_4x.png"))


if __name__ == "__main__":
    main()
