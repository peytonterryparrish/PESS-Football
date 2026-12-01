"""Round-2 approval gallery (motion-driven takes in ArtWork/c1_round2) at ArtWork/c1_gallery2, same page as round 1.
  python Tools/pixellab/c1_gallery2.py"""
import os, sys, json, glob
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
from c1_motion import ACTIONS, OUT as SRC, ROOT
from c1_gallery import clean as clean1
import debake_ball

def clean(im, keeper):
    if not keeper: im = debake_ball.clean(im, blobs=True)[0]    # most drawn balls next to a boot
    return clean1(im, keeper)

DST = os.path.join(ROOT, "ArtWork", "c1_gallery2")
TPL = os.path.join(os.path.dirname(__file__), "c1_gallery_tpl.html")
LABEL = {"run": "Run", "sprint": "Sprint", "jog": "Jog", "burst": "Burst from standing", "backpedal": "Back-pedal",
         "dribble": "Dribble (flair)", "dribble_speed": "Dribble at speed", "skill_stepover": "Step-over", "skill_feint": "Body feint",
         "skill_flipflap": "Flip-flap", "skill_dragback": "Drag-back", "skill_cut": "Fake kick and cut", "pass": "Pass, inside foot (moving)",
         "pass_standing": "Pass, inside foot (standing)", "cross": "Cross", "long_pass": "Long pass", "gk_high": "High catch",
         "gk_set": "Keeper set", "gk_dive_catch": "Diving catch", "gk_tip_over": "Tip over the bar"}

def build():
    os.makedirs(os.path.join(DST, "sheets"), exist_ok=True)
    data = []; total = 0
    for a, (who, _, loop, dt, cell, _x) in ACTIONS.items():
        takes = sorted(d for d in glob.glob(os.path.join(SRC, a, "[0-9][0-9]")) if os.path.exists(os.path.join(d, "meta.json")))
        if not takes: continue
        metas = [json.load(open(os.path.join(d, "meta.json"))) for d in takes]
        cols = max(m["frames"] for m in metas)
        sheet = Image.new("RGBA", (cols * cell, len(takes) * cell), (0, 0, 0, 0))
        for r, d in enumerate(takes):
            for k in range(metas[r]["frames"]):
                im = clean(Image.open(os.path.join(d, "f%02d.png" % k)).convert("RGBA"), who == "K")
                if im.size != (cell, cell): im = im.resize((cell, cell), Image.NEAREST)
                sheet.paste(im, (k * cell, r * cell))
        a_ = sheet.getchannel("A").point(lambda v: 255 if v > 100 else 0)
        rgb = Image.new("RGB", sheet.size, (255, 0, 255)); rgb.paste(sheet, mask=a_)
        p = rgb.quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).convert("RGBA"); p.putalpha(a_)
        p.save(os.path.join(DST, "sheets", a + ".png"), optimize=True)
        data.append({"a": a, "label": LABEL.get(a, a), "keeper": who == "K", "cell": cell, "dt": dt, "loop": loop,
                     "takes": [{"n": int(os.path.basename(d)), "f": m["frames"]} for d, m in zip(takes, metas)]})
        total += len(takes)
    json.dump(data, open(os.path.join(DST, "data.json"), "w"))
    html = open(TPL, encoding="utf-8").read().replace("%%N%%", str(total)).replace("%%ACTIONS%%", str(len(data)))
    html = html.replace("<title>Superstar 96 Animation Casting</title>", "<title>Superstar 96 Casting Round 2</title>")
    html = html.replace("Each one starts from your own pose for that action and plays at game speed.",
        "Round 2 follows your notes: every take is driven by real body mechanics (a full run cycle with flight, knee drive and arm "
        "pump; low samba dribbling with hip sway; inside-of-the-foot passes; an angled run-up cross with the arm flung wide and the "
        "leg wrapping across; a one-knee-up high catch), with new skills and keeper actions. Your round 1 Bests are kept.")
    open(os.path.join(DST, "index.html"), "w", encoding="utf-8").write(html)
    size = sum(os.path.getsize(f) for f in glob.glob(os.path.join(DST, "sheets", "*.png")))
    print(total, "takes in", len(data), "actions, sheets", round(size / 1e6, 1), "MB")

if __name__ == "__main__": build()
