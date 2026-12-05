"""The sticker portraits on one pixel grid, with every face in the same place and at the same size.

  python Tools/wc98/ui/portraits_px.py                    -> GameData/Portraits rebuilt from ArtWork/audit_portraits_v015/backup
  python Tools/wc98/ui/portraits_px.py --src D --out O [nations...] [--sheets S]   (S: a contact sheet a nation, with the lines)

Why: the 1998 sheets were drawn at different sizes, so after the cut some men came out in big hard pixels (Belgium, about
5.5 px) and some in small soft ones (Nigeria, Paraguay, Chile, about 4), and the faces sat at different heights. This pass:
  1 finds the face: a mean face (brow to chin, cheek to cheek, no hair, no ears; portraits_face.npy) is matched over
    scale and place (normalised correlation on the grey picture, so skin tone does not matter). Hair is left out on
    purpose: it varies from man to man and stays as it is.
  2 moves and scales the man so that face sits on the same lines on every sticker (FRAME below); the shirt that the
    move uncovers at the sides and the bottom is the shirt mirrored, the top stays clear.
  3 puts him on one grid of 5 x 5 blocks (Belgium's size), 56 x 84 blocks: each block is the mean of the opaque pixels
    in its middle 3 x 3 (crisp like a sampled pixel, without the specks), solid when at least half of that was; every
    gap inside him and every one-block bite out of his outline closes, lone specks and one-block stubs go (mend());
    then 96 colours; then back up to 280 x 420 with hard edges.
portraits_px_fixes.json (optional) overrides a measurement for a man the face finder gets wrong: {"spain_3": {"eye_y": 150}}.
portraits_px_report.json says, for each man, where his face was before and where it is after."""
import os, sys, json, glob
import numpy as np, cv2

CW, CH = 280, 420
GRID = 5                            # Belgium's art pixel, measured on its sheet: 5 to 6 sheet pixels, about 5.5 here


def dims(g):
    """blocks across and down, and how far the grid hangs off the left (6 -> 47 x 70 on 282 x 420, one pixel off each side)"""
    c = -(-CW // g); c += (c * g - CW) % 2 and 1 or 0; return c, -(-CH // g), (c * g - CW) // 2


CORE = 3                            # see grid()
COLOURS = 96
# the face lines in the 280 x 420 frame (scale 1 = Belgium's face size)
FRAME = {"centre_x": 140, "eye_y": 165, "scale": 1.0}
# the mean face, in Belgium no. 2's frame: its box, and the lines inside it
TBOX = (85, 110, 195, 262)          # x0, y0, x1, y1
T_EYE, T_CHIN, T_MID = 33, 145, 55  # eye line, chin and centre line, from the box's corner
HERE = os.path.dirname(os.path.abspath(__file__))
TPL = os.path.join(HERE, "portraits_face.npy")


def grey(a):
    g = cv2.cvtColor(a[..., :3], cv2.COLOR_RGB2GRAY).astype(np.float32); g[a[..., 3] == 0] = 128
    return cv2.GaussianBlur(g, (0, 0), 1.5)


def locate(a, T):
    """(score, scale, x, y): the face box's corner and its scale against the mean face"""
    g = grey(a)[:340]; best = (-2, 1, 0, 0)

    def at(k):
        r = cv2.resize(g, None, fx=1 / k, fy=1 / k, interpolation=cv2.INTER_AREA)
        if r.shape[0] < T.shape[0] or r.shape[1] < T.shape[1]: return (-2, k, 0, 0)
        _, v, _, l = cv2.minMaxLoc(cv2.matchTemplate(r, T, cv2.TM_CCOEFF_NORMED)); return (v, k, l[0] * k, l[1] * k)
    for k in np.arange(0.70, 1.42, 0.02): best = max(best, at(k))
    for k in np.arange(best[1] - 0.02, best[1] + 0.021, 0.005): best = max(best, at(k))
    return best


def face_template(pics):
    """the mean face of a set of portraits, starting from Belgium no. 2 (the look we want)"""
    x0, y0, x1, y1 = TBOX; T = grey(pics["belgium_2"])[y0:y1, x0:x1].copy()
    for _ in range(2):
        acc = np.zeros_like(T); n = 0
        for a in pics.values():
            v, k, x, y = locate(a, T)
            if v < .6: continue
            w = cv2.warpAffine(grey(a), np.float32([[k, 0, x], [0, k, y]]), (T.shape[1], T.shape[0]), flags=cv2.WARP_INVERSE_MAP | cv2.INTER_LINEAR)
            acc += (w - w.mean()) / (w.std() + 1e-3); n += 1
        T = (acc / n).astype(np.float32)
    return T


def measure(a, T):
    v, k, x, y = locate(a, T)
    al = a[..., 3] > 0; cx = x + k * T_MID
    band = al[:, max(0, int(cx) - 50):int(cx) + 50]; rows = np.where(band.sum(1) > 8)[0]
    return {"score": round(float(v), 3), "scale": round(float(k), 4), "centre_x": round(float(cx), 1), "eye_y": round(float(y + k * T_EYE), 1),
            "chin_y": round(float(y + k * T_CHIN), 1), "top_y": int(rows[0]) if len(rows) else -1}


def place(a, m, frame=FRAME, g=GRID):
    """move and scale so the face sits on the frame's lines; returns the grid's canvas (282 x 420 for 6), premultiplied"""
    c, r, off = dims(g); s = frame["scale"] / m["scale"]; P = 80
    pm = np.concatenate([a[..., :3].astype(np.float32) * (a[..., 3:4] / 255.), a[..., 3:4].astype(np.float32)], 2)
    # the shirt goes on past the sides and the bottom (mirrored); above the head there is nothing. The last rows and
    # columns go first: some cuts kept a sliver of the sheet's frame there (France 3's red rule, France 16's black one)
    E, B = 4, 8; pm = pm[:CH - B, E:CW - E]
    pm = cv2.copyMakeBorder(pm, 0, P + B, P + E, P + E, cv2.BORDER_REFLECT); pm = cv2.copyMakeBorder(pm, P, 0, 0, 0, cv2.BORDER_CONSTANT, value=0)
    tx = (frame["centre_x"] + off) - s * (m["centre_x"] + P); ty = frame["eye_y"] - s * (m["eye_y"] + P)
    return cv2.warpAffine(pm, np.float32([[s, 0, tx], [0, s, ty]]), (c * g, r * g), flags=cv2.INTER_LINEAR, borderMode=cv2.BORDER_CONSTANT, borderValue=0)


def grid(o, g=GRID, core=None):
    """the blocks: each is the mean of the opaque pixels in its middle core x core (the whole block when None; 1 = the
    nearest pixel), and solid when at least half of that was"""
    c, r, _ = dims(g); b = o[:r * g].reshape(r, g, c, g, 4)
    if core: lo = (g - core) // 2; b = b[:, lo:lo + core, :, lo:lo + core]
    w = b[..., 3].sum((1, 3)) / 255.; cov = w / (b.shape[1] * b.shape[3]); col = b[..., :3].sum((1, 3)) / np.maximum(w[..., None], 1e-3)
    return np.clip(col, 0, 255).astype(np.uint8), cov >= .5


def palette(col, solid, n=COLOURS):
    from PIL import Image
    px = col[solid].reshape(1, -1, 3)
    if px.size == 0: return col
    q = Image.fromarray(px).quantize(n, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = np.array(q.getpalette()[:3 * n]).reshape(-1, 3)
    out = col.copy(); out[solid] = pal[np.array(q).ravel()]
    return out


def neighbours(solid):
    """solid 4- and 8-neighbours of each block (the canvas edge repeats the edge blocks)"""
    sp = np.pad(solid, 1, mode="edge").astype(np.int32); h, w = solid.shape
    at = lambda dy, dx: sp[1 + dy:1 + dy + h, 1 + dx:1 + dx + w]
    n4 = at(1, 0) + at(-1, 0) + at(0, 1) + at(0, -1)
    return n4, n4 + at(1, 1) + at(1, -1) + at(-1, 1) + at(-1, -1)


def mend(col, solid, full, fcov):
    """v0.16 (owner: "some pixels are missing in the hair on the portrait"): every gap inside the man is closed, of any
    size (France 22's black hair and South Korea 22's had holes cut through to the sticker; collars lost their trim
    stripes), and so is every bite out of his outline (a clear block with solid blocks on three sides) where the sheet
    had paint and the grid lost it; bites the artist drew (the gaps between Mexico 10's spikes) stay. A block that hangs
    on by one side only goes, and so does a lone speck. A new block takes the colour of the sheet under it when the
    sheet had some there, otherwise it is painted in from the blocks around it."""
    from scipy.ndimage import binary_fill_holes
    was = solid.copy()
    solid = binary_fill_holes(solid)
    for _ in range(8):
        n4, _ = neighbours(solid); bite = ~solid & (n4 >= 3) & (fcov >= .3)
        if not bite.any(): break
        solid = solid | bite
    n4, n8 = neighbours(solid); solid = solid & ~((n4 <= 1) & (n8 <= 2)) & (n8 > 0)
    new = solid & ~was
    if new.any():
        paint = cv2.inpaint(np.ascontiguousarray(col), (~was).astype(np.uint8), 2, cv2.INPAINT_TELEA)
        use = new & (fcov >= .2); col = col.copy(); col[new] = paint[new]; col[use] = full[use]
    return col, solid


def finish(a, T, frame=FRAME, m=None, g=GRID, core=CORE):
    """one portrait (280 x 420 RGBA) on the common grid and lines; returns (picture, measurement)"""
    m = m or measure(a, T); _, _, off = dims(g)
    o = place(a, m, frame, g); col, solid = grid(o, g, core)
    c, r, _ = dims(g); b = o[:r * g].reshape(r, g, c, g, 4); w = b[..., 3].sum((1, 3)) / 255.
    full = np.clip(b[..., :3].sum((1, 3)) / np.maximum(w[..., None], 1e-3), 0, 255).astype(np.uint8)
    col, solid = mend(col, solid, full, w / (g * g))
    col = palette(col, solid)
    big = np.repeat(np.repeat(np.dstack([col, solid.astype(np.uint8) * 255]), g, 0), g, 1)
    return np.ascontiguousarray(big[:CH, off:off + CW]), m


def load(p):
    from PIL import Image
    return np.array(Image.open(p).convert("RGBA"))


def contact(paths, out, label=None, guides=True):
    """a nation's 22 on one sheet, on sticker blue, with the frame's lines"""
    from PIL import Image, ImageDraw
    W = Image.new("RGB", (8 * 290 + 10, 3 * 450 + 10), (40, 52, 96)); d = ImageDraw.Draw(W)
    for i, p in enumerate(paths):
        x, y = 10 + (i % 8) * 290, 10 + (i // 8) * 450
        d.rectangle((x, y, x + CW - 1, y + CH - 1), fill=(90, 130, 210))
        if guides:
            for gy in (8, 336): d.line((x, y + gy, x + CW - 1, y + gy), fill=(60, 90, 160))
        im = Image.open(p).convert("RGBA"); W.paste(im, (x, y), im)
        if guides:
            for gy, c in ((FRAME["eye_y"], (255, 230, 0)), (LINES["chin_y"], (0, 255, 180)), (LINES["top_y"], (255, 120, 0))): d.line((x, y + gy, x + 12, y + gy), fill=c); d.line((x + CW - 13, y + gy, x + CW - 1, y + gy), fill=c)
            d.line((x + 140, y, x + 140, y + 6), fill=(255, 230, 0)); d.line((x + 140, y + CH - 7, x + 140, y + CH - 1), fill=(255, 230, 0))
        d.text((x, y + CH + 4), os.path.basename(p)[:-4] + (f"  {label[i]}" if label else ""), fill=(230, 230, 230))
    W.save(out)


LINES = {"top_y": 55, "chin_y": 277}   # the median hair top and the chin after a run (portraits_px_report.json); guides on the contact sheets

def _one(job):
    from PIL import Image
    n, src, out, fix = job; T = np.load(TPL); a = load(f"{src}/{n}.png")
    m = measure(a, T); m.update(fix); b, _ = finish(a, T, m=m)
    Image.fromarray(b).save(f"{out}/{n}.png", optimize=True)
    return n, {"before": m, "after": measure(b, T)}


if __name__ == "__main__":
    from multiprocessing import Pool
    arg = sys.argv[1:]; opt = lambda k, d: arg[arg.index(k) + 1] if k in arg else d
    src, out, sheets = opt("--src", "ArtWork/audit_portraits_v015/backup"), opt("--out", "GameData/Portraits"), opt("--sheets", None)
    only = [x for x in arg if not x.startswith("--") and x not in (src, out, sheets)]
    names = sorted(os.path.basename(f)[:-4] for f in glob.glob(f"{src}/*.png"))
    if not os.path.exists(TPL): np.save(TPL, face_template({n: load(f"{src}/{n}.png") for n in names}))
    fx = os.path.join(HERE, "portraits_px_fixes.json"); fixes = json.load(open(fx)) if os.path.exists(fx) else {}
    os.makedirs(out, exist_ok=True)
    with Pool(max(1, (os.cpu_count() or 2) - 2)) as pool:
        rep = dict(pool.map(_one, [(n, src, out, fixes.get(n, {})) for n in names if not only or n.rsplit("_", 1)[0] in only]))
    rp = os.path.join(HERE, "portraits_px_report.json")
    if out == "GameData/Portraits":
        old = json.load(open(rp)) if os.path.exists(rp) else {}; old.update(rep); json.dump(old, open(rp, "w"), indent=0, sort_keys=True)
    A = [r["after"] for r in rep.values()]
    for k in ("scale", "centre_x", "eye_y", "chin_y", "top_y"): print(k, np.percentile([x[k] for x in A], [0, 5, 50, 95, 100]).round(2))
    if sheets:
        os.makedirs(sheets, exist_ok=True)
        for nat in sorted({n.rsplit("_", 1)[0] for n in rep}): contact([f"{out}/{nat}_{i}.png" for i in range(1, 23)], f"{sheets}/{nat}.png")
