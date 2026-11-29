"""v0.10.4: every frame of one or more frame folders, s-times on grass, one row per folder (frame numbers on top).
  python Tools/pixellab/zoom_v104.py out.png [--s=4] [--box=x0,y0,x1,y1] [--cols=N] [--frames=0,4,8] [--grid] label=folder ..."""
import os, sys, glob
from PIL import Image, ImageDraw
GRASS = (62, 122, 52, 255)
def main():
    a = [x for x in sys.argv[1:] if not x.startswith("--")]; s = next((int(x[4:]) for x in sys.argv if x.startswith("--s=")), 4)
    box = next((tuple(int(v) for v in x[6:].split(",")) for x in sys.argv if x.startswith("--box=")), None)
    rows = [(l, [Image.open(f).convert("RGBA") for f in sorted(glob.glob(os.path.join(p, "f*.png")))]) for l, p in (x.split("=", 1) for x in a[1:])]
    fsel = next(([int(v) for v in x[9:].split(",")] for x in sys.argv if x.startswith("--frames=")), None)
    if fsel: rows = [(l, [fr[i] for i in fsel if i < len(fr)]) for l, fr in rows]
    W, H = rows[0][1][0].size; bx = box or (0, 0, W, H); cw, ch = (bx[2] - bx[0]) * s, (bx[3] - bx[1]) * s
    cols = next((int(x[7:]) for x in sys.argv if x.startswith("--cols=")), 0)
    if cols:   # wrap long rows
        rows = [(l + ("" if i == 0 else "+%d" % i), fr[i:i + cols]) for l, fr in rows for i in range(0, len(fr), cols)]
    n = max(len(r[1]) for r in rows)
    sh = Image.new("RGB", (70 + n * (cw + 2), len(rows) * (ch + 14)), (30, 30, 30)); dr = ImageDraw.Draw(sh)
    for r, (l, fr) in enumerate(rows):
        y = r * (ch + 14); dr.text((2, y + 16), l[:10], fill=(255, 255, 0))
        for c, im in enumerate(fr):
            g = Image.new("RGBA", im.size, GRASS); g.alpha_composite(im)
            cx0 = 70 + c * (cw + 2); sh.paste(g.crop(bx).resize((cw, ch), Image.NEAREST), (cx0, y + 12))
            if "--grid" in sys.argv:   # a line every 4 px of the frame, labelled every 8
                for v in range((bx[0] + 3) // 4 * 4, bx[2], 4):
                    X = cx0 + (v - bx[0]) * s; dr.line([(X, y + 12), (X, y + 12 + ch)], fill=(255, 255, 255) if v % 8 == 0 else (120, 120, 120))
                    if v % 8 == 0: dr.text((X + 1, y + 12 + ch - 10), str(v), fill=(255, 255, 0))
                for v in range((bx[1] + 3) // 4 * 4, bx[3], 4):
                    Y = y + 12 + (v - bx[1]) * s; dr.line([(cx0, Y), (cx0 + cw, Y)], fill=(255, 255, 255) if v % 8 == 0 else (120, 120, 120))
                    if v % 8 == 0: dr.text((cx0 + 1, Y + 1), str(v), fill=(255, 255, 0))
            dr.text((70 + c * (cw + 2), y), "f%02d" % (c + (int(l.split("+")[1]) if "+" in l else 0)), fill=(255, 255, 255))
    sh.save(a[0]); print(a[0])
main()
