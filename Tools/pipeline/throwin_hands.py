"""v0.16 throw-in hands: where the ball sits in the thrower's hands, every frame of every throw-in take in every view.

Owner: "The ball on throw-ins is not even in his hands." The W98A player atlas has no hand anchors, so the held ball was
drawn in front of his chest. This finds the hands in the drawings themselves: the skin of the arms is the part of the
figure furthest from his shirt (the arms are raised over his head, swung back behind it, then thrown forward), and the
ball sits just beyond the hands. Frames where the hands are hidden behind his head (seen from the front) or in front of
him (seen from behind) are marked "behind" so the ball is drawn behind the body there.

    python Tools/pipeline/throwin_hands.py [--sheet out.png]

Writes GameData/Match/throwin_hands.json: { "<view>/<take>_fNN": [x, y, behind], ... } in atlas texels from the feet
(the frame's own placement), as PFSetPiece.cpp SetPieceHands() reads them.
"""
import json, os, sys
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
BALL_R = 6.7          # the drawn ball's radius in atlas texels (16 x 0.56 sprite px x 1.5 texels / 2)
TAKES = ['throwin', 'throwin_00', 'throwin_01', 'throwin_02', 'throwin_03']
FRONT = ('south', 'south-east', 'south-west')
BACK = ('north', 'north-east', 'north-west')


def skin(r, g, b):
    return r > 150 and 25 < r - g < 110 and g - b > 8 and g > 70


def frame_image(atlas, fr):
    ax, ay, fl, w, h, ox, oy = fr
    im = atlas.crop((ax, ay, ax + w, ay + h))
    if fl:
        im = im.transpose(Image.FLIP_LEFT_RIGHT)
    return im, ox, oy


def anchor(im, ox, oy):
    w, h = im.size
    px = im.load()
    solid, skins, shirt = [], [], []
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a < 128:
                continue
            solid.append((x, y))
            if skin(r, g, b):
                skins.append((x, y))
    if not solid:
        return None
    ys = sorted(p[1] for p in solid)
    top, foot = ys[0], ys[-1]
    tall = max(1, foot - top)
    # the shirt: opaque, not skin, in the band 30-55% of the way down from the top of the figure
    for (x, y) in solid:
        if top + 0.30 * tall <= y <= top + 0.55 * tall:
            r, g, b, a = px[x, y]
            if not skin(r, g, b):
                shirt.append((x, y))
    if not shirt:
        shirt = solid
    cx = sum(p[0] for p in shirt) / len(shirt)
    cy = sum(p[1] for p in shirt) / len(shirt)
    upper = [p for p in skins if p[1] < cy + 0.05 * tall]
    if len(upper) < 6:
        return (cx + ox, top + oy - BALL_R * 0.6, 1)
    far = sorted(upper, key=lambda p: -((p[0] - cx) ** 2 + (p[1] - cy) ** 2))[:10]
    hx = sum(p[0] for p in far) / len(far)
    hy = sum(p[1] for p in far) / len(far)
    # the ball just beyond the hands, away from his chest
    dx, dy = hx - cx, hy - cy
    L = max(1e-3, (dx * dx + dy * dy) ** 0.5)
    bx, by = hx + dx / L * BALL_R * 0.55, hy + dy / L * BALL_R * 0.55
    return (bx + ox, by + oy, 0)


def main():
    meta = json.load(open(os.path.join(ROOT, 'GameData/Sprites/W98A/player.json')))
    atlas = Image.open(os.path.join(ROOT, meta['atlas'])).convert('RGBA')
    frames, anims = meta['frames'], meta['anims']
    out = {}
    sheet_rows = []
    for take in TAKES:
        a = anims.get(take)
        if not a:
            continue
        ev = a.get('ev', 9)
        ev_dir = a.get('ev_dir', {})
        for view in sorted(set(k.split('/')[0] for k in frames)):
            e = ev_dir.get(view, ev)
            row = []
            for f in range(a['n']):
                key = '%s/%s_f%02d' % (view, take, f)
                if key not in frames:
                    continue
                im, ox, oy = frame_image(atlas, frames[key])
                r = anchor(im, ox, oy)
                if r is None:
                    continue
                bx, by, behind = r
                head_top = oy + min(y for x in range(im.size[0]) for y in range(im.size[1]) if im.getpixel((x, y))[3] >= 128)
                # seen from the front the ball goes behind his head while he swings it back (it is below the top of his
                # head and within his outline); seen from behind it is in front of him (hidden) from the swing to the release
                if view in FRONT and 3 <= f < e and by > head_top + 2:
                    behind = 1
                if view in BACK and f >= e - 2:
                    behind = 1
                out[key] = [round(bx, 1), round(by, 1), behind]
                row.append((im, ox, oy, bx, by, behind, f >= e))
            if take == 'throwin_00' or take == 'throwin_02':
                sheet_rows.append((take + ' ' + view, row))
    dst = os.path.join(ROOT, 'GameData/Match/throwin_hands.json')
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, 'w') as fh:
        json.dump(out, fh, separators=(',', ':'), sort_keys=True)
    print('wrote %d anchors to %s' % (len(out), dst))
    if '--sheet' in sys.argv:
        from PIL import ImageDraw
        W, H = 90, 130
        sh = Image.new('RGBA', (W * 15, H * len(sheet_rows)), (40, 120, 40, 255))
        d = ImageDraw.Draw(sh)
        for r, (name, row) in enumerate(sheet_rows):
            for j, (im, ox, oy, bx, by, behind, released) in enumerate(row):
                X, Y = j * W + 45, r * H + 120
                ball = lambda: d.ellipse((X + bx - BALL_R, Y + by - BALL_R, X + bx + BALL_R, Y + by + BALL_R), fill=(250, 250, 250, 255) if not released else (250, 250, 250, 70), outline=(0, 0, 0, 255))
                if behind:
                    ball()
                sh.paste(im, (int(X + ox), int(Y + oy)), im)
                if not behind:
                    ball()
            d.text((2, r * H + 2), name, fill=(255, 255, 0, 255))
        sh.save(sys.argv[sys.argv.index('--sheet') + 1])


if __name__ == '__main__':
    main()
