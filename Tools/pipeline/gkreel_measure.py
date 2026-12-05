"""Measures every keeper dive take as drawn (W98A keeper.json / keeper_back.json) for the -pfgkreel diagnosis.

  python -I Tools/pipeline/gkreel_measure.py <repo> <out.json>

Per frame (alpha > 0.4, flips applied, texels from the feet pivot, y down): the body's centre (cx, cy), the angle of its
long axis above the screen horizontal (ang), how long and thin it is (el = long / short axis) and its box. Per take:
the drawn travel from the first frame to the landing frame (dx sideways, dy up/down the screen), the body angle at full
stretch (the most stretched frame in the flight) and how far the top of the body moves up the screen.
"""
import json
import math
import sys

import numpy as np
from PIL import Image


def measure(root):
    out = {}
    for fn in ('keeper', 'keeper_back'):
        d = json.load(open(f'{root}/GameData/Sprites/W98A/{fn}.json'))
        im = np.array(Image.open(f'{root}/GameData/Sprites/W98A/{fn}.png').convert('RGBA'))
        view = 'south' if fn == 'keeper' else 'north'
        res = {}
        for an, a in d['anims'].items():
            if not an.startswith('gk_dive_') or an in ('gk_dive_high', 'gk_dive_low'):
                continue
            rows = []
            for i in range(a['n']):
                x, y, fl, w, h, ox, oy = d['frames'][f'{view}/{an}_f{i:02d}']
                al = im[y:y + h, x:x + w, 3].astype(float) / 255.
                if fl > 0.5:
                    al = al[:, ::-1]
                ys, xs = np.nonzero(al > 0.4)
                if len(xs) == 0:
                    rows.append(None)
                    continue
                px = xs + ox
                py = ys + oy
                cx, cy = px.mean(), py.mean()
                ev, evec = np.linalg.eigh(np.cov(np.vstack([px - cx, py - cy])))
                v = evec[:, 1]
                ang = math.degrees(math.atan2(-v[1], v[0]))
                if ang > 90:
                    ang -= 180
                if ang < -90:
                    ang += 180
                rows.append(dict(cx=round(float(cx), 1), cy=round(float(cy), 1), ang=round(ang, 1),
                                 el=round(math.sqrt(ev[1] / max(ev[0], 1e-6)), 2),
                                 top=int(py.min()), bot=int(py.max()), l=int(px.min()), r=int(px.max())))
            g = a.get('ground') or [0, a['n'] - 1, a['n'] - 1]
            s, l = g[0], g[1]
            f0, fl_ = rows[0], rows[l]
            flight = [(k, rows[k]) for k in range(s, l + 1) if rows[k]]
            k_best, best = max(flight, key=lambda q: q[1]['el'])
            res[an] = dict(src=a['src'], n=a['n'], dt=a['dt'], ground=g,
                           dx=round(fl_['cx'] - f0['cx'], 1), dy=round(fl_['cy'] - f0['cy'], 1),
                           stretch_f=k_best, stretch_ang=best['ang'], stretch_el=best['el'],
                           stretch_dx=round(best['cx'] - f0['cx'], 1), stretch_dy=round(best['cy'] - f0['cy'], 1),
                           land_ang=fl_['ang'], rows=rows)
        out[fn] = res
    return out


if __name__ == '__main__':
    out = measure(sys.argv[1])
    json.dump(out, open(sys.argv[2], 'w'), indent=1)
    for fn, res in out.items():
        print('=====', fn)
        for an, r in res.items():
            print(f"{an:16s} {r['src']:30s} land f{r['ground'][1]:02d} travel dx {r['dx']:+6.1f} dy {r['dy']:+6.1f} | "
                  f"stretch f{r['stretch_f']:02d} ang {r['stretch_ang']:+6.1f} el {r['stretch_el']:.2f} at dx {r['stretch_dx']:+6.1f} dy {r['stretch_dy']:+6.1f} | land ang {r['land_ang']:+6.1f}")
