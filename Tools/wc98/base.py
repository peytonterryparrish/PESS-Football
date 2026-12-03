"""Match-scale base figures for one nation: the owner's front-facing sprite scaled to 128 px tall on a 256 canvas, posed into
a neutral stance, then turned to 8 directions.  python Tools/wc98/base.py france"""
import os, sys, json
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "Tools", "pixellab"))
from PIL import Image
import plclient as pl, c1_motion3 as m3
OUT = os.path.join(ROOT, "ArtWork", "wc98", "base")
DESC = {"france": {"player": "athletic man with brown curly mullet hair, blue polo jersey with a white collar and one red chest stripe, white shorts, long red socks, black shoes, empty hands",
                   "keeper": "athletic man with brown curly mullet hair, yellow long-sleeved jersey with blue and black zigzag sides, black shorts, long yellow socks, black shoes, empty white gloves"}}
T = dict(r_shabd=90, l_shabd=90, r_el=0, l_el=0, r_abd=7, l_abd=7)
def small(nation, role, h=128, c=256):
    im = Image.open(os.path.join(ROOT, "ArtSource", "WC98", "nations", nation, role + ".png")).convert("RGBA")
    im = im.crop(im.getbbox()); s = h / im.height
    p = im.convert("RGBa").resize((round(im.width * s), h), Image.LANCZOS).convert("RGBA")
    a = p.getchannel("A").point(lambda v: 255 if v > 110 else 0)
    q = p.convert("RGB").quantize(64, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).convert("RGBA"); q.putalpha(a)
    cv = Image.new("RGBA", (c, c), (0, 0, 0, 0)); cv.paste(q, ((c - q.width) // 2, c - h - 40), q); return cv
def main(nation):
    for role in ("player", "keeper"):
        d = os.path.join(OUT, nation, role); os.makedirs(d, exist_ok=True)
        st = small(nation, role); st.save(d + "/t.png")
        if not os.path.exists(d + "/t_kps.json"): json.dump(pl.estimate_skeleton(st)["keypoints"], open(d + "/t_kps.json", "w"))
        rest = json.load(open(d + "/t_kps.json"))
        pose = dict(r_shabd=14, l_shabd=14, r_el=22, l_el=22, r_abd=5, l_abd=5, r_knee=4, l_knee=4)
        first, kps, _ = m3.to_kps(rest, T, [pose] * 3, "south")
        if not os.path.exists(d + "/south.png"):
            ims, _ = pl.pose_frames(st, first, kps, DESC[nation][role], "stands relaxed facing the viewer, arms by his sides, hands empty", "south", seed=98, tag="wc98_stand_" + role)
            for k, im in enumerate(ims): im.save(d + "/stand%d.png" % k)
            ims[1].save(d + "/south.png")
        if not os.path.exists(d + "/east.png"):
            for n, im in zip(pl.DIRS8, pl.rotations8(Image.open(d + "/south.png"), DESC[nation][role], seed=98, tag="wc98_rot_" + role)): im.save(d + "/rot_%s.png" % n)
            for n in pl.DIRS8: Image.open(d + "/rot_%s.png" % n).save(d + "/%s.png" % n)
if __name__ == "__main__": main(sys.argv[1])
