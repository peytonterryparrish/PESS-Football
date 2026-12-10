"""v0.18.1 pixel tidy (owner board: A, B, C all YES, 2026-12-10). Run on GameData/Sprites, then copy <out>/files/* over it.

  A  missing pixels: a see-through pocket of 1-3 pixels inside a figure, all round it one flat colour
  B  tiny gaps: the other see-through pockets of 1-3 pixels inside a figure (between two parts, e.g. arm and shirt)
  C  solid insides: a visible but clearly see-through pixel (alpha 128-239) whose four neighbours are all visible -> alpha 255

A and B fill each pocket pixel by copying one visible neighbour pixel whole (A: the neighbour nearest the ring's middle
colour, B: the darkest neighbour, the outline), and copy that same neighbour's entry in every data sheet the game reads
beside the atlas (<stem>_hdops/_head/_looks/_parts/_uv.png, heads_looks.png), so the skin/hair, head and kit maps stay
true. C changes alpha only. Pockets are found frame by frame (grid cell or packed rect), so nothing bleeds between drawings.

v0.18.1 ran ABC (A 605, B 19,576, C 76,712 pixels), then C once more (24,014: the soft edges of the gaps B closed,
now inside a figure). A filled texel's _hdops copy op is re-aimed at its neighbour's own source.

usage: python sprite_tidy.py <Sprites dir> <out dir> <options e.g. ABC> [--write]
  writes <out>/changes.json (per atlas, per option: [y, x, src_y, src_x] or [y, x]) and, with --write, the changed
  atlases and data sheets under <out>/files/<same relative path> (option set given)."""
import json, os, sys, glob
import numpy as np
from PIL import Image
from scipy import ndimage as ndi
from concurrent.futures import ProcessPoolExecutor

SPR, OUT, OPTS = sys.argv[1], sys.argv[2], sys.argv[3]
WRITE = "--write" in sys.argv
MAPS = ("hdops", "head", "looks", "parts", "uv")
N8 = [(-1, -1), (-1, 0), (-1, 1), (0, -1), (0, 1), (1, -1), (1, 0), (1, 1)]

def jobs():
    out = []
    for jf in sorted(glob.glob(os.path.join(SPR, "**", "*.json"), recursive=True)):
        try: d = json.load(open(jf))
        except Exception: continue
        if not isinstance(d, dict): continue
        if "atlas" in d and d.get("frames"):
            rel = d["atlas"].replace("GameData/Sprites/", "")
            packed = bool(d.get("rects")); c = d.get("cell", 0); rects = set()
            for v in d["frames"].values():
                rects.add((int(v[0]), int(v[1]), int(v[3]), int(v[4])) if packed else (int(v[0]) * c, int(v[1]) * c, c, c))
            out.append((rel, sorted(rects), not packed))
        elif os.path.basename(jf) == "heads.json" and "size" in d:
            rel = (os.path.relpath(jf, SPR)[:-5] + ".png").replace("\\", "/")
            rects = set()   # each head drawing (and its second piece) is its own packed rect [x, y, w, h, ox, oy]
            for v in (d.get("heads") or {}).values():
                for e in v:
                    for part in (e if isinstance(e, list) else []):
                        if isinstance(part, list) and len(part) >= 4: rects.add(tuple(int(q) for q in part[:4]))
            out.append((rel, sorted(rects), False))
    return out

def maps_of(rel, size):
    stem = os.path.join(SPR, rel)[:-4]; found = []
    for m in MAPS:
        p = f"{stem}_{m}.png"
        if os.path.exists(p) and Image.open(p).size == size: found.append(p)
    return found

def work(job):
    rel, rects, grid = job
    path = os.path.join(SPR, rel)
    im = np.array(Image.open(path).convert("RGBA")); H, W = im.shape[:2]
    a = im[..., 3]; rgb = im[..., :3].astype(int)
    ch = {"A": [], "B": [], "C": []}
    for (x, y, w, h) in rects:
        if w <= 0 or h <= 0 or y + h > H or x + w > W: continue
        A = a[y:y + h, x:x + w]; C = rgb[y:y + h, x:x + w]; op = A >= 128
        if not op.any(): continue
        tr = ~op; lab, n = ndi.label(tr)
        if n:
            edge = set(np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]]).tolist()))
            for i, sl in enumerate(ndi.find_objects(lab), 1):
                if i in edge or sl is None: continue
                pts = np.argwhere(lab[sl] == i) + [sl[0].start, sl[1].start]
                if len(pts) > 3: continue
                ring = {(py + dy, px + dx) for py, px in pts for dy, dx in N8
                        if 0 <= py + dy < h and 0 <= px + dx < w and op[py + dy, px + dx]}
                if not ring: continue
                cols = np.array([C[p] for p in ring]); flat = np.ptp(cols, axis=0).max() < 48
                mid = np.median(cols, axis=0)
                for py, px in pts:
                    nb = [(py + dy, px + dx) for dy, dx in N8 if (py + dy, px + dx) in ring]
                    if not nb: nb = sorted(ring, key=lambda q: abs(q[0] - py) + abs(q[1] - px))[:1]
                    if flat: src = min(nb, key=lambda q: np.abs(C[q] - mid).sum())
                    else: src = min(nb, key=lambda q: C[q].sum())
                    ch["A" if flat else "B"].append([int(y + py), int(x + px), int(y + src[0]), int(x + src[1])])
        # C: visible, part see-through, all four neighbours visible
        soft = (A >= 128) & (A < 240)
        if soft.any():
            p = np.pad(op, 1)
            inner = soft & p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:]
            for py, px in np.argwhere(inner): ch["C"].append([int(y + py), int(x + px)])
    res = {"atlas": rel, "maps": [os.path.relpath(m, SPR).replace("\\", "/") for m in maps_of(rel, (W, H))],
           "A": ch["A"], "B": ch["B"], "C": ch["C"]}
    if WRITE and any(ch[o] for o in OPTS):
        new = im.copy(); fills = [c for o in "AB" if o in OPTS for c in ch[o]]
        for yy, xx, sy, sx in fills: new[yy, xx] = im[sy, sx]; new[yy, xx, 3] = 255
        if "C" in OPTS:
            for yy, xx in ch["C"]: new[yy, xx, 3] = 255
        def save(arr, relp, mode):   # keep each file's own PNG mode (atlases RGBA; data sheets L / RGB / RGBA)
            dst = os.path.join(OUT, "files", relp); os.makedirs(os.path.dirname(dst), exist_ok=True)
            Image.fromarray(arr, mode).save(dst, optimize=False, compress_level=6)
        assert Image.open(path).mode == "RGBA", rel
        save(new, rel, "RGBA")
        if fills:
            for mrel in res["maps"]:
                mi = Image.open(os.path.join(SPR, mrel)); assert mi.mode in ("L", "RGB", "RGBA"), (mrel, mi.mode)
                M = np.array(mi); M2 = M.copy()
                for yy, xx, sy, sx in fills:
                    M2[yy, xx] = M[sy, sx]
                    # _hdops (PFSprites HeadOps): R op (2 = copy from (x + G - 128, y + B - 128)); a filled texel copies
                    # its neighbour's op, so re-aim it at the neighbour's own source and it ends up the same colour
                    if mrel.endswith("_hdops.png") and M[sy, sx, 0] == 2:
                        M2[yy, xx, 1] = int(M[sy, sx, 1]) + (sx - xx); M2[yy, xx, 2] = int(M[sy, sx, 2]) + (sy - yy)
                save(M2, mrel, mi.mode)
    return res

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    J = jobs()
    with ProcessPoolExecutor(8) as ex: R = list(ex.map(work, J))
    json.dump(R, open(os.path.join(OUT, "changes.json"), "w"))
    for o in "ABC":
        n = sum(len(r[o]) for r in R); k = sum(1 for r in R if r[o]); print(f"{o}: {n} pixels in {k} atlases")
    print("atlases", len(R), "with data sheets", sum(1 for r in R if r["maps"]))
