"""Round 4 A/B: score every generated take (ArtWork/c1_round4/<action>/<NN>_s<k>) and draw contact sheets for review.
Score checks: frames touching the edge, a drawn football (ball_detect.py for the keeper's gloves, ball_low.py at the
outfielder's boots), and broken pixels (holes punched through the figure, stray islands, a frame much smaller or
bigger than its neighbours = a body part missing or a blob added).
  python Tools/pixellab/select4.py score              -> ArtWork/c1_round4/scores.json + _sheets/<action>.png
  python Tools/pixellab/select4.py pick a:NN_sK,...   -> writes ArtWork/c1_round4/selection.json (in the order given)"""
import os, sys, json, glob
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(__file__))
from ball_detect import score as disc
from ball_low import low_light
from c1_motion4 import OUT, ACTIONS

def islands_holes(im):
    a = im.getchannel("A").point(lambda v: 1 if v > 100 else 0); W, H = a.size; px = a.load()
    seen = set(); isl = []
    for y in range(H):
        for x in range(W):
            if px[x, y] and (x, y) not in seen:
                st = [(x, y)]; seen.add((x, y)); n = 0
                while st:
                    cx, cy = st.pop(); n += 1
                    for nx, ny in ((cx + 1, cy), (cx - 1, cy), (cx, cy + 1), (cx, cy - 1)):
                        if 0 <= nx < W and 0 <= ny < H and px[nx, ny] and (nx, ny) not in seen: seen.add((nx, ny)); st.append((nx, ny))
                isl.append(n)
    # holes: empty regions not connected to the border
    out = set(); st = [(x, y) for x in range(W) for y in (0, H - 1)] + [(x, y) for y in range(H) for x in (0, W - 1)]
    st = [p for p in st if not px[p]]; out.update(st)
    while st:
        cx, cy = st.pop()
        for nx, ny in ((cx + 1, cy), (cx - 1, cy), (cx, cy + 1), (cx, cy - 1)):
            if 0 <= nx < W and 0 <= ny < H and not px[nx, ny] and (nx, ny) not in out: out.add((nx, ny)); st.append((nx, ny))
    holes = sum(1 for y in range(H) for x in range(W) if not px[x, y] and (x, y) not in out)
    isl.sort(reverse=True)
    return sum(isl), sum(isl[1:]), holes

def score_take(d, who):
    m = json.load(open(os.path.join(d, "meta.json")))
    fs = sorted(glob.glob(os.path.join(d, "f*.png"))); ims = [Image.open(f).convert("RGBA") for f in fs]
    ball = [disc(im)[0] if who == "K" else low_light(im) for im in ims]
    ballf = sum(1 for b in ball if (b >= .4 if who == "K" else b >= 5))
    area, stray, holes = zip(*[islands_holes(im) for im in ims])
    jumps = sum(1 for i in range(1, len(area)) if abs(area[i] - area[i - 1]) > .22 * max(area[i], area[i - 1]))
    bad = m["edge_frames"] * 5 + ballf * 4 + sum(1 for s in stray if s > 12) + sum(1 for h in holes if h > 6) + jumps * 2
    return dict(dir=os.path.basename(d), name=m["name"], arch=m["arch"], seed_k=m["seed_k"], edge=m["edge_frames"],
                ball_frames=ballf, ball=[round(b, 2) for b in ball], stray=max(stray), holes=max(holes), jumps=jumps, bad=bad)

def sheet(action, rows):
    cell = max(json.load(open(os.path.join(OUT, action, r["dir"], "meta.json")))["canvas"] for r in rows)
    n = max(len(glob.glob(os.path.join(OUT, action, r["dir"], "f*.png"))) for r in rows)
    sc = Image.new("RGB", (n * cell + 150, len(rows) * cell), (70, 120, 70)); dr = ImageDraw.Draw(sc)
    for j, r in enumerate(rows):
        for k, f in enumerate(sorted(glob.glob(os.path.join(OUT, action, r["dir"], "f*.png")))):
            im = Image.open(f).convert("RGBA"); c = im.width
            sc.paste(im, (150 + k * cell + (cell - c) // 2, j * cell + (cell - c)), im)
        dr.text((4, j * cell + 4), f"{r['dir']}\nbad={r['bad']}\nball={r['ball_frames']}\nedge={r['edge']}\n{r['name'][:22]}", fill=(255, 255, 255))
    os.makedirs(os.path.join(OUT, "_sheets"), exist_ok=True)
    sc.save(os.path.join(OUT, "_sheets", action + ".png"))

if __name__ == "__main__":
    if sys.argv[1] == "score":
        res = {}
        for a, (who, *_r) in ACTIONS.items():
            ds = sorted(d for d in glob.glob(os.path.join(OUT, a, "*_s*")) if os.path.exists(os.path.join(d, "meta.json")))
            res[a] = [score_take(d, who) for d in ds]
            if res[a]: sheet(a, res[a])
            for r in res[a]: print(a, r["dir"], "bad", r["bad"], "ball", r["ball_frames"], "edge", r["edge"], "stray", r["stray"], "holes", r["holes"], "jumps", r["jumps"])
        json.dump(res, open(os.path.join(OUT, "scores.json"), "w"), indent=1)
    elif sys.argv[1] == "trim":
        # takes that should finish on the grass: if the last frame suddenly stands up (the drawing drifted), drop it
        import shutil
        for a in sys.argv[2:]:
            for d in sorted(glob.glob(os.path.join(OUT, a, "*_s*"))):
                mf = os.path.join(d, "meta.json")
                if not os.path.exists(mf): continue
                m = json.load(open(mf)); cut = 0
                while m["frames"] > 8:
                    h = []
                    for k in (m["frames"] - 2, m["frames"] - 1):
                        bb = Image.open(os.path.join(d, "f%02d.png" % k)).getchannel("A").point(lambda v: 255 if v > 100 else 0).getbbox()
                        h.append(bb[3] - bb[1] if bb else 0)
                    if h[1] <= 1.3 * h[0]: break
                    os.makedirs(os.path.join(d, "_trimmed"), exist_ok=True)
                    shutil.move(os.path.join(d, "f%02d.png" % (m["frames"] - 1)), os.path.join(d, "_trimmed", "f%02d.png" % (m["frames"] - 1)))
                    m["frames"] -= 1; cut += 1
                if cut:
                    m["trimmed"] = m.get("trimmed", 0) + cut; json.dump(m, open(mf, "w"), indent=1)
                    print("trimmed", a, os.path.basename(d), cut)
    elif sys.argv[1] == "pick":
        sel = {}
        for part in sys.argv[2:]:
            a, ds = part.split(":"); sel[a] = ds.split(",")
        json.dump(sel, open(os.path.join(OUT, "selection.json"), "w"), indent=1)
        print({a: len(v) for a, v in sel.items()})
