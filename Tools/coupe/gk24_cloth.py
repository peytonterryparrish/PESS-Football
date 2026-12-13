"""v0.22.0: which garment each piece of the keeper's cloth is, from the pose it was drawn from.

He is drawn in one kit whose shirt and socks are the same yellow and whose shorts, boots and elbow pads are the same black, so
kits2.keeper_drawing guesses by neighbours; in a dive or a crouch it took socks for sleeves and sleeves for socks, and in a kit
with other socks they flickered. Every drawing of the _gk22 rows has its skeleton (the dives, get-ups, saves on his feet, throws):
each patch of cloth goes to the limb it lies on.

  python Tools/coupe/gk24_cloth.py [role ...]     writes <role>_uv.png and <role>_parts.png (only those drawings' pixels)
then gk23_atlas.py seat."""
import os, sys, json
import numpy as np
from PIL import Image
from scipy.ndimage import label, binary_dilation, binary_erosion, binary_opening, uniform_filter
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import kits2 as K2, gk22_atlas as g22, gk23_atlas as g23, build_anims as ba
W = g23.W; S = ba.SCALE; S3 = np.ones((3, 3), bool)
TORSO, UARM, FARM, THIGH, SHIN, FOOT, HAND, HEAD = range(8)


def poses(role, js):
    """rect -> {joint: (x, y) in that drawing}"""
    view = "back" if "back" in role else "front"; face = "north" if view == "back" else "south"; out = {}
    def add(key, r, kf):
        e = js["frames"].get("%s/%s" % (face, key))
        if e and r: out[tuple(e[:2] + e[3:5])] = {p["label"]: np.array([p["x"], p["y"]]) * 256 * S - np.array([r["sx0"], r["sy0"]]) for p in kf}
    tk = g22.load(view)
    for (t, s), v in tk.items():
        for dd in ("dl", "dr"):
            if g22.SIDE[view, dd] == s:
                for i, r in enumerate(v["frames"]): add("%s_f%02d_%s" % (g22.TAKES[t][0], i, dd), r, v["kps"][i])
    tk = g23.load(view)
    for t, s, name in g23.entries(tk, view):
        for i, r in enumerate(tk[t, s]["frames"]): add("%s_f%02d" % (name, i), r, tk[t, s]["kps"][i])
    return out


def limbs(f, h, w):
    """per pixel: the limb it lies on (distance to the bone over the limb's thickness), and how far down the trunk or the thigh it is"""
    yy, xx = np.mgrid[0:h, 0:w]; best = np.full((h, w), 1e9); lim = np.zeros((h, w), np.uint8); at = np.zeros((h, w))
    def seg(a, b, r, k, lo=0., hi=1.):
        nonlocal best
        v = b - a; L = max(float(v @ v), 1e-6); t = np.clip(((xx - a[0]) * v[0] + (yy - a[1]) * v[1]) / L, lo, hi); d = np.hypot(xx - a[0] - v[0] * t, yy - a[1] - v[1] * t) / r
        m = d < best; best = np.where(m, d, best); lim[m] = k; at[m] = t[m]
    mid = (f["LEFT HIP"] + f["RIGHT HIP"]) / 2
    for q in ("LEFT", "RIGHT"):
        seg(f["NECK"] * .35 + f[q + " SHOULDER"] * .65, mid * .35 + f[q + " HIP"] * .65, 7., TORSO); seg(f[q + " SHOULDER"], f[q + " ELBOW"], 5.5, UARM); seg(f[q + " ELBOW"], f[q + " ARM"], 5., FARM)
        u = f[q + " ARM"] - f[q + " ELBOW"]; seg(f[q + " ARM"], f[q + " ARM"] + u / max(np.hypot(*u), 1e-6) * 9, 6., HAND)
        seg(f[q + " HIP"], f[q + " KNEE"], 7.5, THIGH); seg(f[q + " KNEE"], f[q + " LEG"], 5.5, SHIN)
        u = f[q + " LEG"] - f[q + " KNEE"]; seg(f[q + " LEG"] + u / max(np.hypot(*u), 1e-6) * 3, f[q + " LEG"] + u / max(np.hypot(*u), 1e-6) * 9, 6.5, FOOT)
    seg(f["NECK"], mid, 8., TORSO)
    return lim, at, best


def drawing(c, hd, f):
    """as kits2.keeper_drawing: 1 shirt, 2 shirt trim, 3 shorts, 4 socks, 5 number, 6 shorts trim, 7 sock band, 0 not kit"""
    p, head = K2.keeper_drawing(c, hd); op, Y, B, K, G, Wh, skin, l, hh, cc = K2.kclasses(c); lim, at, dist = limbs(f, *op.shape); q = p.copy()
    up = np.isin(lim, (TORSO, UARM, FARM, HAND)); leg = np.isin(lim, (SHIN, FOOT, THIGH))
    # yellow: shirt or sock, patch by patch (cut where a thin bridge joins two), pixel by pixel where a patch lies on both
    Ya = Y & ~head; core = binary_erosion(Ya, np.array([[0, 1, 0], [1, 1, 1], [0, 1, 0]], bool)); lab, n = label(core)
    from scipy.ndimage import distance_transform_edt
    if n:
        dd, (iy, ix) = distance_transform_edt(lab == 0, return_indices=True); lab = np.where(Ya & (dd < 4), lab[iy, ix], 0)
    rest, m2 = label(Ya & (lab == 0), structure=S3); lab = np.where(rest > 0, rest + n, lab)
    for i in range(1, n + m2 + 1):
        m = lab == i; k = int(m.sum())
        if not k: continue
        s = leg[m].mean()
        if s > .7: q[m] = 4
        elif s < .3: q[m] = np.where(np.isin(p[m], (1, 2, 5)), p[m], 1)
        else:
            w = np.where(m, np.where(leg, 1., -1.), 0.); z = uniform_filter(w, 7, mode="constant"); q[m] = np.where(z[m] > 0, 4, 1)
    # blue: the flash on the shirt; on a leg it is the boot's shine
    b = B & ~head; q[b & leg & (q != 3)] = 0; q[b & up & ((q == 4) | (q == 0)) & (lim != HAND)] = 2
    # black and grey: shorts round the hips, pads on the arms, bands on the shins, boots on the feet
    dark = (K | (G & (l < .42))) & ~head; hip = ((lim == TORSO) & (at > .82)) | ((lim == THIGH) & (at < .8)); lab, n = label(dark, structure=S3)
    for i in range(1, n + 1):
        m = lab == i; k = int(m.sum()); ft = (lim[m] == FOOT).mean(); hp = hip[m].mean(); sh = (lim[m] == SHIN).mean(); ar = np.isin(lim[m], (UARM, FARM)).mean()
        if ft + sh > .6: q[m] = np.where(q[m] == 7, 7, 0)
        elif k >= 60 and hp > .45:   # the shorts' patch, with whatever pad or shadow it runs into left to its own limb
            q[m & (hip | (lim == THIGH) | ((lim == TORSO) & (at > .7)) | (q == 3))] = 3; q[m & np.isin(lim, (UARM, FARM)) & (dist < .9)] = 2; q[m & ((lim == FOOT) | ((lim == SHIN) & (at > .55)))] = 0
        elif ar > .6 and k < 120: q[m] = 2
        elif (q[m] == 3).any() and hp < .1: q[m] = np.where(up[m] & (lim[m] != HAND), 2, 0)
    light = G & (l >= .42) & ~head; q[light & (lim == FOOT)] = 0
    lab, n = label(light, structure=S3)
    for i in range(1, n + 1):
        m = lab == i
        if hip[m].mean() > .6 and (binary_dilation(m, S3) & (q == 3)).sum() > 3 and not np.isin(lim[m], (HAND,)).any(): q[m] = 6
    q[np.isin(lim, (SHIN, FOOT)) & np.isin(q, (1, 2, 3, 5, 6))] = 0; q[(lim == FOOT) & ~Y] = 0   # no shirt and no shorts below the knee; what is not yellow on a foot is boot
    # the shorts are one patch round the hips: a boot by the other knee is not shorts, nor the dark band at the top of a sock
    sh = np.isin(q, (3, 6)); lab, n = label(binary_opening(sh, S3))
    if n:
        keep = np.zeros_like(sh); sz = np.bincount(lab.ravel()); sz[0] = 0
        for i in range(1, n + 1):
            m = lab == i
            if i == sz.argmax() or hip[m].mean() > .4: keep |= m
        keep = binary_dilation(keep, S3) & sh; by = binary_dilation(q == 4, S3, iterations=3); off = sh & ~keep; q[off] = np.where(by & ((lim == SHIN) | ((lim == THIGH) & (at > .7))) & (cc < .3), 7, 0)[off]
    q[~op | head | (skin & ~np.isin(p, (1, 2, 3, 4, 5, 6, 7)))] = 0; q[lim == HAND] = np.where(Y[lim == HAND], q[lim == HAND], 0)
    return q, head, lim, up


def run(role, write=True):
    js, a = K2.load(role); po = poses(role, js); rects = sorted(po); hd = K2.head_mask(role, a, rects); dirs = K2.rect_dirs(js)
    g = np.zeros(a.shape[:2], np.uint8); src = np.zeros_like(g); part = np.zeros_like(g); head = np.zeros(g.shape, bool); body = {}; ns = 0
    old = np.array(Image.open(os.path.join(W, role + "_uv.png")))
    for r in rects:
        x, y, w, h = r; sl = (slice(y, y + h), slice(x, x + w)); c = a[sl]; p, hm, lim, up = drawing(c, hd[sl], po[r]); op, Y, B, K, G, Wh, skin, l, hh, cc = K2.kclasses(c)
        g[sl] = np.select([np.isin(p, (1, 2)), np.isin(p, (3, 6)), np.isin(p, (4, 7)), p == 5], [1, 3, 4, 5], 0); src[sl] = np.where(g[sl] > 0, np.select([Y, B, l < .2, True], [3, 0, 4, 5], 5), 0)
        part[sl] = np.select([p == 1, np.isin(p, (2, 6, 7)), p == 3, p == 4, p == 5], [1, 2, 3, 4, 5], 0); head[sl] = hm; body[r] = ((lim == TORSO) & (g[sl] == 1), np.zeros(c.shape[:2], bool))
    # the crops one under the other, so the machine never holds the classes of the whole sheet
    top = min(r[1] for r in rects); sl = slice(top, None); g[sl], src[sl] = K2.fill_specks(a[sl], g[sl], src[sl], head[sl], keeper=True)
    rs = {}; new = {}
    for r in rects:
        x, y, w, h = r; s = (slice(y, y + h), slice(x, x + w)); slot, take, _ = dirs.get(r, (0, "", False)); i = K2.uv_drawing(g[s], src[s], head[s], slot, 9, keeper=True, body=body[r])[3]
        if "r" in i: rs.setdefault((slot, take), []).append(i["r"])
    med = {k: float(np.median(v)) for k, v in rs.items()}; U = old.copy(); P = np.array(Image.open(os.path.join(W, role + "_parts.png")))
    for r in rects:
        x, y, w, h = r; s = (slice(y, y + h), slice(x, x + w)); slot, take, _ = dirs.get(r, (0, "", False)); u, v, G, _ = K2.uv_drawing(g[s], src[s], head[s], slot, 9, med.get((slot, take)), keeper=True, body=body[r])
        o = np.zeros((h, w, 3), np.uint8); m = G > 0; o[..., 0][m] = u[m]; o[..., 1][m] = v[m]; o[..., 2][m] = (G * 16 + src[s])[m]; pp = np.where(part[s] > 0, part[s] * 16 + src[s], 0).astype(np.uint8)
        gl = (U[s][..., 2] == 0) & (a[s][..., :3].max(2).astype(int) - a[s][..., :3].min(2) < 56) & near_hand(po[r], h, w)   # his gloves stay out of the kit
        o[gl] = 0; pp[gl] = 0; ga, gb = U[s][..., 2] // 16, o[..., 2] // 16; ns += int((((ga == 4) != (gb == 4)) & (ga > 0) & (gb > 0)).sum()); U[s] = o; P[s] = pp
    print(role, len(rects), "drawings with their pose;", ns, "pixels changed between sock and shirt", flush=True)
    if write: g22.put(U, "RGB", os.path.join(W, role + "_uv.png")); g22.put(P, "L", os.path.join(W, role + "_parts.png"))


def near_hand(f, h, w):
    yy, xx = np.mgrid[0:h, 0:w]; n = np.zeros((h, w), bool)
    for L in ("RIGHT", "LEFT"):
        wr, el = f[L + " ARM"], f[L + " ELBOW"]; d = (wr - el) / max(np.linalg.norm(wr - el), 1e-6); c = wr + d * 5; n |= (xx - c[0]) ** 2 + (yy - c[1]) ** 2 < 11.5 ** 2
    return n


if __name__ == "__main__":
    for r in sys.argv[1:] or g23.ROLES: run(r)
