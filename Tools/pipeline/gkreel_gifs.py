"""The -pfgkreel / -pfreel frames -> GIFs, key frames, contact sheets and index.json (Tools/ue/gkreel.sh runs it per part).

  python -I Tools/pipeline/gkreel_gifs.py <shots_dir> <game.log> <out_dir> [game args]   one part: GIFs + key frames + meta
  python -I Tools/pipeline/gkreel_gifs.py --index <out_dir> <repo>                     contact sheets per category + index.json

<out_dir>/<category>/<take>_<A|B>[_gkside].gif: A = the match camera (the whole 1280x720 frame at half size), B = the close
camera (the middle 640x360 at full size). 15 frames a second, one palette per GIF, no dithering, and each frame after the
first stores only the pixels that changed (the rest transparent). Kept under 400 KB: fewer colours first, then smaller, then
every other frame.
"""
import glob
import json
import os
import re
import sys

import numpy as np
from PIL import Image, ImageDraw

LIMIT = 400 * 1024
CLEAR = 255   # the transparent palette index
SCENE = re.compile(r'PFGKREEL scene (\d+) \| view (\w+) \| cat (\S+) \| take (\S+) \| mode ([^|]+) \| keeper (\d+) team (\d+) \| (.*)$')
DONE = re.compile(r'PFGKREEL scene (\d+) frames (\d+)')


def read_log(path):
    scenes = {}
    for line in open(path, encoding='utf-8', errors='replace'):
        m = SCENE.search(line)
        if m:
            n = int(m.group(1))
            scenes[n] = dict(scene=n, view=m.group(2), category=m.group(3), take=m.group(4), mode=m.group(5).strip(),
                             note=m.group(8).strip())
            continue
        m = DONE.search(line)
        if m and int(m.group(1)) in scenes:
            scenes[int(m.group(1))]['frames'] = int(m.group(2))
    return scenes


def frame_for(cam, im):
    im = im.convert('RGB')
    if cam == 'A':
        return im.resize((im.width // 2, im.height // 2), Image.LANCZOS)
    cx, cy = im.width // 2, im.height // 2
    return im.crop((cx - 320, cy - 180, cx + 320, cy + 180))


def save_gif(frames, path, fps=15):
    def attempt(fr, colours, dur, scale):
        if scale != 1:
            fr = [f.resize((int(f.width * scale), int(f.height * scale)), Image.LANCZOS) for f in fr]
        # one palette for the whole clip, from a mosaic of some of its frames
        pick = fr[:: max(1, len(fr) // 6)][:6]
        mos = Image.new('RGB', (fr[0].width, fr[0].height * len(pick)))
        for i, f in enumerate(pick):
            mos.paste(f, (0, i * f.height))
        pal = mos.quantize(colors=colours, method=Image.MEDIANCUT)
        q = [np.array(f.quantize(palette=pal, dither=Image.Dither.NONE)) for f in fr]
        # every frame after the first keeps only the pixels that changed (the rest transparent over the last frame)
        ims, prev = [], None
        palette = pal.getpalette()[:colours * 3] + [0] * (768 - colours * 3)
        for a in q:
            o = a.copy()
            if prev is not None:
                o[a == prev] = CLEAR
            prev = a
            im = Image.fromarray(o.astype(np.uint8), 'P')
            im.putpalette(palette)
            ims.append(im)
        ims[0].save(path, save_all=True, append_images=ims[1:], duration=dur, loop=0, optimize=False, disposal=1, transparency=CLEAR)
        return os.path.getsize(path)

    tries = [(96, 1, 1.0), (64, 1, 1.0), (40, 1, 1.0), (32, 1, 0.85), (24, 1, 0.75), (32, 2, 0.85), (24, 2, 0.66), (32, 3, 0.5)]
    for colours, step, scale in tries:
        size = attempt(frames[::step], colours, int(round(1000 / fps * step)), scale)
        if size <= LIMIT:
            return dict(colours=colours, fps=round(fps / step, 1), scale=scale, bytes=size)
    return dict(colours=32, fps=round(fps / 3, 1), scale=0.5, bytes=size, over_limit=True)


def keyframes(frames, n=6):
    """n frames spread over the clip after the first second (the lead-in), for the contact sheet"""
    lead = min(len(frames) - 1, 12)
    span = frames[lead:] or frames
    return [span[min(len(span) - 1, int(i * (len(span) - 1) / max(1, n - 1)))] for i in range(n)]


def convert(shots, log, out, args):
    suffix = '_gktilt' if 'pfgkside=tilt' in args else '_gkside' if 'pfgkside' in args else ''
    scenes = read_log(log)
    os.makedirs(os.path.join(out, '_meta'), exist_ok=True)
    os.makedirs(os.path.join(out, '_keys'), exist_ok=True)
    for n, s in sorted(scenes.items()):
        if not s.get('frames'):
            print(f'scene {n} {s["take"]}: not finished, skipped')
            continue
        cat_dir = os.path.join(out, s['category'])
        os.makedirs(cat_dir, exist_ok=True)
        s['gifs'] = {}
        s['variant'] = suffix
        for cam in ('A', 'B'):
            files = sorted(glob.glob(os.path.join(shots, f'gkr_{n:04d}_{cam}_*.png')))
            if not files:
                continue
            fr = [frame_for(cam, Image.open(f)) for f in files]
            name = f'{s["take"]}_{cam}{suffix}.gif'
            info = save_gif(fr, os.path.join(cat_dir, name))
            s['gifs'][cam] = dict(path=f'{s["category"]}/{name}', frames=len(fr), **info)
            if cam == 'B':
                ks = keyframes(fr)
                strip = Image.new('RGB', (6 * 256, 144))
                for i, k in enumerate(ks):
                    strip.paste(k.resize((256, 144), Image.LANCZOS), (i * 256, 0))
                strip.save(os.path.join(out, '_keys', f'{s["category"]}__{s["take"]}{suffix}.png'))
        json.dump(s, open(os.path.join(out, '_meta', f'{s["category"]}__{s["take"]}{suffix}.json'), 'w'), indent=1)
        print(f'scene {n} {s["category"]}/{s["take"]}{suffix}: ' + ', '.join(f'{c} {g["frames"]} fr {g["bytes"] // 1024} KB' for c, g in s['gifs'].items()))


def duplicates(repo):
    """take -> the other takes of its set drawn with exactly the same frames (a "_flip" twin is the same drawing; the
    engine mirrors it by the side of the dive)"""
    out = {}
    for fn, view in (('keeper', 'front'), ('keeper_back', 'back'), ('player', 'outfield')):
        p = os.path.join(repo, 'GameData', 'Sprites', 'W98A', fn + '.json')
        if not os.path.exists(p):
            continue
        d = json.load(open(p))
        sig = {}
        for an, a in d['anims'].items():
            fr = tuple(tuple(v) for k, v in sorted(d['frames'].items()) if k.split('/', 1)[1].rsplit('_f', 1)[0] == an)
            sig.setdefault(fr, []).append(an)
        src = {an: a.get('src', '') for an, a in d['anims'].items()}
        for group in sig.values():
            for an in group:
                out[(view, an)] = dict(src=src.get(an, ''), same_frames_as=[g for g in group if g != an and re.search(r'_\d\d$', g)])
    return out


def index(out, repo):
    metas = [json.load(open(p)) for p in sorted(glob.glob(os.path.join(out, '_meta', '*.json')))]
    dup = duplicates(repo)
    outfield = not any(m['category'].startswith('dive') for m in metas)   # a -pfreel folder (no keeper dives in it)
    takes = {}
    for m in metas:
        key = (m['category'], m['take'])
        t = takes.setdefault(key, dict(category=m['category'], take=m['take'], view=m['view'], mode=m['mode'], note=m['note'], gifs={}))
        view_key = 'outfield' if outfield else m['view']
        d = dup.get((view_key, m['take']), {})
        t['source'] = d.get('src', '')
        t['same_frames_as'] = d.get('same_frames_as', [])
        t['approved_round'] = 'W98A set (round not recorded in the sprite JSON)'
        for cam, g in m.get('gifs', {}).items():
            t['gifs'][cam + m.get('variant', '')] = g['path']
            if not m.get('variant'):
                t['frames'] = g['frames']
    items = sorted(takes.values(), key=lambda t: (t['category'], t['take']))
    json.dump(dict(count=len(items), takes=items), open(os.path.join(out, 'index.json'), 'w'), indent=1)
    # a contact sheet per category: a row per take, six moments from the close camera
    cats = sorted({t['category'] for t in items})
    for c in cats:
        rows = [t for t in items if t['category'] == c]
        for part in range(0, len(rows), 40):
            chunk = rows[part:part + 40]
            sheet = Image.new('RGB', (200 + 6 * 256, 150 * len(chunk)), (24, 24, 24))
            dr = ImageDraw.Draw(sheet)
            for i, t in enumerate(chunk):
                p = os.path.join(out, '_keys', f'{c}__{t["take"]}.png')
                if os.path.exists(p):
                    sheet.paste(Image.open(p), (200, i * 150 + 3))
                dr.text((6, i * 150 + 8), t['take'], fill=(255, 255, 255))
                dr.text((6, i * 150 + 26), t.get('source', '')[:30], fill=(200, 200, 200))
                dr.text((6, i * 150 + 44), t['mode'][:30], fill=(200, 200, 120))
                if t.get('same_frames_as'):
                    dr.text((6, i * 150 + 62), 'same as ' + ','.join(x[-2:] for x in t['same_frames_as'])[:28], fill=(160, 160, 255))
            name = f'sheet_{c}.png' if len(rows) <= 40 else f'sheet_{c}_{part // 40 + 1}.png'
            sheet.save(os.path.join(out, c, name) if os.path.isdir(os.path.join(out, c)) else os.path.join(out, name))
    counts = {}
    for t in items:
        counts[t['category']] = counts.get(t['category'], 0) + 1
    print(json.dumps(counts, indent=1))


if __name__ == '__main__':
    if sys.argv[1] == '--index':
        index(sys.argv[2], sys.argv[3])
    else:
        convert(sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4] if len(sys.argv) > 4 else '')
