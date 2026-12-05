"""-pfholdfilm frames -> GIFs and key-frame strips (Tools/ue/gkhold_film.sh runs it).

  python -I Tools/pipeline/gkhold_gifs.py <shots_dir> <game.log> <out_dir> <label>
  python -I Tools/pipeline/gkhold_gifs.py --sheet <out_dir>          the contact sheet of every label's key frames

<out_dir>/<label>_<view>_<kind>_<A|B>.gif: A = the match camera (the 1920x1080 frame, middle 1280x720 at half size),
B = the close camera (the middle 640x360 at full size). 15 frames a second, one palette per GIF, no dithering, each frame
after the first stores only the changed pixels. Kept under 400 KB: fewer colours first, then smaller, then every other frame
(the same rule as the keeper take reel's GIFs)."""
import glob, json, os, re, sys
import numpy as np
from PIL import Image, ImageDraw

LIMIT = 400 * 1024
CLEAR = 255
SCENE = re.compile(r'PFHOLD scene (\d+) \| view (\w+) \| kind (\w+) \| variant (\w+)')
DONE = re.compile(r'PFHOLD scene (\d+) frames (\d+)')


def read_log(path):
    sc = {}
    for line in open(path, encoding='utf-8', errors='replace'):
        m = SCENE.search(line)
        if m: sc[int(m.group(1))] = dict(view=m.group(2), kind=m.group(3), variant=m.group(4)); continue
        m = DONE.search(line)
        if m and int(m.group(1)) in sc: sc[int(m.group(1))]['frames'] = int(m.group(2))
    return sc


def centre_of(files):
    """the middle of what moves in the clip (the keeper; everyone else stands still): the camera clamps near the goal, so
    the crop follows the action, not the screen's middle"""
    a = [np.asarray(Image.open(f).convert('L'), np.int16) for f in files[::4]]
    m = np.zeros(a[0].shape, bool)
    for b in a[1:]: m |= np.abs(b - a[0]) > 24
    ys, xs = np.nonzero(m)
    if len(xs) < 50: return a[0].shape[1] // 2, a[0].shape[0] // 2
    return int(np.median(xs)), int(np.median(ys)) - 20   # medians: the clock and a far man barely count


def frame_for(cam, im, c=None):
    im = im.convert('RGB'); cx, cy = c or (im.width // 2, im.height // 2)
    hw, hh = (640, 360) if cam == 'A' else (320, 180)
    cx, cy = min(max(cx, hw), im.width - hw), min(max(cy, hh), im.height - hh)
    if cam == 'A':
        c = im.crop((cx - 640, cy - 360, cx + 640, cy + 360))
        return c.resize((640, 360), Image.LANCZOS)
    return im.crop((cx - 320, cy - 180, cx + 320, cy + 180))


def save_gif(frames, path, fps=15):
    def attempt(fr, colours, dur, scale):
        if scale != 1: fr = [f.resize((int(f.width * scale), int(f.height * scale)), Image.LANCZOS) for f in fr]
        pick = fr[:: max(1, len(fr) // 6)][:6]
        mos = Image.new('RGB', (fr[0].width, fr[0].height * len(pick)))
        for i, f in enumerate(pick): mos.paste(f, (0, i * f.height))
        pal = mos.quantize(colors=colours, method=Image.MEDIANCUT)
        q = [np.array(f.quantize(palette=pal, dither=Image.Dither.NONE)) for f in fr]
        ims, prev = [], None
        palette = pal.getpalette()[:colours * 3] + [0] * (768 - colours * 3)
        for a in q:
            o = a.copy()
            if prev is not None: o[a == prev] = CLEAR
            prev = a
            im = Image.fromarray(o.astype(np.uint8), 'P'); im.putpalette(palette); ims.append(im)
        ims[0].save(path, save_all=True, append_images=ims[1:], duration=dur, loop=0, optimize=False, disposal=1, transparency=CLEAR)
        return os.path.getsize(path)
    for colours, step, scale in [(96, 1, 1.0), (64, 1, 1.0), (40, 1, 1.0), (32, 1, 0.85), (24, 1, 0.75), (24, 1, 0.66), (16, 1, 0.66), (24, 1, 0.55), (32, 2, 0.85), (24, 2, 0.66), (32, 3, 0.5)]:
        size = attempt(frames[::step], colours, int(round(1000 / fps * step)), scale)
        if size <= LIMIT: return dict(colours=colours, fps=round(fps / step, 1), scale=scale, bytes=size)
    return dict(over_limit=True, bytes=size)


def convert(shots, log, out, label):
    sc = read_log(log); os.makedirs(os.path.join(out, '_keys'), exist_ok=True); meta = {}
    for n, s in sorted(sc.items()):
        if not s.get('frames'): print('scene', n, 'not finished'); continue
        name = '%s_%s_%s' % (label, s['view'], s['kind'])
        for cam in ('A', 'B'):
            files = sorted(glob.glob(os.path.join(shots, 'ghold_%02d_%s_*.png' % (n, cam))))
            if not files: continue
            c = centre_of(files)
            fr = [frame_for(cam, Image.open(f), c) for f in files]
            info = save_gif(fr, os.path.join(out, '%s_%s.gif' % (name, cam)))
            meta['%s_%s' % (name, cam)] = dict(s, frames=len(fr), **info)
            print(name, cam, len(fr), 'frames', info)
            if cam == 'B':   # eight key frames for the contact sheet
                k = [fr[min(len(fr) - 1, int(i * (len(fr) - 1) / 7))] for i in range(8)]
                strip = Image.new('RGB', (320 * 8, 180))
                for i, f in enumerate(k): strip.paste(f.resize((320, 180), Image.LANCZOS), (320 * i, 0))
                strip.save(os.path.join(out, '_keys', name + '.png'))
    mp = os.path.join(out, '_keys', 'meta.json')
    allm = json.load(open(mp)) if os.path.exists(mp) else {}
    allm.update(meta); json.dump(allm, open(mp, 'w'), indent=1)


def sheet(out):
    keys = sorted(glob.glob(os.path.join(out, '_keys', '*.png')))
    order = {'none': 0, 'a': 1, 'b': 2, 'c': 3}
    keys.sort(key=lambda p: (order.get(os.path.basename(p).split('_')[0], 9), os.path.basename(p)))
    rows = [(os.path.basename(p)[:-4], Image.open(p)) for p in keys]
    W, H = 2560, 180
    sh = Image.new('RGB', (W + 220, (H + 4) * len(rows)), (24, 24, 24)); d = ImageDraw.Draw(sh)
    for i, (nm, im) in enumerate(rows):
        sh.paste(im, (220, i * (H + 4))); d.text((8, i * (H + 4) + 80), nm, fill=(240, 240, 240))
    sh = sh.resize((sh.width // 2, sh.height // 2), Image.LANCZOS)
    sh.save(os.path.join(out, 'gkhold_sheet.png'), optimize=True); print('sheet', sh.size)


if __name__ == '__main__':
    if sys.argv[1] == '--sheet': sheet(sys.argv[2])
    else: convert(*sys.argv[1:5])
