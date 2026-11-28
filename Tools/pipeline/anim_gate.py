"""v0.10.1 sprite gates and measures (fable_sprite_diagnosis P1, P2, P6, P7) over a built body atlas.

  python -I Tools/pipeline/anim_gate.py N01                 # gate + measures on GameData/Sprites/N01.*
  python -I Tools/pipeline/anim_gate.py N01_v100 --measure  # measures only (the v0.10.0 copy, for the A/B)

Gate (build_anim_atlas.py runs it after writing the atlas and exits 1 if anything trips): in every drawn direction a
locomotion or kick take may be drawn in (its "dirs_ok"), no frame may have
  - "ball": a round, light, non-kit blob of 12 px or more below 72% of the body's height (a baked-in ball), or
  - "loose": a blob apart from the body (debris, a ball kicked loose), other than a limb PixelLab drew a pixel apart.
Measures: hands above the shoulders in locomotion, the lowest foot row per take (ground line), the shirt's dark-shade
share per take."""
import json, os, sys
import numpy as np
from PIL import Image
from scipy import ndimage as ND
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path[:0] = [os.path.join(ROOT, "Tools", "pipeline")]
import kit

OUTD = os.path.join(ROOT, "GameData", "Sprites")
DRAWN = ["south", "a030", "a060", "east", "a120", "a150", "north"]
LOCO = ["walk", "run", "sprint", "dribble"]
KICKS = ["pass", "shot", "volley"]
KICKS3 = ["pass_short", "pass_long", "through_ball", "cross", "corner", "jockey", "stop", "turn"]   # v0.10.2 round-3 picks
E8 = np.ones((3, 3), bool)

def masks(im):
    a = np.array(im.convert("RGBA")); op = a[..., 3] > 0
    key = op & (a[..., 2] == 1) & np.isin(a[..., 0], list(kit.REGION_CODE.values()))
    rgb = a[..., :3].astype(int); mx = rgb.max(-1); mn = rgb.min(-1)
    sat = np.where(mx > 0, (mx - mn) / np.maximum(mx, 1), 0); val = mx / 255
    # light: grey/white (a classic ball) or pale skin-pink (the dribble's balls were snapped to the body's skin tones);
    # nothing on a footballer below the knee is that light except a ball
    light = op & ~key & (((sat < 0.26) & (val > 0.45)) | ((val > 0.62) & (sat < 0.62)))
    warm = (rgb[..., 0] >= rgb[..., 1]) & (rgb[..., 1] >= rgb[..., 2] - 4)
    skin = op & ~key & warm & (val > 0.55) & (sat > 0.12) & (sat < 0.62)
    return a, op, key, light, skin

def grey_of(im):
    a = np.array(im.convert("RGBA")).astype(int); mx = a[..., :3].max(-1); mn = a[..., :3].min(-1)
    return (a[..., 3] > 0) & (np.where(mx > 0, (mx - mn) / np.maximum(mx, 1), 0) < 0.26)

def light_blobs(light, op, min_px=12, grey=None):
    """round light blobs of min_px or more below 72% of the body height: (cx, cy, n). A skin-toned blob (not grey) must
    sit in the bottom 15% (the feet): a hand swinging past the hip sits at 70-75%."""
    ys = np.nonzero(op.any(1))[0]
    if not len(ys): return []
    top, bot = ys.min(), ys.max() + 1; hgt = bot - top
    # a classic ball's black panels split its white into crumbs: close the light mask (3x3) so it counts as one blob
    closed = ND.binary_closing(light, E8) & op | light
    lab, n = ND.label(closed, E8); out = []
    for i in range(1, n + 1):
        m = lab == i; k = int(m.sum())
        if k < min_px: continue
        yy, xx = np.nonzero(m); w = xx.max() - xx.min() + 1; h = yy.max() - yy.min() + 1
        cy = (yy.min() + yy.max()) / 2
        lim = 0.72 if grey is None or (grey & m).sum() >= 0.5 * k else 0.85
        if 0.7 <= w / h <= 1.4 and k >= 0.4 * w * h and cy > top + lim * hgt: out.append((int(xx.mean()), int(cy), k))
    return out

def loose_blobs(op, skin):
    """blobs apart from the main body; a foot or hand PixelLab drew a pixel or two apart is not loose"""
    lab, n = ND.label(op, E8)
    if n < 2: return []
    sizes = ND.sum(op, lab, range(1, n + 1)); mi = 1 + int(np.argmax(sizes)); main = lab == mi
    dist = ND.distance_transform_cdt(~main, metric="chessboard"); out = []
    for i in range(1, n + 1):
        if i == mi: continue
        m = lab == i; k = int(m.sum()); d = int(dist[m].min())
        if (k >= 30 and d <= 8) or (d <= 2 and k >= 4) or (d <= 6 and k >= 4 and (skin & m).sum() >= 0.5 * k): continue
        yy, xx = np.nonzero(m); out.append((int(xx.mean()), int(yy.mean()), k))
    return out

def ground_row(op, light):
    """lowest opaque row, not counting light non-kit blobs (a baked ball must not set the ground line)"""
    lab, n = ND.label(light, E8); keep = op.copy()
    for i in range(1, n + 1):
        m = lab == i
        if m.sum() >= 5: keep &= ~m
    ys = np.nonzero(keep.any(1))[0]
    return int(ys.max()) + 1 if len(ys) else -1   # bbox bottom (fable's units; the pivot row is 88)

def hands_up(op, skin):
    """skin pixels in the body's top 12 rows more than 6 px from the body centre (fable's raised-hands measure)"""
    ys = np.nonzero(op.any(1))[0]
    if not len(ys): return 0
    top = ys.min(); cx = np.median(np.nonzero(op)[1])
    sk = skin.copy(); sk[top + 12:] = False
    xx = np.nonzero(sk)[1]
    return int((np.abs(xx - cx) > 6).sum())

def shirt_dark(a, key):
    sh = key & (a[..., 0] == kit.REGION_CODE["shirt"])
    n = int(sh.sum())
    return (int((sh & (a[..., 1] <= 128)).sum()), n)

def load(bid):
    meta = json.load(open(os.path.join(OUTD, bid + ".json")))
    atlas = Image.open(os.path.join(OUTD, bid + ".png")).convert("RGBA")
    return meta, atlas

def cell(meta, atlas, key):
    C = meta["cell"]; c, r, fl = meta["frames"][key]
    im = atlas.crop((c * C, r * C, c * C + C, r * C + C))
    return im.transpose(Image.FLIP_LEFT_RIGHT) if fl else im

def gate_cells(cells, anims):
    """cells: {"dir/anim_fNN": Image}; anims: {anim: {"dirs_ok": [...]}}. Returns failures [(key, kind, x, y, px)]."""
    bad = []
    for key, im in cells.items():
        d, n = key.split("/")
        if d not in DRAWN or "_f" not in n: continue
        an = n.rsplit("_f", 1)[0]
        b = an.rsplit("_", 1)[0] if an.split("_")[-1].isdigit() else an   # v0.10.2: several takes (pass_short_01)
        if an not in LOCO + KICKS and b not in LOCO + KICKS + KICKS3: continue
        ok = anims.get(an, {}).get("dirs_ok")
        if ok and d not in ok: continue
        a, op, key_, light, skin = masks(im)
        for x, y, k in light_blobs(light, op, grey=grey_of(im)): bad.append((key, "ball", x, y, k))
        for x, y, k in loose_blobs(op, skin): bad.append((key, "loose", x, y, k))
    return bad

def measure(bid):
    meta, atlas = load(bid); anims = meta.get("anims", {}); res = {}
    cells = {k: cell(meta, atlas, k) for k in meta["frames"] if k.split("/")[0] in DRAWN and "_f" in k and k.split("/")[1].rsplit("_f", 1)[0] in LOCO + KICKS}
    res["gate"] = gate_cells(cells, anims)
    res["gate_all_dirs"] = gate_cells(cells, {})
    ground, dark, hands = {}, {}, {}
    for an in LOCO + KICKS:
        for d in DRAWN:
            ks = sorted(k for k in cells if k.startswith(f"{d}/{an}_f"))
            if not ks: continue
            g, dk, nn = -1, 0, 0
            for k in ks:
                a, op, key_, light, skin = masks(cells[k])
                g = max(g, ground_row(op, light))
                x, y = shirt_dark(a, key_); dk += x; nn += y
                ok = anims.get(an, {}).get("dirs_ok")
                if an in LOCO and (not ok or d in ok):   # only directions the take is drawn in
                    h = hands_up(op, skin)
                    if h >= 5: hands.setdefault(an, []).append((k, h))
            ground.setdefault(an, {})[d] = g
            dark.setdefault(an, {})[d] = round(100 * dk / max(1, nn))
    res["ground"], res["dark"], res["hands"] = ground, dark, hands
    return res

def report(bid, res, ok_dirs=None):
    print(f"== {bid}")
    balls = [b for b in res["gate_all_dirs"] if b[1] == "ball"]
    print(f"baked-ball frames (all 7 drawn dirs): {len({b[0] for b in balls})}; loose-blob frames: {len({b[0] for b in res['gate_all_dirs'] if b[1] == 'loose'})}")
    print(f"gate (dirs_ok only): {len({b[0] for b in res['gate']})} frames")
    for an, d in res["ground"].items():
        v = [x for x in d.values() if x >= 0]
        print(f"  ground {an:8s} {d}  spread {max(v) - min(v)}")
    for an, d in res["dark"].items():
        v = list(d.values())
        print(f"  shirt dark% {an:8s} {d}  spread {max(v) - min(v)}")
    for an, l in res["hands"].items():
        print(f"  hands-up {an}: {len(l)} frames: {', '.join(k for k, _ in l)}")

if __name__ == "__main__":
    bid = sys.argv[1]
    res = measure(bid); report(bid, res)
    if "--json" in sys.argv: json.dump(res, open(sys.argv[sys.argv.index("--json") + 1], "w"), indent=1)
    if "--measure" not in sys.argv and res["gate"]:
        for b in res["gate"]: print("  GATE", *b)
        sys.exit(1)
