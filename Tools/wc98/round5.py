"""Round 5 of the owner's animations (2026-12-03): a close-control dribble, a natural run and sprint (north-west drawn for real), every
approved keeper move seen from behind (the keeper of the south goal), and the goal kick as four takes. Categories live in moves.py
("round 5" block); this script draws them, tests them and builds their approval board.
  python Tools/wc98/round5.py dry [dir]       stick figures of every take in every facing (free)
  python Tools/wc98/round5.py draw [cat ...]  PixelLab, one job per take and facing (finished ones are kept, never paid twice)
  python Tools/wc98/round5.py board           qa.py + trim.py on everything -> ArtWork/wc98/round5_qa.json, board -> ArtWork/wc98/board_round5/
  python Tools/wc98/round5.py redraw          each facing that failed is drawn once more (seed 1); the better of the two is kept
  python Tools/wc98/round5.py merge           after the owner's Bests: copy the test results into trim_france.json / faces_france.json
                                              so export.py can read them (then add the Bests to approved_france.json and run export.py)"""
import os, sys, json, re
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor, as_completed
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import moves as mv
T = os.path.join(mv.ROOT, "ArtWork", "wc98"); NAT = "france"
BATCH = [("1. Dribble", ["dribble_close"]),
         ("2. Run and sprint", ["run_nat", "sprint_nat"]),
         ("3. Keeper from behind", list(mv.BACK_SRC)),
         ("4. Goal kick", ["gkick_walkback", "gkick_idle", "gkick_runup", "gkick_kick"])]
ROUND = "round5"; FIRST = {}; ACCEPT = None                                         # round6.py reuses this script with its own batches
COUNT = dict(dribble_close=12, run_nat=12, sprint_nat=12, gkick_walkback=10, gkick_idle=10, gkick_runup=10, gkick_kick=10)
EIGHT = ["east", "north-east", "north", "north-west", "west", "south-west", "south", "south-east"]
FLIP = {"west": "east", "north-west": "north-east", "south-west": "south-east"}
SHORT = {"east": "E", "north-east": "NE", "north": "N", "north-west": "NW", "west": "W", "south-west": "SW", "south": "S", "south-east": "SE"}

def count(c): return len(mv.takes(c)) if c in mv.BACK_SRC else COUNT[c]
def nums(c): return range(FIRST.get(c, 0), count(c))                  # the take numbers this round draws
def cats(): return [c for _g, cs in BATCH for c in cs]
def tdir(c, i, f=None):
    d = os.path.join(T, "takes", NAT, c, "%02d" % i); return d if f in (None, mv.facing(c)) else os.path.join(d, f)
def key(c, i, f): return "%s/%02d" % (c, i) if f == mv.facing(c) else "%s/%02d/%s" % (c, i, f)

def dry(out):
    import generate as g
    from PIL import Image
    os.makedirs(out, exist_ok=True)
    for c in cats():
        lp = mv.CATS[c][5]; rows = []
        for i in nums(c):
            fr = mv.takes(c)[i][0]; fr = fr if lp else g.smooth(fr, 14)[0]
            rows += [g.stick(g.place(NAT, mv.CATS[c][0], fr, f)[2], 72) for f in mv.R5[c]]
        o = Image.new("RGB", (max(r.width for r in rows), 72 * len(rows)))
        for j, r in enumerate(rows): o.paste(r, (0, 72 * j))
        o.save(os.path.join(out, c + ".png")); print(c, len(rows), "rows")

def draw(only):
    import generate as g
    cs = only or cats(); jobs = [(NAT, c, i, 0, f) for c in cs for i in nums(c) for f in mv.R5[c]]
    for r in {(mv.CATS[c][0], f) for c in cs for f in mv.R5[c]}: g.base(NAT, *r)
    for c in cs: [mv.clean_words(mv.face_words(c, f, t[1])) for t in mv.takes(c) for f in mv.R5[c]]   # every prompt checked before paying
    todo = [j for j in jobs if not os.path.exists(tdir(j[1], j[2], j[4]) + "/meta.json")]
    print(len(jobs), "jobs,", len(todo), "to draw", flush=True)
    def once(*j):                                                       # the account allows 20 jobs at once, shared with other work
        import time
        for k in range(40):
            try: return g.one(*j)
            except RuntimeError as e:
                if "429" not in str(e) or k == 39: raise
                time.sleep(30)
    with ThreadPoolExecutor(int(os.environ.get("PF_PAR", "12"))) as ex:
        fs = {ex.submit(once, *j): j for j in todo}
        for f in as_completed(fs):
            try: print(*f.result(), fs[f][4], flush=True)
            except Exception as e: print("FAILED", fs[f][1:], repr(e)[:300], flush=True)

def test(a):
    import qa, trim
    k, d = a; q = qa.take(d); _k, t = trim.one((k, q["bad"], d)); return k, dict(t, bad=q["bad"])

def frames(d, skip):
    """(drawing numbers kept, holds): a left-out drawing's screen time goes to the one before (as export.py does)"""
    m = json.load(open(d + "/meta.json")); F, h, carry = [], [], 0.0
    for k in range(m["frames"]):
        t = m["hold"][k] if m["hold"] else 1.0
        if k in skip and h: h[-1] += t
        elif k in skip: carry += t
        else: h.append(round(t + carry, 3)); carry = 0.0; F.append(k)
    return F, h

def board():
    from PIL import Image
    ds = [(key(c, i, f), tdir(c, i, f)) for c in cats() for i in nums(c) for f in mv.R5[c] if os.path.exists(tdir(c, i, f) + "/meta.json")]
    with ProcessPoolExecutor(14) as ex: R = dict(ex.map(test, ds, chunksize=2))
    if ACCEPT: R = {k: ACCEPT(k, v) for k, v in R.items()}                 # a round may overrule a test it knows is wrong for its moves
    json.dump(R, open(os.path.join(T, ROUND + "_qa.json"), "w"), indent=0)
    dst = os.path.join(T, "board_" + ROUND); os.makedirs(dst + "/sheets", exist_ok=True); data = []; left = {}
    for gname, cs in BATCH:
        grp = dict(g=gname, cats=[])
        for c in cs:
            role, label, _f, _w, _o, lp, dt = mv.CATS[c]; drawn = mv.R5[c]; rows = []
            for i in nums(c):
                ok = [f for f in drawn if R.get(key(c, i, f), {}).get("ok")]; bad = [f for f in drawn if f not in ok]
                if mv.facing(c) in bad or len(bad) > 2 or (c.startswith(("run_nat", "sprint_nat")) and "north-west" in bad):
                    left["%s/%02d" % (c, i)] = {f: R.get(key(c, i, f), {}).get("bad", "not drawn") for f in bad}; continue
                fac = []
                for f in drawn:
                    if f in bad: fac.append(([], [])); continue
                    d = tdir(c, i, f); F, h = frames(d, set(R[key(c, i, f)]["skip"]))
                    fac.append(([Image.open(d + "/f%02d.png" % k).convert("RGBA") for k in F], h))
                rows.append((i, fac, bad))
            if not rows: print(c, "no takes passed"); continue
            bb = [im.getbbox() for _i, fac, _b in rows for F, _h in fac for im in F if im.getbbox()]
            x0, y0, x1, y1 = min(b[0] for b in bb), min(b[1] for b in bb), max(b[2] for b in bb), max(b[3] for b in bb)
            x0 = max(0, min(x0, 256 - x1) - 4); x1 = 256 - x0; y0, y1 = max(0, y0 - 4), min(256, y1 + 4); w, h = x1 - x0, y1 - y0
            n = max(len(F) for _i, fac, _b in rows for F, _h in fac)
            sh = Image.new("RGBA", (len(drawn) * n * w, len(rows) * h), (0, 0, 0, 0))
            for r, (_i, fac, _b) in enumerate(rows):
                for q, (F, _h) in enumerate(fac):
                    for k, im in enumerate(F): sh.paste(im.crop((x0, y0, x1, y1)), ((q * n + k) * w, r * h))
            sh.save(dst + "/sheets/%s.png" % c, optimize=True)
            # the columns the owner sees: every drawn facing, plus the mirrors the engine would use (west side of the gaits and the
            # goal kick's walk/idle/run-up; the other dive side of the keeper seen from behind)
            show = []
            for f in EIGHT:
                if f in drawn: show.append([SHORT[f], drawn.index(f), 0])
                elif FLIP.get(f) in drawn and c != "gkick_kick": show.append([SHORT[f] + " (mirror)", drawn.index(FLIP[f]), 1])
            if c in mv.BACK_SRC:
                lb = SHORT[mv.facing(c)]; lm = {"NE": "NW", "NW": "NE"}.get(lb, lb)
                show = [[lb + ", to his right", 0, 0], [lm + ", to his left (mirror)", 0, 1]] if "_right" in c else [[lb, 0, 0], [lm + " (mirror)", 0, 1]]
            tk = []
            for i, fac, bad in rows:
                t = mv.takes(c)[i]; nm = t[1].replace(mv.BACK_WORDS, "").replace("goalkeeper", "keeper")
                if c in mv.BACK_SRC: nm = ("Back view of the approved " if "(new" not in t[3] else "New take, ") + re.sub(r" \(new.*\)", "", t[3]).replace("/", " ") + ": " + nm
                tk.append(dict(n=i, f=[len(F) for F, _h in fac], h=[hh for _F, hh in fac], bad=[drawn.index(f) for f in bad], nm=nm))
            grp["cats"].append(dict(a=c, label=label, w=w, h=h, n=n, dt=dt, loop=lp, show=show, takes=tk))
            print("%-24s %2d of %2d takes on the board" % (c, len(rows), len(nums(c))))
        data.append(grp)
    json.dump(data, open(dst + "/data.json", "w")); json.dump(left, open(os.path.join(T, ROUND + "_left_off.json"), "w"), indent=1)
    print(len(left), "takes left off:", left)

def redraw():
    """every facing that failed the test (round5_qa.json) is drawn once more with seed 1; the old drawing moves to
    ArtWork/wc98/round5_rejects/<key>/ and comes back if the new one tests worse (more bad drawings)"""
    import shutil, generate as g
    R = json.load(open(os.path.join(T, ROUND + "_qa.json"))); keys = sorted(k for k, v in R.items() if not v["ok"]); rj = os.path.join(T, ROUND + "_rejects")
    def nbad(v): return len({x for fr in v["bad"].values() for x in fr})
    def one(k):
        p = k.split("/"); c, i = p[0], int(p[1]); f = p[2] if len(p) > 2 else mv.facing(c); d = tdir(c, i, f); o = os.path.join(rj, k.replace("/", "_"))
        if os.path.exists(o): return k, "already redrawn"
        os.makedirs(o)
        for x in os.listdir(d):
            if os.path.isfile(os.path.join(d, x)): shutil.move(os.path.join(d, x), o)
        for t in range(40):
            try: g.one(NAT, c, i, 1, f); break
            except RuntimeError as e:
                if "429" not in str(e): raise
                import time; time.sleep(30)
        _k, v = test((k, d))
        if nbad(v) > nbad(R[k]):                                         # the first drawing was better: put it back
            for x in os.listdir(d):
                if os.path.isfile(os.path.join(d, x)): os.remove(os.path.join(d, x))
            for x in os.listdir(o): shutil.copy(os.path.join(o, x), d)
            return k, "kept the first drawing", v["bad"]
        return k, "new drawing", "passes" if v["ok"] else v["bad"]
    with ThreadPoolExecutor(12) as ex:
        for r in ex.map(one, keys): print(*r, flush=True)

def merge():
    """test results into the files export.py reads: the take's own facing -> trim_france.json, the others -> faces_france.json"""
    R = json.load(open(os.path.join(T, ROUND + "_qa.json"))); tp, fp = os.path.join(T, "trim_%s.json" % NAT), os.path.join(T, "faces_%s.json" % NAT)
    tr, fa = json.load(open(tp)), json.load(open(fp))
    for k, v in R.items(): (fa if k.count("/") == 2 else tr)[k] = v
    json.dump(tr, open(tp, "w")); json.dump(fa, open(fp, "w"), indent=0); print(len(R), "results merged")

def cli():
    a = sys.argv[1:]
    {"dry": lambda: dry(a[1] if len(a) > 1 else os.path.join(T, ROUND + "_dry")), "draw": lambda: draw(a[1:]), "board": board, "redraw": redraw, "merge": merge}[a[0]]()

if __name__ == "__main__": cli()
