#!/usr/bin/env python3
"""COUPE 98 v0.18 - new 1998 French street life for the card store's window, drawn by PixelLab (owner: "Generate new 1998
French cars with PixelLab - side view with driving loops: hatchbacks, saloons, vans, a moped, a bus, no brand badges.
And pedestrians with walking loops"). New art: it goes in only with -pfstreet2 (off) until the owner picks.

  python Tools/wc98/ui/street_pixellab.py keys [names]     # still keys: /generate-image-v2, styled on v0.16's street sprites
  python Tools/wc98/ui/street_pixellab.py anim name=k ...  # the loop from key k of each: /animate-with-text-v3
  python Tools/wc98/ui/street_pixellab.py build            # the picked loops -> GameData/UI/store/street/v18_*.png + street2.json

Keys and loops are kept in ArtWork/coupe/street_v018/. Every PixelLab call goes to ArtWork/pixellab_log.jsonl (plclient).
"""
import os, sys, json, concurrent.futures as cf
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Tools', 'pixellab'))
import plclient as pl  # noqa: E402

STREET = os.path.join(ROOT, 'GameData', 'UI', 'store', 'street')
OUT = os.path.join(ROOT, 'ArtWork', 'coupe', 'street_v018')
NOBRAND = 'no badges, no logos, no text, no lettering, no number plate text'
CAR = 'side view, facing right, flat side-on profile, whole vehicle in frame, wheels on the ground, 1998 France, ' + NOBRAND
WALK = 'side view, facing right, full body, walking, feet on the ground, 1998 France, small pixel art street pedestrian, ' + NOBRAND

# name: (kind, size (w, h), the v0.16 sprite whose look it follows, description)
SPECS = {
    'hatch_red':    ('car', (96, 48), 'hatch_red', 'a small boxy late-1980s French three-door hatchback supermini, bright red paint, black plastic bumpers, square headlamps, ' + CAR),
    'hatch_white':  ('car', (96, 48), 'hatch_white', 'a small rounded 1990s French five-door hatchback, white paint, grey bumpers, ' + CAR),
    'hatch_green':  ('car', (96, 48), 'hatch_blue', 'a small 1990s French hatchback with a sloping tailgate, dark racing green paint, ' + CAR),
    'saloon_blue':  ('car', (96, 48), 'saloon_grey', 'a 1990s French four-door family saloon car with a long boot, metallic blue-grey paint, ' + CAR),
    'saloon_wine':  ('car', (96, 48), 'saloon_black', 'a 1990s French executive saloon car, four doors, burgundy paint, chrome trim, ' + CAR),
    'van_white':    ('car', (96, 48), 'van_white', 'a small 1990s French delivery van, tall boxy body, sliding side door, plain white, ' + CAR),
    'van_yellow':   ('car', (96, 48), 'van_yellow', 'a small 1990s French post van, tall boxy body, plain sunflower yellow with a thin blue stripe, ' + CAR),
    'moped':        ('bike', (48, 48), 'moped', 'a man riding a 1990s French moped (a small step-through mofa with pedals), open-face helmet, jacket, ' + CAR),
    'bus':          ('bus', (192, 64), 'bus', 'a long 1990s Paris city bus, green lower body and cream upper body, big side windows, two doors, ' + CAR),
    'man_coat':     ('walk', (48, 48), 'man_navy', 'a man in a beige trench coat and dark trousers, ' + WALK),
    'woman_bag':    ('walk', (48, 48), 'woman_dress', 'a woman in a light summer dress carrying a string shopping bag with a baguette, ' + WALK),
    'boy_shirt':    ('walk', (48, 48), 'kid_ball', 'a teenage boy in a plain royal blue football shirt, white shorts, trainers, ' + WALK),
    'old_lady':     ('walk', (48, 48), 'old_man', 'an old lady in a grey coat and headscarf pulling a tartan shopping trolley, ' + WALK),
    'suit_case':    ('walk', (48, 48), 'man_beret', 'a businessman in a grey suit carrying a briefcase, ' + WALK),
    'girl_flag':    ('walk', (48, 48), 'fan_flag', 'a young woman with blue white red face paint waving a small French tricolour flag, ' + WALK),
}
ACTION = {
    'car': 'driving steadily to the right along a flat street, the wheels turning round, the body rocking very slightly on its springs; the car stays the same size and shape',
    'bus': 'driving steadily to the right along a flat street, the wheels turning round, the body rocking very slightly; the bus stays the same size and shape',
    'bike': 'riding steadily to the right, the wheels turning, the rider sitting still on the moped; same size and shape',
    'walk': 'walking to the right at an easy pace, a full looping walk cycle, arms swinging, side view',
}


def first_frame(name):
    """frame 0 of a v0.16 street sprite strip"""
    sp = SPECS[name][2]
    J = json.load(open(os.path.join(STREET, 'street.json')))
    for v in J['vehicles'] + J['walkers']:
        if v['tex'] == 'street/%s.png' % sp:
            return Image.open(os.path.join(STREET, sp + '.png')).convert('RGBA').crop((0, 0, int(v['w']), int(v['h'])))
    raise KeyError(sp)


def on_canvas(img, w, h):
    cv = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    cv.paste(img, ((w - img.width) // 2, h - img.height), img)
    return cv


def keys(name, seed):
    kind, (w, h), _, desc = SPECS[name]
    ref = first_frame(name)
    s = min(w / ref.width, h / ref.height, 2.0)
    style = on_canvas(ref.resize((max(1, int(ref.width * s)), max(1, int(ref.height * s))), Image.NEAREST), w, h)
    body = {'description': desc, 'image_size': {'width': w, 'height': h}, 'seed': seed, 'no_background': True,
            'style_image': {'image': pl.b64img(style), 'size': {'width': w, 'height': h}},
            'style_options': {'color_palette': True, 'outline': True, 'detail': False, 'shading': True}}
    r = pl.run_job('/generate-image-v2', body, tag='v018_street_key_' + name)
    d = os.path.join(OUT, 'keys', name); os.makedirs(d, exist_ok=True)
    ims = [pl.to_img(x) for x in r['images']]
    for k, im in enumerate(ims):
        im.save(os.path.join(d, '%02d.png' % k))
    return name, len(ims)


def anim(name, k, seed, take=0):
    kind = SPECS[name][0]
    ff = Image.open(os.path.join(OUT, 'keys', name, '%02d.png' % k)).convert('RGBA')
    fc = 8 if kind == 'walk' else 4 if kind != 'bike' else 4
    body = {'first_frame': pl.b64img(ff), 'action': ACTION[kind], 'frame_count': fc, 'seed': seed, 'no_background': True}
    r = pl.run_job('/animate-with-text-v3', body, tag='v018_street_loop_%s_k%02d_t%d' % (name, k, take))
    ims = [pl.to_img(x) for x in r['images']]
    d = os.path.join(OUT, 'loops', '%s_k%02d_t%d' % (name, k, take)); os.makedirs(d, exist_ok=True)
    for i, im in enumerate(ims):
        im.save(os.path.join(d, '%02d.png' % i))
    return name, k, len(ims)


def sheet(folder, out, scale=3):
    """a contact sheet of every PNG under folder/<sub>/ (one row per sub-folder)"""
    subs = sorted(d for d in os.listdir(folder) if os.path.isdir(os.path.join(folder, d)))
    rows = []
    for s in subs:
        fs = sorted(f for f in os.listdir(os.path.join(folder, s)) if f.endswith('.png'))
        rows.append([Image.open(os.path.join(folder, s, f)).convert('RGBA') for f in fs])
    cw = max((im.width for r in rows for im in r), default=1) * scale + 8
    ch = max((im.height for r in rows for im in r), default=1) * scale + 8
    n = max((len(r) for r in rows), default=1)
    S = Image.new('RGBA', (cw * n + 160, ch * len(rows)), (58, 64, 72, 255))
    from PIL import ImageDraw
    dr = ImageDraw.Draw(S)
    for y, (s, r) in enumerate(zip(subs, rows)):
        dr.text((4, y * ch + 4), s, fill=(255, 255, 255, 255))
        for x, im in enumerate(r):
            S.alpha_composite(im.resize((im.width * scale, im.height * scale), Image.NEAREST), (160 + x * cw, y * ch + 4))
    S.save(out)


def build(picks):
    """picks: name -> (key, take); each loop (its frames after the key) cut to the frames' common box, bottom on the
    ground, into a strip GameData/UI/store/street/v18_<name>.png, and street2.json (read by -pfstreet2)"""
    J = {'comment': 'v0.18 new street life drawn by PixelLab (Tools/wc98/ui/street_pixellab.py); the game reads it only with -pfstreet2.',
         'only': True, 'slots': {'car': 1.35, 'walk': 1.4, 'bike': 1.3}, 'vehicles': [], 'walkers': []}
    for name, (k, t) in picks.items():
        kind = SPECS[name][0]
        d = os.path.join(OUT, 'loops', '%s_k%02d_t%d' % (name, k, t))
        fs = sorted(f for f in os.listdir(d) if f.endswith('.png'))
        fr = [np.asarray(Image.open(os.path.join(d, f)).convert('RGBA')) for f in fs[1:]] or [np.asarray(Image.open(os.path.join(d, fs[0])).convert('RGBA'))]
        fr = [np.where(f[..., 3:4] >= 128, np.concatenate([f[..., :3], np.full(f.shape[:2] + (1,), 255, np.uint8)], 2), 0).astype(np.uint8) for f in fr]
        a = np.zeros(fr[0].shape[:2], bool)
        for f in fr:
            a |= f[..., 3] > 0
        ys, xs = np.nonzero(a)
        x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
        w, h = int(x1 - x0), int(y1 - y0)
        strip = np.zeros((h, w * len(fr), 4), np.uint8)
        for i, f in enumerate(fr):
            strip[:, i * w:(i + 1) * w] = f[y0:y1, x0:x1]
        tex = 'street/v18_%s.png' % name
        Image.fromarray(strip, 'RGBA').save(os.path.join(STREET, 'v18_%s.png' % name))
        e = {'tex': tex, 'n': len(fr), 'w': w, 'h': h}
        if kind == 'walk':
            e.update({'speed': 17 + sum(map(ord, name)) % 7, 'stride': 4.0})
            J['walkers'].append(e)
        else:
            e.update({'kind': 'bike' if kind == 'bike' else 'car', 'wheel': 0.1 if kind != 'bike' else 0.14, 'weight': 0.5 if kind == 'bus' else 1})
            J['vehicles'].append(e)
        print(name, 'frames', len(fr), 'size', w, h)
    json.dump(J, open(os.path.join(STREET, 'street2.json'), 'w'), indent=1)


if __name__ == '__main__':
    cmd = sys.argv[1] if len(sys.argv) > 1 else 'keys'
    if cmd == 'keys':
        names = sys.argv[2:] or list(SPECS)
        with cf.ThreadPoolExecutor(8) as ex:
            fs = [ex.submit(keys, n, 1998 + i) for i, n in enumerate(names)]
            for f in cf.as_completed(fs):
                try: print(*f.result(), flush=True)
                except Exception as e: print('FAILED', e, flush=True)
        sheet(os.path.join(OUT, 'keys'), os.path.join(OUT, 'keys_sheet.png'))
    elif cmd == 'anim':
        jobs = []
        for a in sys.argv[2:]:
            n, k = a.split('=')
            for t in (0, 1):
                jobs.append((n, int(k), 980 + t, t))
        with cf.ThreadPoolExecutor(8) as ex:
            fs = [ex.submit(anim, *j) for j in jobs]
            for f in cf.as_completed(fs):
                try: print(*f.result(), flush=True)
                except Exception as e: print('FAILED', e, flush=True)
        sheet(os.path.join(OUT, 'loops'), os.path.join(OUT, 'loops_sheet.png'))
    elif cmd == 'build':
        picks = {}
        for a in sys.argv[2:]:
            n, kt = a.split('=')
            k, t = kt.split(':') if ':' in kt else (kt, '0')
            picks[n] = (int(k), int(t))
        build(picks)
    elif cmd == 'sheet':
        sheet(os.path.join(OUT, 'keys'), os.path.join(OUT, 'keys_sheet.png'))
        if os.path.isdir(os.path.join(OUT, 'loops')):
            sheet(os.path.join(OUT, 'loops'), os.path.join(OUT, 'loops_sheet.png'))
