"""contact sheets of numbers23.py's result, drawn as the game's material draws them:
python Tools/coupe/numbers23_look.py <out.png> <number> <what> [count]   what: a direction/take (north/run22), 'seed:7:n' random drawings of facing n, or 'old' beside"""
import sys, os, json, numpy as np, random
from PIL import Image, ImageDraw
from scipy.ndimage import map_coordinates
W = os.environ.get("PF_W98A", "GameData/Sprites/W98A").replace("\\", "/").rstrip("/") + "/"; R = os.environ.get("PF_ROLE", "player_run22"); Image.MAX_IMAGE_PIXELS = None
def sets():
    js = json.load(open(W + R + ".json"))["frames"]; A = Image.open(W + R + ".png").convert("RGBA"); nj = json.load(open(W + R + "_num23.json"))["rects"]
    return js, A, nj, np.array(Image.open(W + R + "_num23.png")), np.array(Image.open(W + R + "_num23_px.png")), np.array(Image.open(W + "numbers23.png"))[..., 0] / 255.
def draw(S, key, num, Z=3, new=True, ink=(244, 244, 244), ink2=(20, 40, 150), flip=None):
    js, A, nj, M, X, D = S; v = js[key]; x, y, f, w, h = map(int, v[:5]); a = np.array(A.crop((x, y, x + w, y + h))).astype(float); q = nj.get("%d,%d" % (x, y)); mir = bool(f)
    big = lambda im: np.array(Image.fromarray(im.clip(0, 255).astype(np.uint8)).resize((w * Z, h * Z), Image.NEAREST if Z >= 2 else Image.BOX)).astype(float)
    if new and q:
        mx, my, mw, mh, ox, oy, nb = q; p = X[my:my + mh, mx:mx + mw].astype(float); z = p[..., 3] > 0; a[oy:oy + mh, ox:ox + mw, :3][z] = p[..., :3][z]
    o = big(a)
    if new and q and q[6]:
        m = M[my:my + mh, mx:mx + mw].astype(float); Y, XX = np.mgrid[0:mh * Z, 0:mw * Z]; c = [(Y + .5) / Z - .5, (XX + .5) / Z - .5]
        u, v_, b, al = (map_coordinates(m[..., i], c, order=1, mode="nearest") for i in range(4)); sh = v_ > 127; u = u / 255; v_ = np.where(sh, v_ - 132, v_) / 123
        if mir: u = 1 - u
        t = map_coordinates(D, [(num // 10 + v_.clip(0, 1)) * 96 - .5, (num % 10 + u.clip(0, 1)) * 96 - .5], order=1) * al / 255; k = np.clip(.45 + .55 * b / 128, .55, 1.04)[..., None]; T = o[oy * Z:(oy + mh) * Z, ox * Z:(ox + mw) * Z]
        T[..., :3] = T[..., :3] * (1 - t[..., None]) + np.where(sh[..., None], ink2, ink) * k * t[..., None]
    al = o[..., 3:] / 255; o = o[..., :3] * al + np.array([70, 110, 60]) * (1 - al)
    return Image.fromarray((o[:, ::-1] if mir else o).astype(np.uint8))
def sheet(S, items, num, out, Z=3, cols=14, cw=56, ch=62, new=True):
    rows = (len(items) + cols - 1) // cols; I = Image.new("RGB", (cols * cw * Z, rows * (ch * Z + 12)), (30, 30, 30)); d = ImageDraw.Draw(I)
    for i, it in enumerate(items):
        k, n = it if isinstance(it, tuple) else (it, num); im = draw(S, k, n, Z, new); x = (i % cols) * cw * Z; y = (i // cols) * (ch * Z + 12); w, h = im.size; x0 = max(0, (w - cw * Z) // 2)
        I.paste(im.crop((x0, 0, x0 + min(cw * Z, w), min(h, ch * Z))), (x, y + 12)); d.text((x, y), k.replace("north", "N").replace("south", "S").replace("east", "E").replace("west", "W"), fill=(255, 255, 0))
    I.save(out); print(out, I.size)
if __name__ == "__main__":
    S = sets(); out, num, what = sys.argv[1], int(sys.argv[2]), sys.argv[3]; cnt = int(sys.argv[4]) if len(sys.argv) > 4 else 84
    if what.startswith("seed:"):
        _, s, f = what.split(":"); random.seed(int(s)); ks = [k for k in S[0] if k.split("/")[0] == f]; ks = random.sample(ks, cnt)
        sheet(S, [(k, num if num else random.randint(1, 23)) for k in ks], num, out)
    else:
        ks = sorted(k for k in S[0] if any(k.startswith(w + "_f") for w in what.split(","))); sheet(S, ks[:cnt], num, out)
