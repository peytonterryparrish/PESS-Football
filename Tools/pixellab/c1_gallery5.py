"""Round-5 approval gallery at ArtWork/c1_gallery5: the 10 takes per action that select4.py kept
(ArtWork/c1_round5/selection.json), numbered 00-09 in that order; selection.json maps the numbers back to the
source take folders, so picks/<action>_<NN> -> selection[action][NN].
  python Tools/pixellab/c1_gallery5.py"""
import os, sys, json
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
from c1_motion5 import ACTIONS, OUT as SRC, ROOT
from c1_gallery2 import LABEL as LABEL2
LABEL = dict(LABEL2, gk_punch="Punch clear (right knee up)", gk_one_hand_dive="One-hand dive",
             gk_one_hand_save="One-hand reflex stop", gk_getup="Getting up after a dive")

DST = os.path.join(ROOT, "ArtWork", "c1_gallery5")
TPL = os.path.join(os.path.dirname(__file__), "c1_gallery_tpl.html")

def build():
    sel = json.load(open(os.path.join(SRC, "selection.json")))
    os.makedirs(os.path.join(DST, "sheets"), exist_ok=True)
    data = []; total = 0
    for a, (who, *_r) in ACTIONS.items():
        takes = [os.path.join(SRC, a, t) for t in sel.get(a, [])]
        if not takes: continue
        metas = [json.load(open(os.path.join(d, "meta.json"))) for d in takes]
        cell = max(m["canvas"] for m in metas); cols = max(m["frames"] for m in metas)
        sheet = Image.new("RGBA", (cols * cell, len(takes) * cell), (0, 0, 0, 0))
        for r, (d, m) in enumerate(zip(takes, metas)):
            for k in range(m["frames"]):
                im = Image.open(os.path.join(d, "f%02d.png" % k)).convert("RGBA"); c = im.width
                sheet.alpha_composite(im, (k * cell + (cell - c) // 2, r * cell + (cell - c)))
        a_ = sheet.getchannel("A").point(lambda v: 255 if v > 100 else 0)
        rgb = Image.new("RGB", sheet.size, (255, 0, 255)); rgb.paste(sheet, mask=a_)
        p = rgb.quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).convert("RGBA"); p.putalpha(a_)
        p.save(os.path.join(DST, "sheets", a + ".png"), optimize=True)
        data.append({"a": a, "label": LABEL.get(a, a), "keeper": who == "K", "cell": cell, "dt": metas[0]["dt"], "loop": False,
                     "takes": [{"n": n, "f": m["frames"], "nm": m.get("name", "")} for n, m in enumerate(metas)]})
        total += len(takes)
    json.dump(data, open(os.path.join(DST, "data.json"), "w"))
    html = open(TPL, encoding="utf-8").read().replace("%%N%%", str(total)).replace("%%ACTIONS%%", str(len(data)))
    html = html.replace("<title>Superstar 96 Animation Casting</title>", "<title>Superstar 96 Casting Round 5</title>")
    html = html.replace("Each one starts from your own pose for that action and plays at game speed.",
        "Round 5 follows your round 4 notes. Punch: both arms come out straight in front of him first, then he springs "
        "off the left foot and drives his right knee up high to protect himself as the fists go through. New: dramatic "
        "one-hand dives (27 frames, big arching and scissor-leg flights, the near right hand or the top left hand "
        "reaching, the other arm tucked) and short one-hand reflex stops. Getting up is redone: each take is drawn "
        "backwards from the clean standing keeper down to the grass and then played in reverse, so the art holds up. "
        "More takes were made than are shown: these are the best 10 of each, checked for a drawn football, cut-off "
        "frames and broken pixels.")
    html = html.replace("<div><b>No ball drawn</b><span class=\"status\">The game draws its own ball, so takes are made without one.</span></div>",
        "<div><b>No ball drawn</b><span class=\"status\">Takes with a football drawn in them were thrown out; the game draws its own.</span></div>")
    html = html.replace('<div class="meta">', '${t.nm?`<div class="nm">${esc(t.nm)}</div>`:""}<div class="meta">')
    html = html.replace(".id{", ".nm{padding:6px 8px 0;font-size:.78rem;line-height:1.25;overflow-wrap:anywhere}\n.id{", 1)
    assert '${t.nm' in html and '.nm{' in html and "Round 5" in html
    open(os.path.join(DST, "index.html"), "w", encoding="utf-8").write(html)
    print(total, "takes in", len(data), "actions")

if __name__ == "__main__": build()
