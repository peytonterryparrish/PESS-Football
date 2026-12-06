"""COUPE 98 Team screen: the camera for the stadium backdrop (GameData/UI/Squad3D/camera.json).

World axes (metres): x along the pitch toward the far goal, y across (positive = screen right),
z up, origin at the centre spot. The pitch is 105 x 68 (goal lines x = +-52.5, touchlines y = +-34).

A pinhole camera with an off-centre principal point (lens shift):
    d   = P - eye
    fwd = normalize(target - eye)
    rt  = (0, 1, 0)                      # the camera has no roll and looks straight up the pitch (eye.y = target.y = 0)
    up  = cross(fwd, rt)                  # (x fwd, y right, z up is left-handed, so this is +z-ish)
    xc, yc, zc = d.rt, d.up, d.fwd
    px  = cx + xc / zc * focal_px         # in 1920x1080 units
    py  = cy - yc / zc * focal_px
    focal_px = 540 / tan(vfov / 2)

Run it to (re)write camera.json; other stadium tools import `load()` and `project()`.
"""
import json, math, os, sys
import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
# v0.18: PF_SQUAD3D_SUB=v18 builds the closer camera's stadium into GameData/UI/Squad3D/v18/ (the game reads it unless
# -pfnoteamcam); without it everything is the v0.16 stadium in GameData/UI/Squad3D/ as before
SUB = os.environ.get('PF_SQUAD3D_SUB', '')
DIR = os.path.join(ROOT, 'GameData', 'UI', 'Squad3D', SUB) if SUB else os.path.join(ROOT, 'GameData', 'UI', 'Squad3D')
PREVIEW = os.path.join(ROOT, 'ArtWork', 'coupe', 'squad3d_v018' if SUB == 'v18' else 'squad3d_v015')
OUT = os.path.join(DIR, 'camera.json')

W, H = 1920, 1080
# v0.16 (owner: "it's a little too far. The camera needs to zoom in more on the field evenly ... and the player stickers
# will be a little bigger"): 24 degrees down, 160 m from a point 4 m past the centre spot, a long lens (focal 2400 px) and
# the middle of the formations (14 m into our half, on the pitch's centre line) on the middle of the screen right of the
# player column (x 1234, y 650). Our goal line sits just under the hint bar, the far goal at y ~ 296 with the far stand
# above it; the stickers are ~1.4x the v0.15 ones (1.3x from the lens, and 8.25 m tall instead of 7.5: STICKER_H).
TH, DIST, TX = 24.0, 160.0, 4.0
FOCAL = 2400.0
ANCHOR, ANCHOR_PX = (-14.0, 0.0), (1234.0, 650.0)
STICKER_H = 8.25                       # a sticker's height in metres (PFNation::Slot3D reads it from camera.json)
VIEW = (560.0, 110.0, 1905.0, 1012.0)  # where every sticker (and its name plate) must fit: right of the player column, between the bars
CARD_H_PX = 0.0                        # v0.18: every sticker the same height on screen (0: the v0.16 perspective size)
if SUB == 'v18':
    # v0.18 (owner: "The camera can be positioned maybe 15% closer to make the cards a little bit bigger. The forwards' cards
    # are smaller than the goalkeeper's. Make them all the same size and 15 to 20% bigger"): 142 m out instead of 160 and
    # 21 degrees down instead of 24, so the formation's middle is 1.15x as big on screen while the far stand stays in
    # view; every sticker 178 px tall (the keeper's was 151, a forward's 108: +18% on the biggest)
    TH, DIST, ANCHOR_PX, CARD_H_PX = 21.0, 142.0, (1234.0, 630.0), 178.0
# PFWorld::FormationSlots: x 0 own goal .. 1 their goal, y -1..1 across; world = (-46.5 + 90 x, 27 y)
FORMS = {
    '4-4-2': [(0.0, 0), (0.18, -0.85), (0.15, -0.3), (0.15, 0.3), (0.18, 0.85), (0.44, -0.85), (0.40, -0.3), (0.40, 0.3), (0.44, 0.85), (0.72, -0.25), (0.72, 0.25)],
    '4-3-3': [(0.0, 0), (0.18, -0.85), (0.15, -0.3), (0.15, 0.3), (0.18, 0.85), (0.42, -0.5), (0.38, 0), (0.42, 0.5), (0.68, -0.8), (0.74, 0), (0.68, 0.8)],
    '5-3-2': [(0.0, 0), (0.22, -0.95), (0.14, -0.45), (0.12, 0), (0.14, 0.45), (0.22, 0.95), (0.42, -0.5), (0.40, 0), (0.42, 0.5), (0.72, -0.25), (0.72, 0.25)],
}


def basis(eye, tgt):
    eye = np.asarray(eye, float); tgt = np.asarray(tgt, float)
    f = tgt - eye; f /= np.linalg.norm(f)
    r = np.array([0.0, 1.0, 0.0])
    r = r - f * (r @ f); r /= np.linalg.norm(r)
    u = np.cross(f, r)
    return f, r, u


def project(cam, P):
    """P: (..., 3) world points -> (..., 2) pixel coords in 1920x1080 units, and depth (..., )."""
    P = np.asarray(P, float)
    f, r, u = basis(cam['eye'], cam['target'])
    d = P - np.asarray(cam['eye'], float)
    zc = d @ f; xc = d @ r; yc = d @ u
    foc = cam['focal_px']
    return np.stack([cam['cx'] + xc / zc * foc, cam['cy'] - yc / zc * foc], -1), zc


def unproject_ground(cam, px, py):
    """pixel coords (1920x1080 units) -> world (x, y) where the ray meets z = 0."""
    f, r, u = basis(cam['eye'], cam['target'])
    foc = cam['focal_px']
    dx = (np.asarray(px, float) - cam['cx']) / foc
    dy = -(np.asarray(py, float) - cam['cy']) / foc
    D = f + dx[..., None] * r + dy[..., None] * u
    e = np.asarray(cam['eye'], float)
    t = -e[2] / D[..., 2]
    G = e + t[..., None] * D
    return G[..., 0], G[..., 1], t


def load(path=OUT):
    with open(path) as fh:
        return json.load(fh)


def solve():
    th = math.radians(TH)
    eye = np.array([round(TX - DIST * math.cos(th), 3), 0.0, round(DIST * math.sin(th), 3)])
    tgt = np.array([TX, 0.0, 0.0])
    f, r, u = basis(eye, tgt)
    vfov = round(2 * math.degrees(math.atan(540.0 / FOCAL)), 4)
    foc = 540.0 / math.tan(math.radians(vfov) / 2)
    d = np.array([ANCHOR[0], ANCHOR[1], 0.0]) - eye
    cx = round(ANCHOR_PX[0] - (d @ r) / (d @ f) * foc, 2)
    cy = round(ANCHOR_PX[1] + (d @ u) / (d @ f) * foc, 2)
    cam = {
        'comment': 'COUPE 98 Team screen camera. World metres: x along the pitch toward the far goal, y across '
                   '(+ = screen right), z up, origin = centre spot. Pixel coords are in 1920x1080 units '
                   '(the backdrop PNGs are 960x540: divide by 2). See Tools/coupe/stadium_camera.py for the projection.',
        'image_size': [W, H],
        'eye': [float(eye[0]), 0.0, float(eye[2])],
        'target': [TX, 0.0, 0.0],
        'up_hint': [0.0, 0.0, 1.0],
        'vfov_deg': vfov,
        'hfov_deg': round(2 * math.degrees(math.atan(960.0 / foc)), 4),
        'focal_px': round(foc, 4),
        'cx': cx,
        'cy': cy,
        'sticker_h_m': STICKER_H,
        **({'card_h_px': CARD_H_PX} if CARD_H_PX > 0 else {}),
        'pitch': {'length': 105.0, 'width': 68.0},
        'projection': 'd=P-eye; fwd=normalize(target-eye); rt=(0,1,0); up=cross(fwd,rt); '
                      'px=cx+(d.rt)/(d.fwd)*focal_px; py=cy-(d.up)/(d.fwd)*focal_px; focal_px=540/tan(vfov/2)',
    }
    return cam


def sticker_boxes(cam, form):
    """every place's sticker as (x0, y0, x1, y1) in 1920x1080 units as PFNation::Slot3D stands it, with its name plate"""
    out = []
    for sx, sy in FORMS[form]:
        X, Y = -46.5 + sx * 90.0, sy * 27.0
        q, _ = project(cam, [[X, Y, 0.0], [X, Y, STICKER_H]])
        wc = (q[0, 1] - q[1, 1]) * 0.75 if CARD_H_PX <= 0 else CARD_H_PX * 0.75
        out.append((q[0, 0] - wc / 2, q[0, 1] - wc * 4 / 3, q[0, 0] + wc / 2, q[0, 1] + 32))
    return out


def check(cam):
    corners = np.array([[sx * 52.5, sy * 34.0, 0] for sx in (-1, 1) for sy in (-1, 1)])
    p, _ = project(cam, corners)
    ok = True
    for fm in FORMS:
        b = np.array(sticker_boxes(cam, fm))
        inside = bool((b[:, 0] >= VIEW[0]).all() and (b[:, 1] >= VIEW[1]).all() and (b[:, 2] <= VIEW[2]).all() and (b[:, 3] <= VIEW[3]).all())
        print(f'{fm}: stickers x {b[:, 0].min():.0f}..{b[:, 2].max():.0f}, y {b[:, 1].min():.0f}..{b[:, 3].max():.0f}, '
              f'widths {(b[:, 2] - b[:, 0]).min():.0f}..{(b[:, 2] - b[:, 0]).max():.0f}, inside {VIEW}: {inside}')
        ok &= inside
    return p, ok


if __name__ == '__main__':
    cam = solve()
    p, ok = check(cam)
    for c, q in zip(['near-left', 'near-right', 'far-left', 'far-right'], [p[0], p[1], p[2], p[3]]):
        print(f'{c:10s} pitch corner -> ({q[0]:7.1f}, {q[1]:7.1f})')
    if not ok:
        sys.exit(1)
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w') as fh:
        json.dump(cam, fh, indent=2)
    print('wrote', OUT)
    print(json.dumps({k: cam[k] for k in ('eye', 'target', 'vfov_deg', 'hfov_deg', 'focal_px', 'cx', 'cy')}))
