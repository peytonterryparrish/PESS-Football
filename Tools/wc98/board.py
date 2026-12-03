"""Build the approval billboard from the takes that passed the test.
  python Tools/wc98/board.py france   -> ArtWork/wc98/board_<nation>/ (index.html, data.json, sheets/<category>.png)
Takes are numbered by their folder number, so picks/<category>_<NN> is ArtWork/wc98/takes/<nation>/<category>/<NN>.
ArtWork/wc98/drop_<nation>.json ({"category": ["NN", ...]}) lists takes left out after looking at them."""
import os, sys, json, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import moves as mv
from PIL import Image
ROOT = mv.ROOT

def build(nation):
    T = os.path.join(ROOT, "ArtWork", "wc98"); dst = os.path.join(T, "board_" + nation); os.makedirs(dst + "/sheets", exist_ok=True)
    for f in glob.glob(dst + "/sheets/*.png"): os.remove(f)
    trim = json.load(open(os.path.join(T, "trim_%s.json" % nation))); dj = os.path.join(T, "drop_%s.json" % nation); drop = json.load(open(dj)) if os.path.exists(dj) else {}
    data = []; total = 0
    for c, (role, label, _f, _w, _o, lp, dt) in mv.CATS.items():
        ok = [i for i in range(mv.N) if trim.get("%s/%02d" % (c, i), {"ok": 0})["ok"] and "%02d" % i not in drop.get(c, [])]
        if not ok: print("none for", c); continue
        rows = []
        for i in ok:
            d = os.path.join(T, "takes", nation, c, "%02d" % i); m = json.load(open(d + "/meta.json")); sk = trim["%s/%02d" % (c, i)]["skip"]; h = []; F = []; carry = 0
            for k in range(m["frames"]):
                t = m["hold"][k] if m["hold"] else 1
                if k in sk and h: h[-1] += t
                elif k in sk: carry += t
                else: h.append(t + carry); carry = 0; F.append(Image.open(d + "/f%02d.png" % k).convert("RGBA"))
            rows.append((i, dict(m, frames=len(F), hold=h if sk or m["hold"] else None), F))
        bb = [im.getbbox() for _i, _m, F in rows for im in F if im.getbbox()]; x0, y0, x1, y1 = min(b[0] for b in bb), min(b[1] for b in bb), max(b[2] for b in bb), max(b[3] for b in bb)
        x0, y0, x1, y1 = max(0, x0 - 6), max(0, y0 - 6), min(256, x1 + 6), min(256, y1 + 6); w, h = x1 - x0, y1 - y0; n = max(m["frames"] for _i, m, _F in rows)
        sh = Image.new("RGBA", (n * w, len(rows) * h), (0, 0, 0, 0))
        for r, (_i, m, F) in enumerate(rows):
            for k, im in enumerate(F): sh.paste(im.crop((x0, y0, x1, y1)), (k * w, r * h))
        a = sh.getchannel("A").point(lambda v: 255 if v > 100 else 0); rgb = Image.new("RGB", sh.size, (0, 0, 0)); rgb.paste(sh.convert("RGB"), mask=a)
        p = rgb.quantize(255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).convert("RGBA"); p.putalpha(a); p.save(dst + "/sheets/%s.png" % c, optimize=True)
        data.append(dict(a=c, label=label, keeper=role == "keeper", w=w, h=h, dt=dt, loop=lp, takes=[dict(n=i, f=m["frames"], h=m["hold"] and [round(x, 2) for x in m["hold"]], nm=m["words"].split(", chest and face turned")[0].replace("seen from the front, ", "").replace(", alone on the grass, empty hands", "").replace("man in gloves", "keeper")) for i, m, _F in rows])); total += len(rows)
    json.dump(data, open(dst + "/data.json", "w"))
    intro = ("%d takes of the new %s player and keeper across %d categories. Every take was tested against its skeleton for missing limbs, drawn footballs and cut-off frames, and the failures are not shown. "
             "Single bad drawings were left out. Mark Best on the ones that should go into the match engine; nothing goes in without it. Use the notes box under each category to say what to remake." % (total, nation.capitalize(), len(data)))
    open(dst + "/index.html", "w", encoding="utf-8").write(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "board_tpl.html"), encoding="utf-8").read().replace("%%INTRO%%", intro))
    print(total, "takes in", len(data), "categories;", {d["a"]: len(d["takes"]) for d in data})
if __name__ == "__main__": build(sys.argv[1])
