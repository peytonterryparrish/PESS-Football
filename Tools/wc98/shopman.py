"""v0.21.2 (switch shopman22): the owner's man in the card store, drawn big: 190 px tall, shown at exactly two screen pixels
a texel, so he stands in proportion to the shopkeeper and the room.   python Tools/wc98/shopman.py draw france [nation ...]
From the owner's own front figure of each nation (ArtSource/WC98/nations/<nation>/player.png) at a 256 canvas: arms down,
turned to face right and away, then a walk (facing right), a reach up to a shelf (from behind, the hand rising frame by
frame so the game stops at the height of the pack) and three quiet idles. Output ArtWork/wc98/shopman/<nation>/. Kept, never
paid for twice. Not in git (source art)."""
import os, sys, json, concurrent.futures as cf
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(ROOT, "Tools", "pixellab"))
from PIL import Image
import plclient as pl, c1_motion3 as m3, moves as mv, kitwords
C = 256; H = 190; FOOT = 250; OUT = os.path.join(ROOT, "ArtWork", "wc98", "shopman")
T = dict(r_shabd=90, l_shabd=90, r_el=0, l_el=0, r_abd=7, l_abd=7)
REST = dict(r_shabd=10, l_shabd=10, r_el=14, l_el=14, r_abd=3, l_abd=3)
def small(nation):
    im = Image.open(os.path.join(ROOT, "ArtSource", "WC98", "nations", nation, "player.png")).convert("RGBA")
    im = im.crop(im.getbbox()); s = H / im.height
    p = im.convert("RGBa").resize((round(im.width * s), H), Image.LANCZOS).convert("RGBA")
    a = p.getchannel("A").point(lambda v: 255 if v > 110 else 0)
    q = p.convert("RGB").quantize(64, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).convert("RGBA"); q.putalpha(a)
    cv = Image.new("RGBA", (C, C), (0, 0, 0, 0)); cv.paste(q, ((C - q.width) // 2, FOOT - H), q)
    # plain black boots: the pale stripes on the figure's boots are a maker's mark. Boot = the rows below the last sock row
    px = cv.load()
    top = FOOT - 17                                 # the same figure in every kit: the boots are its last 17 rows
    for y in range(top, FOOT):
        for x in range(C):
            p = px[x, y]
            if p[3] and sum(p[:3]) >= 210: v = 44 + (x + y) % 3 * 6; px[x, y] = (v, v, v + 6, 255)
    return cv
def kps(im, f):
    if not os.path.exists(f): json.dump(pl.estimate_skeleton(im)["keypoints"], open(f, "w"))
    return json.load(open(f))
def save(d, ims):
    os.makedirs(d, exist_ok=True)
    for k, im in enumerate(ims): im.save("%s/f%02d.png" % (d, k))
def reach():
    """from standing to the right arm straight up: 12 poses, the hand higher in each"""
    keys = [(0, dict(REST)), (3, dict(REST, r_sh=52, r_el=92, r_shabd=14, head=-2)), (6, dict(REST, r_sh=98, r_el=76, r_shabd=12, head=-8)),
            (9, dict(REST, r_sh=142, r_el=38, r_shabd=8, head=-14, l_shabd=14)), (11, dict(REST, r_sh=174, r_el=4, r_shabd=4, head=-18, l_shabd=17))]
    return m3.sample(keys, 12)
def stroll():
    """an easy walk round a shop, arms hanging"""
    return mv.gaiter(12, air=0)(dict(mv.takes("walk_easy")[0][2], el=22, arm=17, open=4, sb=5, cross=0, twist=5, stride=.5, lean=1, head=0, roll=1, bob=.3))
def spare(F):
    """the 5th and 10th drawing of a job come back grainy: send those poses twice and throw the bad ones away"""
    return F[:4] + [F[3]] + F[4:8] + [F[7]] + F[8:], [i for i in range(len(F) + 2) if i not in (4, 9)]
def unmark(im):
    """plain boots: a pale spot enclosed by black boot is a maker's mark the drawing made up"""
    import numpy as np
    from scipy import ndimage as ni
    a = np.array(im.convert("RGBA")); m = a[..., 3] >= 128; s = a[..., :3].astype(int).sum(2); ys = np.nonzero(m.any(1))[0]
    if not len(ys): return im
    low = np.zeros_like(m); low[max(0, ys[-1] - 46):] = True; dark = m & (s < 190) & low; lab, n = ni.label(dark, np.ones((3, 3)))
    sz = ni.sum(dark, lab, range(1, n + 1)) if n else []; boot = np.isin(lab, [i + 1 for i in range(n) if sz[i] >= 40])
    fill = ni.binary_closing(np.pad(boot, 6), ni.generate_binary_structure(2, 1), iterations=4)[6:-6, 6:-6] & m & ~boot & (s >= 190) & (np.ptp(a[..., :3].astype(int), axis=2) < 60)
    yy, xx = np.nonzero(fill)
    for y, x in zip(yy, xx): v = 40 + (x + y) % 3 * 6; a[y, x, :3] = (v, v, v + 6)
    return Image.fromarray(a, "RGBA")
# the three standing views the takes are drawn from, put right before the takes are paid for: no three-stripe sleeves or chevrons
# (makers' marks; stripes become one band), no made-up names on the back, and a 10 on every back
BAND = dict(argentina=(20, 20, 24), france=(240, 240, 244), germany=(24, 22, 22), spain=(236, 168, 40), norway=(240, 240, 244), cameroon=(236, 196, 30), iran=(24, 120, 60), morocco=(240, 240, 240), nigeria=None)
NAME = dict(france=(93, 105), iran=(89, 100), scotland=(89, 102), usa=(92, 103), yugoslavia=(90, 102)); EMBLEM = ("argentina", "austria", "bulgaria", "germany", "jamaica", "saudi-arabia", "south-africa", "tunisia", "england")
TEN = {"belgium": (246, 206, 30), "england": (16, 34, 96), "japan": (244, 244, 246), "nigeria": (244, 244, 244)}
def views(n):
    import numpy as np, shutil
    d = os.path.join(OUT, n); raw = d + "/raw"; os.makedirs(raw, exist_ok=True); I = {}
    for v in ("south", "east", "north"):
        if not os.path.exists(raw + "/%s.png" % v): shutil.copy(d + "/%s.png" % v, raw + "/%s.png" % v)
        I[v] = np.array(Image.open(raw + "/%s.png" % v).convert("RGBA"))
    dist = lambda a, c: np.abs(a[..., :3].astype(int) - np.array(c)).sum(-1)
    def band(a, box, col, th=150):
        """stripes side by side -> one band from the first to the last of them, keeping its folds"""
        x0, y0, x1, y1 = box; q = a[y0:y1, x0:x1]; m = (dist(q, col) < th) & (q[..., 3] > 200)
        for y in range(q.shape[0]):
            xs = np.nonzero(m[y])[0]
            if len(xs) < 2 or xs[-1] - xs[0] < 4: continue
            lit = q[y, xs[len(xs) // 2], :3].copy()
            for x in range(xs[0], xs[-1] + 1):
                if q[y, x, 3] > 200 and not m[y, x]: q[y, x, :3] = lit
    def clear(a, box, bad):
        """the marks in a box take the nearest clean cloth of their row"""
        x0, y0, x1, y1 = box; q = a[y0:y1, x0:x1]; m = bad(q) & (q[..., 3] > 200); g = m.copy(); g[:, 1:] |= m[:, :-1]; g[:, :-1] |= m[:, 1:]
        for y, x in zip(*np.nonzero(g)):
            ok = np.nonzero(~g[y] & (q[y, :, 3] > 200))[0]
            if len(ok) > 3: q[y, x, :3] = q[y, ok[np.abs(ok - x).argmin()], :3]
            elif (~g & (q[..., 3] > 200)).any(): q[y, x, :3] = np.median(q[~g & (q[..., 3] > 200)][:, :3], 0)
    e, nt, so = I["east"], I["north"], I["south"]
    if BAND.get(n): band(e, (112, 84, 134, 117), BAND[n])
    if n == "argentina": band(e, (112, 136, 130, 172), (225, 235, 245)); band(so, (94, 88, 108, 114), BAND[n], 190); band(so, (148, 88, 162, 114), BAND[n], 190)
    if n == "spain": band(e, (112, 136, 130, 172), BAND[n])
    if n == "denmark":
        red = lambda q: (q[..., 0].astype(int) - q[..., 1] > 60)
        clear(e, (108, 88, 127, 116), red); clear(so, (93, 88, 106, 116), red); clear(so, (150, 88, 164, 116), red)
    if n == "usa": clear(e, (104, 90, 124, 116), lambda q: np.ptp(q[..., :3].astype(int), axis=-1) > 24)
    cloth = lambda q: np.median(q[q[..., 3] > 200][:, :3], 0)
    if n in NAME or n in EMBLEM:
        y0, y1 = NAME.get(n, (85, 97)); w = 14 if n in NAME else 7
        if n == "argentina": clear(nt, (121, y0, 136, y1), lambda q: q[..., :3].astype(int).sum(-1) < 380)
        else: c = cloth(nt[y0:y1, 128 - 24:128 + 24]); clear(nt, (128 - w - 3, y0, 128 + w + 3, y1), lambda q: dist(q, c) > (64 if n in NAME else 110))
    if n in TEN:
        ref = np.array(Image.open(os.path.join(OUT, "denmark", "north.png")).convert("RGBA")); g = (ref[96:126, 110:147, :3].astype(int).min(-1) > 130); ys, xs = np.nonzero(g)
        c = cloth(nt[96:126, 110:147]); clear(nt, (111, 93, 146, 129), lambda q: dist(q, c) > (170 if n == "nigeria" else 120))
        if n == "nigeria": nt[96:126, 112:145, :3] = np.where((dist(nt[96:126, 112:145], c) > 170)[..., None], c, nt[96:126, 112:145, :3])
        for y, x in zip(ys, xs): k = ref[96 + y, 110 + x, :3].max() / 250.; nt[96 + y, 110 + x, :3] = np.clip(np.array(TEN[n]) * k, 0, 255)
    for v, a in I.items(): Image.fromarray(a, "RGBA").save(d + "/%s.png" % v)
def one(nation, seed=0):
    d = os.path.join(OUT, nation); os.makedirs(d, exist_ok=True); D = "athletic man with brown curly mullet hair, " + kitwords.words(nation) + ", plain black unmarked shoes, empty hands"
    if not os.path.exists(d + "/south.png"):
        st = small(nation); st.save(d + "/t.png"); rest = kps(st, d + "/t_kps.json")
        first, ks, _ = m3.to_kps(rest, T, [REST] * 3, "south")
        ims, _ = pl.pose_frames(st, first, ks, D, "stands relaxed facing the viewer, arms hanging loosely by his sides, hands empty", "south", seed=98 + seed, tag="shopman_%s_stand" % nation)
        save(d + "/stand", ims); ims[1].save(d + "/south.png")
    if not os.path.exists(d + "/north.png"):
        for n, im in zip(pl.DIRS8, pl.rotations8(Image.open(d + "/south.png"), D + ", the back of the jersey plain except for the number 10, no name, no lettering", seed=98 + seed, tag="shopman_%s_rot" % nation)): im.save(d + "/%s.png" % n) if n != "south" else None
        for n in ("east", "north"): unmark(Image.open(d + "/%s.png" % n)).save(d + "/%s.png" % n)
    if "--stage=1" in sys.argv: return nation
    jobs = []
    def walk():
        if os.path.exists(d + "/walk/f11.png"): return
        frames, pick = spare(stroll()); im = Image.open(d + "/east.png").convert("RGBA")
        first, ks, _ = m3.to_kps(kps(im, d + "/east_kps.json"), REST, frames, "east")
        ims, _ = pl.pose_frames(im, first, ks, D, "strolling calmly through a shop, seen from the side, arms hanging loosely and swinging a little, hands low by his hips, upright, unhurried", "east", seed=1998 + seed, tag="shopman_%s_walk" % nation); save(d + "/walk", [ims[i] for i in pick])
    def up():
        if os.path.exists(d + "/reach/f11.png"): return
        im = Image.open(d + "/north.png").convert("RGBA"); fr, pick = spare(reach())
        first, ks, _ = m3.to_kps(kps(im, d + "/north_kps.json"), REST, fr, "north")
        ims, _ = pl.pose_frames(im, first, ks, D, "seen from behind, his back toward the viewer the whole time, he slowly raises his right arm straight up above his head to touch something on a high shelf, looking up, feet stay where they are", "north", seed=2022 + seed, tag="shopman_%s_reach" % nation); save(d + "/reach", [ims[i] for i in pick])
    def idle(face, w):
        if os.path.exists(d + "/idle_%s/f07.png" % face): return
        im = Image.open(d + "/%s.png" % face).convert("RGBA")
        r = pl.run_job("/animate-with-text-v3", {"first_frame": pl.b64img(im), "last_frame": pl.b64img(im), "action": w, "frame_count": 8, "seed": 5 + seed, "no_background": True}, tag="shopman_%s_idle_%s" % (nation, face))
        save(d + "/idle_" + face, [pl.to_img(x) for x in r["images"]])
    Q = "stands still and relaxed, breathing slowly so the chest and shoulders rise and fall a little, %s, arms hang loosely, feet do not move"
    with cf.ThreadPoolExecutor(5) as ex:
        fs = [ex.submit(walk), ex.submit(up), ex.submit(idle, "south", Q % "a small turn of the head to one side and back, one blink"), ex.submit(idle, "north", Q % "seen from behind, his head turns a little as he looks along a shelf"), ex.submit(idle, "east", Q % "seen from the side, a tiny nod")]
        for f in fs: f.result()
    return nation
if __name__ == "__main__" and sys.argv[1] == "views":
    for n in sorted(x for x in os.listdir(OUT) if not x.startswith("_")): views(n)
    sys.exit()
if __name__ == "__main__":
    b0 = pl.balance()["credits"]["usd"]; ns = [a for a in sys.argv[2:] if not a.startswith("-")]; sd = ([int(a[7:]) for a in sys.argv if a.startswith("--seed=")] + [0])[0]
    with cf.ThreadPoolExecutor(4) as ex:
        fs = {ex.submit(one, n, sd): n for n in ns}
        for f in cf.as_completed(fs):
            try: print("done", f.result(), flush=True)
            except Exception as e: print("FAILED", fs[f], str(e)[:300], flush=True)
    print("spent $%.3f, left $%.2f" % (b0 - pl.balance()["credits"]["usd"], pl.balance()["credits"]["usd"]))
