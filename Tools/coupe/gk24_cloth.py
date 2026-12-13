"""v0.22.0: which garment each piece of the keeper's cloth is, from the pose it was drawn from.

He is drawn in one kit whose shirt and socks are the same yellow and whose shorts, boots and elbow pads are the same black, so
kits2.keeper_drawing guesses by neighbours; in a dive or a crouch it took socks for sleeves and sleeves for socks, and in a kit
with other socks they flickered. Every drawing of the _gk22 rows has its skeleton (the dives, get-ups, saves on his feet, throws):
each patch of cloth goes to the limb it lies on.

  python Tools/coupe/gk24_cloth.py [role ...]     writes <role>_uv.png and <role>_parts.png (only those drawings' pixels)
then gk23_atlas.py seat."""
import os, sys, json, glob
import numpy as np
from PIL import Image
from scipy.ndimage import label, binary_dilation, binary_erosion, binary_opening, uniform_filter
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import kits2 as K2, gk22_atlas as g22, gk23_atlas as g23, build_anims as ba
W = g23.W; S = ba.SCALE; S3 = np.ones((3, 3), bool)
TORSO, UARM, FARM, THIGH, SHIN, FOOT, HAND, HEAD = range(8)


def poses(role, js):
    """rect -> {joint: (x, y) in that drawing}"""
    view = "back" if "back" in role else "front"; face = "north" if view == "back" else "south"; out = {}; names = {}
    def add(key, r, kf):
        e = js["frames"].get("%s/%s" % (face, key))
        if e and r: names[tuple(e[:2] + e[3:5])] = key; out[tuple(e[:2] + e[3:5])] = {p["label"]: np.array([p["x"], p["y"]]) * 256 * S - np.array([r["sx0"], r["sy0"]]) for p in kf}
    tk = g22.load(view)
    for (t, s), v in tk.items():
        for dd in ("dl", "dr"):
            if g22.SIDE[view, dd] == s:
                for i, r in enumerate(v["frames"]): add("%s_f%02d_%s" % (g22.TAKES[t][0], i, dd), r, v["kps"][i])
    tk = g23.load(view)
    for t, s, name in g23.entries(tk, view):
        for i, r in enumerate(tk[t, s]["frames"]): add("%s_f%02d" % (name, i), r, tk[t, s]["kps"][i])
    for q, f in out.items(): f["KEY"] = names[q]; f["BACK"] = view == "back"
    return out


def poses_old(js, a, have):
    """the same for the drawings from before v0.21: the stored take whose outline is this drawing's (he was recoloured since)"""
    rect = {}; out = {}; best = {}; want = {}; T = os.path.join(HERE, "..", "..", "ArtWork", "wc98", "takes", "france")
    for k, v in js["frames"].items(): rect.setdefault(tuple(v[:2] + v[3:5]), k)
    for q in rect:
        if q not in have: want.setdefault((q[3], q[2]), []).append((q, a[q[1]:q[1] + q[3], q[0]:q[0] + q[2]]))
    for kp in glob.glob(os.path.join(T, "gk*", "**", "kps.json"), recursive=True):
        d = os.path.dirname(kp); ks = json.load(open(kp))
        for i, f in enumerate(sorted(glob.glob(d + "/f[0-9][0-9].png"))[:len(ks)]):
            try: r = ba.load_png(f)
            except Exception: continue
            for q, im in want.get(r["img"].shape[:2], ()) if r else ():
                n = int(((im[..., 3] > 0) != (r["img"][..., 3] > 0)).sum()) * 100 + int((im != r["img"]).any(-1).sum())
                if n < best.get(q, 6000):
                    best[q] = n; out[q] = {p["label"]: np.array([p["x"], p["y"]]) * 256 * S - np.array([r["sx0"], r["sy0"]]) for p in ks[i]}
    out = {q: f for q, f in out.items() if all(j in f for j in ("NECK", "LEFT LEG", "RIGHT LEG", "LEFT ARM", "RIGHT ARM", "LEFT HIP", "RIGHT HIP", "LEFT KNEE", "RIGHT KNEE", "LEFT ELBOW", "RIGHT ELBOW", "LEFT SHOULDER", "RIGHT SHOULDER"))}
    for q, f in out.items(): f["KEY"] = rect[q].split("/")[1]; f["BACK"] = rect[q].startswith("north"); f["OLD"] = True
    return out


def hidden(f, c):
    """from behind, a hand that lies over his trunk or thigh is in front of him: not a pixel of it is in the drawing (c), unless a
    glove's white is there (the hand he pushes himself up with)"""
    h, w = c.shape[:2]; lim, _, d = limbs(dict(f, HID=("LEFT", "RIGHT")), h, w); out = []; at = {}; yy, xx = np.mgrid[0:h, 0:w]
    rgb = c[..., :3].astype(int); L = rgb @ np.array([.299, .587, .114]); white = (c[..., 3] > 0) & (L > 184) & (rgb[..., 2] > 110) & (rgb.max(2) - rgb.min(2) < 90)
    for q in ("LEFT", "RIGHT"):
        wr, el = f[q + " ARM"], f[q + " ELBOW"]; at[q] = wr + (wr - el) / max(np.linalg.norm(wr - el), 1e-6) * 4
    for q, o in (("LEFT", "RIGHT"), ("RIGHT", "LEFT")):
        x, y = np.round(at[q]).astype(int); dq = np.hypot(xx - at[q][0], yy - at[q][1]); seen = (white & (dq < 10) & (dq < np.hypot(xx - at[o][0], yy - at[o][1]))).sum() >= 4
        if 0 <= x < w and 0 <= y < h and lim[y, x] in (TORSO, THIGH) and d[y, x] < 1. and not seen: out.append(q)
    return tuple(out)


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
        u = f[q + " ARM"] - f[q + " ELBOW"]
        if q not in f.get("HID", ()): seg(f[q + " ARM"], f[q + " ARM"] + u / max(np.hypot(*u), 1e-6) * 9, 6., HAND)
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
            q[m & (hip | (lim == THIGH) | ((lim == TORSO) & (at > .7)) | (q == 3))] = 3; q[m & np.isin(lim, (UARM, FARM)) & (dist < .9)] = 3 if f.get("BACK") else 2; q[m & ((lim == FOOT) | ((lim == SHIN) & (at > .55)))] = 0
        elif ar > .6 and k < 120: q[m] = 2
        elif (q[m] == 3).any() and hp < .1: q[m] = np.where(up[m] & (lim[m] != HAND), 2, 0)
    light = G & (l >= .42) & ~head; q[light & (lim == FOOT)] = 0
    lab, n = label(light, structure=S3)
    for i in range(1, n + 1):
        m = lab == i
        if hip[m].mean() > .6 and (binary_dilation(m, S3) & (q == 3)).sum() > 3 and not np.isin(lim[m], (HAND,)).any(): q[m] = 6
    pan = np.zeros_like(light)
    if f.get("BACK") or f.get("OLD"):   # the light panel down the side of his shorts (never as white as a glove), whatever limb the hand in front of him makes of it
        L = c[..., :3].astype(float) @ np.array([.299, .587, .114]); lab, n = label(G & (l >= .36) & (L < 186) & ~head, structure=S3)
        for i in range(1, n + 1):
            m = lab == i; ring = binary_dilation(m, S3) & ~m
            if 6 <= m.sum() <= 140 and (lim[m] == HAND).mean() < .3 and (ring & np.isin(q, (3, 6))).sum() >= .22 * ring.sum() and L[binary_dilation(m, S3, iterations=2) & G].max() < 200: pan |= m
        if f.get("OLD"):   # where his own hand hangs beside it: what lies further from the palm than a glove reaches
            yy, xx = np.mgrid[0:op.shape[0], 0:op.shape[1]]; far = np.ones_like(light); rgb = c[..., :3].astype(int)
            for h2 in ("LEFT", "RIGHT"):
                if h2 in f.get("HID", ()): continue
                wr, el = f[h2 + " ARM"], f[h2 + " ELBOW"]; p2 = wr + (wr - el) / max(np.linalg.norm(wr - el), 1e-6) * 5; far &= np.hypot(xx - p2[0], yy - p2[1]) > 8
            lab, n = label((rgb.max(2) - rgb.min(2) < 46) & (L > 92) & (L < 215) & op & ~skin & ~head & hip & far & (q != 3), structure=S3)
            for i in range(1, n + 1):
                m = lab == i; ring = binary_dilation(m, S3) & ~m & far
                if m.sum() >= 4 and (ring & np.isin(q, (3, 6))).sum() >= .3 * ring.sum(): pan |= m
        q[pan] = 6
    if f.get("KEY", "").startswith("gks_punt"):   # the kicking leg passes under his hand: yellow below the hips is sock
        lab, n = label(Ya, structure=S3); hy = max(f["LEFT HIP"][1], f["RIGHT HIP"][1]) + 6
        for i in range(1, n + 1):
            m = lab == i
            if np.nonzero(m)[0].min() > hy: q[m] = 4; pan |= m
    q[~pan & np.isin(lim, (SHIN, FOOT)) & np.isin(q, (1, 2, 3, 5, 6))] = 0; q[(lim == FOOT) & ~Y] = 0   # no shirt and no shorts below the knee; what is not yellow on a foot is boot
    # the shorts are one patch round the hips: a boot by the other knee is not shorts, nor the dark band at the top of a sock
    sh = np.isin(q, (3, 6)); lab, n = label(binary_opening(sh, S3))
    if n:
        keep = np.zeros_like(sh); sz = np.bincount(lab.ravel()); sz[0] = 0
        for i in range(1, n + 1):
            m = lab == i
            if i == sz.argmax() or hip[m].mean() > .4: keep |= m
        keep = binary_dilation(keep, S3) & sh; by = binary_dilation(q == 4, S3, iterations=3); off = sh & ~keep; q[off] = np.where(by & ((lim == SHIN) | ((lim == THIGH) & (at > .7))) & (cc < .3), 7, 0)[off]
    q[~op | head | (skin & ~np.isin(p, (1, 2, 3, 4, 5, 6, 7)))] = 0; hn = (lim == HAND) & ~pan; q[hn] = np.where(Y[hn], q[hn], 0); f["PAN"] = pan
    lab, n = label(Ya & (q == 0), structure=S3)   # no yellow of the drawing stays: it goes with the cloth it touches, else with its limb
    for i in range(1, n + 1):
        m = lab == i
        if m.sum() < 5: continue
        ring = binary_dilation(m, S3, iterations=2) & ~m; a1, a4 = (ring & np.isin(q, (1, 2, 5))).sum(), (ring & (q == 4)).sum()
        q[m] = 1 if a1 > a4 else 4 if a4 > 0 or leg[m].mean() > .5 else 1
    if f.get("BACK"):   # a speck of shirt in the middle of the shorts is the pad of the arm in front of him: shorts
        lab, n = label(np.isin(q, (1, 2)), structure=S3)
        for i in range(1, n + 1):
            m = lab == i; ring = binary_dilation(m, S3) & ~m
            if m.sum() <= 45 and (ring & np.isin(q, (3, 6))).sum() > .5 * ring.sum(): q[m] = 3
    return q, head, lim, up


def run(role, write=True, only=""):
    """only: just the drawings with this in their name"""
    js, a = K2.load(role); po = poses(role, js); po.update(poses_old(js, a, po)); rects = sorted(po)
    for q in rects:
        if po[q]["BACK"]: po[q]["HID"] = hidden(po[q], a[q[1]:q[1] + q[3], q[0]:q[0] + q[2]])
    keys = {}; [keys.setdefault(tuple(e[:2] + e[3:5]), k) for k, e in js["frames"].items()]; todo = [q for q in rects if not only or only in po[q]["KEY"]]
    if only: print(len(todo), "drawings,", sum(bool(po[q].get("HID")) for q in todo), "with a hidden hand")
    hd = K2.head_mask(role, a, rects); dirs = K2.rect_dirs(js)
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
    for r in todo:
        x, y, w, h = r; s = (slice(y, y + h), slice(x, x + w)); slot, take, _ = dirs.get(r, (0, "", False)); u, v, G, _ = K2.uv_drawing(g[s], src[s], head[s], slot, 9, med.get((slot, take)), keeper=True, body=body[r])
        o = np.zeros((h, w, 3), np.uint8); m = G > 0; o[..., 0][m] = u[m]; o[..., 1][m] = v[m]; o[..., 2][m] = (G * 16 + src[s])[m]; pp = np.where(part[s] > 0, part[s] * 16 + src[s], 0).astype(np.uint8)
        gl = (U[s][..., 2] == 0) & (a[s][..., :3].max(2).astype(int) - a[s][..., :3].min(2) < 56) & near_hand(po[r], h, w) & ~po[r]["PAN"]   # his gloves stay out of the kit
        L = a[s][..., :3] @ np.array([.299, .587, .114]); dk = (g[s] == 3) & (L < 92); gl &= ~(binary_dilation(binary_opening(dk, np.ones((5, 5), bool)), S3, iterations=2) & (g[s] == 3) & (L < 150))   # a solid piece of black is shorts, not glove
        o[gl] = 0; pp[gl] = 0; ga, gb = U[s][..., 2] // 16, o[..., 2] // 16; ns += int((((ga == 4) != (gb == 4)) & (ga > 0) & (gb > 0)).sum()); U[s] = o; P[s] = pp
    print(role, len(rects), "drawings with their pose;", ns, "pixels changed between sock and shirt", flush=True)
    if write: g22.put(U, "RGB", os.path.join(W, role + "_uv.png")); g22.put(P, "L", os.path.join(W, role + "_parts.png"))


def near_hand(f, h, w):
    yy, xx = np.mgrid[0:h, 0:w]; n = np.zeros((h, w), bool)
    for L in ("RIGHT", "LEFT"):
        if L in f.get("HID", ()): continue
        wr, el = f[L + " ARM"], f[L + " ELBOW"]; d = (wr - el) / max(np.linalg.norm(wr - el), 1e-6); c = wr + d * 5; n |= (xx - c[0]) ** 2 + (yy - c[1]) ** 2 < 11.5 ** 2
    return n


if __name__ == "__main__":
    for r in sys.argv[1:] or g23.ROLES: run(r)
