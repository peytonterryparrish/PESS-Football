"""v0.27: the number maps of the new celebrations (frames ce27_*) added below player_tk23's own, which keep the repairs of fix_sprites27.py.
    python Tools/coupe/celeb27_numbers.py <folder numbers23.py wrote to> <folder of the map to grow> """
import sys, json
import numpy as np
from PIL import Image
S, D = [a.rstrip("/") + "/player_tk23" for a in sys.argv[1:3]]; SUF = ("_num23", "_num23_px", "_num23_uv")
F = json.load(open(S + ".json"))["frames"]; Rs, J = json.load(open(S + "_num23.json"))["rects"], json.load(open(D + "_num23.json")); R = J["rects"]
A = [np.array(Image.open(S + s + ".png")) for s in SUF]; B = [np.array(Image.open(D + s + ".png")) for s in SUF]; W, H = J["size"]; assert B[0].shape[:2] == (H, W)
new = sorted({"%d,%d" % tuple(v[:2]) for k, v in F.items() if "/ce27_" in k}); have = [k for k in new if k in Rs]; print(len(new), "drawings,", len(have), "with a number,", sum(k in R for k in new), "there already")
x, y, rh, at = 0, H, 0, {}
for k in sorted((k for k in have if k not in R), key=lambda k: -Rs[k][3]):
    w, h = Rs[k][2:4]
    if x + w + 2 > W: x = 0; y += rh + 2; rh = 0
    at[k] = (x, y); x += w + 2; rh = max(rh, h)
if at:
    H2 = -(-(y + rh + 2) // 64) * 64; B = [np.concatenate([b, np.zeros((H2 - H,) + b.shape[1:], b.dtype)]) for b in B]
    for k, (qx, qy) in at.items():
        sx, sy, w, h = Rs[k][:4]
        for a, b in zip(A, B): b[qy:qy + h, qx:qx + w] = a[sy:sy + h, sx:sx + w]
        R[k] = [qx, qy] + Rs[k][2:]
    J["size"] = [W, H2]
    for s, b in zip(SUF, B): Image.fromarray(b).save(D + s + ".png", optimize=True)
    json.dump(J, open(D + "_num23.json", "w"), separators=(",", ":")); print("map", W, H, "->", H2)
