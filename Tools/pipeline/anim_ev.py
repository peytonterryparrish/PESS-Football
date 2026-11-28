"""v0.10.1 (fable P3): the contact frame of a kick take, per direction.

Order: "ev" in the take's take.json (the lead's call), else an estimate: the frame where the kicking foot reaches
furthest from the standing foot along the way he faces (side and three-quarter views), or where the legs are spread
widest (straight toward or away from the camera, where forward reach can't be seen), searched after the wind-up."""
import math
import numpy as np

ANGLE = {"south": 0, "a030": 30, "a060": 60, "east": 90, "a120": 120, "a150": 150, "north": 180}
KICK_ANIMS = ("pass", "shot", "volley", "through", "cross", "corner")

def boots(im):
    """the two boots: dark (non-kit) blobs in the lower part of the body, [(x, y_sole, n)] lowest sole first"""
    from scipy import ndimage as ND
    a = np.array(im.convert("RGBA")); op = a[..., 3] > 0
    ys, xs = np.nonzero(op)
    if not len(ys): return [], 0
    top, bot = ys.min(), ys.max(); hgt = bot - top + 1
    dark = op & (a[..., 2] != 1) & (a[..., :3].astype(int).max(-1) < 90)
    dark[: int(top + 0.5 * hgt)] = False
    lab, n = ND.label(ND.binary_dilation(dark, np.ones((2, 2), bool)) & op, np.ones((3, 3), bool))
    out = []
    for k in range(1, n + 1):
        m = (lab == k) & dark; c = int(m.sum())
        if c < 3: continue
        yy, xx = np.nonzero(m); out.append((float(xx.mean()), int(yy.max()), c))
    out.sort(key=lambda b: (-b[1], -b[2]))
    return out[:2], bot

def reach(im, d):
    """how far the swinging boot is out in front of the planted one, counted only while it is off the ground"""
    B, bot = boots(im)
    if len(B) < 2: return 0.0
    (gx, gy, _), (kx, ky, _) = B
    lift = gy - ky
    f = math.radians(ANGLE.get(d, 90)); fx = math.sin(f)
    fwd = (kx - gx) * (1 if fx > 0 else -1)
    return fwd + 0.3 * lift if lift >= 5 else 0.3 * fwd

def estimate(frames, d, anim, side=None):
    """side: the neighbouring three-quarter view's frames, for a straight front or back view (south uses a030, north a150):
    forward reach can't be seen from there, and the takes of one action share their timing to within a frame"""
    if side is not None and abs(math.sin(math.radians(ANGLE.get(d, 90)))) < 0.45:
        return estimate(side, {"south": "a030", "north": "a150"}.get(d, "east"), anim)
    n = len(frames)
    lo = max(3, n // 3); hi = n - 2
    if hi <= lo: return min(n - 1, max(0, n // 2))
    r = [reach(frames[i], d) for i in range(n)]
    top = max(r[lo:hi + 1])
    if top <= 0: return max(range(lo, hi + 1), key=lambda i: r[i])   # v0.10.2: no reach measured (all negative): the least bad
    return next(i for i in range(lo, hi + 1) if r[i] >= 0.95 * top)   # the strike: the first frame near the furthest reach
