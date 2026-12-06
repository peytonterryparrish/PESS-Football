"""v0.17 candidate (-pffans2): the cheer and "no!" frames for the owner's France 98 supporters.

The pack is 20 base figures recoloured for 32 nations (same silhouettes pixel for pixel). Each of the 10 standing figures
is animated once, in one nation's colours (BASE), by PixelLab from its pixelized idle (Tools/coupe/fans2.py idle):
a 3-frame cheer and a 3-frame "no!" - the same poses as v0.9's fans (Tools/pixellab/produce_fans.py). Tools/coupe/fans2.py
sheets moves them into every nation's colours.

  python -I Tools/pixellab/produce_fans2.py --spend 4

Output: ArtWork/raw_fans2/<BASE>/S<nn>/<job>/t<take>/<pose>.png (96 px canvas; the 64 x 80 cell pasted at 16, 8)."""
import argparse, json, os, sys, threading, time
from concurrent.futures import ThreadPoolExecutor, as_completed
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path[:0] = [HERE]
import plclient, poses
from PIL import Image
from produce_fans import P as P9, JOBS
# take 0 with v0.9's hands-on-head angles drew the forearms crossed in an X over the head on these taller figures; take 1
# puts the elbows out wider
P = dict(P9)
P_T1 = {"fan_head": dict(lean=-4, r_sh=100, r_shabd=100, r_el=120, l_sh=100, l_shabd=100, l_el=120, head=-10),
        "fan_bow": dict(lean=20, r_sh=110, r_shabd=90, r_el=130, l_sh=110, l_shabd=90, l_el=130, head=25)}

BASE = "TUN"
IDLE = os.path.join(ROOT, "ArtWork", "fans2", "idle")
RAW = os.path.join(ROOT, "ArtWork", "raw_fans2")
DESC = "pixel art football supporter standing in the stands, front view, same clothes, face and colours as the reference"
lock = threading.Lock(); state = {"start": 0.0, "spend": 4.0, "stop": False}

def say(*a):
    with lock: print(time.strftime("%H:%M:%S"), *a, flush=True)

def budget_ok():
    if state["stop"]: return False
    if state["start"] - plclient.balance()["credits"]["usd"] >= state["spend"]:
        state["stop"] = True; say("SPEND CAP reached"); return False
    return True

def idle(base, k):
    cell = Image.open(os.path.join(IDLE, base, f"standing_{k:02d}.png")).convert("RGBA")
    cv = Image.new("RGBA", (96, 96), (0, 0, 0, 0)); cv.paste(cell, (16, 8), cell)
    return cv

def job(base, k, take, name, batch, action):
    d = os.path.join(RAW, base, f"S{k:02d}"); td = os.path.join(d, name, f"t{take}"); os.makedirs(td, exist_ok=True)
    if all(os.path.exists(os.path.join(td, f"{n}.png")) for n in batch): return "skip"
    if not budget_ok(): return "budget"
    im = idle(base, k)
    kpf = os.path.join(d, "_rest.json")
    if os.path.exists(kpf): rest = json.load(open(kpf))
    else:
        rest = plclient.estimate_skeleton(im)["keypoints"]
        for kp in rest: kp["z_index"] = int(round(kp.get("z_index", 0)))
        json.dump(rest, open(kpf, "w"))
    kps = [poses.keypoints_for(P_T1[n] if take >= 1 and n in P_T1 else P[n], "south", rest) for n in batch]
    imgs, _ = plclient.pose_frames(im, rest, kps, DESC, action, "south", seed=1000 * take + 17, tag=f"fans2/{base}-S{k:02d}-{name}-t{take}")
    for n, x in zip(batch, imgs): x.save(os.path.join(td, f"{n}.png"))
    return "ok"

NO_TEXT = ("football supporter standing in the stands, front view, reacts to a missed chance in disbelief: lifts both hands "
           "and puts them on top of his head, elbows pointing out wide to the sides, then holds them there, disappointed. "
           "Same person, clothes and colours; feet stay planted")

def job_text(base, k, take):
    """take 2+: the "no!" by animate-with-text (the skeleton crossed the forearms); 4 frames, 1..3 kept"""
    td = os.path.join(RAW, base, f"S{k:02d}", "notext", f"t{take}"); os.makedirs(td, exist_ok=True)
    if os.path.exists(os.path.join(td, "f3.png")): return "skip"
    if not budget_ok(): return "budget"
    body = {"first_frame": plclient.b64img(idle(base, k)), "action": NO_TEXT, "frame_count": 4, "seed": 900 + 31 * take + k, "no_background": True}
    r = plclient.run_job("/animate-with-text-v3", body, tag=f"fans2/{base}-S{k:02d}-notext-t{take}")
    for i, y in enumerate(r["images"]): plclient.to_img(y).save(os.path.join(td, f"f{i}.png"))
    return "ok"

def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--base", default=BASE); ap.add_argument("--takes", type=int, default=1); ap.add_argument("--first-take", type=int, default=0)
    ap.add_argument("--spend", type=float, default=4.0); ap.add_argument("--figs", nargs="*", type=int, default=list(range(1, 11))); ap.add_argument("--only", nargs="*", default=None)
    a = ap.parse_args()
    state["start"] = plclient.balance()["credits"]["usd"]; state["spend"] = a.spend
    say(f"balance ${state['start']:.2f}")
    tasks = [(a.base, k, t, n, b, act) for k in a.figs for t in range(a.first_take, a.first_take + a.takes) for n, b, act in JOBS if not a.only or n in a.only]
    if a.only == ["notext"]: tasks = [(a.base, k, t, "notext", None, None) for k in a.figs for t in range(a.first_take, a.first_take + a.takes)]
    with ThreadPoolExecutor(5) as ex:
        fut = {ex.submit(job_text, t[0], t[1], t[2]) if t[3] == "notext" else ex.submit(job, *t): t for t in tasks}
        for x in as_completed(fut):
            t = fut[x]
            try: say(f"S{t[1]:02d}", t[3], f"t{t[2]}", x.result())
            except Exception as e: say(f"S{t[1]:02d}", t[3], "FAILED", str(e)[:200])
    say(f"done: spent ${state['start'] - plclient.balance()['credits']['usd']:.2f}")

if __name__ == "__main__":
    main()
