"""v0.10.2 approval round: feet-first slide tackles. The owner rejected every slide2 take: PixelLab read "tackle" as a
head-first dive. So the word is never used, and half the takes are keyframed: a still of the slide pose (sitting low on
one hip, both legs out in front, leading foot first) is generated from his own frame, then the take is animated from
his run frame into that pose, so the motion has to end feet-first.
  python Tools/pixellab/slide3.py keys      # slide-pose stills -> ArtWork/anim_candidates/_slide3_keys/
  python Tools/pixellab/slide3.py takes     # 26 takes -> ArtWork/anim_candidates/slide3/NN/"""
import os, sys, json, glob, concurrent.futures as cf
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
import plclient as pl
from anim_candidates import WHO, clean, first_frame, OUT, FIGX

KEYS = os.path.join(OUT, "_slide3_keys")
POSE = ("a footballer doing a feet-first sliding challenge, seen exactly from the side, facing and sliding to the right: "
        "he sits low on the grass on his left hip and bottom, torso leaning back at 45 degrees, his right leg stretched "
        "straight out in front of him toward the right at ankle height leading with the boot sole, his left leg bent under "
        "him, his left hand down on the grass behind him, right arm out for balance. Like a baseball player sliding feet "
        "first into a base. His head is up and visible. No ball, no shadow, no background")
MOTION = ("seen from the side, he runs to the right, then sits down and slides FEET FIRST along the grass to the right like a "
          "baseball player sliding into a base: his boots lead the way out in front, right leg straight, left leg bent under "
          "him, he leans back on his left hip with his left hand trailing on the grass. His head and chest stay behind his "
          "feet the whole time; he never dives forward and never goes head first or onto his belly")
VAR = ["long fast skid on the hip", "low and late, leg fully stretched", "short sharp slide, arm out for balance", "smooth and controlled",
       "aggressive, studs of the lead boot showing", "classic 1990s slide, then he stays low", "both legs out together", "skids a long way on the wet grass",
       "quick drop into the slide", "upright torso, leaning back on one hand", "slides across the ground, dust flying", "neat and compact", "strong and committed"]
RULES = "Keep his exact look, colours, size and pixel style. His head stays clearly visible in every frame. No ball, no shadow."
CANVAS = 160

def keys():
    ref = Image.open(os.path.join(os.path.dirname(OUT), "raw_base_n", "N01", "rot_east.png")).convert("RGBA")
    os.makedirs(KEYS, exist_ok=True)
    def one(seed):
        body = {"description": POSE, "image_size": {"width": 128, "height": 128}, "seed": seed, "no_background": True,
                "reference_images": [{"image": pl.b64img(ref), "size": {"width": 96, "height": 96},
                                      "usage_description": "the player to draw: same face, hair, body, proportions, kit colours and pixel shading"}],
                "style_image": {"image": pl.b64img(ref), "size": {"width": 96, "height": 96}},
                "style_options": {"color_palette": True, "outline": True, "detail": True, "shading": True}}
        r = pl.run_job("/generate-image-v2", body, tag=f"slide3_key_{seed}")
        out = []
        for k, x in enumerate(r["images"]):
            im = pl.lone(pl.to_img(x)); im.save(os.path.join(KEYS, f"s{seed}_{k}.png")); out.append(im)
        return seed, len(out)
    with cf.ThreadPoolExecutor(6) as ex:
        for f in cf.as_completed([ex.submit(one, s) for s in (101, 202, 303, 404, 505, 606)]): print(*f.result(), flush=True)

def key_score(im):
    """a feet-first slide still is wide and low, with more of the body to the right (the feet) than the left"""
    bb = im.getbbox()
    if not bb: return -9
    w, h = bb[2] - bb[0], bb[3] - bb[1]
    return w / max(1, h)

def to_canvas(im, h_target):
    """the key pose scaled to the run figure's scale (the head size matches when the slide is ~0.62 of his height) on
    the take canvas, feet on the same ground line"""
    bb = im.getbbox(); fig = im.crop(bb)
    s = h_target * 0.62 / fig.height
    fig = fig.resize((max(1, round(fig.width * s)), max(1, round(fig.height * s))), Image.NEAREST)
    cv = Image.new("RGBA", (CANVAS, 128), (0, 0, 0, 0))
    cx = int(CANVAS * 0.62); cv.paste(fig, (cx - fig.width // 2, 128 - 10 - fig.height), fig); return cv

def takes():
    ks = sorted(glob.glob(os.path.join(KEYS, "s*.png")), key=lambda f: -key_score(Image.open(f).convert("RGBA")))
    BAD = {"s303_2.png"}   # off-model (dark kit, outlined)
    good = [f for f in ks if key_score(Image.open(f).convert("RGBA")) >= 1.25 and os.path.basename(f) not in BAD][:10]
    print("key poses used:", [os.path.basename(f) for f in good], flush=True)
    FIGX["slide3"] = 0.25
    ff = first_frame("N01", "east/run_contactR", CANVAS, "slide3")
    h_run = ff.getbbox()[3] - ff.getbbox()[1]
    jobs = []
    for i in range(26):
        v = VAR[i % len(VAR)]
        key = good[i % len(good)] if (i % 3 != 2 and good) else None
        jobs.append((i, v, key, 1300 + 17 * i))
    def one(i, v, key, seed):
        d = os.path.join(OUT, "slide3", "%02d" % i)
        if os.path.exists(os.path.join(d, "meta.json")): return i, "kept"
        text = f"{WHO['N01']}: {MOTION}, {v}. {RULES}"
        body = {"first_frame": pl.b64img(ff), "action": text[:1000], "frame_count": 10 if key else 12, "seed": seed, "no_background": True}
        if key: body["last_frame"] = pl.b64img(to_canvas(Image.open(key).convert("RGBA"), h_run))
        r = pl.run_job("/animate-with-text-v3", body, tag=f"cand_slide3_{i:02d}")
        ims = [clean(pl.to_img(x), "N01") for x in r["images"]]
        os.makedirs(d, exist_ok=True)
        for k, im in enumerate(ims): im.save(os.path.join(d, "f%02d.png" % k))
        json.dump({"action": "slide3", "body": "N01", "first": "east/run_contactR", "loop": False, "frames": len(ims), "dt": 0.07,
                   "prompt": text, "seed": seed, "key": os.path.basename(key) if key else None}, open(os.path.join(d, "meta.json"), "w"), indent=1)
        return i, len(ims), "keyed" if key else "text"
    with cf.ThreadPoolExecutor(6) as ex:
        for f in cf.as_completed([ex.submit(one, *j) for j in jobs]):
            try: print(*f.result(), flush=True)
            except Exception as e: print("FAILED", str(e)[:300], flush=True)

if __name__ == "__main__":
    {"keys": keys, "takes": takes}[sys.argv[1]]()
