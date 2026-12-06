"""v0.18 match-keepers (owner: "When the goalkeepers make a catching save, the ball ends up in the actual hands and stays
there"): where the keeper's gloves are drawn in every frame he can hold the ball in, measured from the atlas.

For each keeper sprite set (GameData/Sprites/W98A/keeper*.json, every chain: gkhold, gkdive2, moves2) this writes
<role>_gloves.json:
    { "about": ..., "frames": { "<dir>/<pose>": [ax, ay, [[cx, cy, r, n], ...]] } }
  ax, ay   the glove point: where the game draws the ball he holds (texels from the feet point, the frame as it is drawn
           before the game's own mirror; the same units as <role>_hands.json, whose anchors still come first)
  blobs    each glove drawn: its centre, the radius of a disc of its area, and its texel count (the ball-to-glove check in
           -pfanimtest measures the drawn ball against these)

A glove texel: drawn (alpha > 96), light grey or white (kits2.kclasses: low chroma, lightness >= .42), and not kit in the
set's part map (<role>_parts.png part 0: skin, hair, gloves, boots, outline; the grey collar, shorts panels and sock bands
are kit). Blobs of 6 texels or more (8-connected); a blob in the lowest 6 rows of a standing frame is a boot's shine.
The glove point: the two gloves' middle when they are within 20 texels of each other (both hands on the ball); else, in a
dive's flight the leading glove (furthest from his body's centre: the ball meets the outstretched hand) and then the same
hand for the rest of the dive; anywhere else the glove nearest his chest (the ball held in to him), the same glove kept
from frame to frame unless the other is clearly nearer (6 texels), so the ball does not hop between hands.

  python -I Tools/coupe/gk_gloves.py [--src <root with the PNGs>] [--only <role>] [--dir <view>] [--sheet <out.png> <role> <take>...]
"""
import hashlib, json, os, sys
import numpy as np
from PIL import Image
from scipy.ndimage import label

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
W98A = os.path.join(ROOT, 'GameData', 'Sprites', 'W98A')
S8 = np.ones((3, 3), bool)
HELD_FAMS = ('gk_dive_', 'gk_getup', 'gk_high', 'gk_catch', 'gk_hold', 'gk_smother', 'gk_scoop', 'gk_throw', 'gk_punt',
             'gk_roll', 'gkm_', 'gk_fly', 'gk_reach', 'gk_land', 'gk_stretch', 'gk_getball', 'gk_goalkick', 'idle', 'gk_ready')
TOGETHER = 20.0   # texels: two gloves this close hold the ball between them
KEEP = 6.0        # texels: the other glove must be this much better to take the ball over within a take
KEEP_DIVE = 40.0  # in a dive's flight the ball stays in the hand that met it (the drawing swaps which arm leads)


def classes(c):
    """light grey / white texels (kits2.kclasses' G with lightness >= .42, and W)"""
    rgb = c[..., :3].astype(np.float32) / 255.
    op = c[..., 3] > 96
    mx, mn = rgb.max(-1), rgb.min(-1)
    l = (mx + mn) / 2
    ch = mx - mn
    # yellow / blue (the France keeper's shirt) are never grey: chroma rules them out
    grey = op & (ch < .30) & (l >= .42) & (l < .80)
    white = op & (l >= .80) & (ch < .35)
    return op, grey | white


def frame_blobs(c, part):
    op, light = classes(c)
    m = light & ((part >> 4) == 0)
    if not m.any():
        return [], op
    lab, n = label(m, structure=S8)
    ys, xs = np.nonzero(op)
    bottom = ys.max() if len(ys) else 0
    standing = op.shape[0] >= 72 and bottom >= op.shape[0] - 2
    out = []
    for i in range(1, n + 1):
        yy, xx = np.nonzero(lab == i)
        if len(yy) < 6:
            continue
        cy, cx = yy.mean() + .5, xx.mean() + .5
        if standing and cy > bottom - 6:
            continue   # a boot's shine
        out.append([cx, cy, float(np.sqrt(len(yy) / np.pi)), int(len(yy))])
    # the two biggest are his hands (a third is a stray light texel run: a sleeve's highlight)
    out.sort(key=lambda b: -b[3])
    return out[:2], op


def centre_of(op):
    """the point a held ball goes to: his body's centre across, a third of the way down from the top of the drawing (his
    chest standing; about his middle lying, where the drawing is low and wide)"""
    ys, xs = np.nonzero(op)
    if not len(ys):
        return (0., 0.)
    return (xs.mean() + .5, ys.min() + .35 * (ys.max() - ys.min()) + .5)


def pick(blobs, cen, lead, prev, keep):
    if not blobs:
        return None, -1
    if len(blobs) == 1:
        return (blobs[0][0], blobs[0][1]), 0
    a, b = blobs[0], blobs[1]
    d = np.hypot(a[0] - b[0], a[1] - b[1])
    if d <= TOGETHER:
        return ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2), 2
    da = np.hypot(a[0] - cen[0], a[1] - cen[1])
    db = np.hypot(b[0] - cen[0], b[1] - cen[1])
    sa, sb = (da, db) if lead else (-da, -db)   # higher is better
    best = 0 if sa >= sb else 1
    if prev is not None:
        # keep the glove nearest where the ball was, unless the other is clearly better
        near = 0 if np.hypot(a[0] - prev[0], a[1] - prev[1]) <= np.hypot(b[0] - prev[0], b[1] - prev[1]) else 1
        if near != best and abs(sa - sb) < keep:
            best = near
    g = blobs[best]
    return (g[0], g[1]), best


def take_key(name):
    """'south/gk_dive_high_00_f08_dl' -> ('south', 'gk_dive_high_00', '_dl', 8)"""
    d, pose = name.split('/', 1)
    side = ''
    if pose.endswith('_dl') or pose.endswith('_dr'):
        side = pose[-3:]; pose = pose[:-3]
    if '_f' in pose:
        t, f = pose.rsplit('_f', 1)
        if f.isdigit():
            return d, t, side, int(f)
    return d, pose, side, -1


def build(role, src_root, cache):
    j = json.load(open(os.path.join(W98A, role + '.json')))
    if 'frames' not in j:
        return None
    atlas = os.path.join(src_root, j['atlas'])
    parts = os.path.join(src_root, 'GameData', 'Sprites', 'W98A', role + '_parts.png')
    if not os.path.exists(parts):
        print('  no part map for', role); return None
    A = np.array(Image.open(atlas).convert('RGBA'))
    P = np.array(Image.open(parts).convert('L'))
    if P.shape != A.shape[:2]:
        print('  part map size differs for', role, P.shape, A.shape); return None
    fr = j['frames']
    groups = {}
    for name, v in fr.items():
        d, t, side, f = take_key(name)
        fam = t
        if not any(fam.startswith(h) for h in HELD_FAMS):
            continue
        groups.setdefault((d, t, side), []).append((f, name, v))
    out = {}
    for (d, t, side), items in groups.items():
        items.sort()
        lead = t.startswith('gk_dive_') or t.startswith('gk_fly') or t.startswith('gk_reach') or t.startswith('gk_stretch')
        prev = None
        for f, name, v in items:
            x, y, fl, w, h, ox, oy = v[:7]
            c = A[y:y + h, x:x + w]; p = P[y:y + h, x:x + w]
            if fl:
                c = c[:, ::-1]; p = p[:, ::-1]
            key = hashlib.md5(c.tobytes() + p.tobytes()).hexdigest()
            if key not in cache:
                bl, op = frame_blobs(c, p)
                cache[key] = (bl, centre_of(op))
            bl, cen = cache[key]
            pt, _ = pick(bl, cen, lead, prev, KEEP_DIVE if lead else KEEP)
            if pt is None:
                prev = None; continue
            prev = pt
            out[name] = [round(pt[0] + ox, 1), round(pt[1] + oy, 1), [[round(b[0] + ox, 1), round(b[1] + oy, 1), round(b[2], 1), b[3]] for b in bl]]
    return out


def sheet(out_png, role, takes, src_root, view='south'):
    j = json.load(open(os.path.join(W98A, role + '.json')))
    g = json.load(open(os.path.join(W98A, role + '_gloves.json')))['frames']
    A = Image.open(os.path.join(src_root, j['atlas'])).convert('RGBA')
    names = [n for n in j['frames'] if any(take_key(n)[1] == t for t in takes) and n.startswith(view + '/')]
    names.sort(key=lambda n: (take_key(n)[1], take_key(n)[2], take_key(n)[3]))
    cells = []
    from PIL import ImageDraw
    for n in names:
        x, y, fl, w, h, ox, oy = j['frames'][n][:7]
        c = A.crop((x, y, x + w, y + h))
        if fl: c = c.transpose(Image.FLIP_LEFT_RIGHT)
        cv = Image.new('RGBA', (200, 200), (40, 120, 40, 255)); cv.alpha_composite(c, (int(100 + ox), int(185 + oy)))
        dr = ImageDraw.Draw(cv)
        if n in g:
            ax, ay = g[n][0] + 100, g[n][1] + 185
            dr.ellipse((ax - 6, ay - 6, ax + 6, ay + 6), outline=(255, 255, 255, 255), fill=(250, 250, 250, 200))
            for b in g[n][2]:
                bx, by, r = b[0] + 100, b[1] + 185, b[2]
                dr.ellipse((bx - r, by - r, bx + r, by + r), outline=(255, 0, 255, 255))
        cells.append(cv.resize((300, 300), Image.NEAREST))
    W = 10
    s = Image.new('RGBA', (300 * W, 300 * ((len(cells) + W - 1) // W)), (0, 0, 0, 255))
    for i, c in enumerate(cells): s.paste(c, ((i % W) * 300, (i // W) * 300))
    s.save(out_png)
    print('sheet', out_png, len(cells))


def main():
    a = sys.argv[1:]
    src = ROOT
    if '--src' in a:
        i = a.index('--src'); src = a[i + 1]; del a[i:i + 2]
    view = 'south'
    if '--dir' in a:
        i = a.index('--dir'); view = a[i + 1]; del a[i:i + 2]
    if '--sheet' in a:
        i = a.index('--sheet'); sheet(a[i + 1], a[i + 2], a[i + 3:], src, view); return
    only = None
    if '--only' in a:
        i = a.index('--only'); only = a[i + 1]
    roles = sorted(f[:-5] for f in os.listdir(W98A) if f.startswith('keeper') and f.endswith('.json')
                   and not any(f.endswith(s) for s in ('_hands.json', '_heads.json', '_gloves.json')))
    cache = {}
    for r in roles:
        if only and r != only:
            continue
        out = build(r, src, cache)
        if out is None:
            continue
        n2 = sum(1 for v in out.values() if len(v[2]) >= 2)
        with open(os.path.join(W98A, r + '_gloves.json'), 'w', newline='\n') as f:
            json.dump({'about': 'v0.18 match-keepers: Tools/coupe/gk_gloves.py (the ball drawn in his gloves)', 'frames': out}, f, separators=(',', ':'))
        print(f'{r}: {len(out)} frames with gloves ({n2} with both drawn)')


if __name__ == '__main__':
    main()
