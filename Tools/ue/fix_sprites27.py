"""v0.27: three repairs of the outfield sheet's number and kit maps left over from the v0.26 audit (12, 13, 14). Only the maps change, but for the
hip of four crouching drawings. Done again it changes nothing.

  python Tools/ue/fix_sprites27.py [folder]        (GameData/Sprites/W98A)

  12  shot22_pass f10-11 (south-west), shot22_place f11-12 (west): scraps of the shorts' number at the back of the thigh: none there
  13  walk22 (south-east): walking, his shorts' number was missing or on the far leg, running on the near one: on the near thigh in every drawing,
      where the crest was drawn (the crest gives way to it, as on the run)
  14  jockey_02 f07-10 (south-east, and south-west which shows the same drawings): a pale blue square at the hip: shorts"""
import sys, os, json
import numpy as np
from PIL import Image
from scipy import ndimage as nd
Image.MAX_IMAGE_PIXELS = None
G = (sys.argv[1] if len(sys.argv) > 1 else "GameData/Sprites/W98A").rstrip("/") + "/player_tk23"
rd = lambda s: np.array(Image.open(G + s + ".png")); F = json.load(open(G + ".json"))["frames"]; J = json.load(open(G + "_num23.json")); R = J["rects"]
A, U, L, N, P, V = rd(""), rd("_uv"), rd("_looks"), rd("_num23"), rd("_num23_px"), rd("_num23_uv"); before = [x.copy() for x in (A, U, N, P, V)]
key = lambda k: "%d,%d" % tuple(F[k][:2])
def rect(k): return [int(v) for v in F[k][:2] + F[k][3:5]]
def cell(k): x, y, w, h, ox, oy = [int(v) for v in R[key(k)][:6]]; return x, y, w, h, ox, oy
# ---- 12
for k in ("south-west/shot22_pass_f10", "south-west/shot22_pass_f11", "west/shot22_place_f11", "west/shot22_place_f12"):
    x, y, w, h, _, _ = cell(k); q = N[y:y + h, x:x + w]; m = (q[..., 3] > 0) & (q[..., 1] >= 128); print(k, "shorts' number off:", int(m.sum())); q[m] = 0
# ---- 14
for i, (sx, sy) in {7: (12, 14), 8: (15, 14), 9: (16, 14), 10: (14, 14)}.items():
    # the shorts seen between the stripe down their side and his forearm: one piece, white with the drawn number's blue in it
    k = "south-east/jockey_02_f%02d" % i; x, y, w, h = rect(k); a, u = A[y:y + h, x:x + w], U[y:y + h, x:x + w]; c = a[..., :3].astype(int); g = u[..., 2] >> 4
    m = np.zeros(g.shape, bool); m[34:47, 19 if i == 10 else 17:27] = True; m &= (a[..., 3] > 0) & ((c.min(-1) > 165) | (c[..., 2] - c[..., 0] > 40)); lab, n = nd.label(m); at = lab[28 + sy, 8 + sx]
    if not at: print(k, "no hip there"); continue
    z = lab == at; blue = z & (c[..., 2] - c[..., 0] > 26)
    if blue.any() and (z & ~blue).any(): a[blue, :3] = (222, 225, 238)
    j = nd.distance_transform_edt((g != 3) | z, return_distances=False, return_indices=True); u[z] = u[j[0], j[1]][z]; print(k, "hip:", int(z.sum()), "texels,", int(blue.sum()), "were blue")
# ---- 13
def crest(a, u):
    """the drawn crest on the shorts: the middle of the dark specks on the near thigh"""
    c = a[..., :3].astype(int); w = (u[..., 2] >> 4) == 3; w = nd.binary_closing(w, iterations=2); m = w & (c.min(-1) < 140) & (c[..., 2] - c[..., 0] < 46) & (a[..., 3] > 0) & nd.binary_erosion(w, iterations=2)
    m[:, a.shape[1] * 2 // 3:] = False; lab, n = nd.label(nd.binary_dilation(m, iterations=2))
    if not n: return None, m
    sz = nd.sum(m, lab, range(1, n + 1)); q = m & (lab == 1 + int(np.argmax(sz))); ys, xs = np.nonzero(q); return (xs.mean(), ys.mean()) if len(xs) > 2 else None, q
def patch(k):
    x, y, w, h, ox, oy = cell(k); q = N[y:y + h, x:x + w]; m = (q[..., 3] > 0) & (q[..., 1] >= 128); ys, xs = np.nonzero(m); return q[ys.min():ys.max() + 1, xs.min():xs.max() + 1] * m[ys.min():ys.max() + 1, xs.min():xs.max() + 1, None]
if __name__ == "__main__" and not J.get("walk27"):
    Pt = patch("south-east/jog22_f00"); ph, pw = Pt.shape[:2]; pts = {}
    ks = ["south-east/walk22_f%02d" % i for i in range(24)]
    for k in ks:
        x, y, w, h = rect(k); c, q = crest(A[y:y + h, x:x + w], U[y:y + h, x:x + w]); pts[k] = (c, q); print(k, "crest", None if c is None else tuple(round(v, 1) for v in c), int(q.sum()))
    ok = [i for i, k in enumerate(ks) if pts[k][0]]; assert len(ok) > 14, len(ok)
    # his walk is a round: where the crest is hidden by the hand, between the steps before and after, measured from the hips (the frame's own place)
    C = np.array([[pts[ks[i]][0][0] + F[ks[i]][5], pts[ks[i]][0][1] + F[ks[i]][6]] if pts[ks[i]][0] else [np.nan] * 2 for i in range(24)])
    for d in range(2): v = C[:, d]; g = ~np.isnan(v); t = np.arange(24); v[~g] = np.interp(t[~g], np.r_[t[g] - 24, t[g], t[g] + 24], np.tile(v[g], 3))
    C = (np.roll(C, 1, 0) + 2 * C + np.roll(C, -1, 0)) / 4
    # new cells for these drawings, in rows below the map
    W, H = N.shape[1], N.shape[0]; cx, cy, rowh = 0, H, 0; new = []
    for i, k in enumerate(ks):
        x, y, w, h = rect(k)
        if cx + w + 2 > W: cx = 0; cy += rowh + 2; rowh = 0
        new.append((k, cx, cy, w, h)); cx += w + 2; rowh = max(rowh, h)
    H2 = -(-(cy + rowh + 2) // 64) * 64; grow = lambda M: np.concatenate([M, np.zeros((H2 - H,) + M.shape[1:], M.dtype)]); N, P, V = grow(N), grow(P), grow(V)
    for (k, qx, qy, w, h), (fx, fy) in zip(new, C):
        x, y, _, _ = rect(k); a, u = A[y:y + h, x:x + w], U[y:y + h, x:x + w]; ox0, oy0, ow, oh, dx, dy = cell(k); r = R[key(k)]
        n, p, v = N[qy:qy + h, qx:qx + w], P[qy:qy + h, qx:qx + w], V[qy:qy + h, qx:qx + w]
        for D, S in ((n, N), (p, P), (v, V)): D[dy:dy + oh, dx:dx + ow] = S[oy0:oy0 + oh, ox0:ox0 + ow]
        n[(n[..., 3] > 0) & (n[..., 1] >= 128)] = 0
        # the crest off, the cloth under it
        q = nd.binary_dilation(pts[k][1], iterations=1) & (a[..., 3] > 0); g = (u[..., 2] >> 4) == 3; src = g & ~nd.binary_dilation(q) & (a[..., :3].min(-1) > 150); j = nd.distance_transform_edt(~src, return_distances=False, return_indices=True)
        p[q, :3] = a[j[0], j[1]][q][:, :3]; p[q, 3] = 255; v[q] = u[j[0], j[1]][q][:, :v.shape[-1]] if v.ndim == 3 else 0
        X, Y = int(round(fx - F[k][5] - pw / 2)), int(round(fy - F[k][6] - ph / 2)); cloth = nd.binary_closing(g | q, iterations=1) & (a[..., 3] > 0)
        for yy in range(ph):
            for xx in range(pw):
                yt, xt = Y + yy, X + xx
                if 0 <= yt < h and 0 <= xt < w and Pt[yy, xx, 3] and cloth[yt, xt]: n[yt, xt] = Pt[yy, xx]
        R[key(k)] = [qx, qy, w, h, 0, 0] + r[6:]
    J["size"] = [W, H2]; J["walk27"] = 1; print("map", W, H, "->", H2)
if __name__ == "__main__":
    for s, M in (("", A), ("_uv", U), ("_num23", N), ("_num23_px", P), ("_num23_uv", V)): Image.fromarray(M).save(G + s + ".png", optimize=s != "")
    json.dump(J, open(G + "_num23.json", "w"), separators=(",", ":"))
