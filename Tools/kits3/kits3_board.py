"""v0.18 kits3 board: for each nation redrawn, the owner's sheet (tournament marks masked), the match kit as v0.17 drew it
and as v0.18 draws it, at 1x (match size) and 4x, through the Python replica of the game's recolour (kits2.recolour2).

  python -I Tools/kits3/kits3_board.py OUT_DIR [nation ...]     -> OUT_DIR/<nation>_match.png (now | fixed)
  python -I Tools/kits3/kits3_board.py OUT_DIR --overview       -> OUT_DIR/overview_kits3.png (every redrawn kit, now | fixed)"""
import json, os, sys
import numpy as np
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "coupe")); sys.path.insert(0, HERE)
import kits2 as K2
import kits2_board as B
import kits3_designs as D3

POSES = [("idle S", ("south/idle_00_f00",)), ("idle N (back)", ("north/idle_00_f00",)), ("run E", ("east/run_00_f04", "east/run")),
         ("run SE", ("south-east/run_00_f04", "south-east/run")), ("run SW", ("south-west/run_00_f04", "south-west/run")),
         ("shot", ("south-east/shot_00_f05", "south-east/shot"))]
BG = (54, 112, 58, 255)
UI2KIT = os.path.join(K2.ROOT, "GameData", "UI", "c98", "ui2", "kit")

def strip_old(nat, kd):
    return K2.strip_of(nat, kd)

def strip_new(nat, kd):
    k = D3.D.get(nat, {}).get(kd)
    return k.strip() if k is not None else strip_old(nat, kd)

def row(nat, kd, strip, scale):
    tiles = []
    for nm, pats in POSES:
        k = B.key_like("player", *pats)
        if k: tiles.append((nm, B.crop_tight(B.fig("player", k, strip=strip))))
    H = max(t.shape[0] for _, t in tiles) * scale + 22; Wd = sum(t.shape[1] * scale + 10 for _, t in tiles)
    im = Image.new("RGBA", (Wd, H), BG); d = ImageDraw.Draw(im); x = 0
    for nm, t in tiles:
        im.alpha_composite(B.up(t, scale), (x, 20 + (H - 20 - t.shape[0] * scale)))
        if scale > 1: d.text((x + 2, 1), nm, fill="white", font=B.font(14))
        x += t.shape[1] * scale + 10
    return im

def sheet(nat, h):
    p = os.path.join(UI2KIT, nat + ".png")
    if os.path.exists(p):
        im = Image.open(p).convert("RGBA")
    else:
        im = B.sheet_img(B.SHEET[nat], 1024).convert("RGBA")
    return im.resize((round(im.width * h / im.height), h), Image.NEAREST)

def panel(nat, kinds=("home", "away")):
    rows = []
    for kd in kinds:
        if kd not in D3.D.get(nat, {}): continue
        o4, n4 = row(nat, kd, strip_old(nat, kd), 4), row(nat, kd, strip_new(nat, kd), 4)
        o1, n1 = row(nat, kd, strip_old(nat, kd), 1), row(nat, kd, strip_new(nat, kd), 1)
        rows.append((kd, o4, n4, o1, n1))
    sh = sheet(nat, 470)
    W = max(1920, sh.width + 20)
    H = 60 + sh.height + 20 + sum(r[1].height * 2 + 120 for r in rows)
    im = Image.new("RGBA", (min(W, 1920), H), (30, 32, 36, 255)); d = ImageDraw.Draw(im)
    d.text((12, 8), "%s - the owner's sheet and the match kit, v0.17 (now) and v0.18 (fixed)" % nat.upper(), fill="white", font=B.font(28))
    im.alpha_composite(sh, (10, 52))
    d.text((sh.width + 30, 60), "the owner's sheet (tournament text and logo left off)", fill="white", font=B.font(18))
    x1 = sh.width + 30; y1 = 100
    for kd, o4, n4, o1, n1 in rows:
        d.text((x1, y1), "%s at 1x, as in the match:   now" % kd, fill="white", font=B.font(16)); im.alpha_composite(o1, (x1, y1 + 22))
        d.text((x1 + o1.width + 30, y1), "fixed", fill=(255, 220, 90), font=B.font(16)); im.alpha_composite(n1, (x1 + o1.width + 30, y1 + 22))
        y1 += o1.height + 40
    y = 52 + sh.height + 16
    for kd, o4, n4, o1, n1 in rows:
        meta = D3.D[nat][kd]
        tag = " (derived: no away sheet)" if meta.derived else ""
        d.text((10, y), "%s%s at 4x - now (v0.17)" % (kd.upper(), tag), fill="white", font=B.font(20)); im.alpha_composite(o4, (10, y + 28)); y += o4.height + 34
        d.text((10, y), "%s at 4x - fixed (v0.18)" % kd.upper(), fill=(255, 220, 90), font=B.font(20)); im.alpha_composite(n4, (10, y + 28)); y += n4.height + 40
    return im

def overview():
    nats = list(D3.D)
    tiles = []
    k = B.key_like("player", "south/idle_00_f00")
    for nat in nats:
        for kd in D3.D[nat]:
            o = B.crop_tight(B.fig("player", k, strip=strip_old(nat, kd))); n = B.crop_tight(B.fig("player", k, strip=strip_new(nat, kd)))
            tiles.append(("%s %s" % (nat, kd), o, n))
    s = 3; cw = 2 * 64 * s + 30; ch = 100 * s + 34; cols = 1920 // cw
    rows_ = (len(tiles) + cols - 1) // cols
    im = Image.new("RGBA", (cols * cw, rows_ * ch + 40), (30, 32, 36, 255)); d = ImageDraw.Draw(im)
    d.text((10, 6), "every redrawn kit at 3x: v0.17 (left) and v0.18 (right)", fill="white", font=B.font(22))
    for i, (lab, o, n) in enumerate(tiles):
        x, y = (i % cols) * cw + 6, (i // cols) * ch + 40
        d.text((x, y), lab, fill="white", font=B.font(15))
        im.alpha_composite(B.up(o, s), (x, y + 20)); im.alpha_composite(B.up(n, s), (x + 64 * s + 12, y + 20))
    return im

def compact(nats, kd="home", s=3):
    """one row a nation: the sheet, then idle S / run SE / run SW / idle N now, then the same fixed (a design check)"""
    keys = [B.key_like("player", *p) for _, p in (POSES[0], POSES[3], POSES[4], POSES[1])]
    rows = []
    for nat in nats:
        if kd not in D3.D.get(nat, {}): continue
        sh = sheet(nat, 100 * s)
        o = [B.crop_tight(B.fig("player", k, strip=strip_old(nat, kd))) for k in keys]
        n = [B.crop_tight(B.fig("player", k, strip=strip_new(nat, kd))) for k in keys]
        w = sh.width + 20 + sum(t.shape[1] * s + 6 for t in o) + 30 + sum(t.shape[1] * s + 6 for t in n)
        im = Image.new("RGBA", (w, 100 * s + 24), (30, 32, 36, 255)); d = ImageDraw.Draw(im)
        d.text((4, 2), "%s %s" % (nat, kd), fill="white", font=B.font(16)); im.alpha_composite(sh, (0, 22)); x = sh.width + 20
        for grp, lab in ((o, "now (v0.17)"), (n, "fixed (v0.18)")):
            d.text((x, 2), lab, fill="white" if grp is o else (255, 220, 90), font=B.font(16))
            for t in grp: im.alpha_composite(B.up(t, s), (x, 22 + 100 * s - t.shape[0] * s)); x += t.shape[1] * s + 6
            x += 30
        rows.append(im)
    W = max(r.width for r in rows); H = sum(r.height + 6 for r in rows)
    out = Image.new("RGBA", (W, H), (30, 32, 36, 255)); y = 0
    for r in rows: out.alpha_composite(r, (0, y)); y += r.height + 6
    return out

if __name__ == "__main__":
    out = sys.argv[1]; os.makedirs(out, exist_ok=True)
    args = sys.argv[2:]
    if args and args[0] == "--compact":
        kd = "away" if "--away" in args else "home"
        nats = [a for a in args[1:] if not a.startswith("--")] or list(D3.D)
        compact(nats, kd).save(os.path.join(out, "compact_%s.png" % kd)); print("compact_%s.png" % kd)
    elif args == ["--overview"]:
        overview().save(os.path.join(out, "overview_kits3.png")); print("overview_kits3.png")
    else:
        for nat in (args or list(D3.D)):
            panel(nat).convert("RGB").save(os.path.join(out, "%s_match.png" % nat), optimize=True); print(nat)
