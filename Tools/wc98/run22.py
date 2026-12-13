"""v0.21.3 (switch run22): the outfield runs drawn again with twice the drawings and no stop in the stride.

  python Tools/wc98/run22.py dry                         stick figures of every pace in every facing (free)
  python Tools/wc98/run22.py draw [jog run sprint walk dribble] [--face=east,south] [--seed=N]

Owner (2026-12-12): "better ... running animations, more fluid changes between movements". The runs until now (c1_motion3.gait) had 12 drawings,
and the trailing leg folded, opened and folded again between toe-off and the other foot's landing, so four of the twelve looked the
same and the stride stood still in the air. Here every joint is one smooth curve round the whole cycle (hip, knee and arm angles of a
real runner; frame 0 = his right foot lands, frame 12 = his left), 24 drawings a cycle: two PixelLab jobs of twelve a facing, from one start figure.
Base figure and settings as every outfield take (Tools/wc98/generate.py). Output: ArtWork/wc98/takes/france/run22/<pace>/<facing>/fNN.png,
kps.json, meta.json. Finished facings are kept, never paid for twice."""
import os, sys, json, math, concurrent.futures as cf
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(ROOT, "Tools", "pixellab"))
import numpy as np
from scipy.interpolate import CubicSpline, PchipInterpolator
import moves as mv, generate as g

OUT = os.path.join(ROOT, "ArtWork", "wc98", "takes", "france", "run22"); N = 24
FACES = ["east", "north-east", "north", "north-west", "west", "south-west", "south", "south-east"]
# the right leg round one cycle, 0 = it lands; off = toe-off; A = arm swing back / forward, el = elbow back / forward
P = dict(
    jog=dict(off=.40, air=.035, lean=5, twist=8, A=(-30, 18), el=(84, 100), sb=7, cr=7, dt=.036,
             hip=[(0, 26), (.1, 17), (.2, 4), (.3, -10), (.4, -19), (.48, -18), (.57, -5), (.67, 16), (.77, 33), (.86, 38), (.94, 33)],
             knee=[(0, 14), (.1, 28), (.2, 30), (.3, 20), (.4, 18), (.48, 38), (.57, 68), (.67, 80), (.77, 66), (.86, 38), (.94, 17)],
             words="jogging easily, relaxed and upright, short light steps, arms bent and swinging gently close to his sides"),
    run=dict(off=.35, air=.06, lean=9, twist=12, A=(-44, 30), el=(82, 108), sb=6, cr=10, dt=.030,
             hip=[(0, 34), (.09, 24), (.18, 6), (.27, -12), (.35, -25), (.43, -26), (.52, -12), (.62, 16), (.72, 42), (.81, 54), (.90, 49), (.96, 40)],
             knee=[(0, 14), (.09, 32), (.18, 34), (.27, 22), (.35, 14), (.43, 36), (.52, 78), (.62, 106), (.72, 98), (.81, 68), (.90, 32), (.96, 16)],
             words="running at a good pace with smooth powerful strides, leaning slightly forward, arms bent at the elbow and driving forward and back close to his body"),
    sprint=dict(off=.29, air=.085, lean=16, twist=15, A=(-58, 46), el=(80, 112), sb=6, cr=8, dt=.026,
             hip=[(0, 34), (.08, 20), (.16, 0), (.23, -18), (.29, -30), (.37, -33), (.46, -20), (.56, 10), (.67, 46), (.77, 68), (.87, 62), (.95, 44)],
             knee=[(0, 16), (.08, 30), (.16, 28), (.23, 16), (.29, 10), (.37, 34), (.46, 82), (.56, 120), (.67, 118), (.77, 88), (.87, 44), (.95, 18)],
             words="sprinting flat out like a track athlete, leaning forward, knees driving high, heel folding up to the buttock, arms pumping hard forward and back close to his body"),
    # the walk: one foot always down (off .5 = never in the air)
    walk=dict(off=.5, air=0., lean=2, twist=6, A=(-22, 16), el=(22, 36), sb=8, cr=4, dt=.05,
             hip=[(0, 24), (.12, 18), (.25, 6), (.38, -8), (.5, -16), (.58, -10), (.68, 10), (.78, 24), (.88, 28), (.95, 26)],
             knee=[(0, 6), (.12, 18), (.25, 12), (.38, 10), (.5, 26), (.58, 44), (.68, 58), (.78, 42), (.88, 14), (.95, 5)],
             words="walking at an easy relaxed pace, upright, arms hanging loose and swinging a little"),
    # the close control (owner, v0.18: "the arms going across the chest, not flailing to the left and to the right"): the right foot
    # nudges with the laces at .87, just before it lands, where the ball waits for it as in dribble2_a
    dribble=dict(off=.38, air=.04, lean=10, twist=10, A=(-30, 32), el=(90, 98), sb=-3, cr=16, dt=.036, look=14,
             hip=[(0, 30), (.1, 20), (.2, 4), (.3, -12), (.38, -22), (.46, -20), (.56, -4), (.66, 20), (.76, 42), (.87, 42), (.94, 35)],
             knee=[(0, 10), (.1, 28), (.2, 32), (.3, 22), (.38, 16), (.46, 40), (.56, 80), (.66, 96), (.76, 72), (.87, 17), (.94, 10)],
             words="running relaxed with short close steps, small soft touches of the right foot, elbows tucked in and each hand swinging forward and across the front of his chest, never out to the sides, eyes down on his feet"))


def loop(keys):
    t = [k[0] for k in keys] + [1.]; v = [k[1] for k in keys] + [keys[0][1]]
    return CubicSpline(t, v, bc_type="periodic")


def frames(pace, n=N):
    o = P[pace]; hip, knee = loop(o["hip"]), loop(o["knee"]); out = []
    for i in range(n):
        t = i / n; u = (t + .5) % 1.; c = math.cos(2 * math.pi * (t - .02)); p = dict(lean=o["lean"] + 1.5 * math.cos(4 * math.pi * (t - .1)), twist=-o["twist"] * c, roll=1.5 * math.sin(2 * math.pi * t))
        for s, q, k in (("r", t, c), ("l", u, -c)):      # k = 1: this arm is right back
            b = (1 + k) / 2; p[s + "_hip"] = float(hip(q)); p[s + "_knee"] = max(4., float(knee(q))); p[s + "_abd"] = 1.
            p[s + "_sh"] = o["A"][0] * b + o["A"][1] * (1 - b); p[s + "_el"] = o["el"][0] * b + o["el"][1] * (1 - b); p[s + "_shabd"] = o["sb"] + (5 if o["sb"] > 0 else 0) * b - o["cr"] * (1 - b)
        h = t % .5; p["air"] = o["air"] * math.sin(math.pi * (h - o["off"]) / (.5 - o["off"])) if h > o["off"] else 0.
        p["head"] = -o["lean"] * .6 + o.get("look", 0); out.append(p)
    return out


def words(pace, face):
    w = P[pace]["words"] + ", natural human running form like a real athlete, loose relaxed hands, %salone on the grass, empty hands" % ("" if pace == "dribble" else "eyes ahead, ")
    return mv.clean_words(mv.face_words("dribble_close" if pace == "dribble" else "run_nat", face, w))


def one(pace, face, seed=0):
    import plclient as pl, time
    d = os.path.join(OUT, pace, face) + ("_s%d" % seed if seed else "")
    if os.path.exists(d + "/meta.json"): return pace, face, "kept"
    fr = frames(pace); w = words(pace, face); st, first, kps, off = g.place("france", "player", fr, face); got = []
    for h in (0, 1):
        K = kps[h * 12:h * 12 + 12]; nx = kps[(h * 12 + 12) % N]; idx = [0, 1, 2, 3, 4, 4, 5, 6, 7, 8, 8, 9, 10, 11]      # drawings 4 and 9 of a job come out grainy: drawn twice, the first left out
        for k in range(40):
            try:
                ims, _ = pl.pose_frames(st, first, [K[i] for i in idx] + [nx], g.DESC["france"]["player"], w[:900], face, seed=3100 + sum(map(ord, pace + face)) + seed * 977, tag="v021_run22_%s_%s_%d" % (pace, face, h)); break
            except RuntimeError as e:
                if "429" not in str(e) or k == 39: raise
                time.sleep(30)
        ims = [pl.lone(im, 25) for im in ims]; got += [ims[j] for j in range(14) if j not in (4, 9)]
    os.makedirs(d, exist_ok=True); st.save(d + "/start.png")
    for k, im in enumerate(got): im.save(d + "/f%02d.png" % k)
    json.dump(kps, open(d + "/kps.json", "w"))
    json.dump(dict(cat="run22", role="player", pace=pace, frames=len(got), loop=True, dt=P[pace]["dt"], facing=face, words=w, offset=off, seed=seed), open(d + "/meta.json", "w"), indent=1)
    return pace, face, len(got)


if __name__ == "__main__":
    av = [a for a in sys.argv[1:] if not a.startswith("--")]; op = dict(a[2:].split("=", 1) for a in sys.argv[1:] if a.startswith("--") and "=" in a); cmd = av[0] if av else "dry"
    ps = av[1:] or list(P); fs = op.get("face", ",".join(FACES)).split(",")
    if cmd == "dry":
        from PIL import Image
        os.makedirs(OUT, exist_ok=True)
        for p in ps:
            rows = [g.stick(g.place("france", "player", frames(p), f)[2], 110) for f in fs]; o = Image.new("RGB", (max(r.width for r in rows), 110 * len(rows)))
            for j, r in enumerate(rows): o.paste(r, (0, 110 * j))
            o.save(OUT + "/dry_%s.png" % p); print(p, o.size)
        sys.exit()
    for p in ps:
        for f in fs: words(p, f)
    jobs = [(p, f, int(op.get("seed", 0))) for p in ps for f in fs]; print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "8"))) as ex:
        for r in cf.as_completed([ex.submit(one, *j) for j in jobs]):
            try: print(*r.result(), flush=True)
            except Exception as e: print("FAILED", repr(e)[:400], flush=True)
