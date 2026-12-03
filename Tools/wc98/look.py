"""By-eye sheets: every take of a category, 7 of 14 drawings (--odd: the other 7), two takes per row.
  python Tools/wc98/look.py france out_dir [category ...] [--odd]     flagged takes get a red number"""
import os, sys, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import moves as mv
from PIL import Image, ImageDraw
def look(nation, out, c, odd=0, Z=104):
    T = os.path.join(mv.ROOT, "ArtWork", "wc98"); q = json.load(open(T + "/qa_%s.json" % nation)); rows = []
    for i in range(mv.N):
        d = os.path.join(T, "takes", nation, c, "%02d" % i)
        if os.path.exists(d + "/meta.json"):
            n = json.load(open(d + "/meta.json"))["frames"]; rows.append((i, [Image.open(d + "/f%02d.png" % k).convert("RGBA") for k in ([1, 3, 6, 8, 10, 12, 0] if odd else [2, 4, 5, 7, 9, 11, 13]) if k < n]))
    bb = [im.getbbox() for _i, F in rows for im in F if im.getbbox()]; x0, y0, x1, y1 = min(b[0] for b in bb), min(b[1] for b in bb), max(b[2] for b in bb), max(b[3] for b in bb)
    s = Z / (x1 - x0); h = int((y1 - y0) * s)
    if h > 112: s = 112 / (y1 - y0); h = 112
    w = int((x1 - x0) * s); H = (len(rows) + 1) // 2; o = Image.new("RGB", (w * 14 + 12, h * H), (70, 120, 70)); dr = ImageDraw.Draw(o)
    for j, (i, F) in enumerate(rows):
        X = (j % 2) * (w * 7 + 12); Y = j // 2 * h
        for k, im in enumerate(F): t = im.crop((x0, y0, x1, y1)).resize((w, h), Image.LANCZOS); o.paste(t, (X + k * w, Y), t)
        dr.line((0, Y, o.width, Y), fill=(40, 80, 40)); b = q.get("%s/%02d" % (c, i), {"bad": {}})["bad"]
        dr.rectangle((X, Y, X + 14, Y + 11), fill=(200, 0, 0) if b else (0, 0, 0)); dr.text((X + 1, Y), "%02d" % i, fill=(255, 255, 255))
    o.save(os.path.join(out, c + ("_odd" if odd else "") + ".png"))
if __name__ == "__main__":
    a = [x for x in sys.argv[1:] if x[:2] != "--"]; os.makedirs(a[1], exist_ok=True)
    for c in a[2:] or mv.CATS: look(a[0], a[1], c, int("--odd" in sys.argv))
