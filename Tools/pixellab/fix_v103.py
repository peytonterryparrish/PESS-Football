"""v0.10.3 sprite audit (ArtWork/audit_v103/ISSUES.md): deterministic colour and speck repairs on the raw 12-direction
frames, no PixelLab spend. Every changed frame is backed up first to ArtWork/audit_v103/backup/<body>/<dir>/<anim>/fNN.png
(the first copy is kept, so re-running is safe and idempotent).
Rules (kit.kit_region with WIDE, as the build uses):
  face   red/magenta kit-coloured pixels on the face (eyes drawn sock-red: white/black "sunglasses" in club kits) -> eye
         dark or skin; pale yellow-white face mask -> skin
  hair   hair drawn navy or teal (snapped to shirt/shorts keys: grey hair in a white kit) -> the body's hair browns
  teal   dark teal shorts shading the snap misses (teal cracks on white/black shorts) -> shorts template shade
  rust   orange-red sock pixels next to the socks the snap misses -> sock template shade (keeper: pink-purple next to the
         sleeves -> trim template shade)
  hole   1-3 px transparent holes enclosed by the body -> filled from the neighbours
  speck  1-3 px opaque specks 2+ px from the body -> removed
Approved takes (take.json "approved") get only teal/rust/hole/speck (speck-level fixes).
  python Tools/pixellab/fix_v103.py [--dry] [body[/dir[/anim]] ...]"""
import os, sys, glob, json, shutil, collections
import numpy as np
from PIL import Image
from scipy import ndimage as ND
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "pipeline"))
import kit
kit.WIDE = True
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
RAW = os.path.join(ROOT, "ArtWork", "raw_12"); BAK = os.path.join(ROOT, "ArtWork", "audit_v103", "backup")
E8 = np.ones((3, 3), bool); E4 = ND.generate_binary_structure(2, 1)
HAIR = [(28, 19, 18), (45, 30, 29), (52, 44, 47), (84, 69, 71)]
SKIN = [(121, 77, 64), (167, 117, 100), (193, 133, 108), (220, 159, 132), (232, 177, 157)]
RC = {"shirt": 1, "shorts": 2, "socks": 3, "trim": 4}

def val(c): return max(c[:3]) / 255
def by_val(ramp, v): return min(ramp, key=lambda c: abs(val(c) - v))
def tmpl(region, v): return by_val([kit.hx(x) for x in kit.TEMPLATE[region]], v)

def backup(f):
    b = os.path.join(BAK, os.path.relpath(f, RAW))
    if not os.path.exists(b): os.makedirs(os.path.dirname(b), exist_ok=True); shutil.copy(f, b)

def fix(im, approved, body_is_n01=True):
    a = np.array(im.convert("RGBA")); op = a[..., 3] >= 128
    if not op.any(): return a, {}
    H, W = op.shape
    reg = np.zeros(op.shape, np.uint8)
    cache = {}
    for y, x in zip(*np.nonzero(op)):
        c = tuple(int(v) for v in a[y, x, :3])
        if c not in cache: cache[c] = RC.get(kit.kit_region(c), 0)
        reg[y, x] = cache[c]
    ys, xs = np.nonzero(op); top, bot = ys.min(), ys.max(); hgt = bot - top + 1; wid = xs.max() - xs.min() + 1
    n = collections.Counter(); out = a.copy()
    def setc(y, x, c, why): out[y, x, :3] = c; out[y, x, 3] = 255; n[why] += 1
    rgb = a[..., :3].astype(int); mx = rgb.max(-1); mn = rgb.min(-1)
    sat = np.where(mx > 0, (mx - mn) / np.maximum(mx, 1), 0); v = mx / 255
    # ---- head rules (upright figures, not approved takes)
    headbox = None
    if not approved and hgt >= 40:
        # the head sits on the collar: the first row with 8+ shirt pixels (raised arms put the hands at the top)
        rows = (reg == 1).sum(1); cr = next((y for y in range(H) if rows[y] >= 8), None)
        if cr is not None and cr - top >= 6:
            scx = np.nonzero(reg[cr] == 1)[0].mean()
            band = op[max(0, cr - 10):cr] & (reg[max(0, cr - 10):cr] != 1)
            cols = [x for x in np.nonzero(band.any(0))[0] if abs(x - scx) <= 10]
            hcx = np.median(cols) if cols else scx
            headbox = np.zeros_like(op); headbox[max(0, cr - 16):cr + 1, max(0, int(hcx - 7)):min(W, int(hcx + 8))] = True
    if body_is_n01 and (reg == 4).any():
        # the outfield kit has no trim: any magenta-keyed pixel is paint (eye patches, lips, hands)
        for y, x in zip(*np.nonzero(reg == 4)): setc(y, x, HAIR[1] if v[y, x] < 0.5 else by_val(SKIN, v[y, x]), "face")
    if headbox is not None:
        # face: socks/trim components inside the head box
        for rc in (3, 4):
            lab, k = ND.label((reg == rc) & op, E8)
            for i in range(1, k + 1):
                m = lab == i
                if m.sum() > 14 or not (m & headbox).sum() >= 0.8 * m.sum(): continue
                for y, x in zip(*np.nonzero(m)):
                    setc(y, x, HAIR[1] if v[y, x] < 0.55 else by_val(SKIN, v[y, x]), "face")
        # hair as shirt/shorts: components in the head box not joined to the big kit region
        for rc in (1, 2):
            allm = (reg == rc) & op
            lab, k = ND.label(allm, E4)
            if not k: continue
            sizes = ND.sum(allm, lab, range(1, k + 1))
            for i in range(1, k + 1):
                m = lab == i
                if sizes[i - 1] >= 40 or (m & headbox).sum() < 0.7 * m.sum(): continue
                if np.nonzero(m)[0].mean() > cr - 3: continue
                for y, x in zip(*np.nonzero(m)): setc(y, x, by_val(HAIR, v[y, x] * 0.8), "hair")
        # pale mask on the face
        pale = headbox & op & (reg == 0) & (rgb[..., 0] > 215) & (rgb[..., 1] > 196) & (rgb[..., 0] - rgb[..., 2] < 110) & (rgb[..., 0] - rgb[..., 2] > 25)
        for y, x in zip(*np.nonzero(pale)): setc(y, x, SKIN[-1], "pale")
    # ---- teal next to the shorts / shirt
    h = np.zeros(op.shape)
    for y, x in zip(*np.nonzero(op & (reg == 0) & (sat > 0.25))):
        h[y, x] = kit.hsv(tuple(int(c) for c in rgb[y, x]))[0]
    near_sh = ND.binary_dilation(reg == 2, E8, iterations=2); near_st = ND.binary_dilation(reg == 1, E8, iterations=2)
    near_so = ND.binary_dilation(reg == 3, E8, iterations=2); near_tr = ND.binary_dilation(reg == 4, E8, iterations=2)
    teal = op & (reg == 0) & (sat > 0.25) & (h >= 150) & (h <= 205) & (v > 0.1)
    for y, x in zip(*np.nonzero(teal)):
        if near_sh[y, x]: setc(y, x, tmpl("shorts", v[y, x]), "teal")
        elif near_st[y, x]: setc(y, x, tmpl("shirt", v[y, x]), "teal")
    rust = op & (reg == 0) & (sat > 0.55) & ((h >= 335) | ((h <= 12) & (sat > 0.6))) & (v > 0.38) & near_so
    rust[top:top + int(0.3 * hgt)] = False
    for y, x in zip(*np.nonzero(rust)): setc(y, x, tmpl("socks", v[y, x]), "rust")
    purp = op & (reg == 0) & (sat > 0.3) & (h >= 270) & (h < 336) & (v > 0.2) & near_tr
    for y, x in zip(*np.nonzero(purp)): setc(y, x, tmpl("trim", v[y, x]), "rust")
    # yellow seams drawn on the shorts (a yellow line in every kit): 3+ shorts pixels round them -> shorts
    nsh = ND.convolve((reg == 2).astype(int), np.ones((3, 3), int), mode="constant")
    yel = op & (reg == 0) & (sat > 0.5) & (h >= 45) & (h < 85) & (v > 0.45) & (nsh >= 3)
    for y, x in zip(*np.nonzero(yel)): setc(y, x, tmpl("shorts", v[y, x]), "teal")
    if body_is_n01 and not approved:
        # the outfield body has nothing white: white streaks on arms/knees -> lightest skin, on the shorts -> shorts
        white = op & (reg == 0) & (mn > 195)
        warmsk = op & (reg == 0) & (rgb[..., 0] > rgb[..., 2] + 25) & (v > 0.5) & ~white
        nsk = ND.convolve(warmsk.astype(int), np.ones((3, 3), int), mode="constant")
        for y, x in zip(*np.nonzero(white)):
            if nsh[y, x] >= 3: setc(y, x, tmpl("shorts", 0.9), "white")
            elif nsk[y, x] >= 1: setc(y, x, SKIN[-1], "white")
    # ---- holes and specks
    op2 = out[..., 3] >= 128
    holes = ND.binary_fill_holes(op2) & ~op2
    lab, k = ND.label(holes, E8)
    for i in range(1, k + 1):
        m = lab == i
        if m.sum() > 3: continue
        ring = ND.binary_dilation(m, E8) & ~m
        if not op2[ring].all(): continue
        cols = collections.Counter(tuple(int(c) for c in out[y, x, :3]) for y, x in zip(*np.nonzero(ring)))
        c = cols.most_common(1)[0][0]
        for y, x in zip(*np.nonzero(m)): setc(y, x, c, "hole")
    lab, k = ND.label(op2, E8)
    if k > 1:
        sizes = ND.sum(op2, lab, range(1, k + 1)); main = lab == 1 + int(np.argmax(sizes))
        dist = ND.distance_transform_cdt(~main, metric="chessboard")
        for i in range(1, k + 1):
            m = lab == i
            if m.sum() <= 3 and dist[m].min() >= 2: out[m] = 0; n["speck"] += int(m.sum())
    return out, n

def main():
    dry = "--dry" in sys.argv
    sel = [s for s in sys.argv[1:] if not s.startswith("--")] or ["N01", "NK1"]
    tot = collections.Counter(); frames = 0; changed = 0; per = collections.Counter()
    for s in sel:
        parts = s.split("/") + ["*"] * (3 - len(s.split("/")))
        for td in sorted(glob.glob(os.path.join(RAW, *parts[:3]))):
            tj = os.path.join(td, "take.json")
            ap = bool(json.load(open(tj)).get("approved")) if os.path.exists(tj) else False
            for f in sorted(glob.glob(os.path.join(td, "f*.png"))):
                frames += 1
                im = Image.open(f); out, n = fix(im, ap, os.path.relpath(f, RAW).startswith("N01"))
                if not n: continue
                tot.update(n); changed += 1; per[os.path.relpath(td, RAW)] += sum(n.values())
                if not dry: backup(f); Image.fromarray(out.astype(np.uint8)).save(f)
    print(frames, "frames,", changed, "changed", dict(tot))
    for k, c in per.most_common(15): print(" ", k, c)

if __name__ == "__main__": main()
