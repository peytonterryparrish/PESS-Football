"""v0.22.0: the outfield kit map against the pose each drawing was made from (gk24_cloth.py for the keeper). The France kit's blue
is in the boots' shine too, so a boot could be taken for shirt and turn the shirt's colour (a sliding tackle in yellow: a yellow
boot), and a sock seen from the front or in shadow could be left in France's red.

  python Tools/coupe/player24_cloth.py [role]     <role>_uv.png: shirt or shorts on a shin or a boot -> as drawn; red left on a shin -> sock"""
import os, sys, json, glob
import numpy as np
from PIL import Image
from scipy.ndimage import label, binary_dilation, distance_transform_edt
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import kits2 as K2, build_anims as ba, gk24_cloth as G, gk_moves_atlas as gma, gk22_atlas as g22
S = ba.SCALE; T = os.path.join(HERE, "..", "..", "ArtWork", "wc98", "takes", "france"); S3 = np.ones((3, 3), bool)
CATS = "celebrate chest cross first_touch header idle jog jog_easy long_pass pass run run_nat run_nat2 shoot shoot_hop short_pass slide_tackle sprint sprint_nat sprint_nat2 stance stand_tackle throw_in volley walk walk_easy dribble dribble2 dribble_close run22 shot22 tackle23".split()


def poses(js, a):
    """atlas rect -> {joint: (x, y) in the drawing}: the take's frame whose pixels these are (but for a dozen tidied since)"""
    want = {}
    for r in {tuple(v[:2] + v[3:5]) for v in js["frames"].values()}: want.setdefault((r[3], r[2]), []).append((r, a[r[1]:r[1] + r[3], r[0]:r[0] + r[2]]))
    out, best = {}, {}
    for c in CATS:
        for kp in glob.glob(os.path.join(T, c, "**", "kps.json"), recursive=True):
            d = os.path.dirname(kp); ks = json.load(open(kp))
            for i, f in enumerate(sorted(glob.glob(d + "/f[0-9][0-9].png"))[:len(ks)]):
                try: r = ba.load_png(f)
                except Exception: continue
                if not r: continue
                for q, im in want.get(r["img"].shape[:2], ()):
                    if best.get(q) == 0: continue
                    n = int(((im != r["img"]).any(-1) & ((im[..., 3] > 0) | (r["img"][..., 3] > 0))).sum())
                    if n <= 12 and n < best.get(q, 99): best[q] = n; out[q] = {p["label"]: np.array([p["x"], p["y"]]) * 256 * S - np.array([r["sx0"], r["sy0"]]) for p in ks[i]}
    return out


def run(role):
    js, a = K2.load(role); po = poses(js, a); rects = {tuple(v[:2] + v[3:5]) for v in js["frames"].values()}; U = np.array(Image.open(os.path.join(K2.W98, role + "_uv.png"))); off = add = 0; worst = []
    print(role, len(po), "of", len(rects), "drawings have their pose", flush=True)
    for r, f in po.items():
        if not all(k in f for k in ("NECK", "LEFT LEG", "RIGHT LEG", "LEFT ARM", "RIGHT ARM")): continue
        x, y, w, h = r; s = (slice(y, y + h), slice(x, x + w)); c = a[s]; u = U[s]; g = u[..., 2] // 16; lim, at, dist = G.limbs(f, h, w); hh, l, ch = K2.kp.hlc(c); hh = np.where(hh < 0, hh + 360, hh); op = c[..., 3] >= 8
        low = (lim == G.FOOT) | ((lim == G.SHIN) & (at > .25)); m = low & (np.isin(g, (1, 2, 5)) | ((g == 3) & (lim == G.FOOT)))
        # a patch that runs up into the shirt or the shorts is cloth hanging over the leg: only patches that are mostly on it
        lab, n = label(np.isin(g, (1, 2, 5)), structure=S3); bad = np.zeros_like(m)
        for i in range(1, n + 1):
            q = lab == i
            if low[q].mean() > .6: bad |= q
        lab, n = label(g == 3, structure=S3)
        for i in range(1, n + 1):
            q = lab == i
            if (lim[q] == G.FOOT).mean() > .6: bad |= q
        u[bad] = 0; k1 = int(bad.sum()); off += k1
        red = op & ((hh >= 345) | (hh < 11)) & (ch > .42) & (u[..., 2] == 0) & (low | ((lim == G.SHIN) & (at <= .25))); so = u[..., 2] // 16 == 4; k2 = 0
        if red.sum() >= 6:
            if so.any():
                _, (iy, ix) = distance_transform_edt(~so, return_indices=True); u[..., 0][red] = u[..., 0][iy[red], ix[red]]; u[..., 1][red] = u[..., 1][iy[red], ix[red]]
            else: u[..., 0][red] = 128; u[..., 1][red] = 140
            u[..., 2][red] = 4 * 16 + 2; k2 = int(red.sum()); add += k2
        if k1 + k2 > 25: worst.append((k1 + k2, k1, k2, r))
    worst.sort(reverse=True); rk = {}
    for k, v in js["frames"].items(): rk.setdefault(tuple(v[:2] + v[3:5]), k)
    print(off, "pixels of shirt or shorts taken off boots and shins,", add, "red ones made sock;", len(worst), "drawings changed by more than 25"); print([(q[1], q[2], rk[q[3]]) for q in worst[:24]])
    g22.put(U, "RGB", os.path.join(K2.W98, role + "_uv.png"))


if __name__ == "__main__": run(sys.argv[1] if len(sys.argv) > 1 else "player_run22")
