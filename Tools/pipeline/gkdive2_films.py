"""-pfgkdive2 films: the keeper reel's close-camera frames (-pfgkreel -pfgkreelonly=dive -pfgkreeldistinct -pfgkreelboth)
-> true-colour animated WebP, the ball-at-contact check, and the contact sheet (Tools/ue/gkdive2_film.sh runs it per part).

  python -I Tools/pipeline/gkdive2_films.py <shots_dir> <game.log> <out_dir> <label>     one part: WebP + key frames + meta
  python -I Tools/pipeline/gkdive2_films.py --sheet <out_dir>                            contact sheets + contact.json

<out_dir>/<front|back>/<take>_<L|R>_<label>.webp: label "now" (the approved dive as the game draws it today) or "d2"
(-pfgkdive2). Camera B (2.2 times the match zoom), a still crop of the same place for both labels (he takes off in the
middle of camera B, which sits between his take-off and his landing), twice the size with nearest neighbour, 15 frames a
second, the best lossy quality under 800 KB.
The contact check: the reel logs where the ball is against his feet at the save (PFGKREEL contact, sprite texels) and Draw
logs the frame drawn (PFGKD2); the distance from the ball to the nearest pixel of that frame is measured in the atlas.
"""
import glob, json, os, re, sys
import numpy as np
from PIL import Image, ImageDraw

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
LIMIT = 800 * 1024
SCENE = re.compile(r'PFGKREEL scene (\d+) \| view (\w+) \| cat (\S+) \| take (\S+) \| mode ([^|]+) \| keeper (\d+) team (\d+) \| (.*)$')
DONE = re.compile(r'PFGKREEL scene (\d+) frames (\d+)')
CONTACT = re.compile(r'PFGKREEL contact (\d+) ball (\S+) (\S+) z (\S+) actT (\S+)')
DRAWN = re.compile(r'PFGKD2 pose (\S+) right (\d) ball (\S+) (\S+) z (\S+)')
# the crop in camera B at 1080 lines, around the screen's middle: he flies about 2 body lengths either way along the line
BOX = (-330, -250, 330, 190)


def read_log(path):
    sc, cur, want = {}, None, None
    for line in open(path, encoding='utf-8', errors='replace'):
        m = SCENE.search(line)
        if m:
            cur = int(m.group(1)); want = None
            sc[cur] = dict(scene=cur, view=m.group(2), cat=m.group(3), take=m.group(4), note=m.group(8).strip())
            continue
        m = DONE.search(line)
        if m and int(m.group(1)) in sc: sc[int(m.group(1))]['frames'] = int(m.group(2)); continue
        m = CONTACT.search(line)
        if m and int(m.group(1)) in sc:
            sc[int(m.group(1))]['contact'] = dict(ball=[float(m.group(2)), float(m.group(3))], z=float(m.group(4)), t=float(m.group(5)))
            want = int(m.group(1)); continue
        m = DRAWN.search(line)
        if m and want is not None:
            sc[want]['contact']['pose'] = m.group(1); sc[want]['contact']['right'] = int(m.group(2)); want = None
    return sc


def save_webp(frames, path, fps=15):
    dur = int(round(1000 / fps))

    def enc(q):
        frames[0].save(path, save_all=True, append_images=frames[1:], duration=dur, loop=0, quality=q, method=4, kmin=0, kmax=0)
        return os.path.getsize(path)
    if enc(92) <= LIMIT: return dict(quality=92, bytes=os.path.getsize(path))
    lo, hi = 30, 91
    while lo < hi:
        mid = (lo + hi + 1) // 2
        if enc(mid) <= LIMIT: lo = mid
        else: hi = mid - 1
    enc(lo)
    return dict(quality=lo, bytes=os.path.getsize(path), over_limit=os.path.getsize(path) > LIMIT)


def convert(shots, log, out, label):
    sc = read_log(log); meta = {}
    for n, s in sorted(sc.items()):
        if not s.get('frames'): print('scene', n, 'not finished'); continue
        files = sorted(glob.glob(os.path.join(shots, 'gkr_%04d_B_*.png' % n)))
        if not files: continue
        ims = [Image.open(f).convert('RGB') for f in files]
        W, H = ims[0].size; k = H / 1080.
        x0, y0, x1, y1 = [int(round(v * k)) for v in BOX]
        x0, x1 = x0 + W // 2, x1 + W // 2; y0, y1 = y0 + H // 2, y1 + H // 2
        z = 2 if H <= 800 else 1
        fr = [im.crop((x0, y0, x1, y1)) for im in ims]
        if z > 1: fr = [f.resize((f.width * z, f.height * z), Image.NEAREST) for f in fr]
        view = s['view']; side = s['cat'][-1]
        d = os.path.join(out, view); os.makedirs(os.path.join(d, '_keys'), exist_ok=True)
        name = '%s_%s_%s' % (s['take'], side, label)
        info = save_webp(fr, os.path.join(d, name + '.webp'))
        # six key frames for the sheet: from take-off to down
        ks = [fr[min(len(fr) - 1, int(len(fr) * q))] for q in (.3, .38, .46, .54, .62, .74)]
        st = Image.new('RGB', (ks[0].width * 6 // 2, ks[0].height // 2))
        for i, f in enumerate(ks): st.paste(f.resize((f.width // 2, f.height // 2), Image.LANCZOS), (i * f.width // 2, 0))
        st.save(os.path.join(d, '_keys', name + '.png'))
        meta[name] = dict(s, label=label, view=view, side=side, size=list(fr[0].size), nframes=len(fr), **info)
        print(view, name, len(fr), 'frames', info, flush=True)
    mp = os.path.join(out, 'films.json')
    allm = json.load(open(mp)) if os.path.exists(mp) else {}
    allm.update(meta); json.dump(allm, open(mp, 'w'), indent=1)


def contact(out):
    """ball to the nearest drawn pixel (and to the nearest glove-grey pixel) at the save, in sprite texels, per film"""
    meta = json.load(open(os.path.join(out, 'films.json')))
    W98 = os.path.join(ROOT, 'GameData', 'Sprites', 'W98A')
    sets = {}
    def get(role):
        if role not in sets:
            js = json.load(open(os.path.join(W98, role + '.json')))
            sets[role] = (js, np.array(Image.open(os.path.join(W98, role + '.png')).convert('RGBA')))
        return sets[role]
    res = {}
    for name, m in sorted(meta.items()):
        c = m.get('contact')
        if not c or 'pose' not in c: continue
        role = ('keeper_back' if m['view'] == 'back' else 'keeper') + ('_gkdive2' if m['label'] == 'd2' else '')
        js, at = get(role)
        shown = 'north' if m['view'] == 'back' else 'south'
        pose = c['pose']; right = c['right']
        key = '%s/%s' % (shown, pose)
        if m['label'] == 'd2' and key + ('_dr' if right else '_dl') in js['frames']: e = js['frames'][key + ('_dr' if right else '_dl')]; mir = False
        else: e = js['frames'].get(key); mir = bool(right)
        if not e: continue
        x, y, fl, w, h, ox, oy = e
        a = at[y:y + h, x:x + w]
        if fl > .5: a = a[:, ::-1]
        if mir: a = a[:, ::-1]; ox = -(ox + w)
        ys, xs = np.nonzero(a[..., 3] > 96)
        px, py = xs + ox + .5, ys + oy + .5
        bx, by = c['ball']
        dist = float(np.sqrt((px - bx) ** 2 + (py - by) ** 2).min()) if len(xs) else 999.
        rgb = a[ys, xs, :3].astype(int); grey = (np.abs(rgb - rgb.mean(1, keepdims=True)).max(1) < 14) & (rgb.mean(1) > 120)
        gd = float(np.sqrt((px[grey] - bx) ** 2 + (py[grey] - by) ** 2).min()) if grey.any() else 999.
        res[name] = dict(pose=pose, right=right, ball=[bx, by], z=c['z'], body_px=round(dist, 1), glove_px=round(gd, 1))
    json.dump(res, open(os.path.join(out, 'contact.json'), 'w'), indent=1)
    return res


def sheet(out):
    res = contact(out)
    for view in ('front', 'back'):
        keys = sorted(glob.glob(os.path.join(out, view, '_keys', '*_now.png')))
        rows = []
        for p in keys:
            b = os.path.basename(p)[:-8]
            q = os.path.join(out, view, '_keys', b + '_d2.png')
            if os.path.exists(q): rows.append((b, Image.open(p), Image.open(q)))
        if not rows: continue
        rw, rh = rows[0][1].size
        per = 24
        for part in range(0, len(rows), per):
            chunk = rows[part:part + per]
            sh = Image.new('RGB', (rw * 2 + 30, (rh + 18) * len(chunk) + 24), (22, 22, 22)); dr = ImageDraw.Draw(sh)
            dr.text((8, 4), 'today (approved, mirrored for screen-right)', fill=(240, 240, 240)); dr.text((rw + 38, 4), '-pfgkdive2 (redrawn along the goal line)', fill=(240, 240, 240))
            for i, (b, im0, im1) in enumerate(chunk):
                yy = 24 + i * (rh + 18)
                c0 = res.get(b + '_now', {}); c1 = res.get(b + '_d2', {})
                dr.text((8, yy), '%s   ball to body at the save: %s px today, %s px redrawn (glove %s / %s)' % (b, c0.get('body_px', '-'), c1.get('body_px', '-'), c0.get('glove_px', '-'), c1.get('glove_px', '-')), fill=(220, 220, 140))
                sh.paste(im0, (0, yy + 14)); sh.paste(im1, (rw + 30, yy + 14))
            nm = os.path.join(out, 'sheet_%s%s.png' % (view, '' if len(rows) <= per else '_%d' % (part // per + 1)))
            sh.save(nm, optimize=True); print('sheet', nm, sh.size)


if __name__ == '__main__':
    if sys.argv[1] == '--sheet': sheet(sys.argv[2])
    elif sys.argv[1] == '--contact': print(json.dumps(contact(sys.argv[2]), indent=1))
    else: convert(*sys.argv[1:5])
