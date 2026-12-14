"""v0.23.2: stray dots beside a man and far hands that had gone grey and see-through, put right in the drawings themselves.

  python Tools/coupe/hands24.py <role> [out folder]      writes <role>.png; prints what it changed"""
import json, os, sys
import numpy as np
from PIL import Image
from scipy.ndimage import label, binary_dilation, find_objects
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import kits2 as K2
Image.MAX_IMAGE_PIXELS = None; S3 = np.ones((3, 3), bool)
# the men's skin, dark to light, as drawn on every hand
RAMP = np.array([(112, 44, 24), (150, 62, 32), (196, 84, 40), (224, 112, 58), (242, 144, 88), (250, 176, 124)], float); RL = (RAMP @ [.299, .587, .114]) / 255

GHOST = {"south-west/volley_01_f07": (0, .235, .3, 1, 0), "north/cross_02_f10": (.58, 1, 0, .34, 1), "north/cross_02_f11": (.58, 1, 0, .34, 1)}


def run(role, out=None):
    js = json.load(open(os.path.join(K2.W98, role + ".json"))); a = np.array(Image.open(os.path.join(K2.W98, role + ".png")).convert("RGBA")); U = np.array(Image.open(os.path.join(K2.W98, role + "_uv.png")))
    hd = np.array(Image.open(os.path.join(K2.W98, role + "_head.png"))) > 127; names = {}; dots = hands = ghosts = 0; took = []; gone = []
    for k, v in js["frames"].items(): names.setdefault(tuple(int(z) for z in v[:2] + v[3:5]), k)
    for (x, y, w, h), k in sorted(names.items()):
        s = (slice(y, y + h), slice(x, x + w)); c = a[s]; op = c[..., 3] > 8; L, n = label(op, structure=S3)
        if n > 1:
            z = np.bincount(L.ravel()); z[0] = 0; big = z.argmax()
            for i in range(1, n + 1):
                if i != big and z[i] <= 9: c[L == i] = 0; dots += int(z[i])
            op = c[..., 3] > 8
        if k in GHOST:   # a third leg left faintly in the picture: gone
            hh, l, ch = K2.kp.hlc(c); hh = np.where(hh < 0, hh + 360, hh); x0, x1, y0, y1 = (int(q * z) for q, z in zip(GHOST[k][:4], (w, w, h, h)))
            box = np.zeros((h, w), bool); box[y0:y1, x0:x1] = True; G = U[s][..., 2] >> 4
            m = box & op & (G == 0) & ~hd[s] & ((ch < .36) | (c[..., 3] < 220)) & (l > .22); m |= box & op & (binary_dilation(m, S3)) & (G == 0) & ~hd[s] & (l > .16); m = box & op & (G == 0) & (~hd[s] | (l > .25) | (ch < .12)) if GHOST[k][4] else m; c[m] = 0; ghosts += 1; gone.append((int(m.sum()), k)); op = c[..., 3] > 8
            L, n = label(op, structure=S3); z = np.bincount(L.ravel()); z[0] = 0
            for i in range(1, n + 1):
                if i != z.argmax() and z[i] <= 30: c[L == i] = 0
            op = c[..., 3] > 8
        hh, l, ch = K2.kp.hlc(c); hh = np.where(hh < 0, hh + 360, hh); G = U[s][..., 2] >> 4
        pink = op & (G == 0) & ~hd[s] & ((hh < 40) | (hh > 325)) & (ch > .07) & (ch < .34) & (l > .24) & (l < .8)
        # every one of its pixels washed out, and none of the body's own edges: a blob with a middle of its own
        L, n = label(pink, structure=S3)
        for i, sl in enumerate(find_objects(L), 1):
            m = L[sl] == i; sz = int(m.sum())
            if sz < 9 or sz > 90 or min(m.shape) < 3 or sz / m.size < .5: continue
            b = tuple(slice(max(0, q.start - 1), q.stop + 1) for q in sl); mm = L[b] == i; ring = binary_dilation(mm, S3) & ~mm; air = (~op[b])[ring].mean()
            if air < .4: continue
            yc = (sl[0].start + sl[0].stop) / 2 / h
            if h > 70 and yc > .72:   # a smudge by the feet: nothing of his
                c[sl][m] = 0; ghosts += 1; gone.append((sz, k)); continue
            p = c[sl]; t = np.clip(l[sl][m] * 1.05 + .02, RL[0], RL[-1]); p[..., :3][m] = np.stack([np.interp(t, RL, RAMP[:, q]) for q in range(3)], -1).astype(np.uint8); p[..., 3][m] = np.maximum(p[..., 3][m], 235)
            hands += 1; took.append((sz, k))
    print(role, "stray dots", dots, "hands", hands, "ghosts", ghosts, gone); took.sort(reverse=True); print(took[:60])
    Image.fromarray(a).save(os.path.join(out or K2.W98, role + ".png"), optimize=True); json.dump(took, open("Saved/r3/uv/%s_hands.json" % role, "w"))


if __name__ == "__main__": run(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None)
