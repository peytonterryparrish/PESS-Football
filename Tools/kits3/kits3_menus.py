"""v0.18 kitcards board: each nation's menu kits in v0.17 (now) and v0.18 (fixed), cut from the off-screen menu shots that
Tools/kits3/kitshots.sh takes (pairs of nations: a home, b away; 1280 x 720 shots).

  python -I Tools/kits3/kits3_menus.py SHOTS OUT_DIR    -> OUT_DIR/<nation>_menus.png for every nation shot
                                                            (+ OUT_DIR/menus_overview.png: every nation's first-kit card)"""
import os, sys
from PIL import Image, ImageDraw, ImageFont

def font(n):
    for f in ("arialbd.ttf", "arial.ttf", "DejaVuSans-Bold.ttf"):
        try: return ImageFont.truetype(f, n)
        except OSError: pass
    return ImageFont.load_default()

# boxes in a 1280 x 720 shot
BOX = {"card_a": ("friendly", (58, 425, 258, 652)), "card_b": ("friendly", (1022, 425, 1222, 652)),
       "second_a": ("friendly_rows", (830, 395, 1037, 655)), "second_b": ("friendly_rows", (1037, 395, 1245, 655)),
       "namekit": ("nation_club", (420, 215, 945, 565)), "editor": ("edit_nation", (660, 290, 1245, 640))}

def shot(d, name):
    for f in os.listdir(d):
        if f.endswith("_%s.png" % name): return Image.open(os.path.join(d, f)).convert("RGB")
    return None

def pieces(d, side):
    out = []
    for key, lab in (("card_" + side, "first kit (Play Now card)"), ("second_" + side, "second kit (kits panel)")) + \
                    ((("namekit", "NAME & KIT"), ("editor", "editor: first and second kit")) if side == "a" else ()):
        nm, box = BOX[key]; im = shot(d, nm)
        if im is not None:
            s = im.width / 1280.
            out.append((lab, im.crop(tuple(round(v * s) for v in box)).resize((round((box[2] - box[0]) * 1.25), round((box[3] - box[1]) * 1.25)), Image.LANCZOS)))
    return out

def nation_board(nat, now, fixed):
    rows = [("now (v0.17)", now, (255, 255, 255)), ("fixed (v0.18)", fixed, (255, 220, 90))]
    W = max(sum(p.width + 16 for _, p in r) for _, r, _ in rows) + 20
    H = 50 + sum(max(p.height for _, p in r) + 60 for _, r, _ in rows)
    im = Image.new("RGB", (min(W, 1920), H), (30, 32, 36)); d = ImageDraw.Draw(im)
    d.text((10, 8), "%s - the kits on the menus" % nat.upper().replace("-", " "), fill="white", font=font(26))
    y = 50
    for lab, r, col in rows:
        d.text((10, y), lab, fill=col, font=font(20)); x = 10
        for cap, p in r:
            d.text((x, y + 26), cap, fill=(200, 205, 220), font=font(14)); im.paste(p, (x, y + 44)); x += p.width + 16
        y += max(p.height for _, p in r) + 60
    return im

def main():
    shots, out = sys.argv[1], sys.argv[2]; os.makedirs(out, exist_ok=True)
    done = []
    for f in sorted(os.listdir(shots)):
        if not f.startswith("fixed_"): continue
        rest = f[len("fixed_"):]
        nowd, fixd = os.path.join(shots, "now_" + rest), os.path.join(shots, f)
        if not os.path.isdir(nowd): continue
        # the pair's two names (a nation id may hold a dash, never an underscore)
        a, b = rest.split("_", 1)
        for nat, side in ((a, "a"), (b, "b")):
            nation_board(nat, pieces(nowd, side), pieces(fixd, side)).save(os.path.join(out, "%s_menus.png" % nat), optimize=True)
            done.append((nat, side, nowd, fixd)); print(nat)
    # overview: every nation's first-kit card, now above fixed
    cards = []
    for nat, side, nowd, fixd in done:
        nm, box = BOX["card_" + side]; a, b = shot(nowd, nm), shot(fixd, nm)
        if a is None or b is None: continue
        s = a.width / 1280.; bx = tuple(round(v * s) for v in box)
        cards.append((nat, a.crop(bx), b.crop(bx)))
    if not cards: return
    cw, ch = cards[0][1].width + 10, cards[0][1].height
    cols = min(len(cards), 1900 // cw); rows_ = (len(cards) + cols - 1) // cols
    im = Image.new("RGB", (cols * cw + 10, 46 + rows_ * (2 * ch + 64)), (30, 32, 36)); d = ImageDraw.Draw(im)
    d.text((10, 8), "the first kit on the Play Now card: v0.17 (top) and v0.18 (below)", fill="white", font=font(22))
    for i, (nat, a, b) in enumerate(cards):
        x, y = 10 + (i % cols) * cw, 46 + (i // cols) * (2 * ch + 64)
        d.text((x, y), nat, fill="white", font=font(15)); im.paste(a, (x, y + 20)); im.paste(b, (x, y + 24 + ch))
    im.save(os.path.join(out, "menus_overview.png"), optimize=True); print("menus_overview.png", im.size)

if __name__ == "__main__":
    main()
