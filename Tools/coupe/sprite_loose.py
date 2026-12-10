# v0.18.1 QA (sprite_loose.py <Sprites dir> [out.json]): loose marks: a separate group of >= 4 visible pixels in a frame, at least 3 px from the frame's main figure
import json, os, sys, glob, collections
import numpy as np
from PIL import Image
from scipy import ndimage as ndi
SPR = sys.argv[1]; hits = collections.defaultdict(list)
for jf in sorted(glob.glob(os.path.join(SPR, "**", "*.json"), recursive=True)):
    try: d = json.load(open(jf))
    except Exception: continue
    if not isinstance(d, dict) or "atlas" not in d or not d.get("frames"): continue
    rel = d["atlas"].replace("GameData/Sprites/", ""); im = np.array(Image.open(os.path.join(SPR, rel)).convert("RGBA"))[..., 3]
    packed = bool(d.get("rects")); c = d.get("cell", 0); seen = {}
    for name, v in d["frames"].items():
        r = (int(v[0]), int(v[1]), int(v[3]), int(v[4])) if packed else (int(v[0]) * c, int(v[1]) * c, c, c)
        if r in seen: continue
        x, y, w, h = r; A = im[y:y + h, x:x + w] >= 128
        lab, n = ndi.label(A, structure=np.ones((3, 3)))
        if n < 2: seen[r] = 0; continue
        sizes = ndi.sum(A, lab, range(1, n + 1)); main = int(np.argmax(sizes)) + 1
        dist = ndi.distance_transform_edt(lab != main)
        k = 0
        for i in range(1, n + 1):
            if i == main or sizes[i - 1] < 4: continue
            if dist[lab == i].min() >= 3: k += 1; hits[rel].append((name, int(sizes[i - 1]), int(dist[lab == i].min())))
        seen[r] = k
for rel, L in sorted(hits.items()): print(rel, len(L), L[:6])
json.dump(hits, open(sys.argv[2], "w")) if len(sys.argv) > 2 else None
