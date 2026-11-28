"""v0.9.8 -> v0.9.9: build the owner's approved animations (ArtWork/anim_candidates, picks from the approval gallery) in all
12 directions. For each action the Best take's prompt, seed and frame count are replayed from that take's first frame
turned to each of the 7 drawn directions (south, a030, a060, east, a120, a150, north; the other 5 are mirrors in the
atlas). Output: ArtWork/raw_12/<body>/<dir>/<action>/fNN.png + take.json.
  python Tools/pixellab/produce_approved.py picks.json [action ...]
picks.json: {"run": "07", "gk_dive_low": "03", ...}  (exported from the gallery's db: the Best per action)"""
import os, sys, json, glob, concurrent.futures as cf
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
import plclient as pl
from anim_candidates import SPEC, first_frame, clean, qa

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
CAND = os.path.join(ROOT, "ArtWork", "anim_candidates"); OUT = os.path.join(ROOT, "ArtWork", "raw_12")
# which drawn 8-direction view each 12-direction one is turned from, and by how much (see plclient.turns12)
TURN = {"south": ("south", 0), "a030": ("south", 30), "a060": ("south", 60), "east": ("east", 0), "a120": ("east", -30),
        "a150": ("north", 30), "north": ("north", 0)}

def clean_turn(im, deg, tag):
    """turn by deg; /rotate sometimes grows a stick out of the head, which makes the figure taller than the source, so
    re-roll the seed until the height matches (within 3 px)"""
    h0 = im.getbbox()[3] - im.getbbox()[1]; best = None
    for seed in (5, 11, 23, 37, 51, 67, 83, 97):
        r = pl.lone(pl.rotate(im, deg, seed=seed, tag=tag)); bb = r.getbbox()
        if not bb: continue
        dh = (bb[3] - bb[1]) - h0
        if best is None or dh < best[0]: best = (dh, r)
        if dh <= 3: break
    return best[1]

def start_frame(action, d12):
    """the take's first frame, seen from direction d12"""
    body, src, loop, fc, canvas, dt, take, var = SPEC[action]
    base, deg = TURN[d12]
    if src.startswith("rot_"): s2 = "rot_" + base
    elif src.startswith("raw12:"): s2 = "raw12:" + base + "/" + src[6:].split("/", 1)[1]
    else: s2 = base + "/" + src.split("/")[1]
    turn = (lambda im: clean_turn(im, deg, f"appr_turn_{action}_{d12}")) if deg else None
    im = first_frame(body, s2, canvas, action, turn)
    # no ball in the start frame either, or PixelLab carries it through the whole take
    import debake_ball as _db
    sys.path.insert(0, os.path.join(ROOT, "Tools", "pipeline")); import build_base_atlas as _BB
    im, _ = _db.clean(im); im, _ = _BB.strip_ball(im)
    return pl.lone(im)

def one(action, take, d12, key=None):
    m = json.load(open(os.path.join(CAND, action, take, "meta.json")))
    d = os.path.join(OUT, m["body"], d12, key or action)
    if os.path.exists(os.path.join(d, "take.json")): return action, d12, "kept"
    if d12 == TURN_SRC(action):   # the direction the owner approved: his exact frames
        os.makedirs(d, exist_ok=True)
        for f in sorted(glob.glob(os.path.join(CAND, action, take, "f*.png"))): Image.open(f).save(os.path.join(d, os.path.basename(f)))
        json.dump({"take": take, "seed": m["seed"], "loop": m["loop"], "dt": m["dt"], "frames": len(glob.glob(os.path.join(d, "f*.png"))), "approved": True}, open(os.path.join(d, "take.json"), "w"))
        return action, d12, "approved frames"
    ff = start_frame(action, d12)
    prompt = view_prompt(m["prompt"], action, d12)
    prompt += os.environ.get("PF_EXTRA", "")   # e.g. ". Empty hands: draw no ball at all." for a regeneration
    body = {"first_frame": pl.b64img(ff), "action": prompt[:1000], "frame_count": SPEC[action][3], "seed": m["seed"] + int(os.environ.get("PF_SEED_OFF", "0")), "no_background": True}
    if m["loop"]: body["last_frame"] = pl.b64img(ff)
    for attempt in range(3):
        r = pl.run_job("/animate-with-text-v3", body, tag=f"appr_{action}_{d12}")
        ims = [clean(pl.to_img(x), m["body"]) for x in r["images"]]
        bad = qa(action, ims)
        if not bad and m["body"] != "NK1":   # v0.10.2: a ball PixelLab drew anyway, or hands thrown up, is a re-roll too
            import regen_dirs as RD
            sc, why = RD.score(ims, action); bad = ",".join(why) if sc >= 20 else ""
        if not bad: break
        print("  re-roll", action, d12, bad, flush=True)
        body["seed"] += 1000
    os.makedirs(d, exist_ok=True)
    for k, im in enumerate(ims): im.save(os.path.join(d, "f%02d.png" % k))
    json.dump({"take": take, "seed": body["seed"], "loop": m["loop"], "dt": m["dt"], "frames": len(ims)}, open(os.path.join(d, "take.json"), "w"))
    return action, d12, len(ims)

def TURN_SRC(action):
    src = SPEC[action][1]
    if src.startswith("raw12:"): src = src[6:]
    return src[4:] if src.startswith("rot_") else src.split("/")[0]

def view_prompt(prompt, action, d12):
    """v0.10.2: the direction named the way regen_dirs does it (the old "three-quarter view" let kicks go the wrong way),
    plus that action's motion rule (no ball, hands low when running)"""
    import regen_dirs as RD
    v = RD.VIEW[d12]
    p = prompt.replace("side view facing right", v).replace("side view", v).replace("facing the camera", v).replace("seen from the side", v)
    if v not in p: p = p.replace(": ", ": " + v + "; ", 1)
    a = action.split("_")[0]
    rule = RD.RULE_LOCO if action in ("jockey", "stop", "turn", "gk_hold_walk") else RD.RULE_THROW if a == "throwin" else         " Draw no ball anywhere, the game draws its own ball." if action.startswith("gk_") else RD.RULE_KICK
    return p + rule

if __name__ == "__main__":
    # picks.json: {action: [take, ...]}; several takes of one action become <action>_<take> (mixed in game)
    picks = json.load(open(sys.argv[1])); acts = [a for a in sys.argv[2:]] or list(picks)
    jobs = []
    for a in acts:
        takes = picks[a] if isinstance(picks[a], list) else [picks[a]]
        dirs = ["south"] if a.startswith(("gk_dive", "gk_getup")) else pl.DRAWN12    # dives are drawn front-on and mirrored for every facing
        for t in takes:
            for d in dirs: jobs.append((a, t, d, a if len(takes) == 1 else f"{a}_{t}"))
    print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "12"))) as ex:
        for f in cf.as_completed([ex.submit(one, *j) for j in jobs]):
            try: print(*f.result(), flush=True)
            except Exception as e: print("FAILED", str(e)[:300], flush=True)
