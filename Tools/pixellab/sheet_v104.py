"""v0.10.4 contact sheet: rows of frame folders (all frames, or up to --max), each row led by the body's south idle f00 (keeper: gk_ready f00),
the east frame of the same anim (middle frame) and the direction's base rotation, 3x on grass (style_v103b.cell).
  python Tools/pixellab/sheet_v104.py out.png body anim dir label=folder [label=folder ...] [--max=9] [--zoom=box]"""
import os, sys, glob
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(__file__))
import style_v103b as S

def frames(p): return [Image.open(f).convert("RGBA") for f in sorted(glob.glob(os.path.join(p, "f*.png")))]

def build(out, body, anim, d, rows, maxf=9):
    si = (frames(os.path.join(S.RAW12, body, "south", "idle")) or frames(os.path.join(S.RAW12, body, "south", "gk_ready")))[:1]
    ea = frames(os.path.join(S.RAW12, body, "east", anim)); ea = [ea[len(ea) // 2]] if ea else []
    refs = si + ea + [S.ref(body, d)]
    data = []
    for lab, p in rows:
        fr = frames(p)
        if len(fr) > maxf: fr = [fr[round(i * (len(fr) - 1) / (maxf - 1))] for i in range(maxf)]
        data.append((lab, refs + fr))
    cw, ch = 240, 252; ncol = max(len(x[1]) for x in data)
    sh = Image.new("RGBA", (60 + ncol * (cw + 4), 20 + len(data) * (ch + 4)), (30, 30, 30, 255)); dr = ImageDraw.Draw(sh)
    dr.text((4, 4), f"{body} {anim} {d}  (cols 0-2 = south idle, east {anim} mid, base rot12_{d})", fill=(255, 255, 255, 255))
    for r, (lab, ims) in enumerate(data):
        y = 20 + r * (ch + 4)
        for li in range(0, len(lab), 9): dr.text((2, y + 4 + 12 * (li // 9)), lab[li:li + 9], fill=(255, 255, 0, 255))
        for c, im in enumerate(ims):
            sh.paste(S.cell(im), (60 + c * (cw + 4), y))
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True); sh.convert("RGB").save(out); return out

if __name__ == "__main__":
    a = [x for x in sys.argv[1:] if not x.startswith("--")]
    mx = next((int(x[6:]) for x in sys.argv if x.startswith("--max=")), 9)
    rows = [tuple(x.split("=", 1)) for x in a[4:]]
    print(build(a[0], a[1], a[2], a[3], rows, mx))
