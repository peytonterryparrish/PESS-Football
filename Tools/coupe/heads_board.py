"""v0.17 heads approval boards (behind -pfheads): a Python replica of the game's draw (heads.py compose: the drawn head erased
by <role>_hdops.png, the head type's cell from heads.png at the drawing's neck point, the upper part before the body and the
hanging hair after it), on the approved takes in -pfkits2's kits (kits2.recolour2) with -pflooks' looks (looks.apply, also
on the head cell through heads_looks.png). No game run.

  python -I Tools/coupe/heads_board.py OUT_DIR catalogue          -> catalogue.png (the distinctive portraits + counts)
  python -I Tools/coupe/heads_board.py OUT_DIR library            -> library.png (every head, 8 facings, 4x)
  python -I Tools/coupe/heads_board.py OUT_DIR pitch              -> pitch_<n>.png (portrait vs on-pitch, distinctive men)
  python -I Tools/coupe/heads_board.py OUT_DIR teams [nation ...] -> lineup_<nation>.png
  python -I Tools/coupe/heads_board.py OUT_DIR clips              -> clip_<what>.webp (run, shot, header, slide, dive)
  python -I Tools/coupe/heads_board.py OUT_DIR checks             -> checks.png (front/back/side/run/shot/header/slide/keeper, 1x and 4x)
"""
import json, math, os, sys
import numpy as np
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import looks as LK
import kits2 as K2
import kits2_board as KB
import looks_board as LB
from heads_catalogue import HEADS, DISTINCT, WHY, PICKS

ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
W98A = os.path.join(ROOT, "GameData", "Sprites", "W98A")
BG = (54, 112, 58, 255)
DARK = (24, 24, 28)
NATIONS = ["colombia", "nigeria", "jamaica", "cameroon", "brazil", "netherlands", "england", "japan"]

_c = {}
def heads_lib():
    if "lib" not in _c:
        js = json.load(open(os.path.join(W98A, "heads.json")))
        a = np.array(Image.open(os.path.join(W98A, "heads.png")).convert("RGBA"))
        l = np.array(Image.open(os.path.join(W98A, "heads_looks.png")).convert("RGBA"))
        _c["lib"] = (js, a, l)
    return _c["lib"]

def role_heads(role):
    k = "r" + role
    if k not in _c:
        fr = json.load(open(os.path.join(W98A, role + "_heads.json")))["frames"]
        op = np.array(Image.open(os.path.join(W98A, role + "_hdops.png")).convert("RGBA"))
        _c[k] = (fr, op)
    return _c[k]

def players():
    if "pl" not in _c: _c["pl"] = json.load(open(os.path.join(W98A, "heads_players.json")))["players"]
    return _c["pl"]

def ops_apply(img, ops):
    """the game's PFHeads::ApplyOps on one drawing's rectangle (copies come from body pixels, never erased ones)"""
    o = img.copy(); m = ops[..., 3] > 0
    if not m.any(): return o
    ys, xs = np.nonzero(m)
    op = ops[ys, xs, 0]; dx = ops[ys, xs, 1].astype(int) - 128; dy = ops[ys, xs, 2].astype(int) - 128
    cp = op == 2
    o[ys[cp], xs[cp]] = img[np.clip(ys[cp] + dy[cp], 0, img.shape[0] - 1), np.clip(xs[cp] + dx[cp], 0, img.shape[1] - 1)]
    o[ys[~cp], xs[~cp]] = 0
    return o

def cell(head, d, ang, lower):
    js, a, l = heads_lib()
    if head not in js["heads"]: return None
    angs = js["angles"]; best = min(range(len(angs)), key=lambda i: abs((ang - angs[i] + 180) % 360 - 180))
    r = js["heads"][head][d * len(angs) + best][1 if lower else 0]
    if not r: return None
    x, y, w, h, px, py = r
    return a[y:y + h, x:x + w], l[y:y + h, x:x + w], (px, py)

def paste(dst, src, x, y):
    h, w = src.shape[:2]; H, W = dst.shape[:2]
    a0, b0 = max(0, x), max(0, y); a1, b1 = min(W, x + w), min(H, y + h)
    if a1 <= a0 or b1 <= b0: return
    s = src[b0 - y:b1 - y, a0 - x:a1 - x].astype(np.float32) / 255.; al = s[..., 3:4]
    d = dst[b0:b1, a0:a1]; d[..., :3] = s[..., :3] * al + d[..., :3] * (1 - al); d[..., 3:4] = al + d[..., 3:4] * (1 - al)

def drawing(role, key, nat=None, kind=None, lk=None, head=None, data=None, heads=True, pad=26):
    """one drawing as the game draws it with -pfkits2 (nat/kind) -pflooks (lk) -pfheads (head; None = drawn head kept),
    flipped as stored. Returns (RGBA uint8 of the rect grown by pad each side, (offx - pad, offy - pad))"""
    js, a, uv, lm = LB.atlas(role)
    x, y, fl, w, h, ox, oy = js["frames"][key][:7]
    c = a[y:y + h, x:x + w]; look = lm[y:y + h, x:x + w]
    if nat: c = K2.recolour2(c, uv[y:y + h, x:x + w], K2.strip_of(nat, kind))
    fr, ops = role_heads(role); anc = fr.get(key) if heads and head else None
    if anc:
        o = ops[y:y + h, x:x + w]; c = ops_apply(c, o); look = ops_apply(look, o)
    if lk is not None: c = LK.apply(c, look, data, lk)
    out = np.zeros((h + 2 * pad, w + 2 * pad, 4), np.float32)
    flip = fl > .5
    def put_head(lower):
        if not anc: return
        cl = cell(head, anc[0], anc[1], lower)
        if cl is None: return
        im, lo, (px, py) = cl
        if lk is not None: im = LK.apply(im, lo, data, lk)
        nx = (w - anc[2]) if flip else anc[2]; ny = anc[3]
        if flip: im = im[:, ::-1]; px = im.shape[1] - px
        paste(out, im, int(round(nx + pad - px)), int(round(ny + pad - py)))
    put_head(False)
    paste(out, c[:, ::-1] if flip else c, pad, pad)
    put_head(True)
    al = np.clip(out[..., 3:4], 1e-6, 1); rgb = np.where(out[..., 3:4] > 0, out[..., :3] / al, 0)
    return (np.clip(np.dstack([rgb, out[..., 3:4]]), 0, 1) * 255).astype(np.uint8), (ox - pad, oy - pad)

def on_feet(parts, size=(150, 200), feet=(75, 175), bg=BG):
    """drawings placed by their feet offsets on one canvas (several overlay, e.g. none)"""
    o = np.zeros((size[1], size[0], 4), np.float32)
    for img, (ox, oy) in parts: paste(o, img, int(feet[0] + ox), int(feet[1] + oy))
    im = Image.new("RGBA", size, bg)
    al = np.clip(o[..., 3:4], 1e-6, 1); rgb = np.where(o[..., 3:4] > 0, o[..., :3] / al, 0)
    im.alpha_composite(Image.fromarray((np.clip(np.dstack([rgb, o[..., 3:4]]), 0, 1) * 255).astype(np.uint8)))
    return im.convert("RGB")

def up(im, s): return im.resize((im.width * s, im.height * s), Image.NEAREST)

def font(n): return KB.font(n)

def label(im, text, size=18, bg=DARK, fg=(235, 235, 235)):
    out = Image.new("RGB", (im.width, im.height + size + 8), bg); out.paste(im, (0, size + 8))
    ImageDraw.Draw(out).text((4, 2), text, fill=fg, font=font(size)); return out

row, col = LB.row, LB.col

def key(role, p): return KB.key_like(role, p)

def man(pid):
    """(nation, head, look) of a portrait id"""
    nat = pid.rsplit("_", 1)[0]
    return nat, players().get(pid, "mullet"), LK_DATA["players"].get(pid)

def portrait(pid, h=180):
    p = os.path.join(LK.PORTRAITS, pid + ".png")
    im = Image.open(p).convert("RGBA"); im = im.resize((int(im.width * h / im.height), h), Image.LANCZOS)
    bg = Image.new("RGBA", im.size, DARK + (255,)); bg.alpha_composite(im); return bg.convert("RGB")

# -------------------------------------------------------------------------------------------------------------- boards
def catalogue_board(out):
    cat = json.load(open(os.path.join(ROOT, "ArtWork", "heads", "catalogue.json")))
    counts = cat["counts"]; pl = cat["players"]
    tiles = []
    for pid in sorted(DISTINCT, key=lambda p: (p.split("_")[0], int(p.rsplit("_", 1)[1]))):
        nat, n = pid.rsplit("_", 1)
        hd = DISTINCT[pid]; shared = [q for q, v in pl.items() if v == hd and q != pid]
        t = label(portrait(pid, 210), WHY.get(pid, ""), 13, fg=(170, 200, 255))
        t = label(t, "%s%s" % (hd, " (+ %s)" % ", ".join(shared) if shared else ""), 14)
        tiles.append(label(t, "%s #%s" % (nat.upper().replace("-", " ").replace("SOUTH ", "S. "), n), 16, fg=(255, 220, 90)))
    grid = col([row(tiles[i:i + 11], 8) for i in range(0, len(tiles), 11)], 10)
    basic = []
    for hd in sorted((h for h in counts if HEADS[h]["basic"]), key=lambda h: -counts[h]):
        ex = sorted(q for q, v in pl.items() if v == hd)
        step = max(1, len(ex) // 10); picks = ex[::step][:10]
        basic.append(label(row([portrait(q, 110) for q in picks], 3), "%s: %d men  (e.g. %s)" % (hd, counts[hd], ", ".join(picks[:4])), 16))
    nb, nd = cat["basic_players"], cat["distinct_players"]
    head = Image.new("RGB", (grid.width, 70), DARK); d = ImageDraw.Draw(head)
    d.text((8, 6), "HEADS CATALOGUE: %d portraits (32 nations x 22) -> %d on %d shared basic heads, %d on %d distinctive heads"
           % (nb + nd, nb, sum(1 for h in counts if HEADS[h]["basic"]), nd, sum(1 for h in counts if not HEADS[h]["basic"])), fill=(255, 255, 255), font=font(26))
    d.text((8, 40), "Basic heads:  " + ", ".join("%s %d" % (h, c) for h, c in sorted(counts.items(), key=lambda kv: -kv[1]) if HEADS[h]["basic"]) + "   (each man's own hair colour with -pflooks).  Below: the 33 distinctive men, each on a head of his own, his own hair colour", fill=(200, 200, 200), font=font(15))
    col([head, grid, label(col(basic, 6), "BASIC HEADS (shared; examples of the men on each)", 22)], 12).save(os.path.join(out, "catalogue.png"), optimize=True)

def library_board(out):
    js = heads_lib()[0]
    names = list(js["heads"])
    rows_ = []
    for nm in names:
        figs = []
        for d in LK_DIRS:
            k = key("player", d + "/idle_00_f00")
            img, off = drawing("player", k, head=nm)
            figs.append(on_feet([(img, off)], (96, 130), (48, 118)))
        n = sum(1 for v in players().values() if v == nm)
        tag = "basic, recoloured per man" if HEADS[nm]["basic"] else "distinctive, own colours"
        rows_.append(label(up(row(figs, 2), 4), "%s  (%s; %d men)%s" % (nm, tag, n, "  = the drawn France head" if nm == "mullet" else ""), 22))
    for i in range(0, len(rows_), 6):
        col(rows_[i:i + 6], 8).save(os.path.join(out, "library_%d.png" % (i // 6 + 1)), optimize=True)

LK_DIRS = ["south", "south-east", "east", "north-east", "north", "north-west", "west", "south-west"]
PITCH_POSES = [("idle S", "player", "south/idle_00_f00"), ("idle N", "player", "north/idle_00_f00"), ("idle E", "player", "east/idle_00_f00"),
               ("run SE", "player", "south-east/run_00_f03"), ("shot E", "player", "east/shot_00_f05"), ("header S", "player", "south/header_00_f04"),
               ("slide E", "player", "east/slide_00_f04")]

def pitch_board(out):
    ids = sorted(DISTINCT, key=lambda p: (p.split("_")[0], int(p.rsplit("_", 1)[1])))
    rows_ = []
    for pid in ids:
        nat, hd, lk = man(pid)
        before = [on_feet([drawing(r, key(r, k), nat, "home", lk, None, LK_DATA)], (110, 150), (55, 135)) for _, r, k in PITCH_POSES[:3]]
        after = [on_feet([drawing(r, key(r, k), nat, "home", lk, hd, LK_DATA)], (110, 150), (55, 135)) for _, r, k in PITCH_POSES]
        img = row([portrait(pid, 450), label(up(row(before, 2), 3), "today (-pflooks)", 16), label(up(row(after, 2), 3), "-pfheads: " + " / ".join(p[0] for p in PITCH_POSES), 16)], 10)
        rows_.append(label(img, "%s #%s  %s  ->  %s" % (nat.upper(), pid.rsplit("_", 1)[1], WHY.get(pid, ""), hd), 22, fg=(255, 220, 90)))
    for i in range(0, len(rows_), 4):
        col(rows_[i:i + 4], 10).save(os.path.join(out, "pitch_%d.png" % (i // 4 + 1)), optimize=True)

def lineup_board(out, nat):
    men = []
    for i in range(1, 13):
        pid = "%s_%d" % (nat, i); _, hd, lk = man(pid)
        if i in (1, 12):
            f = [on_feet([drawing("keeper", key("keeper", "south/gk_set"), nat, "keeper", lk, hd, LK_DATA)], (110, 150), (55, 135)),
                 on_feet([drawing("keeper_back", key("keeper_back", "north/gk_set"), nat, "keeper", lk, hd, LK_DATA)], (110, 150), (55, 135))]
        else:
            f = [on_feet([drawing("player", key("player", k), nat, "home", lk, hd, LK_DATA)], (110, 150), (55, 135)) for k in ("south/idle_00_f00", "north/idle_00_f00")]
        men.append(label(row([portrait(pid, 300), up(row(f, 0), 2)], 2), "%d %s" % (i, hd), 18))
    label(col([row(men[:6], 6), row(men[6:], 6)], 8), "%s: squad places 1-12 (1 and 12 keepers), -pfkits2 home kit, -pflooks, -pfheads, 2x" % nat.upper(), 26).save(
        os.path.join(out, "lineup_%s.png" % nat), optimize=True)

def checks_board(out):
    """the risky frames, drawn head vs new head, at 1x and 4x: a basic head, the afro, the ponytails"""
    poses = [("front", "player", "south/idle_00_f00"), ("back", "player", "north/idle_00_f00"), ("side", "player", "east/idle_00_f00"),
             ("run", "player", "east/run_00_f05"), ("shot", "player", "east/shot_hard_00_f06"), ("header", "player", "south-east/header_00_f05"),
             ("slide", "player", "east/slide_00_f05"), ("throw", "player", "south/throwin_00_f03"), ("celebrate", "player", "south/celebrate_00_f06"),
             ("gk set", "keeper", "south/gk_set"), ("gk dive", "keeper", "south/gk_dive_high_10_f06"), ("gk back", "keeper_back", "north/gk_goalkick_00_f04")]
    rows_ = []
    for hd, pid in (("mullet", None), ("short", "england_4"), ("afro_blond_big", "colombia_8"), ("green_ponytails", "nigeria_2"), ("dreads_headband", "usa_7")):
        nat = pid.rsplit("_", 1)[0] if pid else "france"; lk = LK_DATA["players"].get(pid) if pid else None
        figs = []; got = []
        for nm, r, p in poses:
            k = key(r, p)
            if not k: continue
            got.append(nm)
            kd = "keeper" if r != "player" else "home"
            figs.append(on_feet([drawing(r, k, nat, kd, lk, hd if hd != "mullet" else None, LK_DATA)], (150, 170), (75, 150)))
        big = up(row(figs, 2), 3); small = row(figs, 2)
        rows_.append(label(col([big, small], 4), "%s%s: %s (3x, then 1x)" % (hd, " (" + pid + ")" if pid else " (as drawn today)", ", ".join(got)), 20))
    col(rows_, 10).save(os.path.join(out, "checks.png"), optimize=True)

def webp(frames, path, scale=3, dt=80, budget=800_000):
    """true-colour animated WebP, cropped to the frames' union, lossless if it fits the budget, else lossy q 90..60"""
    arr = [np.asarray(f) for f in frames]
    m = np.zeros(arr[0].shape[:2], bool)
    for a in arr: m |= np.any(a != np.array(BG[:3], np.uint8), axis=2)
    ys, xs = np.nonzero(m); y0, y1, x0, x1 = max(0, ys.min() - 3), ys.max() + 4, max(0, xs.min() - 3), xs.max() + 4
    ims = [up(Image.fromarray(a[y0:y1, x0:x1]), scale) for a in arr]
    for kw in (dict(lossless=True), dict(quality=92), dict(quality=82), dict(quality=70), dict(quality=60)):
        ims[0].save(path, save_all=True, append_images=ims[1:], duration=dt, loop=0, **kw)
        if os.path.getsize(path) <= budget: return os.path.getsize(path)
    return os.path.getsize(path)

def clips_board(out):
    cast = [("colombia_8", "afro_blond_big"), ("nigeria_2", "green_ponytails"), ("jamaica_8", "dreads_shoulder"), ("netherlands_6", "braids_long_a"),
            ("england_4", None), ("cameroon_16", "afro_medium")]
    cast = [(p, players().get(p)) for p, _ in cast if players().get(p) in heads_lib()[0]["heads"]]
    for what, role, pref, kd, sc in (("run", "player", "east/run_00", "home", 3), ("shot", "player", "south-east/shot_00", "home", 3),
                                     ("header", "player", "south/header_00", "home", 3), ("slide", "player", "east/slide_00", "home", 2),
                                     ("dive", "keeper", "south/gk_dive_high_10", "keeper", 2)):
        ks = KB.take_frames(role, pref)
        if not ks: print("no frames", pref); continue
        frames = []
        for k in ks:
            cells = []
            for pid, hd in (cast if role == "player" else [(p, h) for p, h in cast][:3]):
                nat = pid.rsplit("_", 1)[0]; lk = LK_DATA["players"].get(pid)
                cells.append(on_feet([drawing(role, k, nat, kd, lk, hd, LK_DATA)], (190, 190), (95, 160)))
            frames.append(row(cells, 0, BG[:3]))
        n = webp(frames, os.path.join(out, "clip_%s.webp" % what), scale=sc)
        print("clip", what, len(ks), "frames", n, "bytes", flush=True)

LK_DATA = None
if __name__ == "__main__":
    out = sys.argv[1]; os.makedirs(out, exist_ok=True)
    what = sys.argv[2]
    LK_DATA = LK.load_data()
    if what == "catalogue": catalogue_board(out)
    elif what == "library": library_board(out)
    elif what == "pitch": pitch_board(out)
    elif what == "teams":
        for n in (sys.argv[3:] or NATIONS): lineup_board(out, n)
    elif what == "checks": checks_board(out)
    elif what == "clips": clips_board(out)
