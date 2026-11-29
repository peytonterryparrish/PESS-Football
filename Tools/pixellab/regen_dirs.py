"""v0.10.1: regenerate the broken directions of the owner's approved takes (Fable's sprite diagnosis, P1-P5).
Each (anim, direction) gets N tries with a prompt that names the direction the man faces and moves in (the old
prompts said "side view" for every direction, so kicks went the wrong way) and the motion rules the owner asked for
(no ball anywhere, hands below the shoulders when running). The tries are scored automatically (ball blobs, hands
above the shoulders, size jumps, stray islands) and the best replaces ArtWork/raw_12/<body>/<dir>/<anim>/; the old
take is kept in ArtWork/audit_v101/replaced/. Every try is kept in ArtWork/audit_v101/tries/ for the visual check.
  python Tools/pixellab/regen_dirs.py jobs.json [--tries=3]
jobs.json: [["N01", "sprint", "north"], ...]"""
import os, sys, json, glob, shutil, concurrent.futures as cf
from PIL import Image
sys.path[:0] = [os.path.dirname(__file__), os.path.join(os.path.dirname(__file__), "..", "pipeline")]
import plclient as pl, debake_ball as db
from anim_candidates import SPEC, clean, qa
from produce_approved import start_frame, TURN_SRC
import kit, build_base_atlas as BB

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
RAW12 = os.path.join(ROOT, "ArtWork", "raw_12"); CAND = os.path.join(ROOT, "ArtWork", "anim_candidates")
AUD = os.environ.get("PF_AUD") or os.path.join(ROOT, "ArtWork", "audit_v101")
VIEW = {"south": "he faces the viewer and moves straight down the picture, toward the viewer",
        "a030": "three-quarter front view: he faces down and to the right of the picture and moves down-right",
        "a060": "he faces right and a little toward the viewer, moving right and slightly down the picture",
        "east": "side view: he faces right and moves to the right",
        "a120": "he faces right and a little away from the viewer, moving right and slightly up the picture; we see his back and right side",
        "a150": "he faces up the picture and slightly right, away from the viewer; we see mostly his back",
        "north": "he faces straight away from the viewer and moves up the picture; we see his back"}
LOCO = {"run", "sprint", "walk", "dribble", "idle"}
KICK = {"shot", "pass", "volley", "tackle", "throwin", "chest"}
RULE_LOCO = (" Arms bent at ninety degrees, swinging close to his ribs, hands never above his shoulders, head level and looking"
             " ahead. Empty feet and empty hands: no ball anywhere.")
RULE_KICK = " The kicking leg swings straight through in the direction he faces. Draw no ball anywhere."
RULE_HEAD = " A jumping header in the direction he faces: arms out for balance at shoulder height, never straight up. Draw no ball."
RULE_THROW = " Both hands empty: draw no ball at all, the game draws its own ball."

def base_anim(a):
    return a.rsplit("_", 1)[0] if a.split("_")[-1].isdigit() else a

def score(ims, action):
    s = 0.0; why = []
    q = qa(action, ims)
    if q: s += 50; why.append(q)
    for im in ims:
        o, n = db.clean(im); o2, notes = BB.strip_ball(o)
        b = n + len([t for t in notes if t.startswith("ball")])
        if b: s += 10 * b; why.append("ball")
        bb = im.getbbox()
        if not bb: continue
        px = im.load(); h = bb[3] - bb[1]
        top = [x for y in range(bb[1], bb[1] + 6) for x in range(bb[0], bb[2]) if px[x, y][3] >= 128]
        hx = sum(top) / len(top) if top else (bb[0] + bb[2]) / 2
        if base_anim(action) in LOCO:
            up = 0
            for y in range(bb[1], int(bb[1] + 0.22 * h)):
                for x in range(bb[0], bb[2]):
                    c = px[x, y]
                    if c[3] >= 128 and abs(x - hx) > 6 and c[0] > 150 and c[0] > c[2] + 30 and c[1] > 90: up += 1
            if up > 4: s += up; why.append(f"hands{up}")
    return s, sorted(set(why))

def one(body, anim, d12, tries):
    take_dir = os.path.join(RAW12, body, d12, anim)
    m = json.load(open(os.path.join(take_dir, "take.json")))
    act = base_anim(anim); cm = json.load(open(os.path.join(CAND, act, m["take"], "meta.json")))
    prompt = cm["prompt"].replace("side view", VIEW[d12]).replace("facing the camera", VIEW[d12]).replace("seen from the side", VIEW[d12])
    if VIEW[d12] not in prompt: prompt = prompt.replace(": ", ": " + VIEW[d12] + "; ", 1)
    prompt = prompt.replace(", arms driving to chin height", "").replace("fists pumping", "arms driving")
    a = base_anim(anim)
    if a == "dribble":   # naming the football makes PixelLab draw one: describe the steps only
        prompt = prompt.replace("dribbling a football in place", "running in place with short quick steps and little touches of the foot, as when dribbling").replace(", but draw no ball", "")
    prompt += RULE_LOCO if a in LOCO else RULE_HEAD if a == "header" else RULE_THROW if a == "throwin" else RULE_KICK if a in KICK else " Draw no ball."
    # v0.10.3: a repaired start frame (face / waist inpainted) can be supplied: $PF_START/<body>_<act>_<dir>.png
    sf = os.path.join(os.environ.get("PF_START", ""), f"{body}_{act}_{d12}.png")
    ff = Image.open(sf).convert("RGBA") if os.environ.get("PF_START") and os.path.exists(sf) else start_frame(act, d12)
    best = None
    for t in range(tries):
        body_ = {"first_frame": pl.b64img(ff), "action": prompt[:1000], "frame_count": SPEC[act][3], "seed": cm["seed"] + 7000 + int(os.environ.get("PF_SEED_OFF", "0")) + 131 * t, "no_background": True}
        if cm["loop"]: body_["last_frame"] = pl.b64img(ff)
        try: r = pl.run_job("/animate-with-text-v3", body_, tag=f"regen_{anim}_{d12}_{t}")
        except Exception as e: print("FAILED", anim, d12, t, str(e)[:160], flush=True); continue
        ims = [clean(pl.to_img(x), body) for x in r["images"]]
        sc, why = score(ims, anim)
        td = os.path.join(AUD, "tries", body, d12, anim, f"t{t}"); os.makedirs(td, exist_ok=True)
        for k, im in enumerate(ims): im.save(os.path.join(td, "f%02d.png" % k))
        json.dump({"score": sc, "why": why, "seed": body_["seed"]}, open(os.path.join(td, "score.json"), "w"))
        if best is None or sc < best[0]: best = (sc, why, ims, body_["seed"], t)
        if sc == 0: break
    if not best: return body, anim, d12, "all failed"
    rep = os.path.join(AUD, "replaced", body, d12, anim)
    if not os.path.exists(rep): shutil.copytree(take_dir, rep)
    for f in glob.glob(os.path.join(take_dir, "f*.png")): os.remove(f)
    for k, im in enumerate(best[2]): im.save(os.path.join(take_dir, "f%02d.png" % k))
    m.update({"seed": best[3], "frames": len(best[2]), "regen": "v0.10.1", "score": best[0], "try": best[4]}); m.pop("approved", None)
    json.dump(m, open(os.path.join(take_dir, "take.json"), "w"))
    return body, anim, d12, best[0], best[1], f"t{best[4]}"

if __name__ == "__main__":
    jobs = json.load(open(sys.argv[1])); tries = next((int(a[8:]) for a in sys.argv if a.startswith("--tries=")), 3)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "6"))) as ex:
        for f in cf.as_completed([ex.submit(one, b, a, d, tries) for b, a, d in jobs]):
            try: print(*f.result(), flush=True)
            except Exception as e: print("FAILED", str(e)[:300], flush=True)
