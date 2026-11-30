"""Builds the approval gallery for the character-1 takes (ArtWork/c1_candidates) at ArtWork/c1_gallery:
index.html (from c1_gallery_tpl.html), data.json (actions, takes, frame counts, timing) and one sprite sheet per action
(sheets/<action>.png: a row per take, a column per frame, palette PNG to keep the publish small).
  python Tools/pixellab/c1_gallery.py"""
import os, sys, json, glob
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
from c1_candidates import SPEC, OUT as SRC, ROOT
import plclient as pl

def clean(im, keeper):
    """drop a detached drawn ball (any island under 400 px) and, on the outfielder (no green in his kit), grass patches"""
    if not keeper:
        px = im.load()
        for y in range(im.height):
            for x in range(im.width):
                r, g, b, a = px[x, y]
                if a and g > r + 25 and g > b + 15: px[x, y] = (0, 0, 0, 0)
    return pl.lone(im, max_px=400)


DST = os.path.join(ROOT, "ArtWork", "c1_gallery")
TPL = os.path.join(os.path.dirname(__file__), "c1_gallery_tpl.html")
LABEL = {"idle": "Idle", "walk": "Walk", "run": "Run", "sprint": "Sprint", "turn": "Turn", "stop": "Stop", "dribble": "Dribble",
         "pass": "Pass", "cross": "Cross / long ball", "shot": "Power shot", "finesse": "Curled shot", "volley": "Volley",
         "bicycle": "Bicycle kick", "header": "Header", "dive_header": "Diving header", "chest": "Chest control", "toe_poke": "Toe-poke",
         "tackle": "Standing tackle", "slide": "Slide tackle", "jockey": "Jockey", "shield": "Shield", "throwin": "Throw-in",
         "celebrate": "Celebration", "fall": "Fouled / fall", "tired": "Tired", "gk_ready": "Keeper ready", "gk_shuffle": "Keeper shuffle",
         "gk_backpedal": "Keeper back-pedal", "gk_catch": "Chest catch", "gk_scoop": "Low scoop", "gk_high": "High catch",
         "gk_tip": "Fingertip dive", "gk_punch": "Two-fist punch", "gk_punch1": "One-fist punch", "gk_parry": "Reflex parry",
         "gk_spread": "1v1 spread block", "gk_dive_low": "Low dive", "gk_cradle": "Ground cradle", "gk_throw": "Overarm throw",
         "gk_roll": "Underarm roll", "gk_punt": "Punt", "gk_shout": "Organising", "gk_celebrate": "Keeper celebration",
         "gk_conceded": "Conceded", "gk_goalkick": "Goal kick"}

def build():
    os.makedirs(os.path.join(DST, "sheets"), exist_ok=True)
    data = []; total = 0
    for a in SPEC:
        takes = sorted(d for d in glob.glob(os.path.join(SRC, a, "[0-9][0-9]")) if os.path.exists(os.path.join(d, "meta.json")))
        if not takes: continue
        metas = [json.load(open(os.path.join(d, "meta.json"))) for d in takes]
        cell = SPEC[a][4]; cols = max(m["frames"] for m in metas)
        sheet = Image.new("RGBA", (cols * cell, len(takes) * cell), (0, 0, 0, 0))
        for r, d in enumerate(takes):
            for k in range(metas[r]["frames"]):
                im = clean(Image.open(os.path.join(d, "f%02d.png" % k)).convert("RGBA"), SPEC[a][0] == "K")
                if im.size != (cell, cell): im = im.resize((cell, cell), Image.NEAREST)
                sheet.paste(im, (k * cell, r * cell))
        a_ = sheet.getchannel("A").point(lambda v: 255 if v > 100 else 0)
        rgb = Image.new("RGB", sheet.size, (255, 0, 255)); rgb.paste(sheet, mask=a_)
        pal = rgb.quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        p = pal.convert("RGBA"); p.putalpha(a_)    # 255 colours + hard alpha: small file, crisp pixel edges
        p.save(os.path.join(DST, "sheets", a + ".png"), optimize=True)
        data.append({"a": a, "label": LABEL.get(a, a), "keeper": SPEC[a][0] == "K", "cell": cell, "dt": SPEC[a][6], "loop": SPEC[a][2],
                     "takes": [{"n": int(os.path.basename(d)), "f": m["frames"]} for d, m in zip(takes, metas)]})
        total += len(takes)
    json.dump(data, open(os.path.join(DST, "data.json"), "w"))
    html = open(TPL, encoding="utf-8").read().replace("%%N%%", str(total)).replace("%%ACTIONS%%", str(len(data)))
    open(os.path.join(DST, "index.html"), "w", encoding="utf-8").write(html)
    size = sum(os.path.getsize(f) for f in glob.glob(os.path.join(DST, "sheets", "*.png")))
    print(total, "takes in", len(data), "actions, sheets", round(size / 1e6, 1), "MB")

if __name__ == "__main__": build()
