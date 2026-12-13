"""v0.21.4 (switch films22): the short films behind the title and the main menu, cut from the game's own matches.

  the match first:   UnrealEditor ... -game -pfmatch -pfwatch -pfmenufilm -UseFixedTimeStep -FPS=30 (pictures mf_<n>.png, 15 a second)
  python Tools/wc98/menu_films.py moments <folder>                     what happens when (from the log beside the pictures)
  python Tools/wc98/menu_films.py sheet <folder> <from> <to> <out.png>  a look at a stretch
  python Tools/wc98/menu_films.py pack <name> <folder>:<from>:<to>[:step] ...   GameData/UI/c98/film/<name>.film, and films.json

A .film is "PFF1", then int32 frames, width, height, frames a second x 100, offset and size of each JPEG, then the JPEGs."""
import os, re, sys, json, struct, io
from PIL import Image
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")); OUT = os.path.join(ROOT, "GameData", "UI", "c98", "film")
W, H, FPS, Q = 960, 540, 15, 58


def log(d):
    R = []
    for l in open(os.path.join(d, "run.log"), encoding="utf-8", errors="ignore"):
        m = re.search(r"PFFILM (\d+) phase (\d+) goal (\S+) replay (\S+) dive (\S+) shot (\d+) ball (\S+) (\S+) (\S+) open (\d) clock (\S+)", l)
        if m: g = m.groups(); R.append((int(g[0]), int(g[1]), float(g[2]), int(g[3]), int(g[4]), int(g[5]), float(g[6]), float(g[7]), float(g[8]), int(g[9]), float(g[10])))
    return R


def moments(d):
    R = log(d); P = None; print(len(R), "pictures")
    for r in R:
        now = (r[1], r[2] >= 0, r[3] >= 0, r[4], r[5], r[9])
        if P and now != P: print("%05d clock %5.1f  phase %d%s%s%s%s  shots %d  ball %.0f %.0f %.1f" % (r[0], r[10], r[1], " GOAL" if r[2] >= 0 else "", " replay" if r[3] >= 0 else "", " DIVE by %d" % r[4] if r[4] >= 0 else "", " opening" if r[9] else "", r[5], r[6], r[7], r[8]))
        P = now


def sheet(d, a, b, out, n=16):
    st = max(1, (b - a) // n); L = [k for k in range(a, b, st)][:n]; c = 4; w, h = 480, 270; S = Image.new("RGB", (w * c, h * -(-len(L) // c)))
    for i, k in enumerate(L):
        f = os.path.join(d, "mf_%05d.png" % k)
        if os.path.exists(f): S.paste(Image.open(f).convert("RGB").resize((w, h), Image.LANCZOS), (i % c * w, i // c * h))
    S.save(out)


def pack(name, cuts):
    os.makedirs(OUT, exist_ok=True); J = []
    for c in cuts:
        p = c.rsplit(":", 3) if c.count(":") >= 4 or (c.count(":") == 3 and c[1] != ":") else c.rsplit(":", 2); d, a, b = p[0], int(p[1]), int(p[2]); st = int(p[3]) if len(p) > 3 else 1
        for k in range(a, b, st):
            f = os.path.join(d, "mf_%05d.png" % k)
            if not os.path.exists(f): print("no", f); continue
            B = io.BytesIO(); Image.open(f).convert("RGB").resize((W, H), Image.LANCZOS).save(B, "JPEG", quality=Q, subsampling=2, optimize=True); J.append(B.getvalue())
    at = 20 + 8 * len(J); head = struct.pack("<5i", 0x31464650, len(J), W, H, FPS * 100)
    for j in J: head += struct.pack("<2i", at, len(j)); at += len(j)
    open(os.path.join(OUT, name + ".film"), "wb").write(head + b"".join(J)); names = sorted(f[:-5] for f in os.listdir(OUT) if f.endswith(".film"))
    json.dump(dict(films=names), open(os.path.join(OUT, "films.json"), "w"), indent=1); print(name, len(J), "pictures,", at // 1024, "KB;", names)


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[0] == "moments": moments(a[1])
    elif a[0] == "sheet": sheet(a[1], int(a[2]), int(a[3]), a[4])
    elif a[0] == "pack": pack(a[1], a[2:])
