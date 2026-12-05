"""v0.17 looks approval board (behind -pflooks): Python replica of M_PFSpriteLooks (looks.apply, the same sum per texel) on
the approved takes, with -pfkits2's kits (kits2.recolour2) underneath. No game run.

  python -I Tools/coupe/looks_board.py OUT_DIR ramps        -> skin_ramps.png (the 7 ramps beside the owner's models)
  python -I Tools/coupe/looks_board.py OUT_DIR hair         -> hair_colours.png
  python -I Tools/coupe/looks_board.py OUT_DIR styles       -> hairstyles.png, hairstyles_run.gif
  python -I Tools/coupe/looks_board.py OUT_DIR teams [nat]  -> lineup_<nation>.png (+ portraits beside each man)
  python -I Tools/coupe/looks_board.py OUT_DIR portraits    -> portrait_check.png (portrait -> look, 8 nations)
"""
import json, os, sys
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import looks as LK
import kits2 as K2
import kits2_board as KB

BG = (54, 112, 58, 255)
NATIONS = ["brazil", "nigeria", "jamaica", "japan", "germany", "england", "cameroon", "usa"]
_atl = {}
def atlas(role):
    if role not in _atl:
        js, a, uv = KB.atlas(role); _atl[role] = (js, a, uv, LK.look_map(role))
    return _atl[role]

def fig(role, key, lk=None, nat=None, kind=None, data=None):
    """one drawing, in a kit (kits2 strip) and a look, flipped as the game draws it"""
    js, a, uv, lm = atlas(role); x, y, fl, w, h = js["frames"][key][:5]
    c = a[y:y + h, x:x + w]
    if nat: c = K2.recolour2(c, uv[y:y + h, x:x + w], K2.strip_of(nat, kind))
    if lk is not None: c = LK.apply(c, lm[y:y + h, x:x + w], data, lk)
    if fl > .5: c = c[:, ::-1]
    return c

def tile(o, s, bg=BG):
    im = Image.new("RGBA", (o.shape[1], o.shape[0]), bg); im.alpha_composite(Image.fromarray(o))
    return im.convert("RGB").resize((o.shape[1] * s, o.shape[0] * s), Image.NEAREST)

def head(o, rows=30):
    ys = np.nonzero(o[..., 3].max(1) > 8)[0]
    return o[max(0, ys.min() - 1):ys.min() + rows] if len(ys) else o

def key(role, *p): return KB.key_like(role, *p)

def row(images, gap=6, bg=(24, 24, 28)):
    H = max(i.height for i in images); W = sum(i.width for i in images) + gap * (len(images) - 1)
    out = Image.new("RGB", (W, H), bg); x = 0
    for i in images: out.paste(i, (x, H - i.height)); x += i.width + gap
    return out

def col(images, gap=6, bg=(24, 24, 28)):
    W = max(i.width for i in images); H = sum(i.height for i in images) + gap * (len(images) - 1)
    out = Image.new("RGB", (W, H), bg); y = 0
    for i in images: out.paste(i, (0, y)); y += i.height + gap
    return out

def label(im, text, size=22, bg=(24, 24, 28)):
    out = Image.new("RGB", (im.width, im.height + size + 8), bg); out.paste(im, (0, size + 8))
    ImageDraw.Draw(out).text((4, 2), text, fill=(235, 235, 235), font=KB.font(size)); return out

def swatch(stops, w=40, h=40):
    im = Image.new("RGB", (w * len(stops), h))
    for i, c in enumerate(stops): im.paste(tuple(int(v) for v in c), (i * w, 0, (i + 1) * w, h))
    return im

VIEWS = [("south", "player", ("south/idle_00_f00",)), ("north", "player", ("north/idle_00_f00",)), ("east", "player", ("east/idle_00_f00",)),
         ("run SE", "player", ("south-east/run_00_f02",))]

def ramps_sheet(out, data):
    rows_ = []
    lk_head = key("player", "south/idle_00_f00")
    fr = [label(row([swatch(data["france_skin"]), tile(head(fig("player", lk_head)), 4)]), "the game today: the France drawing's own skin ramp")]
    for i, sk in enumerate(data["skins"]):
        n = int(sk["src"][4:]); a = LK.owner(n); s = a.shape[0] / 1254.
        crop = Image.fromarray(a[int(30 * s):int(240 * s), int(527 * s):int(727 * s)]).resize((200, 200))
        arm = Image.fromarray(a[int(.2 * a.shape[0]):int(.34 * a.shape[0]), int(.03 * a.shape[1]):int(.33 * a.shape[1])])
        arm = arm.resize((int(arm.width * 200 / arm.height), 200))
        figs = [tile(fig("player", key("player", k), [i, 1, 0], "germany", "home", data), 3) for _, _, (k,) in VIEWS]
        rows_.append(label(row([crop, arm, swatch(sk["stops"], 48, 200)] + figs), "%d %s  (from %s; stops at levels 0 .25 .5 .75 1)" % (i, sk["name"], sk["src"])))
    col(fr + rows_).save(os.path.join(out, "skin_ramps.png"), optimize=True)

def hair_sheet(out, data):
    rows_ = [label(row([swatch(data["france_hair"]), tile(head(fig("player", key("player", "south/idle_00_f00"))), 5)]), "the game today: the France drawing's brown hair")]
    for i, hr in enumerate(data["hairs"]):
        figs = []
        for sk in (0, 3, 5):
            for k in ("south/idle_00_f00", "north/idle_00_f00", "east/idle_00_f00"):
                figs.append(tile(head(fig("player", key("player", k), [sk, i, 0], "germany", "home", data)), 5))
        parts = [swatch(hr["stops"], 40, 150)]
        if hr["src"].startswith("IMG_") and "without" not in hr["src"]:
            n = int(hr["src"][4:8]); a = LK.owner(n); s = a.shape[0] / 1254.
            parts.insert(0, Image.fromarray(a[int(30 * s):int(240 * s), int(527 * s):int(727 * s)]).resize((150, 150)))
        rows_.append(label(row(parts + figs), "%d %s  (%s) on pale, tan and dark skin: front, back, side at 5x" % (i, hr["name"], hr["src"])))
    col(rows_).save(os.path.join(out, "hair_colours.png"), optimize=True)

def styles_sheet(out, data):
    rows_ = []
    looks = [("as drawn (the France mullet), dark brown", [1, 1, 0]), ("DROPPED - shaved: scalp + stubble (black hair, brown skin)", [4, 0, 1]),
             ("DROPPED - shaved: scalp + stubble (blond, pale)", [0, 3, 1]), ("DROPPED - bald (dark skin)", [5, 0, 2]), ("DROPPED - bald (fair skin)", [1, 2, 2])]
    for nm, lk in looks:
        figs = [tile(fig("player", key("player", k), lk, "brazil", "home", data), 4) for _, _, (k,) in VIEWS]
        figs += [tile(head(fig("player", key("player", k), lk, "brazil", "home", data), 26), 6) for k in ("south/idle_00_f00", "north/idle_00_f00", "east/idle_00_f00")]
        kf = [tile(fig(r, key(r, k), lk, "brazil", "keeper", data), 4) for r, k in (("keeper", "south/gk_set"), ("keeper_back", "north/gk_set"))]
        rows_.append(label(row(figs + kf), nm + ": idle front, back, side, run SE at 4x; heads at 6x; keeper front and back at 4x"))
    col(rows_).save(os.path.join(out, "hairstyles.png"), optimize=True)
    ks = KB.take_frames("player", "east/run_00")[:12]
    frames = [np.concatenate([fig("player", k, lk, "brazil", "home", data) for _, lk in looks], 1) for k in ks]
    KB.gif(frames, os.path.join(out, "hairstyles_run.gif"), scale=2, dt=80)

def portrait_img(pid, h=126):
    p = os.path.join(LK.PORTRAITS, pid + ".png")
    if not os.path.exists(p): return Image.new("RGB", (84, h), (24, 24, 28))
    im = Image.open(p).convert("RGBA").resize((84, 126)); bg = Image.new("RGBA", im.size, (24, 24, 28, 255)); bg.alpha_composite(im)
    return bg.convert("RGB").resize((int(84 * h / 126), h))

def lineup(out, nat, data):
    """the side's XI (squad places 1-11: the keeper first) and the second keeper, in the kits2 kits at 4x, each beside his
    portrait; the keeper front and from behind"""
    men = []
    S = [s["name"] for s in data["skins"]]; H = [h["name"] for h in data["hairs"]]
    for i in range(1, 13):
        pid = "%s_%d" % (nat, i); lk = data["players"].get(pid)
        if i in (1, 12):
            f1 = tile(fig("keeper", key("keeper", "south/gk_set"), lk, nat, "keeper", data), 4)
            f2 = tile(fig("keeper_back", key("keeper_back", "north/gk_set"), lk, nat, "keeper", data), 4)
            body = row([f1, f2], 2)
        else:
            body = row([tile(fig("player", key("player", "south/idle_00_f00"), lk, nat, "home", data), 4),
                        tile(fig("player", key("player", "north/idle_00_f00"), lk, nat, "home", data), 4)], 2)
        cap = "%d %s/%s%s" % (i, S[lk[0]], H[lk[1]], "" if not lk[2] else "/" + LK.STYLES[lk[2]]) if lk else "%d -" % i
        men.append(label(row([portrait_img(pid, 160), body], 2), cap, 18))
    top = row(men[:6]); bot = row(men[6:])
    label(col([top, bot]), "%s: squad places 1-12 (1 and 12 keepers: set front and from behind), -pfkits2 home kit, -pflooks, 4x" % nat.upper(), 26).save(os.path.join(out, "lineup_%s.png" % nat), optimize=True)

def portrait_check(out, data):
    S = [s["name"] for s in data["skins"]]; H = [h["name"] for h in data["hairs"]]
    rows_ = []
    for nat in NATIONS:
        cells = []
        for i in range(1, 23):
            pid = "%s_%d" % (nat, i); lk = data["players"].get(pid)
            hd = tile(head(fig("player", key("player", "south/idle_00_f00"), lk, nat, "home", data), 24), 3)
            c = col([portrait_img(pid, 90), hd], 2)
            cells.append(label(c, "%s %s%s" % (S[lk[0]][:4], H[lk[1]][:5], "" if not lk[2] else " " + LK.STYLES[lk[2]][:4]), 12))
        rows_.append(label(row(cells, 3), nat, 18))
    col(rows_).save(os.path.join(out, "portrait_check.png"), optimize=True)

if __name__ == "__main__":
    out = sys.argv[1]; os.makedirs(out, exist_ok=True)
    what = sys.argv[2] if len(sys.argv) > 2 else "all"
    data = LK.load_data()
    if what in ("ramps", "all"): ramps_sheet(out, data)
    if what in ("hair", "all"): hair_sheet(out, data)
    if what in ("styles", "all"): styles_sheet(out, data)
    if what in ("portraits", "all"): portrait_check(out, data)
    if what in ("teams", "all"):
        for n in (sys.argv[3:] or NATIONS): lineup(out, n, data)
