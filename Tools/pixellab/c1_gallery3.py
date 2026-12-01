"""Round-3 approval gallery (10 distinct takes per action, ArtWork/c1_round3) at ArtWork/c1_gallery3, same page as rounds
1 and 2, with each take's style name under it. Frames were already cleaned at generation (specks only), so nothing
more is removed here: round 2's ball/blob pass was eating socks and shorts.
  python Tools/pixellab/c1_gallery3.py"""
import os, sys, json, glob
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
from c1_motion3 import ACTIONS, OUT as SRC, ROOT
from c1_gallery2 import LABEL

DST = os.path.join(ROOT, "ArtWork", "c1_gallery3")
TPL = os.path.join(os.path.dirname(__file__), "c1_gallery_tpl.html")

def build():
    os.makedirs(os.path.join(DST, "sheets"), exist_ok=True)
    data = []; total = 0
    for a, (who, *_r) in ACTIONS.items():
        takes = sorted(d for d in glob.glob(os.path.join(SRC, a, "[0-9][0-9]")) if os.path.exists(os.path.join(d, "meta.json")))
        if not takes: continue
        metas = [json.load(open(os.path.join(d, "meta.json"))) for d in takes]
        cell = max(m["canvas"] for m in metas)
        cols = max(m["frames"] for m in metas)
        sheet = Image.new("RGBA", (cols * cell, len(takes) * cell), (0, 0, 0, 0))
        for r, (d, m) in enumerate(zip(takes, metas)):
            for k in range(m["frames"]):
                im = Image.open(os.path.join(d, "f%02d.png" % k)).convert("RGBA")
                c = im.width
                # a 128 take on a 160 row: centre it horizontally, feet on the same line
                sheet.alpha_composite(im, (k * cell + (cell - c) // 2, r * cell + (cell - c)))
        a_ = sheet.getchannel("A").point(lambda v: 255 if v > 100 else 0)
        rgb = Image.new("RGB", sheet.size, (255, 0, 255)); rgb.paste(sheet, mask=a_)
        p = rgb.quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).convert("RGBA"); p.putalpha(a_)
        p.save(os.path.join(DST, "sheets", a + ".png"), optimize=True)
        data.append({"a": a, "label": LABEL.get(a, a), "keeper": who == "K", "cell": cell, "dt": metas[0]["dt"], "loop": metas[0]["loop"],
                     "takes": [{"n": int(os.path.basename(d)), "f": m["frames"], "nm": m.get("name", "")} for d, m in zip(takes, metas)]})
        total += len(takes)
    json.dump(data, open(os.path.join(DST, "data.json"), "w"))
    html = open(TPL, encoding="utf-8").read().replace("%%N%%", str(total)).replace("%%ACTIONS%%", str(len(data)))
    html = html.replace("<title>Superstar 96 Animation Casting</title>", "<title>Superstar 96 Casting Round 3</title>")
    html = html.replace("Each one starts from your own pose for that action and plays at game speed.",
        "Round 3 follows your notes: 10 takes per action, and each take is a different style of that action (its name is "
        "under it), not the same motion repeated. Every kick and touch is with the right foot. Runs and sprints are 12-frame "
        "cycles with shoulders, arms and head moving. Every frame fits inside its box, and the diving catches finish on the "
        "ground. Your round 1 and round 2 Bests are kept.")
    html = html.replace("<div><b>No ball drawn</b><span class=\"status\">The game draws its own ball, so takes are made without one.</span></div>",
        "<div><b>Ball at the boot</b><span class=\"status\">PixelLab sometimes paints a ball at the moment of contact. "
        "It is painted out by hand on the takes you mark Best; the game draws its own.</span></div>")
    html = html.replace('<div class="meta">', '${t.nm?`<div class="nm">${esc(t.nm)}</div>`:""}<div class="meta">')
    html = html.replace(".id{", ".nm{padding:6px 8px 0;font-size:.78rem;line-height:1.25;overflow-wrap:anywhere}\n.id{", 1)
    assert '${t.nm' in html and '.nm{' in html
    open(os.path.join(DST, "index.html"), "w", encoding="utf-8").write(html)
    size = sum(os.path.getsize(f) for f in glob.glob(os.path.join(DST, "sheets", "*.png")))
    print(total, "takes in", len(data), "actions, sheets", round(size / 1e6, 1), "MB")

if __name__ == "__main__": build()
