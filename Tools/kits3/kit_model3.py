"""v0.18 kitcards: the match man's kit alone, front and back (the NAME & KIT picker's model, kit_parts.model), cut from
today's player atlas together with its kits2 uv map, so a menu can draw any nation's strip on it exactly as the match does.

  python -I Tools/kits3/kit_model3.py   -> GameData/Sprites/W98A/kit_model3.png (RGBA), kit_model3_uv.png (RGB: U, V, garment*16+source)"""
import json, os
import numpy as np
from PIL import Image
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
W = os.path.join(ROOT, "GameData", "Sprites", "W98A")

def main():
    js = json.load(open(os.path.join(W, "player.json")))
    atlas = np.array(Image.open(os.path.join(W, "player.png")).convert("RGBA"))
    uv = np.array(Image.open(os.path.join(W, "player_uv.png")).convert("RGB"))
    out = []
    for d in ("south", "north"):
        k = next(k for k in ("%s/idle_00_f00" % d, "%s/walk_00_f00" % d) if k in js["frames"])
        x, y, fl, w, h = js["frames"][k][:5]
        a, u = atlas[y:y + h, x:x + w], uv[y:y + h, x:x + w]
        if fl > .5: a, u = a[:, ::-1], u[:, ::-1]
        out.append((a, u))
    H = max(a.shape[0] for a, _ in out) + 4; Wd = sum(a.shape[1] for a, _ in out) + 12
    img = np.zeros((H, Wd, 4), np.uint8); m = np.zeros((H, Wd, 3), np.uint8); x0 = 2
    for a, u in out:
        h, w = a.shape[:2]; img[H - 2 - h:H - 2, x0:x0 + w] = a; m[H - 2 - h:H - 2, x0:x0 + w] = u; x0 += w + 8
    Image.fromarray(img, "RGBA").save(os.path.join(W, "kit_model3.png"), optimize=True)
    Image.fromarray(m, "RGB").save(os.path.join(W, "kit_model3_uv.png"), optimize=True)
    print("kit_model3.png", img.shape, "kit pixels", int(((m[..., 2] >> 4) >= 1).sum()), "front width", out[0][0].shape[1] + 2)

if __name__ == "__main__":
    main()
