"""Approval board for the keeper walk and run (owner, 2026-12-03: "make the keepers walk and run with animations too for me to approve").
  python Tools/wc98/gk_gait_board.py   -> ArtWork/wc98/board_gk_gait/ (index.html, data.json, sheets/<cat>.png) + ArtWork/wc98/gk_gait_qa.json
Each take is tested with qa.py/trim.py in its drawn facings (east, north-east, north, south, south-east). Takes with a failed facing are
left off the board. The page plays every take in all 8 directions; west, north-west and south-west are mirrors, as in the engine."""
import os, sys, json
from concurrent.futures import ProcessPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import moves as mv, qa, trim
from PIL import Image
T = os.path.join(mv.ROOT, "ArtWork", "wc98"); NAT = "france"
CATS = ["gk_walk", "gk_run"]; DRAWN = ["east", "north-east", "north", "south", "south-east"]

def test(d):
    k = "/".join(d.replace("\\", "/").split("/")[-3:]) if os.path.basename(d) in DRAWN else "/".join(d.replace("\\", "/").split("/")[-2:])
    q = qa.take(d); _k, t = trim.one((k, q["bad"], d)); return k, dict(t, bad=q["bad"])

def dirs():
    out = []
    for c in CATS:
        for i in range(mv.N):
            d = os.path.join(T, "takes", NAT, c, "%02d" % i)
            if not os.path.exists(d + "/meta.json"): continue
            out.append(d); out += [os.path.join(d, f) for f in DRAWN[1:] if os.path.exists(os.path.join(d, f, "meta.json"))]
    return out

def main():
    ds = dirs()
    with ProcessPoolExecutor(14) as ex: R = dict(ex.map(test, ds, chunksize=2))
    json.dump(R, open(os.path.join(T, "gk_gait_qa.json"), "w"), indent=0)
    dst = os.path.join(T, "board_gk_gait"); os.makedirs(dst + "/sheets", exist_ok=True); data = []
    for c in CATS:
        role, label, _f, _w, _o, lp, dt = mv.CATS[c]; rows = []
        for i in range(mv.N):
            d = os.path.join(T, "takes", NAT, c, "%02d" % i); key = "%s/%02d" % (c, i)
            if key not in R: continue
            ks = [key] + ["%s/%s" % (key, f) for f in DRAWN[1:]]
            if not all(k in R and R[k]["ok"] for k in ks): print("left off", key, {k: R.get(k, {}).get("bad") for k in ks if not R.get(k, {}).get("ok")}); continue
            fac = []
            for f, k in zip(DRAWN, ks):
                fd = d if f == "east" else os.path.join(d, f); m = json.load(open(fd + "/meta.json")); sk = set(R[k]["skip"]); F, h = [], []
                for j in range(m["frames"]):
                    if j in sk and h: h[-1] += 1
                    elif j not in sk: F.append(Image.open(fd + "/f%02d.png" % j).convert("RGBA")); h.append(1)
                fac.append((F, h))
            rows.append((i, json.load(open(d + "/meta.json")), fac))
        bb = [im.getbbox() for _i, _m, fac in rows for F, _h in fac for im in F if im.getbbox()]
        x0, y0, x1, y1 = min(b[0] for b in bb), min(b[1] for b in bb), max(b[2] for b in bb), max(b[3] for b in bb)
        x0 = max(0, min(x0, 256 - x1) - 6); x1 = 256 - x0; y0, y1 = max(0, y0 - 6), min(256, y1 + 6); w, h = x1 - x0, y1 - y0
        n = max(len(F) for _i, _m, fac in rows for F, _h in fac)
        sh = Image.new("RGBA", (len(DRAWN) * n * w, len(rows) * h), (0, 0, 0, 0))
        for r, (_i, _m, fac) in enumerate(rows):
            for q, (F, _h) in enumerate(fac):
                for k, im in enumerate(F): sh.paste(im.crop((x0, y0, x1, y1)), ((q * n + k) * w, r * h))
        sh.save(dst + "/sheets/%s.png" % c, optimize=True)
        data.append(dict(a=c, label=label, w=w, h=h, n=n, dt=dt, loop=lp, takes=[dict(n=i, f=[len(F) for F, _h in fac], h=[hh for _F, hh in fac],
                    nm=m["words"].replace("man in gloves ", "").replace(", alone on the grass, empty hands", "")) for i, m, fac in rows]))
        print(c, len(rows), "takes on the board")
    json.dump(data, open(dst + "/data.json", "w"))

if __name__ == "__main__": main()
