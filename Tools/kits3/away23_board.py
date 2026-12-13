"""v0.22.1 away23: the owner's away sheets beside the kits as the match draws them (the game's recolour and shirt numbers, in Python).
    python Tools/kits3/away23_board.py <folder of the sheets> <out.png> [scale] [nation ...]     (for looking at; nothing here goes into the game)"""
import json, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(HERE, "..", "coupe"))
import kits2 as K2, away23_designs as A, numbers23_look as L
from scipy.ndimage import map_coordinates
R = "player_run22"; os.chdir(K2.ROOT); Image.MAX_IMAGE_PIXELS = None
S = L.sets(); UV = np.array(Image.open(L.W + R + "_uv.png")); PU = np.array(Image.open(L.W + R + "_num23_uv.png"))
def figure(key, strip, num, Z):
    js, at, nj, M, X, D = S; x, y, f, w, h = map(int, js[key][:5]); a = np.array(at.crop((x, y, x + w, y + h))); u = UV[y:y + h, x:x + w].copy(); q = nj.get("%d,%d" % (x, y))
    if q:
        mx, my, mw, mh, ox, oy, nb = q; p = X[my:my + mh, mx:mx + mw]; z = p[..., 3] > 0; a[oy:oy + mh, ox:ox + mw, :3][z] = p[..., :3][z]; u[oy:oy + mh, ox:ox + mw][z] = PU[my:my + mh, mx:mx + mw][z]
    o = np.array(Image.fromarray(K2.recolour2(a, u, strip)).resize((w * Z, h * Z), 0)).astype(float)
    if q and q[6]:
        m = M[my:my + mh, mx:mx + mw].astype(float); Y, XX = np.mgrid[0:mh * Z, 0:mw * Z]; c = [(Y + .5) / Z - .5, (XX + .5) / Z - .5]; uu, v, b, al = (map_coordinates(m[..., i], c, order=1, mode="nearest") for i in range(4))
        sh = v > 127; uu = uu / 255; v = np.where(sh, v - 132, v) / 123; uu = 1 - uu if f > .5 else uu
        t = map_coordinates(D, [(num // 10 + v.clip(0, 1)) * 96 - .5, (num % 10 + uu.clip(0, 1)) * 96 - .5], order=1) * al / 255; k = np.clip(.5 + .5 * b / 128, .62, 1.05)[..., None]; T = o[oy * Z:(oy + mh) * Z, ox * Z:(ox + mw) * Z]
        T[..., :3] = T[..., :3] * (1 - t[..., None]) + np.where(sh[..., None], strip[56, 2, :3].astype(float), strip[56, 0, :3].astype(float)) * k * t[..., None]
    o = o.clip(0, 255).astype(np.uint8); return Image.fromarray(o[:, ::-1] if f > .5 else o)
def board(sheets, out, Z=3, nats=None, cols=3):
    nats = nats or list(A.D); keys = ("south/idle_01_f01", "south-east/run22_f06", "east/run22_f02", "north/idle_01_f01"); cw, ch = 250 + 4 * 56 * Z + 20, max(290, 100 * Z + 30)
    I = Image.new("RGB", (cols * cw, ((len(nats) + cols - 1) // cols) * ch), (40, 42, 46)); d = ImageDraw.Draw(I); F = ImageFont.truetype("arialbd.ttf", 18)
    for i, n in enumerate(nats):
        x, y = (i % cols) * cw, (i // cols) * ch; st = A.strip(n); im = Image.open(os.path.join(sheets, A.D[n][0].src + ".PNG")).convert("RGB").crop((80, 105, 745, 1010)); ImageDraw.Draw(im).rectangle((0, 0, 110, 60), fill=(166, 168, 173))
        im.thumbnail((240, ch - 32)); I.paste(im, (x + 4, y + 26)); d.text((x + 6, y + 3), n.upper(), fill="white", font=F); d.rectangle((x + 250, y + 26, x + cw - 8, y + ch - 6), fill=(60, 118, 40))
        for j, k in enumerate(keys): g = figure(k, st, 10 if j % 3 else 7 if j else 18, Z); I.paste(g, (x + 256 + j * 56 * Z + (56 * Z - g.width) // 2, y + ch - 10 - g.height), g)
    I.save(out); print(out, I.size)
if __name__ == "__main__": board(sys.argv[1], sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 3, sys.argv[4:] or None)
