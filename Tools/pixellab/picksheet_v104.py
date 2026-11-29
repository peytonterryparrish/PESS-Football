"""v0.10.4: one row per inpaint job of fix_v104.py: the source frame, then each seed's result, cropped round the box
(grown 10 px) and scaled 8x on grass, the box outlined in yellow in the source cell.
  python Tools/pixellab/picksheet_v104.py jobs.json out.png [--seeds=31,47,63] [--name=c08]"""
import os, sys, json
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(__file__))
import fix_v104 as F
GRASS = (62, 122, 52, 255)

def main():
    a = [x for x in sys.argv[1:] if not x.startswith("--")]
    seeds = next(([int(v) for v in x[8:].split(",")] for x in sys.argv if x.startswith("--seeds=")), [31, 47, 63])
    only = next((x[7:] for x in sys.argv if x.startswith("--name=")), None)
    jobs = [j for j in json.load(open(a[0])) if not only or j["name"] == only]
    s, g = 8, 10; cells = []
    for j in jobs:
        src = j.get("src_file") or os.path.join(j["src"], "f%02d.png" % j["f"])
        ims = [Image.open(os.path.join(F.ROOT, src)).convert("RGBA")]
        ims += [Image.open(F.fname(j["name"], j["f"], sd)).convert("RGBA") if os.path.exists(F.fname(j["name"], j["f"], sd)) else None for sd in seeds]
        b = j["box"]; W, H = ims[0].size
        cb = (max(0, b[0] - g), max(0, b[1] - g), min(W, b[2] + g), min(H, b[3] + g)); cells.append((j, ims, cb))
    cw = max((c[2][2] - c[2][0]) for c in cells) * s; ch = max((c[2][3] - c[2][1]) for c in cells) * s
    sh = Image.new("RGB", (90 + (len(seeds) + 1) * (cw + 4), len(cells) * (ch + 16)), (30, 30, 30)); dr = ImageDraw.Draw(sh)
    for r, (j, ims, cb) in enumerate(cells):
        y = r * (ch + 16); dr.text((2, y + 20), f"{j['name']} f{j['f']:02d}", fill=(255, 255, 0))
        for c, im in enumerate(ims):
            x = 90 + c * (cw + 4); dr.text((x, y + 2), "src" if c == 0 else f"s{seeds[c - 1]}", fill=(255, 255, 255))
            if im is None: continue
            gg = Image.new("RGBA", im.size, GRASS); gg.alpha_composite(im)
            sh.paste(gg.crop(cb).resize(((cb[2] - cb[0]) * s, (cb[3] - cb[1]) * s), Image.NEAREST), (x, y + 14))
            if c == 0:
                b = j["box"]; dr.rectangle([x + (b[0] - cb[0]) * s, y + 14 + (b[1] - cb[1]) * s, x + (b[2] - cb[0]) * s - 1, y + 14 + (b[3] - cb[1]) * s - 1], outline=(255, 255, 0))
    sh.save(a[1]); print(a[1])

main()
