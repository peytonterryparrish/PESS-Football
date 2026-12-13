"""The big shop man's sheets (Tools/wc98/shopman.py drew him) -> GameData/UI/store/man/<nation>.png + man.json (PFStore22.cpp).
   python Tools/wc98/shopman_atlas.py [nation ...]   (none: every nation that is drawn)      --board=out.png  a look at them"""
import os, sys, json
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", "..")); sys.path.insert(0, HERE)
from PIL import Image
import shopman as sm, plclient as pl, c1_motion3 as m3
OUT = os.path.join(ROOT, "GameData", "UI", "store", "man"); W, H, COLS = 128, 256, 16
TK = [("walk", 12, .1), ("reach", 12, .04), ("idle_south", 8, .2), ("idle_north", 8, .2), ("idle_east", 8, .2)]
def frames(n, t, k):
    d = os.path.join(sm.OUT, n, t); fs = sorted(f for f in os.listdir(d) if f.endswith(".png"))
    ims = [sm.unmark(pl.lone(Image.open(os.path.join(d, f)).convert("RGBA"), 60)) for f in fs][:k]
    while len(ims) < k: ims.append(ims[-1])
    return ims
def build(n):
    d = os.path.join(sm.OUT, n); at = Image.new("RGBA", (W * COLS, H * 5), (0, 0, 0, 0)); i = 0; hand = []; notes = []
    im = Image.open(d + "/north.png").convert("RGBA"); _, ks, _ = m3.to_kps(sm.kps(im, d + "/north_kps.json"), sm.REST, sm.reach(), "north")
    for t, k, dt in TK:
        for j, f in enumerate(frames(n, t, k)):
            a = f.getchannel("A").point(lambda v: 255 if v >= 128 else 0); f.putalpha(a); b = a.getbbox(); dy = sm.FOOT - b[3]
            if abs(dy) > 8: notes.append("%s f%02d foot %d" % (t, j, dy))
            cell = Image.new("RGBA", (W, H), (0, 0, 0, 0)); cell.paste(f, (-(sm.C - W) // 2, dy)); at.paste(cell, ((i % COLS) * W, (i // COLS) * H)); i += 1
            if b[0] < (sm.C - W) // 2 or b[2] > (sm.C + W) // 2: notes.append("%s f%02d wide %d..%d" % (t, j, b[0], b[2]))
            if t == "reach":
                q = {x["label"]: (x["x"] * sm.C, x["y"] * sm.C) for x in ks[j]}; e, w = q["RIGHT ELBOW"], q["RIGHT ARM"]; L = max(1., ((w[0] - e[0]) ** 2 + (w[1] - e[1]) ** 2) ** .5)
                hand.append([round(w[0] + (w[0] - e[0]) / L * 11 - sm.C / 2, 1), round(sm.FOOT - (w[1] + (w[1] - e[1]) / L * 11 + dy), 1)])
    at = at.crop((0, 0, W * COLS, H * ((i + COLS - 1) // COLS))); os.makedirs(OUT, exist_ok=True); at.save(os.path.join(OUT, n + ".png"), optimize=True); return hand, notes
if __name__ == "__main__":
    ns = [a for a in sys.argv[1:] if not a.startswith("-")] or sorted(n for n in os.listdir(sm.OUT) if os.path.exists(os.path.join(sm.OUT, n, "idle_east", "f07.png")) and os.path.exists(os.path.join(sm.OUT, n, "reach", "f11.png")) and os.path.exists(os.path.join(sm.OUT, n, "walk", "f11.png")))
    p = os.path.join(OUT, "man.json"); J = json.load(open(p)) if os.path.exists(p) else {}
    J.update(comment="v0.21.2 the owner's man in the card store (Tools/wc98/shopman.py): one texel a shop pixel; hand = where his fingertip is in each reach frame, right of his middle and above the floor", w=W, h=H, cols=COLS, foot=[W // 2, sm.FOOT])
    i = 0; J["takes"] = {}
    for t, k, dt in TK: J["takes"][t] = dict(first=i, n=k, dt=dt); i += k
    J.setdefault("men", {})
    for n in ns: h, notes = build(n); J["men"][n] = dict(hand=h); print(n, "hand top %.0f" % h[-1][1], "; ".join(notes[:6]))
    json.dump(J, open(p, "w"), indent=1)
    for a in sys.argv:
        if a.startswith("--board="):
            cells = list(range(0, 12)) + [13, 15, 17, 19, 21, 23, 26, 28, 34, 36, 42, 44]; z = Image.new("RGB", (W * len(cells), H * len(ns)), (120, 100, 80))
            for r, n in enumerate(ns):
                im = Image.open(os.path.join(OUT, n + ".png"))
                for c, q in enumerate(cells): f = im.crop(((q % COLS) * W, (q // COLS) * H, (q % COLS + 1) * W, (q // COLS + 1) * H)); z.paste(f, (c * W, r * H), f)
            z.save(a[8:])
