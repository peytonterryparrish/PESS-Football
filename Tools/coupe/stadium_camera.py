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
OUT = os.path.join(ROOT, 'GameData', 'UI', 'Squad3D', 'camera.json')

W, H = 1920, 1080
# the design: 25 degrees down, 150 m from a point 4 m past the centre spot
TH, DIST, TX = 25.0, 150.0, 4.0
RUN_X, RUN_Y = 54.5, 36.0          # pitch plus 2 m of run-off
NEAR_HALF_W, NEAR_Y = 650.0, 1050.0  # the near run-off corners land at x = cx +- 650, y = 1050
CX = 1225.0                          # middle of the pitch rectangle x 560..1890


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
    eye = np.array([round(TX - DIST * math.cos(th), 2), 0.0, round(DIST * math.sin(th), 2)])
    tgt = np.array([TX, 0.0, 0.0])
    f, r, u = basis(eye, tgt)
    d = np.array([-RUN_X, RUN_Y, 0.0]) - eye
    foc = NEAR_HALF_W / ((d @ r) / (d @ f))
    vfov = round(2 * math.degrees(math.atan(540.0 / foc)), 3)
    foc = 540.0 / math.tan(math.radians(vfov) / 2)
    yc = (d @ u) / (d @ f) * foc
    cy = round(NEAR_Y + yc, 1)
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
        'cx': CX,
        'cy': cy,
        'pitch': {'length': 105.0, 'width': 68.0},
        'projection': 'd=P-eye; fwd=normalize(target-eye); rt=(0,1,0); up=cross(fwd,rt); '
                      'px=cx+(d.rt)/(d.fwd)*focal_px; py=cy-(d.up)/(d.fwd)*focal_px; focal_px=540/tan(vfov/2)',
    }
    return cam


def check(cam):
    corners = np.array([[sx * RUN_X, sy * RUN_Y, 0] for sx in (-1, 1) for sy in (-1, 1)])
    p, _ = project(cam, corners)
    ok = (p[:, 0] >= 560).all() and (p[:, 0] <= 1890).all() and (p[:, 1] >= 70).all() and (p[:, 1] <= 1060).all()
    return p, ok


if __name__ == '__main__':
    cam = solve()
    p, ok = check(cam)
    for c, q in zip(['near-left', 'near-right', 'far-left', 'far-right'], [p[0], p[1], p[2], p[3]]):
        print(f'{c:10s} run-off corner -> ({q[0]:7.1f}, {q[1]:7.1f})')
    print('inside x 560..1890, y 70..1060:', ok)
    if not ok:
        sys.exit(1)
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w') as fh:
        json.dump(cam, fh, indent=2)
    print('wrote', OUT)
    print(json.dumps({k: cam[k] for k in ('eye', 'target', 'vfov_deg', 'hfov_deg', 'focal_px', 'cx', 'cy')}))
