"""Check GameData/UI/Squad3D/camera.json against the Blender render it is supposed to match.

    python Tools/coupe/stadium_verify.py <render_dir>

1. Projects the advertising boards' bottom and top edges (x = +-57, y = +-38, z = 0 and 0.9) with camera.json
   and measures the distance to the board pixels Blender rendered (id.png, kind 11). Pass: mean < 0.5 px and 95th percentile <= 1 px (960 grid).
2. Draws the pitch lines / boxes / circle and the board edges from camera.json in red over the clay render and over
   stadium_base.png: ArtWork/coupe/squad3d_v015/verify_clay.png, verify_base.png.
"""
import os, sys
import numpy as np, cv2
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(__file__))
from stadium_camera import load, project, ROOT  # noqa: E402

K_BOARD = 11


def pitch_polylines():
    HL, HW = 52.5, 34.0
    P = []
    def seg(a, b, n=60): P.append(np.c_[np.linspace(a[0], b[0], n), np.linspace(a[1], b[1], n), np.zeros(n)])
    seg((-HL, -HW), (HL, -HW)); seg((-HL, HW), (HL, HW)); seg((-HL, -HW), (-HL, HW)); seg((HL, -HW), (HL, HW)); seg((0, -HW), (0, HW))
    for s in (-1, 1):
        for d, w in ((16.5, 20.16), (5.5, 9.16)):
            seg((s * HL, -w), (s * (HL - d), -w)); seg((s * (HL - d), -w), (s * (HL - d), w)); seg((s * (HL - d), w), (s * HL, w))
    t = np.linspace(0, 2 * np.pi, 120); P.append(np.c_[9.15 * np.cos(t), 9.15 * np.sin(t), np.zeros_like(t)])
    return P


def board_polylines(z):
    XB, YB = 57.0, 38.0
    out = []
    for a, b in [((XB, -YB + 4), (XB, YB - 4)), ((XB - 4, YB), (-XB + 4, YB)), ((-XB + 4, -YB), (XB - 4, -YB))]:
        n = 200
        out.append(np.c_[np.linspace(a[0], b[0], n), np.linspace(a[1], b[1], n), np.full(n, z)])
    return out


def main(rd):
    cam = load()
    idr = cv2.imread(os.path.join(rd, 'id.png'), cv2.IMREAD_UNCHANGED)[..., ::-1].astype(np.float64) / 65535.0
    kind = np.rint(idr[..., 0] * 32).astype(int)
    board = kind == K_BOARD
    # distance (in 960 px) from each board pixel... the other way round: from every projected edge sample to the
    # nearest board pixel; samples hidden behind something (not adjacent to any board pixel) are skipped
    dt = cv2.distanceTransform((~board).astype(np.uint8), cv2.DIST_L2, 5)
    errs = []
    for z in (0.02, 0.88):
        for pl in board_polylines(z):
            q, depth = project(cam, pl)
            q = q / 2.0 - 0.5     # 960 grid, pixel-centre coordinates
            ok = (q[:, 0] >= 0) & (q[:, 0] < 959) & (q[:, 1] >= 0) & (q[:, 1] < 539)
            for x, y in q[ok]:
                d = dt[int(round(y)), int(round(x))]
                if d < 3: errs.append(d)
    errs = np.array(errs)
    print(f'board edge samples: {len(errs)}, distance to rendered board pixels: mean {errs.mean():.2f} px, '
          f'95% {np.percentile(errs, 95):.2f} px, max {errs.max():.2f} px (960 grid)')
    out = os.path.join(ROOT, 'ArtWork', 'coupe', 'squad3d_v015')
    os.makedirs(out, exist_ok=True)
    for name, src in (('verify_clay.png', os.path.join(rd, 'clay.png')),
                      ('verify_base.png', os.path.join(ROOT, 'GameData', 'UI', 'Squad3D', 'stadium_base.png'))):
        im = Image.open(src).convert('RGB').resize((1920, 1080), Image.NEAREST)
        d = ImageDraw.Draw(im)
        for pl in pitch_polylines():
            q, _ = project(cam, pl); d.line([tuple(p) for p in q], fill=(255, 0, 0), width=1)
        for pl in board_polylines(0.9):
            q, _ = project(cam, pl); d.line([tuple(p) for p in q], fill=(255, 0, 255), width=1)
        d.rectangle((560, 70, 1890, 1060), outline=(0, 255, 255))
        im.save(os.path.join(out, name))
    return errs


if __name__ == '__main__':
    e = main(sys.argv[1])
    sys.exit(0 if (e.mean() < 0.5 and np.percentile(e, 95) <= 1.0) else 1)
