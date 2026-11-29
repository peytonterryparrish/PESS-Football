"""v0.10.3b: redraw an approved take in the reference style. The take's own motion is kept: PixelLab estimates the
skeleton on every frame of the current take, then /animate-with-skeleton-v3 paints the player onto those skeletons starting
from that direction's base rotation (or another start image), so the look is inherited from the base and not re-invented.
Tries go to ArtWork/audit_v103b/tries/<body>/<dir>/<anim>/<tag>/; nothing in raw_12 is replaced here (see accept()).
  python Tools/pixellab/restyle_v103b.py jobs.json      jobs: [[body, anim, dir, start, seed, src?], ...]
start: "base" (rot12_<dir>), "se"/"ne" (rot_south-east / rot_north-east), or a png path. src: take dir to read motion from
(default the current raw_12 take)."""
import os, sys, json, glob, shutil, concurrent.futures as cf
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
import plclient as pl
from anim_candidates import clean

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
RAW12 = os.path.join(ROOT, "ArtWork", "raw_12"); BASE = os.path.join(ROOT, "ArtWork", "raw_base_n")
AUD = os.path.join(ROOT, "ArtWork", "audit_v103b"); KCACHE = os.path.join(AUD, "kps")
PLDIR = {"south": "south", "a030": "south-east", "a060": "south-east", "east": "east", "a120": "north-east", "a150": "north-east", "north": "north"}
DESC = {"N01": "retro 16-bit pixel art footballer, realistic detailed shading, stocky compact build, short dark brown hair, fair skin, "
               "blue short-sleeved shirt, green shorts, red socks, black boots, empty hands, nothing at his feet",
        "NK1": "retro 16-bit pixel art football goalkeeper, realistic detailed shading, stocky compact build, blue goalkeeper jersey "
               "with magenta long sleeves, green shorts, red socks, grey goalkeeper gloves, black boots"}

# v0.10.3b: naming the ball (even "no ball") or a set piece makes PixelLab paint one: plain motion words only
ACT = {"run": "running", "sprint": "sprinting", "walk": "walking", "dribble": "jogging with short quick steps", "idle": "standing, breathing",
       "jockey": "side-on defensive shuffle", "turn": "turning round while running", "stop": "slowing down from a run and stopping",
       "pass": "swinging the right leg through", "pass_short": "swinging the right leg through", "pass_long": "swinging the right leg through",
       "through_ball": "swinging the right leg through", "cross": "swinging the right leg through", "corner": "short run-up and a swing of the right leg",
       "shot": "swinging the right leg through hard", "volley": "swinging the right leg through high", "tackle": "lunging with the right leg",
       "block": "lunging with one leg out", "header": "jumping, head first", "chest": "leaning back, chest out", "fall": "falling to the grass and getting up",
       "throwin": "both arms swinging over the head, empty hands", "celebrate": "celebrating", "slide": "sliding feet first"}

def kps_of(im, key):
    f = os.path.join(KCACHE, key + ".json")
    if os.path.exists(f): return json.load(open(f))
    k = pl.estimate_skeleton(im)["keypoints"]
    for p in k: p["z_index"] = int(round(p.get("z_index", 0)))
    os.makedirs(KCACHE, exist_ok=True); json.dump(k, open(f, "w")); return k

def lr_fix(rest, k, d):
    """the estimator sometimes reads a front three-quarter frame as a back view (LEFT/RIGHT swapped against the start
    frame), and PixelLab then paints his back. In the front-facing directions the labels are swapped back when the
    shoulders AND hips sit the other way round from the start frame."""
    if d not in ("south", "a030", "a060"): return k
    R = {p["label"]: p for p in rest}; K = {p["label"]: p for p in k}
    def sgn(D, a): return D["LEFT " + a]["x"] - D["RIGHT " + a]["x"] if "LEFT " + a in D and "RIGHT " + a in D else 0
    if sgn(R, "SHOULDER") * sgn(K, "SHOULDER") < 0 and sgn(R, "HIP") * sgn(K, "HIP") <= 0 and abs(sgn(K, "SHOULDER")) > 0.02:
        out = []
        for p in k:
            q = dict(p); l = p["label"]
            q["label"] = l.replace("LEFT", "#").replace("RIGHT", "LEFT").replace("#", "RIGHT"); out.append(q)
        return out
    return k

def start_img(body, d, start, size):
    if start == "base": p = os.path.join(BASE, body, f"rot12_{d}.png")
    elif start == "se": p = os.path.join(BASE, body, "rot_south-east.png")
    elif start == "ne": p = os.path.join(BASE, body, "rot_north-east.png")
    else: p = start
    im = Image.open(p).convert("RGBA")
    if im.size != size:   # 96 base onto a bigger take canvas: same feet line offset from the bottom, centred
        cv = Image.new("RGBA", size, (0, 0, 0, 0)); cv.paste(im, ((size[0] - im.width) // 2, size[1] - im.height), im); im = cv
    return im

def one(body, anim, d, start, seed, src=None, action=None):
    src = src or os.path.join(RAW12, body, d, anim)
    fr = [Image.open(f).convert("RGBA") for f in sorted(glob.glob(os.path.join(src, "f*.png")))]
    st = start_img(body, d, start, fr[0].size)
    skey = os.path.basename(start).replace(".png", "") if start not in ("base", "se", "ne") else start
    rest = kps_of(st, f"{body}_{d}_start_{skey}_{st.size[0]}")
    tag0 = os.path.relpath(src, ROOT).replace(os.sep, "_")
    kps = [kps_of(im, f"{tag0}_f{k:02d}") for k, im in enumerate(fr)]
    if not anim.startswith("turn"): kps = [lr_fix(rest, k, d) for k in kps]
    else: kps = [lr_fix(rest, k, d) if i < int(os.environ.get("PF_TURN_LR", "0")) else k for i, k in enumerate(kps)]
    a0 = anim.rsplit("_", 1)[0] if anim.split("_")[-1].isdigit() else anim
    act = action or os.environ.get("PF_ACT") or ACT.get(a0, "goalkeeper moving, empty gloves" if a0.startswith("gk_") else a0.replace("_", " "))
    if len(kps) <= 15:
        ims, _ = pl.pose_frames(st, rest, kps, DESC[body], f"{act}, empty hands", PLDIR[d], seed=seed, tag=f"restyle_{anim}_{d}")
    else:   # the endpoint takes 3-15 skeletons: the rest is painted on from the 15th frame
        ims, _ = pl.pose_frames(st, rest, kps[:15], DESC[body], f"{act}, empty hands", PLDIR[d], seed=seed, tag=f"restyle_{anim}_{d}")
        tail = kps[15:]; n = len(tail); tail = tail + [tail[-1]] * max(0, 3 - n)
        ims2, _ = pl.pose_frames(ims[14], kps[14], tail, DESC[body], f"{act}, empty hands", PLDIR[d], seed=seed, tag=f"restyle_{anim}_{d}_b")
        ims = ims + ims2[:n]
    ims = [clean(im, body) for im in ims]
    out = os.path.join(AUD, "tries", body, d, anim, f"{skey}_s{seed}"); os.makedirs(out, exist_ok=True)
    for k, im in enumerate(ims): im.save(os.path.join(out, "f%02d.png" % k))
    json.dump({"start": start, "seed": seed, "src": src, "n_in": len(fr), "n_out": len(ims)}, open(os.path.join(out, "meta.json"), "w"))
    return body, anim, d, skey, seed, len(fr), len(ims)

THETA = {"south": 0, "a030": 30, "a060": 60, "east": 90, "a120": 120, "a150": 150, "north": 180}

def side_fix(k, d):
    """the base's own labels: character's left is on the picture's right in the front views, on its left in the back views"""
    K = {p["label"]: p for p in k}
    if "LEFT SHOULDER" not in K or "RIGHT SHOULDER" not in K or d == "east": return k
    want = 1 if THETA[d] < 90 else -1
    if (K["LEFT SHOULDER"]["x"] - K["RIGHT SHOULDER"]["x"]) * want >= 0: return k
    out = []
    for p in k:
        q = dict(p); q["label"] = p["label"].replace("LEFT", "#").replace("RIGHT", "LEFT").replace("#", "RIGHT"); out.append(q)
    return out

def derive_try(body, anim, d, seed):
    """facing faults: the motion is taken from the approved east take and turned to direction d. Each joint keeps the
    target base pose's sideways place; its forward offset in the east frame (x) is turned by the view angle: sin(theta)
    of it across the picture, cos(theta) toward or away from the camera, which on a 28-degree camera shows as up/down
    and as depth order. Height changes (y) carry over as they are."""
    import math
    fe = [Image.open(f).convert("RGBA") for f in sorted(glob.glob(os.path.join(RAW12, body, "east", anim, "f*.png")))]
    nt = len(glob.glob(os.path.join(RAW12, body, d, anim, "f*.png")))
    W, H = fe[0].size
    se = start_img(body, "east", "base", fe[0].size); st = start_img(body, d, "base", fe[0].size)
    rest_e = {p["label"]: p for p in kps_of(se, f"{body}_east_start_base_{W}")}
    rest_t = side_fix(kps_of(st, f"{body}_{d}_start_base_{W}"), d)
    tag0 = f"ArtWork_raw_12_{body}_east_{anim}"
    ke = [{p["label"]: p for p in kps_of(im, f"{tag0}_f{k:02d}")} for k, im in enumerate(fe)]
    th = math.radians(THETA[d]); tilt = math.sin(math.radians(28))
    out = []
    rel = os.environ.get("PF_DERIVE_REL") == "1"   # depth from the hip, not the canvas: a run-up across the east canvas
    def hipx(D): return sum(D[l]["x"] for l in ("LEFT HIP", "RIGHT HIP") if l in D) / max(1, sum(1 for l in ("LEFT HIP", "RIGHT HIP") if l in D))
    for K in ke:
        fr = []; h0 = (hipx(K) - hipx(rest_e)) if rel else 0.0
        for p in rest_t:
            q = dict(p); lab = p["label"]
            if lab in K and lab in rest_e:
                dx = K[lab]["x"] - rest_e[lab]["x"]; dy = K[lab]["y"] - rest_e[lab]["y"]
                q["x"] = min(1, max(0, p["x"] + dx * math.sin(th)))
                q["y"] = min(1, max(0, p["y"] + dy + (dx - h0) * math.cos(th) * tilt * W / H))
                q["z_index"] = int(round(p.get("z_index", 0) + (dx - h0) * math.cos(th) * 40))
            fr.append(q)
        out.append(fr)
    if nt and nt != len(out): out = [out[round(i * (len(out) - 1) / (nt - 1))] for i in range(nt)]
    a0 = anim.rsplit("_", 1)[0] if anim.split("_")[-1].isdigit() else anim
    act = ACT.get(a0, "goalkeeper moving, empty gloves" if a0.startswith("gk_") else a0)
    if len(out) <= 15: ims, _ = pl.pose_frames(st, rest_t, out, DESC[body], f"{act}, empty hands", PLDIR[d], seed=seed, tag=f"restyle_derive_{anim}_{d}")
    else:
        ims, _ = pl.pose_frames(st, rest_t, out[:15], DESC[body], f"{act}, empty hands", PLDIR[d], seed=seed, tag=f"restyle_derive_{anim}_{d}")
        tail = out[15:]; n = len(tail); tail = tail + [tail[-1]] * max(0, 3 - n)
        ims2, _ = pl.pose_frames(ims[14], out[14], tail, DESC[body], f"{act}, empty hands", PLDIR[d], seed=seed, tag=f"restyle_derive_{anim}_{d}_b")
        ims = ims + ims2[:n]
    ims = [clean(im, body) for im in ims]
    o = os.path.join(AUD, "tries", body, d, anim, f"derive{'r' if rel else ''}_s{seed}"); os.makedirs(o, exist_ok=True)
    for k, im in enumerate(ims): im.save(os.path.join(o, "f%02d.png" % k))
    json.dump({"mode": "derive", "seed": seed, "src": "east", "n_out": len(ims)}, open(os.path.join(o, "meta.json"), "w"))
    return body, anim, d, "derive", seed, len(ims)

def text_try(body, anim, d, start, seed, extra=""):
    """facing faults: a fresh text animation (regen_dirs' direction-named prompt) from the start image, kept as a try"""
    import regen_dirs as RD
    from anim_candidates import SPEC
    take_dir = os.path.join(RAW12, body, d, anim)
    m = json.load(open(os.path.join(take_dir, "take.json")))
    act = RD.base_anim(anim); cm = json.load(open(os.path.join(ROOT, "ArtWork", "anim_candidates", act, m["take"], "meta.json")))
    V = RD.VIEW[d]
    prompt = cm["prompt"].replace("side view facing right", V).replace("side view", V).replace("facing the camera", V).replace("seen from the side", V)
    if V not in prompt: prompt = prompt.replace(": ", ": " + V + "; ", 1)
    prompt += (RD.RULE_LOCO if act in RD.LOCO else RD.RULE_HEAD if act == "header" else RD.RULE_KICK if act in RD.KICK or act in ("block", "corner", "cross", "pass_long", "pass_short", "through_ball") else " Draw no ball.")
    prompt += " He keeps facing the same way the whole time, he does not turn round." + extra
    fr0 = Image.open(os.path.join(take_dir, "f00.png"))
    st = start_img(body, d, start, fr0.size)
    b = {"first_frame": pl.b64img(st), "action": prompt[:1000], "frame_count": SPEC[act][3], "seed": seed, "no_background": True}
    if cm["loop"]: b["last_frame"] = pl.b64img(st)
    r = pl.run_job("/animate-with-text-v3", b, tag=f"restyle_text_{anim}_{d}")
    ims = [clean(pl.to_img(x), body) for x in r["images"]]
    out = os.path.join(AUD, "tries", body, d, anim, f"text_s{seed}"); os.makedirs(out, exist_ok=True)
    for k, im in enumerate(ims): im.save(os.path.join(out, "f%02d.png" % k))
    json.dump({"mode": "text", "start": start, "seed": seed, "prompt": prompt, "n_out": len(ims)}, open(os.path.join(out, "meta.json"), "w"))
    return body, anim, d, "text", seed, len(ims)

if __name__ == "__main__":
    jobs = json.load(open(sys.argv[1]))
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "8"))) as ex:
        def sub(j):
            if j[3] == "derive": return ex.submit(derive_try, j[0], j[1], j[2], j[4])
            if j[3] == "text": return ex.submit(text_try, j[0], j[1], j[2], j[4] if isinstance(j[4], str) else "base", j[5] if len(j) > 5 else 0)
            return ex.submit(one, *j)
        for f in cf.as_completed([sub(j) for j in jobs]):
            try: print(*f.result(), flush=True)
            except Exception as e: print("FAILED", str(e)[:400], flush=True)
