"""v0.10.2 approval round: slide tackles drawn from an authored skeleton (the owner: "none of them look like proper soccer
player sliding tackles with their primary foot in front of them"). Text prompts and generated key stills both gave a man
sitting with his leg kicked up in the air. Here every frame's joints are laid out by hand (Tools/pixellab/poses.py forward
kinematics) and PixelLab only paints the player onto them (/animate-with-skeleton-v3):

  run in -> plant -> drop onto the left hip -> SLIDE: hip on the grass, torso leaning back, the lead (right) leg dead
  straight and flat along the ground out in front, boot first, the trailing leg folded under him, left hand down
  behind, right arm up for balance -> skid -> stop.

Variations change the lean, how flat the lead leg is, the trailing leg and the arms; seeds vary the painting.
  python Tools/pixellab/slide4.py sticks          # stick-figure check sheet (no PixelLab spend)
  python Tools/pixellab/slide4.py takes [--n=24]  # ArtWork/anim_candidates/slide4/NN/"""
import os, sys, json, copy, concurrent.futures as cf
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(__file__))
import plclient as pl, poses
from anim_candidates import clean

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "ArtWork", "anim_candidates", "slide4")
RAW = os.path.join(ROOT, "ArtWork", "raw_base_n", "N01")
F = dict(air=0.001)   # re-ground on the lowest joint

def seq(v):
    """the slide as 12 poses; v = variation dict"""
    lean, flat, tuck, arm = v["lean"], v["flat"], v["tuck"], v["arm"]
    run1 = dict(lean=14, r_hip=45, r_knee=12, l_hip=-35, l_knee=85, r_sh=-50, r_el=90, l_sh=55, l_el=90)
    run2 = dict(lean=12, drop=0.06, r_hip=-20, r_knee=30, l_hip=40, l_knee=80, r_sh=40, r_el=90, l_sh=-40, l_el=90)
    plant = dict(lean=4, drop=0.12, l_hip=25, l_knee=35, r_hip=-25, r_knee=60, r_sh=20, r_el=60, l_sh=-20, l_el=60)
    # dropping: the lead leg swings forward and low, the standing leg folds under him
    drop1 = dict(lean=-10, drop=0.34, r_hip=58, r_knee=10, l_hip=20, l_knee=95, r_sh=25, r_shabd=40, l_sh=-35, l_shabd=30, **F)
    drop2 = dict(lean=-lean * 0.6, drop=0.62, r_hip=flat - 12, r_knee=4, l_hip=60, l_knee=140, l_abd=tuck * 0.6, r_sh=arm * 0.7, r_shabd=50,
                 l_sh=-55, l_shabd=25, l_el=10, head=lean * 0.3, **F)
    # on the ground (stick-checked: hip 5 cm off the grass, the lead boot 2 cm): lead leg straight and flat out in front,
    # boot first; the trailing leg folded flat under him; leaning back on the left hand, right arm up for balance
    slide = dict(lean=-lean, drop=0.80, r_hip=flat, r_knee=0, l_hip=88, l_knee=168, l_abd=tuck, r_sh=arm, r_shabd=55, r_el=20,
                 l_sh=-40, l_shabd=20, l_el=5, head=lean * 0.5, **F)
    skid = dict(slide, r_sh=arm - 15, l_sh=-42, head=lean * 0.45)
    stop1 = dict(slide, lean=-lean * 0.85, r_knee=8, r_sh=arm - 25)
    stop2 = dict(slide, lean=-lean * 0.7, r_hip=flat - 6, r_knee=20, l_knee=160, r_sh=arm - 35, l_sh=-30)
    return [run1, run2, plant, drop1, drop2, slide, slide, skid, skid, skid, stop1, stop2]

VARS = [dict(lean=40, flat=88, tuck=45, arm=60), dict(lean=48, flat=88, tuck=40, arm=75), dict(lean=36, flat=86, tuck=30, arm=45),
        dict(lean=44, flat=90, tuck=45, arm=85), dict(lean=42, flat=87, tuck=35, arm=55), dict(lean=50, flat=90, tuck=45, arm=35)]
DESC = ("retro 16-bit footballer, blue shirt, green shorts, red socks, black boots, sliding feet first along the "
        "grass: sliding on his hip with his leading leg straight out in front along the ground, boot first. Empty grass: no ball anywhere")

def stick(p, dirn="east", s=90):
    J = poses.body_roll(poses.fk(p), p)
    im = Image.new("RGB", (120, 110), (60, 120, 60)); d = ImageDraw.Draw(im)
    pt = lambda k: (60 + poses.project(J[k], dirn)[0] * s * 0.7, 100 + poses.project(J[k], dirn)[1] * s * 0.7)
    for a, b, c in [("RIGHT HIP", "RIGHT KNEE", "red"), ("RIGHT KNEE", "RIGHT LEG", "red"), ("LEFT HIP", "LEFT KNEE", "orange"),
                    ("LEFT KNEE", "LEFT LEG", "orange"), ("RIGHT HIP", "NECK", "blue"), ("LEFT HIP", "NECK", "blue"),
                    ("NECK", "RIGHT SHOULDER", "white"), ("RIGHT SHOULDER", "RIGHT ELBOW", "white"), ("RIGHT ELBOW", "RIGHT ARM", "white"),
                    ("NECK", "LEFT SHOULDER", "grey"), ("LEFT SHOULDER", "LEFT ELBOW", "grey"), ("LEFT ELBOW", "LEFT ARM", "grey")]:
        d.line([pt(a), pt(b)], fill=c, width=2)
    x, y = pt("NOSE"); d.ellipse([x - 5, y - 5, x + 5, y + 5], outline="yellow"); d.line([(0, 100), (120, 100)], fill=(30, 70, 30))
    return im

def sticks():
    rows = [seq(v) for v in VARS]
    sh = Image.new("RGB", (12 * 120, len(rows) * 110))
    for r, row in enumerate(rows):
        for c, p in enumerate(row): sh.paste(stick(p), (c * 120, r * 110))
    out = os.path.join(os.environ.get("PF_SCRATCH", OUT), "slide4_sticks.png"); os.makedirs(os.path.dirname(out), exist_ok=True)
    sh.save(out); print(out)

def takes(n):
    idle = Image.open(os.path.join(RAW, "rot_east.png")).convert("RGBA")
    rest = json.load(open(os.path.join(RAW, "east", "_rest.json")))
    def one(i):
        d = os.path.join(OUT, "%02d" % i)
        if os.path.exists(os.path.join(d, "meta.json")): return i, "kept"
        v = VARS[i % len(VARS)]; ps = seq(v)
        kps = [poses.keypoints_for(p, "east", rest) for p in ps]
        ims, _ = pl.pose_frames(idle, rest, kps, DESC, "sliding feet first on the grass", "east", seed=4100 + 37 * i, tag=f"cand_slide4_{i:02d}")
        ims = [clean(im, "N01") for im in ims]   # a ball PixelLab painted at the boot anyway
        os.makedirs(d, exist_ok=True)
        for k, im in enumerate(ims): im.save(os.path.join(d, "f%02d.png" % k))
        json.dump({"action": "slide4", "body": "N01", "first": "rot_east", "loop": False, "frames": len(ims), "dt": 0.07,
                   "prompt": DESC, "seed": 4100 + 37 * i, "var": v}, open(os.path.join(d, "meta.json"), "w"), indent=1)
        return i, len(ims)
    with cf.ThreadPoolExecutor(6) as ex:
        for f in cf.as_completed([ex.submit(one, i) for i in range(n)]):
            try: print(*f.result(), flush=True)
            except Exception as e: print("FAILED", str(e)[:300], flush=True)

if __name__ == "__main__":
    if sys.argv[1] == "sticks": sticks()
    else: takes(next((int(a[4:]) for a in sys.argv if a.startswith("--n=")), 24))
