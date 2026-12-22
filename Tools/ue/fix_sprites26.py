"""v0.26: repairs of existing drawings (run5/audit_sprites.md). Officials: missing flags, legs and boots put back from their own
other frames. Players and keepers: a torn or smeared frame shows its whole neighbour for that one step (the same rect, its own place)."""
import json, sys
import numpy as np
from PIL import Image
G = 'GameData/Sprites/'
def cells(n):
    im = Image.open(G + n + '.png').convert('RGBA'); return np.array(im), json.load(open(G + n + '.json'))['frames']
def cell(A, F, k): c, r, f = F[k]; assert not f, k; return A[r * 96:r * 96 + 96, c * 96:c * 96 + 96]
def yellow(a): r, g, b = (a[..., i].astype(int) for i in range(3)); return (a[..., 3] > 0) & (((r > 200) & (g > 90) & (b < 90)) | ((r > 180) & (b < 70) & (g > 60)) | ((r > 130) & (g < 95) & (b < 60) & (r - g > 50)))
def put(D, P, m, dx, dy, under=False):
    ys, xs = np.nonzero(m)
    for y, x in zip(ys, xs):
        Y, X = y + dy, x + dx
        if 0 <= Y < 96 and 0 <= X < 96 and not (under and D[Y, X, 3] > 0): D[Y, X] = P[y, x]
def box(x0, y0, x1, y1): m = np.zeros((96, 96), bool); m[y0:y1, x0:x1] = True; return m
# ---- the assistant (R02)
A, F = cells('R02'); c = lambda k: cell(A, F, k)
ef = c('east/lino_flag_up').copy(); em = (ef[..., 3] > 0) & box(22, 6, 46, 23) ; er = ef[:, ::-1].copy(); mr = em[:, ::-1]
put(c('south-east/lino_flag_up'), ef, em, -5, -3)
put(c('north-east/lino_flag_up'), er, mr, 5, 0)          # (mirrored: 95-47 = 48 is his hand)
n = c('north/lino_flag_up'); n[58:82, 59:] = 0; put(n, er, mr, 6, 3)
sr = c('south/run_contactR').copy(); fl = (sr[..., 3] > 0) & box(20, 60, 37, 80); cl = fl & yellow(sr); cl[:, 36:] = False
ys, xs = np.nonzero(cl); fx, fy, fw = xs.min(), ys.min(), xs.max() - xs.min() + 1; rv = sr[:, ::-1].copy(); rm = cl[:, ::-1]; rx = 95 - xs.max()
put(c('east/run_contactR'), rv, rm, 57 - rx, 52 - fy); put(c('east/run_passR'), rv, rm, 67 - rx, 29 - fy); put(c('east/run_contactL'), rv, rm, 65 - rx, 34 - fy); put(c('east/run_passL'), rv, rm, 58 - rx, 48 - fy)
s = c('south/run_contactL'); blob = box(22, 55, 40, 71) & (s[..., 3] > 0); s[blob] = 0; put(s, sr, fl, 3, -3, True)
wl, wr = c('east/walk_contactL'), c('east/walk_contactR'); L0, R0 = wl.copy(), wr.copy()
def grey(a): r, g, b = (a[..., i].astype(int) for i in range(3)); return (a[..., 3] > 0) & (abs(r - g) < 26) & (abs(g - b) < 26) & (r > 78) & (r < 175)
wl[grey(L0) & box(42, 66, 57, 88)] = 0; wr[grey(R0) & box(42, 70, 50, 84)] = 0
put(wl, R0, (R0[..., 3] > 0) & box(50, 63, 64, 90) & ~yellow(R0) & (~grey(R0) | box(50, 83, 64, 96)), -3, 0, True)
put(wr, L0, (L0[..., 3] > 0) & box(31, 66, 47, 92) & ~yellow(L0) & (~grey(L0) | box(31, 83, 42, 96)), 4, 0, True)
back = c('north/lino_flag_up').copy()
for k in ('north/run_contactR', 'north/run_contactL', 'north/run_passR', 'north/run_passL'): put(c(k), back, (back[..., 3] > 0) & box(42, 36, 57, 54), -1, 0)
Image.fromarray(A).save(G + 'R02.png', optimize=True)
# ---- the referee (R01): the front shin and boot
A, F = cells('R01'); a, b = c('east/run_contactR'), c('east/run_contactL').copy()
top = 66; b2 = (b[..., 3] > 0) & box(56, top, 70, 92); a[top:92, 50:64][a[top:92, 50:64, 3] > 0] = 0; put(a, b, b2, -3, 0)
Image.fromarray(A).save(G + 'R01.png', optimize=True)
# ---- players and keepers: whole neighbours for torn frames
def hold(role, pairs):
    p = G + 'W98A/' + role; T = open(p + '.json').read(); H = open(p + '_heads.json').read(); J, K = json.loads(T), json.loads(H); f, h = J['frames'], K['frames']; done = 0
    for k, src, mix in pairs:
        v, w = f[k][:], f[src]
        o = [w[5] + v[5] - v[5], w[6]] if mix is None else [w[5] + (v[5] - w[5]) * mix[0], w[6] + (v[6] - w[6]) * mix[1]]
        f[k] = w[:5] + [round(o[0], 2), round(o[1], 2)]; h[k] = h[src]; done += 1
    json.dump(J, open(p + '.json', 'w'), separators=(',', ':')); json.dump(K, open(p + '_heads.json', 'w'), separators=(',', ':')); print(role, done)
if '--hold' in sys.argv:
    hold('player_tk23', [('west/shot22_head_f08', 'west/shot22_head_f07', (0, .5)), ('south-west/shot22_head_f08', 'south-west/shot22_head_f07', (0, .5)), ('south-west/shot22_head_f11', 'south-west/shot22_head_f10', (0, .5)),
        ('south/shot22_place_f10', 'south/shot22_place_f09', None), ('south/go22_f06', 'south/go22_f05', None), ('south/go22_f12', 'south/go22_f11', None), ('north-east/idle_03_f00', 'north-east/idle_03_f01', None),
        ('south-west/shot22_power_f04', 'south-west/shot22_power_f03', None), ('south-west/shot22_place_f10', 'south-west/shot22_place_f09', None), ('east/shot22_power_f01', 'east/shot22_power_f00', None), ('east/shot22_pass_f01', 'east/shot22_pass_f00', None)])
    for l in 'ac':
        # the frame before it, at the height of the torn one, so the dive's path through the air keeps its line
        hold('keeper_gkhold_%s_gkdive2_moves2_gk22' % l, [('south/gk_dive_high_92_f09_dl', 'south/gk_dive_high_92_f10_dl', (1, .9)), ('south/gk_dive_high_91_f09_dl', 'south/gk_dive_high_91_f10_dl', (1, .9))])
        hold('keeper_back_gkhold_%s_gkdive2_moves2_gk22' % l, [('north/gk_dive_high_91_f09_dr', 'north/gk_dive_high_91_f10_dr', (1, .9)), ('north/gk_dive_high_92_f09_dl', 'north/gk_dive_high_92_f10_dl', (1, .9))])
    # north-east/sprint22_f09: a loose grey boot in the air
    from scipy import ndimage as nd
    p = G + 'W98A/player_tk23'; x, y, _, w, hh = json.load(open(p + '.json'))['frames']['north-east/sprint22_f09'][:5]; Image.MAX_IMAGE_PIXELS = None; im = np.array(Image.open(p + '.png').convert('RGBA')); q = im[y:y + hh, x:x + w]
    g = q[..., :3].astype(int); m = (q[..., 3] > 0) & (g.min(2) > 50) & (g.max(2) < 105) & (np.ptp(g, axis=2) < 28); m[:74] = False
    lab, nn = nd.label(m); sz = nd.sum(m, lab, range(1, nn + 1)); big = int(np.argmax(sz)) + 1; loose = nd.binary_dilation(lab == big, iterations=1) & (g.max(2) < 115) & (q[..., 3] > 0); loose[:74] = False; print('sprint: grey boot pixels', int(loose.sum()))
    assert 80 < loose.sum() < 260; q[loose] = 0; Image.fromarray(im).save(p + '.png')
    q[77:, 20:] = 0; Image.fromarray(im).save(p + '.png')   # (nothing of his own is under the raised boot in this frame)
