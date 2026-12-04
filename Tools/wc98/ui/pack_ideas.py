"""20 pack-art ideas for the COUPE 98 card store (for the owner to pick from; nothing here is built into the game).

  python Tools/wc98/ui/pack_ideas.py ideas [outdir]               -> every concept as classic/gold/prestige PNGs + a trio
                                                                     sheet per concept + the family sheet of FAMILY
  python Tools/wc98/ui/pack_ideas.py render <NN|slug> [outdir]    -> one concept for all five packs (classic, gold,
                                                                     prestige, rookie, icon) and all 32 national packs
  python Tools/wc98/ui/pack_ideas.py list                         -> the concept ids

Default outdir is ArtWork/coupe/packs_ideas (ideas) or ArtWork/coupe/packs/<NN_slug> (render).

Each pack is a flat print (drawn here from the game's own art: portraits, flags, the five 1998 balls, the owner's
stadium paintings, the game's pixel alphabet) wrapped onto a small 3D pillow: crimped seals with teeth and a tear notch,
a bulging body with creases fanning from the corners, embossed lettering, then lit with a key softbox and a reflection
map so paper reads matte, gold foil reads metallic and the prestige holo shifts hue with the angle. The 3D render is
supersampled, cut down to a 150 x 210 pixel grid, reduced to a small palette with ordered dithering, outlined, and
written at 2x (300 x 420) with a transparent background, the size the store draws it on the 1920 x 1080 grid."""
import sys, os, json, math, colorsys
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
G = os.path.join(ROOT, "GameData")
FONTS = "D:/Epic Games/UE_5.8/Engine/Content/Slate/Fonts/"
HERE = os.path.dirname(os.path.abspath(__file__))
GLY = json.load(open(os.path.join(HERE, "px98_glyphs.json"), encoding="utf8"))
NATS = json.load(open(os.path.join(G, "Nations", "nations.json"), encoding="utf8"))["items"]
NAT = {n["id"]: n for n in NATS}

NW, NH = 150, 210          # native pixel grid of one pack image (written at 2x)
BW, BH, SEAL = 134, 196, 12  # wrapper size and seal depth, native pixels
TS = 4                     # texels per native pixel in the flat print
SS = 3                     # supersampling of the 3D render
T, B = SEAL, BH - SEAL     # printable band of the body


def rgb(h): h = h.lstrip("#"); return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))
def mix(a, b, t): return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))
def lum(c): return 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2]


# ------------------------------------------------------------------------------------------------ materials and tiers
MATTE, GLOSS, METAL, HOLO, PEARL = 0, 1, 2, 3, 4


class Scheme:
    def __init__(s, key, name, stars, **roles):
        s.key, s.name, s.stars = key, name, stars
        for k, v in roles.items(): setattr(s, k, (v[0], rgb(v[1]) if isinstance(v[1], str) else v[1]))
        s.photo = MATTE if key == "classic" else GLOSS
        if not hasattr(s, "on"): s.on = s.txt


def tier(key, nation=None):
    if key == "classic":
        return Scheme(key, "CLASSIC", 1, base=(MATTE, "#1D2C72"), base2=(MATTE, "#2A41A0"), panel=(MATTE, "#EFE6CC"),
                      ink=(MATTE, "#D2263A"), ink2=(MATTE, "#F6F2E6"), hi=(MATTE, "#F2C230"), txt=(MATTE, "#FBF8EE"),
                      dark=(MATTE, "#0B1236"), frame=(MATTE, "#F6F2E6"), mid=(MATTE, "#7F8CB8"))
    if key == "gold":
        return Scheme(key, "GOLD", 2, base=(METAL, "#E8B444"), base2=(METAL, "#C98A2A"), panel=(GLOSS, "#14205A"),
                      ink=(GLOSS, "#B0182A"), ink2=(GLOSS, "#F4ECD2"), hi=(METAL, "#FFE38A"), txt=(METAL, "#FFE08A"),
                      dark=(GLOSS, "#22160A"), frame=(METAL, "#F0C050"), mid=(METAL, "#B07A28"), on=(GLOSS, "#14205A"))
    if key == "prestige":
        return Scheme(key, "PRESTIGE", 3, base=(GLOSS, "#101018"), base2=(HOLO, "#4A4E66"), panel=(HOLO, "#C8CCDA"),
                      ink=(GLOSS, "#3A2A7A"), ink2=(METAL, "#E8ECF6"), hi=(HOLO, "#D0D4E4"), txt=(METAL, "#EEF0FA"),
                      dark=(GLOSS, "#06060A"), frame=(HOLO, "#D0D4E4"), mid=(METAL, "#80869A"))
    if key == "rookie":
        return Scheme(key, "ROOKIE", 1, base=(GLOSS, "#0F8A5C"), base2=(GLOSS, "#18A870"), panel=(GLOSS, "#F2F6EE"),
                      ink=(GLOSS, "#C4E43C"), ink2=(GLOSS, "#F4F8F0"), hi=(METAL, "#D6DEE8"), txt=(GLOSS, "#FFFFFF"),
                      dark=(GLOSS, "#062E20"), frame=(METAL, "#D6DEE8"), mid=(GLOSS, "#5CC49A"))
    if key == "icon":
        return Scheme(key, "ICON", 4, base=(PEARL, "#F4F2F8"), base2=(PEARL, "#DCD6EA"), panel=(GLOSS, "#7C0E2C"),
                      ink=(GLOSS, "#8A1032"), ink2=(HOLO, "#E4E4F0"), hi=(HOLO, "#E8E6F2"), txt=(METAL, "#F6CE5A"),
                      dark=(GLOSS, "#2A0612"), frame=(METAL, "#F0C24C"), mid=(PEARL, "#BDB4D2"), on=(GLOSS, "#7C0E2C"))
    if key == "promo":
        # the weekly promo (owner: "flag parade are the promo packs to pull special cards"): one World Cup group's four
        # flags on deep crimson, a holo plate, lettered in gold. nation is the group letter
        return Scheme(key, f"GROUP {nation}", 0, base=(GLOSS, "#7A0C22"), base2=(HOLO, "#C8384E"), panel=(GLOSS, "#3A0410"),
                      ink=(GLOSS, "#F6F2E6"), ink2=(METAL, "#E8ECF6"), hi=(HOLO, "#F2D6E2"), txt=(METAL, "#FFD86A"),
                      dark=(GLOSS, "#2A0410"), frame=(HOLO, "#F2D6E2"), mid=(METAL, "#B07A28"))
    # a national pack: the home kit and the flag, lettered in gold
    n = NAT[nation]; k = n["kits"]["home"]
    sh, tr, so = rgb(k["shirt"]), rgb(k["trim"]), rgb(k["shorts"])
    if abs(lum(sh) - lum(tr)) < 40: tr = (250, 248, 240) if lum(sh) < 140 else (20, 24, 40)
    pan = so if abs(lum(so) - lum(sh)) > 40 else ((246, 244, 236) if lum(sh) < 150 else (24, 30, 60))
    txt = (255, 255, 255) if lum(sh) < 150 else (18, 22, 40)
    return Scheme("nation", n["name"].upper(), 2, base=(GLOSS, sh), base2=(GLOSS, mix(sh, (0, 0, 0), 0.22)),
                  panel=(GLOSS, pan), ink=(GLOSS, tr), ink2=(GLOSS, (246, 244, 236) if lum(sh) < 150 else (20, 24, 44)),
                  hi=(METAL, "#F0C050"), txt=(GLOSS, txt), dark=(GLOSS, mix(sh, (0, 0, 0), 0.7)),
                  frame=(METAL, "#F0C050"), mid=(GLOSS, mix(sh, (255, 255, 255), 0.35)))


# ------------------------------------------------------------------------------------------------ assets
_cache = {}


def asset(path):
    if path not in _cache: _cache[path] = Image.open(os.path.join(ROOT, path)).convert("RGBA")
    return _cache[path]


def ball(key): return asset(f"ArtSource/WC98/balls/{key}.png")
def flag(nid): return asset(f"GameData/Nations/flags/{nid}.png")
def bg(name): return asset(f"GameData/UI/c98/bg/{name}.jpg")


def stars_of(nid, n=9):
    """the nation's best outfield players by their stats, as portrait images"""
    sq = json.load(open(os.path.join(G, "Nations", "squads", f"{nid}.json"), encoding="utf8"))["players"]
    sc = sorted(range(len(sq)), key=lambda i: -(sum(sq[i]["stats"].values()) - sq[i]["stats"].get("keeping", 0) * (sq[i]["position"] != "GK") * 0 - (500 if sq[i]["position"] == "GK" else 0)))
    out = []
    for i in sc:
        p = f"GameData/Portraits/{nid}_{i + 1}.png"
        if os.path.exists(os.path.join(ROOT, p)): out.append(asset(p))
        if len(out) >= n: break
    return out


MIXED = ["brazil", "france", "italy", "netherlands", "argentina", "germany", "england", "croatia", "nigeria", "spain"]


def portraits(nation, key):
    """nine (portrait, nation) pairs: the nation's stars for a national pack, one star each of ten nations otherwise"""
    if nation: return [(p, nation) for p in stars_of(nation, 9)]
    off = {"classic": 0, "gold": 3, "prestige": 6, "rookie": 1, "icon": 4}.get(key, 0)
    return [(stars_of(MIXED[(i + off) % len(MIXED)], 1)[0], MIXED[(i + off) % len(MIXED)]) for i in range(9)]


BALL = {"classic": "classic_hex", "gold": "tricolour_waves", "prestige": "cockade", "rookie": "training_stripe",
        "icon": "tricolour_waves", "nation": "classic_hex", "promo": "cockade"}


class Ctx:
    def __init__(s, key, nation=None):
        s.S = tier(key, nation); s.key = key; s.nation = nation
        if key == "promo":
            # the group's four flags, each row shifted one along so no column repeats
            g = [n["id"] for n in NATS if n.get("group") == nation]
            s.group = g; nation = None
        pn = portraits(nation, key); s.ports = [p for p, _ in pn]; s.pnat = [flag(n) for _, n in pn]; s.ball = ball(BALL[s.S.key])
        s.flag = flag(nation) if nation else None
        s.flags = [flag(nation)] * 32 if nation else [flag(n["id"]) for n in NATS]
        if key == "promo": s.flags = [flag(s.group[(k + k // 4) % len(s.group)]) for k in range(32)]


# ------------------------------------------------------------------------------------------------ the flat print
def _f(name, px):
    k = (name, px)
    if k not in _cache: _cache[k] = ImageFont.truetype(FONTS + name, px)
    return _cache[k]


def glyph_mask(txt, scale=1):
    """the game's own pixel alphabet (13 x 17) as a native-pixel mask"""
    cols = []
    for ch in txt:
        if ch == " ": cols.append(np.zeros((17, 6), bool)); continue
        g = GLY.get(ch)
        if g is None: continue
        a = np.array([[c == "#" for c in r] for r in g], bool)
        a = a[:, a.any(0)] if a.any() else a
        cols.append(a); cols.append(np.zeros((17, 1), bool))
    m = np.concatenate(cols[:-1] if cols else [np.zeros((17, 1), bool)], 1)
    if scale != 1: m = np.kron(m, np.ones((scale, scale), bool))
    return m


def ttf_mask(txt, px, font="Roboto-BoldCondensed.ttf"):
    f = _f(font, px); b = f.getbbox(txt)
    im = Image.new("L", (b[2] - b[0] + 2, b[3] - b[1] + 2), 0); d = ImageDraw.Draw(im); d.fontmode = "1"
    d.text((1 - b[0], 1 - b[1]), txt, font=f, fill=255)
    return np.asarray(im) > 127


class Pt:
    """a flat print in native-pixel coordinates, held at TS texels per pixel: colour, coverage, material, emboss
    height and a foil pattern channel"""

    def __init__(s, w=BW, h=BH):
        s.w, s.h = w, h; s.W, s.H = int(round(w * TS)), int(round(h * TS))
        s.col = np.zeros((s.H, s.W, 3), np.float32); s.a = np.zeros((s.H, s.W), np.float32)
        s.mat = np.zeros((s.H, s.W), np.uint8); s.hgt = np.zeros((s.H, s.W), np.float32)
        s.pat = np.zeros((s.H, s.W), np.float32)
        yy, xx = np.mgrid[0:s.H, 0:s.W]; s.X = (xx + 0.5) / TS; s.Y = (yy + 0.5) / TS

    def _m(s): return Image.new("L", (s.W, s.H), 0)

    def put(s, m, role, emb=None, alpha=1.0):
        if isinstance(m, Image.Image): m = np.asarray(m, np.float32) / 255
        m = m * alpha; mat, c = role; k = m[..., None]
        s.col = s.col * (1 - k) + np.array(c, np.float32) / 255 * k
        s.a = np.maximum(s.a, m)
        hard = m > 0.5
        if alpha >= 0.5: s.mat[hard] = mat
        if emb is not None and alpha >= 0.5: s.hgt[hard] = emb

    def fill(s, role, emb=0): s.put(np.ones((s.H, s.W), np.float32), role, emb)

    def rect(s, x, y, w, h, role, emb=0, alpha=1.0):
        m = s._m(); ImageDraw.Draw(m).rectangle([x * TS, y * TS, (x + w) * TS - 1, (y + h) * TS - 1], fill=255); s.put(m, role, emb, alpha)

    def poly(s, pts, role, emb=0, alpha=1.0):
        m = s._m(); ImageDraw.Draw(m).polygon([(x * TS, y * TS) for x, y in pts], fill=255); s.put(m, role, emb, alpha)

    def ell(s, cx, cy, rx, ry, role, emb=0, alpha=1.0):
        m = s._m(); ImageDraw.Draw(m).ellipse([(cx - rx) * TS, (cy - ry) * TS, (cx + rx) * TS, (cy + ry) * TS], fill=255); s.put(m, role, emb, alpha)

    def ring(s, cx, cy, r, w, role, emb=0, alpha=1.0):
        d = np.hypot(s.X - cx, s.Y - cy); s.put(((d <= r) & (d > r - w)).astype(np.float32), role, emb, alpha)

    def line(s, pts, w, role, emb=0, alpha=1.0):
        m = s._m(); ImageDraw.Draw(m).line([(x * TS, y * TS) for x, y in pts], fill=255, width=max(1, int(w * TS)), joint="curve"); s.put(m, role, emb, alpha)

    def rrect(s, x, y, w, h, r, role, emb=0, alpha=1.0):
        m = s._m(); ImageDraw.Draw(m).rounded_rectangle([x * TS, y * TS, (x + w) * TS - 1, (y + h) * TS - 1], r * TS, fill=255); s.put(m, role, emb, alpha)

    def bits(s, b, x, y, role, emb=0, outline=None, shadow=None, alpha=1.0):
        """a native-pixel bitmap placed at (x, y) top-left"""
        x, y = int(round(x)), int(round(y)); hh, ww = b.shape
        full = np.zeros((s.h + 0, s.w + 0), bool)
        def place(bb, dx, dy):
            f = np.zeros((int(s.h), int(s.w)), bool); x0, y0 = x + dx, y + dy
            xs0, ys0 = max(0, -x0), max(0, -y0); xe, ye = min(ww, int(s.w) - x0), min(hh, int(s.h) - y0)
            if xe > xs0 and ye > ys0: f[y0 + ys0:y0 + ye, x0 + xs0:x0 + xe] = bb[ys0:ye, xs0:xe]
            return np.kron(f, np.ones((TS, TS), bool))[:s.H, :s.W].astype(np.float32)
        if shadow is not None: s.put(place(b, 1, 1), shadow, 0, alpha)
        if outline is not None:
            o = np.zeros((hh + 2, ww + 2), bool)
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1): o[1 + dy:1 + dy + hh, 1 + dx:1 + dx + ww] |= b
            bx = b; s.put(place(o, -1, -1), outline, 0, alpha)
        s.put(place(b, 0, 0), role, emb, alpha)
        return ww, hh

    def title(s, txt, cx, y, role, emb=1, outline=None, shadow=None, maxw=None, scale=1):
        maxw = maxw or s.w - 8
        b = glyph_mask(txt, scale)
        if b.shape[1] > maxw:
            b = ttf_mask(txt, 15, "Roboto-BoldCondensed.ttf")
            if b.shape[1] > maxw: b = ttf_mask(txt, 12, "Roboto-BoldCondensed.ttf")
        return s.bits(b, cx - b.shape[1] / 2, y, role, emb, outline, shadow)

    def text(s, txt, cx, y, px, role, font="Roboto-BoldCondensed.ttf", emb=0, outline=None, shadow=None, align="c"):
        b = ttf_mask(txt, px, font); x = cx - b.shape[1] / 2 if align == "c" else (cx if align == "l" else cx - b.shape[1])
        return s.bits(b, x, y, role, emb, outline, shadow)

    def img(s, im, x, y, w, h, mat, emb=None, keep=True, tint=None, alpha=1.0, crop=None):
        im = im.convert("RGBA")
        if crop: im = im.crop(crop)
        r = im.resize((max(1, int(w * TS)), max(1, int(h * TS))), Image.LANCZOS)
        a = np.asarray(r, np.float32) / 255
        X0, Y0 = int(round(x * TS)), int(round(y * TS)); hh, ww = a.shape[:2]
        xs0, ys0 = max(0, -X0), max(0, -Y0); xe, ye = min(ww, s.W - X0), min(hh, s.H - Y0)
        if xe <= xs0 or ye <= ys0: return
        sub = a[ys0:ye, xs0:xe]; sl = (slice(Y0 + ys0, Y0 + ye), slice(X0 + xs0, X0 + xe))
        k = sub[..., 3:4] * alpha; c = sub[..., :3]
        if tint is not None: c = c * (np.array(tint, np.float32) / 255)
        s.col[sl] = s.col[sl] * (1 - k) + c * k; s.a[sl] = np.maximum(s.a[sl], k[..., 0])
        hard = k[..., 0] > 0.5; s.mat[sl][hard] = mat
        if emb is not None: s.hgt[sl][hard] = emb

    def paste(s, sub, x, y, ang=0):
        """another print laid on this one, turned ang degrees about its centre"""
        ch = [Image.fromarray((np.clip(sub.col[..., i], 0, 1) * 255).astype(np.uint8)) for i in range(3)]
        al = Image.fromarray((sub.a * 255).astype(np.uint8)); mt = Image.fromarray(sub.mat); hg = Image.fromarray((sub.hgt * 100 + 100).astype(np.uint8))
        if ang:
            ch = [c.rotate(ang, Image.BICUBIC, expand=True) for c in ch]; al = al.rotate(ang, Image.BICUBIC, expand=True)
            mt = mt.rotate(ang, Image.NEAREST, expand=True); hg = hg.rotate(ang, Image.NEAREST, expand=True, fillcolor=100)
        col = np.stack([np.asarray(c, np.float32) / 255 for c in ch], -1); a = np.asarray(al, np.float32) / 255
        mt = np.asarray(mt); hg = (np.asarray(hg, np.float32) - 100) / 100
        X0 = int(round(x * TS - col.shape[1] / 2)); Y0 = int(round(y * TS - col.shape[0] / 2))
        hh, ww = a.shape; xs0, ys0 = max(0, -X0), max(0, -Y0); xe, ye = min(ww, s.W - X0), min(hh, s.H - Y0)
        if xe <= xs0 or ye <= ys0: return
        sl = (slice(Y0 + ys0, Y0 + ye), slice(X0 + xs0, X0 + xe)); k = a[ys0:ye, xs0:xe, None]
        s.col[sl] = s.col[sl] * (1 - k) + col[ys0:ye, xs0:xe] * k; s.a[sl] = np.maximum(s.a[sl], k[..., 0])
        hard = k[..., 0] > 0.5; s.mat[sl][hard] = mt[ys0:ye, xs0:xe][hard]; s.hgt[sl][hard] = hg[ys0:ye, xs0:xe][hard]

    def pattern(s, kind, cx=None, cy=None, k=1.0):
        cx = s.w / 2 if cx is None else cx; cy = s.h / 2 if cy is None else cy
        X, Y = s.X - cx, s.Y - cy
        if kind == "lines": p = (X + Y) / 7.0
        elif kind == "rings": p = np.hypot(X, Y) / 6.0
        elif kind == "burst": p = np.arctan2(Y, X) / (2 * math.pi) * 18
        elif kind == "diamond": p = (np.abs(X) + np.abs(Y)) / 6.0
        elif kind == "scales": p = np.hypot((X % 8) - 4, (Y % 8) - 4) / 5.0 + (Y // 8) * 0.13
        elif kind == "weave": p = np.sin(X / 3.0) * 0.5 + np.sin(Y / 3.0) * 0.5 + (X + Y) / 40
        else: p = Y / 30.0
        s.pat = ((p % 1.0) * k).astype(np.float32)


# ------------------------------------------------------------------------------------------------ 3D wrapper render
L_KEY = np.array([-0.5, 0.62, 0.6]); L_KEY /= np.linalg.norm(L_KEY)
L_RIM = np.array([0.72, 0.08, 0.69]); L_RIM /= np.linalg.norm(L_RIM)
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]], np.float32) / 16 - 0.47


def tri(x): return 1 - np.abs((x % 1.0) * 2 - 1)
def sstep(t): t = np.clip(t, 0, 1); return t * t * (3 - 2 * t)


def env(r):
    """the studio the foil reflects: a key softbox high left, a strip light right, light ceiling, dark floor"""
    base = 0.16 + 0.42 * np.clip(r[..., 1] * 0.5 + 0.5, 0, 1) ** 1.6
    key = np.exp((r @ L_KEY - 1) / 0.035) * 1.5
    strip = np.exp(-((r[..., 0] - 0.62) ** 2) / 0.006) * np.clip(r[..., 2], 0, 1) * 0.75
    return base + key + strip


def render(P, yaw=-16.0, pitch=4.0, bulge=11.0, seed=0):
    H, W = P.H, P.W
    u, v = P.X, P.Y
    X = u - BW / 2; Y = BH / 2 - v
    dy = BH / 2 - SEAL - np.abs(Y)                                    # >0 on the body, distance in from the seal
    body = sstep(dy / 26.0) * (dy > 0)
    fx = np.clip(1 - (2 * X / BW) ** 2, 0, 1) ** 0.5
    z = bulge * fx * body
    near = np.exp(-np.clip(dy, 0, None) / 5.0) * (dy > 0)
    z += 0.65 * near * np.sin(X * 0.62 + 2.2 * np.sin(X * 0.083 + seed)) * fx
    for sx in (-1, 1):
        for sy in (-1, 1):                                            # creases fanning in from the four corners
            cx, cy = sx * BW / 2, sy * (BH / 2 - SEAL)
            d = np.array([-sx * 0.62, -sy * 0.78]); px, py = X - cx, Y - cy
            s_ = px * d[0] + py * d[1]; q = np.abs(px * d[1] - py * d[0])
            z -= 1.6 * np.exp(-q ** 2 / 2.2) * np.exp(-np.clip(s_, 0, None) / 16) * (s_ > 0) * (dy > 0)
            q2 = np.abs(px * 0.95 * d[1] - py * 1.05 * d[0] + 4)
            z += 0.8 * np.exp(-q2 ** 2 / 3.0) * np.exp(-np.clip(s_, 0, None) / 11) * (s_ > 0) * (dy > 0)
    seal = dy <= 0
    z = np.where(seal, 0.75 * tri(X / 3.0) - 0.3, z)                 # crimp ridges
    hb = np.asarray(Image.fromarray((P.hgt * 100 + 100).astype(np.uint8)).filter(ImageFilter.GaussianBlur(TS * 0.45)), np.float32)
    hb = (hb - 100) / 100
    z = z + 0.9 * hb
    X = X * (1 - 0.028 * body)                                        # the body draws in a little under the seals
    gy, gx = np.gradient(z, 1.0 / TS)
    n = np.stack([-gx, gy, np.ones_like(z)], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True)
    # silhouette: teeth on both seals and a tear notch
    top = v; bot = BH - v
    ok = (top > 2.2 * tri(u / 3.6)) & (bot > 2.2 * tri(u / 3.6))
    for nx in (u, BW - u):
        ok &= ~((nx < 3.2 - 1.6 * np.abs(v - 6.5)))
    ok &= P.a > 0.01
    # rotate into the world
    a, b = math.radians(yaw), math.radians(pitch)
    Ry = np.array([[math.cos(a), 0, math.sin(a)], [0, 1, 0], [-math.sin(a), 0, math.cos(a)]])
    Rx = np.array([[1, 0, 0], [0, math.cos(b), -math.sin(b)], [0, math.sin(b), math.cos(b)]])
    R = Rx @ Ry
    Pw = np.stack([X, Y, z], -1) @ R.T; nw = n @ R.T
    D = 400.0; cam = np.array([0, 0, D])
    V = cam - Pw; V /= np.linalg.norm(V, axis=-1, keepdims=True)
    ndl = np.clip(nw @ L_KEY, 0, 1); ndr = np.clip(nw @ L_RIM, 0, 1)
    nv = np.clip((nw * V).sum(-1), 0, 1)
    rr = 2 * nv[..., None] * nw - V
    e = env(rr)
    h = L_KEY + V; h /= np.linalg.norm(h, axis=-1, keepdims=True); spec = np.clip((nw * h).sum(-1), 0, 1)
    alb = P.col; m = P.mat
    out = np.zeros_like(alb)
    ao = (1 - 0.38 * (1 - fx) ** 2) * (1 - 0.32 * np.exp(-np.abs(dy) / 2.2))
    dif = ((0.24 + 0.80 * ndl + 0.18 * ndr) * ao)[..., None]
    o = alb * dif + 0.08 * (spec ** 10)[..., None]
    out = np.where((m == MATTE)[..., None], o, out)
    o = alb * dif * 0.96 + (0.5 * spec ** 60 + 0.20 * np.clip(e - 0.9, 0, None))[..., None]
    out = np.where((m == GLOSS)[..., None], o, out)
    ee = (e + 0.10 * (P.pat - 0.5))[..., None]
    o = alb * (0.30 + 1.05 * ee) * ao[..., None] + np.clip(ee - 0.9, 0, None) * 0.6
    out = np.where((m == METAL)[..., None], o, out)
    hue = (1.5 * rr[..., 0] + 1.1 * rr[..., 1] + 0.3 * P.pat + 0.011 * (u - 0.6 * v)) % 1.0
    hs = _hsv(hue, 0.78)
    o = (alb * 0.2 + hs * 0.9) * (0.34 + 0.9 * ee) * ao[..., None] + np.clip(ee - 1.0, 0, None) * 0.5
    out = np.where((m == HOLO)[..., None], o, out)
    pe = _hsv((0.55 + 0.9 * (1 - nv) + 0.3 * P.pat) % 1.0, 0.16)
    o = alb * pe * (0.42 + 0.55 * ndl + 0.12 * ndr)[..., None] + (0.45 * spec ** 30 + 0.12 * np.clip(e - 0.8, 0, None))[..., None]
    out = np.where((m == PEARL)[..., None], o, out)
    out = np.clip(out, 0, 1)
    # splat the texels to a supersampled screen with a z-buffer
    SW, SH = NW * SS, NH * SS; F = D * SS
    w_ = D / (D - Pw[..., 2])
    sx = SW / 2 + Pw[..., 0] * w_ * SS; sy = SH / 2 - Pw[..., 1] * w_ * SS
    ix, iy = sx.astype(np.int32), sy.astype(np.int32)
    keep = ok & (ix >= 0) & (ix < SW) & (iy >= 0) & (iy < SH)
    ix, iy, zz, cc = ix[keep], iy[keep], Pw[..., 2][keep], out[keep]
    order = np.argsort(zz); idx = iy[order] * SW + ix[order]
    buf = np.zeros((SH * SW, 3), np.float32); cov = np.zeros(SH * SW, np.float32)
    buf[idx] = cc[order]; cov[idx] = 1
    buf = buf.reshape(SH, SW, 3); cov = cov.reshape(SH, SW)
    # fill single-pixel holes
    hole = cov == 0
    nb = np.zeros_like(cov); acc = np.zeros_like(buf)
    for dx, dy_ in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        c2 = np.roll(np.roll(cov, dy_, 0), dx, 1); b2 = np.roll(np.roll(buf, dy_, 0), dx, 1)
        nb += c2; acc += b2 * c2[..., None]
    fillm = hole & (nb >= 3)
    buf[fillm] = acc[fillm] / nb[fillm][:, None]; cov[fillm] = 1
    c = buf.reshape(NH, SS, NW, SS, 3).sum((1, 3)); k = cov.reshape(NH, SS, NW, SS).sum((1, 3))
    col = c / np.maximum(k, 1)[..., None]; alpha = k / (SS * SS)
    return pixelate(col, alpha >= 0.5)


def _hsv(hh, s):
    i = np.floor(hh * 6).astype(int) % 6; f = hh * 6 - np.floor(hh * 6)
    p, q, t = 1 - s, 1 - s * f, 1 - s * (1 - f); one = np.ones_like(hh)
    r = np.choose(i, [one, q, p * one, p * one, t, one]); g = np.choose(i, [t, one, one, q, p * one, p * one])
    b = np.choose(i, [p * one, p * one, t, one, one, q])
    return np.stack([r, g, b], -1).astype(np.float32)


def pixelate(col, solid, ncol=60, spread=0.055):
    """limited palette with ordered dithering, then a dark pixel outline"""
    px = (np.clip(col[solid], 0, 1) * 255).astype(np.uint8)
    q = Image.fromarray(px[None]).quantize(ncol, Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = np.array(q.getpalette()[:ncol * 3], np.float32).reshape(-1, 3) / 255
    hh, ww = solid.shape
    th = np.tile(BAYER, (hh // 4 + 1, ww // 4 + 1))[:hh, :ww]
    c = col + th[..., None] * spread
    d = ((c[..., None, :] - pal[None, None]) ** 2).sum(-1)
    res = pal[d.argmin(-1)]
    out = np.zeros((hh, ww, 4), np.uint8); out[..., :3] = (res * 255).astype(np.uint8); out[..., 3] = solid * 255
    ring_ = np.zeros_like(solid)
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)): ring_ |= np.roll(np.roll(solid, dy, 0), dx, 1)
    ring_ &= ~solid
    out[ring_] = (14, 10, 22, 255)
    return Image.fromarray(out)


# ------------------------------------------------------------------------------------------------ shared bits of print
def seals(P, S, role=None, line=None):
    role = role or S.dark; line = line or S.hi
    P.rect(0, 0, BW, T, role); P.rect(0, B, BW, SEAL, role)
    P.rect(0, T - 1, BW, 1, line, 0.4); P.rect(0, B, BW, 1, line, 0.4)


def brand(P, S, cx, y, role=None, sh=None):
    """the COUPE 98 wordmark: a little ball and slanted lettering"""
    role = role or S.txt
    w, h = P.text("COUPE 98", cx + 5, y, 11, role, "Roboto-BlackItalic.ttf", 0.6, shadow=sh)
    P.ell(cx - w / 2 - 1, y + 6.5, 4.2, 4.2, (role[0], (250, 250, 250)) if role[0] != HOLO else role, 0.6)
    P.ell(cx - w / 2 - 1, y + 6.5, 1.6, 1.6, (GLOSS, (20, 20, 30)), 0.6)


def star(P, cx, cy, r, role, emb=0.7, n=5, inner=0.42):
    pts = [(cx + (r if i % 2 == 0 else r * inner) * math.sin(i * math.pi / n), cy - (r if i % 2 == 0 else r * inner) * math.cos(i * math.pi / n)) for i in range(2 * n)]
    P.poly(pts, role, emb)


def stars(P, S, cx, cy, role=None, r=4.2, gap=10, outline=None):
    role = role or S.hi; n = S.stars
    for i in range(n):
        x = cx + (i - (n - 1) / 2) * gap
        if outline: star(P, x, cy, r + 1.2, outline, 0)
        star(P, x, cy, r, role)


def badge5(P, S, cx, cy, r=12, role=None, txt=None):
    role = role or S.ink
    P.ell(cx, cy, r + 1, r + 1, S.dark, 0.3); P.ell(cx, cy, r, r, role, 0.8)
    P.title("5", cx, cy - 9.5, txt or S.ink2, 1.0)
    P.text("STICKERS", cx, cy + 6, 7, txt or S.ink2, emb=0.8) if r >= 14 else None


def sticker(S, port, w=40, h=56, frame=None, flagim=None):
    """one sticker as its own print: frame, coloured panel, portrait, name bar"""
    s = Pt(w, h); frame = frame or S.frame
    s.rrect(0, 0, w, h, 2, frame, 0.5)
    s.rect(2, 2, w - 4, h - 4, (S.photo, mix(S.base2[1], (255, 255, 255), 0.15) if S.base2[0] != METAL else (40, 60, 140)), 0.2)
    s.img(port, 2, 2 + (h - 4) * 0.02, w - 4, (w - 4) * 1.5, S.photo, 0.2, crop=None)
    s.rect(2, h - 11, w - 4, 9, (S.photo, (14, 18, 44)), 0.3)
    if flagim is not None: s.img(flagim, 4, h - 9, 7, 5, S.photo, 0.4)
    s.rect(13, h - 7, w - 18, 2, (S.photo, (220, 224, 236)), 0.3)
    s.rect(2, 2, w - 4, 1, (S.photo, (255, 255, 255)), 0.5)
    return s


def halftone(P, x, y, w, h, role, cell=4, grad="down", lo=0.1, hi=0.95):
    yy, xx = P.Y - y, P.X - x
    inside = (xx >= 0) & (xx < w) & (yy >= 0) & (yy < h)
    t = {"down": yy / h, "up": 1 - yy / h, "right": xx / w, "left": 1 - xx / w,
         "radial": np.clip(np.hypot(xx - w / 2, yy - h / 2) / (0.6 * max(w, h)), 0, 1)}[grad]
    rad = (lo + (hi - lo) * np.clip(t, 0, 1)) * cell * 0.62
    cxr = (xx % cell) - cell / 2; cyr = (yy % cell) - cell / 2
    P.put((inside & (np.hypot(cxr, cyr) < rad)).astype(np.float32), role, 0.15)


def dgrad(P, x, y, w, h, a, b, steps=6, vertical=True):
    """a banded, dithered gradient between two roles (pixel-art style)"""
    for i in range(steps):
        t = i / (steps - 1); c = (a[0], mix(a[1], b[1], t))
        if vertical: P.rect(x, y + h * i / steps, w, h / steps + 0.5, c, 0)
        else: P.rect(x + w * i / steps, y, w / steps + 0.5, h, c, 0)
    # checker dither on the seams
    for i in range(1, steps):
        t = (i - 0.5) / (steps - 1); c = (a[0], mix(a[1], b[1], t))
        yy = y + h * i / steps if vertical else None
        m = np.zeros((P.H, P.W), np.float32)
        if vertical:
            band = (P.Y >= yy - 1) & (P.Y < yy + 1); ck = ((np.floor(P.X) + np.floor(P.Y)) % 2 == 0)
            m[band & ck & (P.X >= x) & (P.X < x + w)] = 1
        else:
            xx = x + w * i / steps; band = (P.X >= xx - 1) & (P.X < xx + 1); ck = ((np.floor(P.X) + np.floor(P.Y)) % 2 == 0)
            m[band & ck & (P.Y >= y) & (P.Y < y + h)] = 1
        P.put(m, c, None)


def ribbon(P, cx, cy, w, h, role, edge, txt, trole, tail=None):
    tail = tail or edge
    P.poly([(cx - w / 2 - 12, cy - h / 2 + 3), (cx - w / 2 + 2, cy - h / 2 + 3), (cx - w / 2 + 2, cy + h / 2 + 3), (cx - w / 2 - 12, cy + h / 2 + 3), (cx - w / 2 - 7, cy + 3)], tail, 0.3)
    P.poly([(cx + w / 2 + 12, cy - h / 2 + 3), (cx + w / 2 - 2, cy - h / 2 + 3), (cx + w / 2 - 2, cy + h / 2 + 3), (cx + w / 2 + 12, cy + h / 2 + 3), (cx + w / 2 + 7, cy + 3)], tail, 0.3)
    P.rect(cx - w / 2 - 1, cy - h / 2 - 1, w + 2, h + 2, edge, 0.6)
    P.rect(cx - w / 2, cy - h / 2, w, h, role, 0.4)
    if role[0] in (GLOSS, MATTE) and trole[0] in (GLOSS, MATTE) and abs(lum(role[1]) - lum(trole[1])) < 90:
        trole = (trole[0], (250, 250, 245) if lum(role[1]) < 128 else (16, 18, 34))     # keep the name readable on any kit colour
    if txt: P.title(txt, cx, cy - 8.5, trole, 1.0, outline=P.dk, maxw=w - 4)


# ------------------------------------------------------------------------------------------------ the 20 concepts
def c01(P, S, c):  # Ribbon Sweep
    P.fill(S.base); P.pattern("lines")
    for i in range(6): P.line([(-10, 40 + i * 26), (150, -20 + i * 26)], 3, S.base2, 0)
    for k, (role, off) in enumerate(((S.ink2, 0), (S.ink, 9), (S.hi, 17))):
        pts = [(x, 132 - x * 0.55 + 10 * math.sin(x / 22) + off) for x in range(-4, 140, 4)]
        P.poly(pts + [(x, y + 8) for x, y in pts[::-1]], role, 0.5)
    P.img(c.ball, 72, 26, 54, 54, S.photo, 0.7)
    for i in range(4): P.line([(60 - i * 7, 54 + i * 9), (30 - i * 9, 66 + i * 12)], 1.6, S.hi, 0.3)
    seals(P, S); brand(P, S, 46, 16, S.on)
    P.rect(0, 148, BW, 30, S.dark, 0); P.rect(0, 148, BW, 2, S.hi, 0.6)
    P.title(S.name, BW / 2, 155, S.txt, 1.0, outline=S.dark); stars(P, S, BW / 2, 140, S.hi, outline=S.dark)


def c02(P, S, c):  # Sticker Fan
    P.fill(S.base); P.pattern("diamond", 67, 80)
    for i in range(-10, 30): P.line([(i * 9, T), (i * 9 - 60, B)], 1.5, S.base2, 0)
    P.ell(67, 82, 56, 56, S.base2, 0)
    for i in range(18):
        a = i * math.pi / 9; P.poly([(67, 82), (67 + 70 * math.cos(a), 82 + 70 * math.sin(a)), (67 + 70 * math.cos(a + 0.17), 82 + 70 * math.sin(a + 0.17))], S.mid, 0, alpha=0.35 if S.key == "classic" else 1.0)
    fl = c.flag
    for ang, dx, dy, k in ((16, -30, 88, 1), (-16, 30, 88, 2), (0, 0, 80, 0)):
        st = sticker(S, c.ports[k], 46, 64, flagim=c.pnat[k])
        P.paste(st, 67 + dx, dy, ang)
    seals(P, S); brand(P, S, 67, 16, S.on, S.dark)
    ribbon(P, 67, 138, 112, 22, S.ink, S.hi, S.name, S.txt if S.key != "gold" else (METAL, (255, 230, 140)))
    P.text("5 STICKERS", 67, 158, 10, S.on, emb=0.6, shadow=S.dark if S.key != "gold" else None); stars(P, S, 67, 177, S.hi, outline=S.dark)


def c03(P, S, c):  # Stadium Window
    P.fill(S.base); P.pattern("rings", 67, 70)
    P.rrect(9, 22, 116, 96, 8, S.hi, 0.9); P.rrect(12, 25, 110, 90, 6, S.dark, 0.2)
    P.img(bg("1998" if S.key != "prestige" else "2021"), 12, 25, 110, 90, S.photo, 0.0, crop=(380, 0, 2180, 1358))
    P.rect(12, 25, 110, 2, (GLOSS, (255, 255, 255)), 0.1, alpha=0.45)
    P.poly([(12, 25), (40, 25), (12, 60)], (GLOSS, (255, 255, 255)), None, alpha=0.18)
    seals(P, S)
    P.title(S.name, 67, 128, S.txt, 1.0, outline=S.dark)
    P.rect(16, 150, 102, 1, S.hi, 0.4); brand(P, S, 67, 155, S.txt); stars(P, S, 67, 176, S.hi, outline=S.dark)


def c04(P, S, c):  # Starburst
    P.fill(S.base); P.pattern("burst", 67, 78)
    for i in range(24):
        a = i * math.pi / 12
        P.poly([(67, 78), (67 + 150 * math.cos(a), 78 + 150 * math.sin(a)), (67 + 150 * math.cos(a + math.pi / 24), 78 + 150 * math.sin(a + math.pi / 24))], S.base2 if S.key != "prestige" else S.hi, 0.15)
    P.ell(67, 78, 40, 40, S.dark, 0.2); P.ring(67, 78, 40, 3, S.hi, 0.9)
    P.img(c.ball, 31, 42, 72, 72, S.photo, 0.6)
    star(P, 112, 34, 14, S.ink, 0.6, 12, 0.7); P.title("5", 112, 26, S.ink2, 1.0)
    seals(P, S); brand(P, S, 50, 16, S.on, S.dark)
    P.rect(0, 134, BW, 36, S.panel if S.key != "prestige" else S.dark, 0.1); P.rect(0, 134, BW, 2, S.hi, 0.6); P.rect(0, 168, BW, 2, S.hi, 0.6)
    tr = S.ink if S.key == "classic" else (S.txt if S.key != "gold" else S.hi)
    P.title(S.name, 67, 143, tr, 1.0, outline=S.dark); stars(P, S, 67, 177, S.hi, outline=S.dark)


def c05(P, S, c):  # Hero Portrait
    P.fill(S.base); P.pattern("lines")
    P.text("98", 67, 18, 96, S.base2, "Roboto-BlackItalic.ttf", 0.25)
    halftone(P, 0, 70, BW, 80, S.dark, 5, "down", 0.05, 0.9)
    P.img(c.ports[0], 7, 22, 120, 180, S.photo, 0.15)
    P.poly([(0, 132), (BW, 118), (BW, B), (0, B)], S.dark, 0.1)
    P.poly([(0, 128), (BW, 114), (BW, 119), (0, 133)], S.hi, 0.7)
    seals(P, S); brand(P, S, 46, 16, S.on, S.dark)
    P.title(S.name, 67, 142, S.txt, 1.0, outline=S.dark)
    if c.flag is not None: P.img(c.flag, 52, 162, 30, 20, S.photo, 0.4)
    else: stars(P, S, 67, 172, S.hi, outline=S.dark)


def c06(P, S, c):  # Album Grid
    P.fill(S.panel if S.key != "gold" else S.base); P.pattern("scales")
    P.rect(0, T, BW, 30, S.base if S.key != "gold" else S.panel, 0)
    brand(P, S, 67, 13, S.txt if S.key != "gold" else S.hi); P.title(S.name, 67, 25, S.hi if S.key != "classic" else S.txt, 1.0, outline=S.dark)
    for j in range(3):
        for i in range(3):
            x, y = 9 + i * 40, 45 + j * 42
            if i == 1 and j == 1:
                P.rrect(x, y, 36, 40, 3, S.hi, 0.9); P.text("?", x + 18, y + 7, 26, S.dark, "Roboto-Black.ttf", 0.2); continue
            P.rect(x, y, 36, 40, S.dark, 0.2); P.rect(x + 1, y + 1, 34, 38, S.frame, 0.4)
            P.rect(x + 3, y + 3, 30, 34, (S.photo, mix(S.base[1], (255, 255, 255), 0.2) if S.base[0] != METAL else (30, 44, 110)), 0)
            P.img(c.ports[(i + j * 3) % 9], x + 3, y + 3, 30, 34, S.photo, 0, crop=(26, 30, 254, 290))
            P.rect(x + 3, y + 33, 30, 4, (S.photo, (14, 18, 44)), 0)
    seals(P, S); P.text("5 STICKERS  ·  1 SHINY", 67, 172, 8, S.hi if S.key != "classic" else S.ink2, emb=0.5)


def c07(P, S, c):  # Newsprint
    paper = S.panel if S.key == "classic" else S.base
    ink = S.dark if S.key != "prestige" else S.ink
    P.fill(paper); P.pattern("weave")
    P.rect(4, T + 3, BW - 8, 1, ink, 0); P.rect(4, T + 5, BW - 8, 1, ink, 0)
    P.text("LE JOURNAL DE LA COUPE", 67, T + 8, 9, ink, emb=0.3)
    P.rect(4, T + 20, BW - 8, 1, ink, 0)
    P.text("ÉDITION", 6, T + 22, 8, ink, align="l"); P.text("1998", BW - 6, T + 22, 8, ink, align="r")
    P.rect(6, 46, 74, 84, ink, 0)
    halftone(P, 7, 47, 72, 82, paper, 3, "up", 0.1, 0.55)
    P.img(c.ports[0].convert("LA").convert("RGBA"), 2, 46, 82, 123, S.photo if S.key != "prestige" else METAL, 0, tint=(230, 230, 230) if S.key != "classic" else None, crop=(0, 0, 280, 380))
    P.rect(6, 130, 74, 1, ink, 0)
    for k in range(9): P.rect(86, 48 + k * 6, 42 if k % 3 else 30, 2, ink, 0)
    P.rrect(84, 104, 46, 24, 2, S.ink if S.key != "prestige" else S.hi, 0.6); P.text("5", 96, 106, 20, S.ink2 if S.key != "prestige" else S.dark, "Roboto-Black.ttf", 1)
    P.text("PER", 117, 108, 8, S.ink2 if S.key != "prestige" else S.dark, emb=1); P.text("PACK", 117, 116, 8, S.ink2 if S.key != "prestige" else S.dark, emb=1)
    P.rect(0, 136, BW, 30, S.ink if S.key != "gold" else S.panel, 0.2)
    P.title(S.name, 67, 142, S.ink2 if S.key != "gold" else S.hi, 1.0, outline=S.dark)
    seals(P, S, ink, S.ink); stars(P, S, 67, 175, S.ink if S.key != "prestige" else S.hi, outline=S.dark)


def c08(P, S, c):  # Pitch Plan
    P.fill(S.base); P.pattern("lines")
    for i in range(10):
        if i % 2: P.rect(0, T + i * 17.2, BW, 17.2, S.base2, 0)
    ln = S.ink2 if S.key == "classic" else S.hi
    P.rect(8, T + 6, BW - 16, 1.5, ln, 0.6); P.rect(8, B - 7.5, BW - 16, 1.5, ln, 0.6)
    P.rect(8, T + 6, 1.5, B - T - 12, ln, 0.6); P.rect(BW - 9.5, T + 6, 1.5, B - T - 12, ln, 0.6)
    P.rect(8, 97, BW - 16, 1.5, ln, 0.6); P.ring(67, 98, 22, 1.6, ln, 0.6)
    for yy, s_ in ((T + 6, 1), (B - 6, -1)):
        P.rect(30, yy if s_ > 0 else yy - 26, 1.5, 26, ln, 0.6); P.rect(BW - 31.5, yy if s_ > 0 else yy - 26, 1.5, 26, ln, 0.6)
        P.rect(30, yy + 26 * s_ - (1.5 if s_ > 0 else 0), BW - 60, 1.5, ln, 0.6)
    P.rect(46, 76, 42, 44, S.base, 0)
    P.img(c.ball, 51, 80, 32, 32, S.photo, 0.7)
    P.rect(4, 120, BW - 8, 26, S.dark, 0.1); P.rect(4, 120, BW - 8, 1.5, ln, 0.6); P.rect(4, 144.5, BW - 8, 1.5, ln, 0.6)
    P.title(S.name, 67, 124, S.txt, 1.0, outline=S.dark)
    seals(P, S); brand(P, S, 67, 30, S.on, S.dark)
    for i, (x, y) in enumerate(((40, 158), (67, 164), (94, 158), (52, 50), (82, 50))): P.ell(x, y, 3, 3, S.ink, 0.6); P.ell(x, y, 1.3, 1.3, S.ink2, 0.6)
    stars(P, S, 67, 63, S.hi, outline=S.dark)


def c09(P, S, c):  # Flag Parade
    P.fill(S.dark if S.key != "gold" else S.base); P.pattern("weave")
    k = 0
    for j in range(9):
        for i in range(4):
            x = 4 + i * 33 + (j % 2) * 8 - 8; y = T + 2 + j * 19.5
            P.img(c.flags[k % 32], x, y + 2 * math.sin(i + j), 28, 18.5, S.photo, 0.2); k += 1
    P.rrect(14, 62, 106, 64, 6, S.hi, 0.9); P.rrect(17, 65, 100, 58, 4, S.panel if S.key != "prestige" else S.dark, 0.2)
    brand(P, S, 67, 69, S.ink if S.key == "classic" else S.hi)
    P.title(S.name, 67, 86, S.ink if S.key == "classic" else (S.txt if S.key != "gold" else S.hi), 1.0, outline=S.dark)
    if S.key == "promo": P.text("PROMO", 67, 106, 12, S.ink, "Roboto-BlackItalic.ttf", 0.6, outline=S.dark)
    else: stars(P, S, 67, 113, S.hi if S.key != "classic" else S.ink, outline=S.dark)
    seals(P, S)


def c10(P, S, c):  # Floodlight Night
    sky0 = (S.base[0], mix(S.dark[1], (0, 0, 0), 0.2)); P.fill(sky0); P.pattern("rings", 67, 30)
    dgrad(P, 0, T, BW, 110, sky0, S.base, 6)
    for i in range(40): P.rect((i * 37) % 130 + 2, T + 4 + (i * 53) % 60, 1, 1, (GLOSS, (255, 255, 230)), 0.2)
    for x in (16, 118):
        P.rect(x - 1, 60, 2, 70, S.mid, 0.2); P.rect(x - 9, 46, 18, 12, S.mid, 0.4)
        for gx in range(4):
            for gy in range(2): P.rect(x - 7.5 + gx * 4, 48 + gy * 5, 3, 3, (GLOSS, (255, 250, 220)), 0.6)
        P.poly([(x - 8, 58), (x + 8, 58), (67 + (x - 67) * 0.15 + 22, 150), (67 + (x - 67) * 0.15 - 22, 150)], (GLOSS, (255, 250, 220)), None, alpha=0.22)
    P.img(bg("2021"), -6, 98, 146, 58, S.photo, 0, crop=(0, 760, 2560, 1180), tint=(150, 150, 170) if S.key != "classic" else (200, 200, 210))
    P.rect(0, 152, BW, 32, S.dark, 0)
    P.rect(0, 150, BW, 2, S.hi, 0.6)
    P.title(S.name, 67, 156, S.txt, 1.0, outline=S.dark)
    seals(P, S); brand(P, S, 67, 20, S.txt); stars(P, S, 67, 38, S.hi)


def c11(P, S, c):  # Art Deco
    P.fill(S.base); P.pattern("burst", 67, 92)
    for r in range(70, 10, -10): P.ring(67, 92, r, 4, S.base2 if (r // 10) % 2 else S.mid, 0.2)
    for i in range(13):
        a = math.pi + i * math.pi / 12; P.line([(67, 92), (67 + 80 * math.cos(a), 92 + 80 * math.sin(a))], 1, S.hi, 0.5)
    P.rect(0, 92, BW, B - 92, S.dark, 0)
    for i in range(7):
        y = 100 + i * 12; P.poly([(4, y), (67, y + 10), (130, y), (130, y + 3), (67, y + 13), (4, y + 3)], S.base2 if i % 2 else S.mid, 0.3)
    P.rect(5, T + 4, 1.5, B - T - 8, S.hi, 0.6); P.rect(BW - 6.5, T + 4, 1.5, B - T - 8, S.hi, 0.6)
    oc = [(22, 82), (30, 72), (104, 72), (112, 82), (112, 106), (104, 116), (30, 116), (22, 106)]
    P.poly([(x + (1.5 if x > 67 else -1.5), y + (1.5 if y > 94 else -1.5)) for x, y in oc], S.hi, 0.9); P.poly(oc, S.dark, 0.3)
    P.title(S.name, 67, 86, S.txt if S.key != "gold" else S.hi, 1.0)
    P.text("COUPE 98", 67, 104, 8, S.hi, "Roboto-Black.ttf", 0.5)
    seals(P, S); stars(P, S, 67, 30, S.hi, gap=12); brand(P, S, 67, 166, S.hi)


def c12(P, S, c):  # Match Ticket
    P.fill(S.base); P.pattern("lines")
    for i in range(0, 200, 6): P.line([(i - 80, T), (i, B)], 1, S.base2, 0)
    tk = S.panel if S.key != "prestige" else (HOLO, (200, 204, 220))
    P.rect(10, 24, 114, 150, S.dark, 0.2); P.rect(11, 25, 112, 148, tk, 0.4)
    for y in (25, 173): [P.ell(11 + i * 8, y, 2, 2, S.base, 0) for i in range(15)]
    ink = S.ink if S.key == "classic" else (S.panel if S.key == "prestige" else S.ink2)
    ink = S.dark if S.key == "prestige" else (S.ink if S.key == "classic" else (GLOSS, (240, 230, 200)))
    P.text("BILLET  ·  ENTRÉE", 67, 31, 8, ink, emb=0.3)
    P.rect(16, 42, 102, 26, S.ink if S.key != "prestige" else S.dark, 0.4); P.title(S.name, 67, 46, S.ink2 if S.key != "prestige" else S.hi, 1.0)
    for k, (a, b) in enumerate((("TRIBUNE", "B"), ("RANG", "12"), ("PLACE", "98"))):
        P.text(a, 30 + k * 37, 74, 7, ink, align="c"); P.text(b, 30 + k * 37, 82, 14, ink, "Roboto-Black.ttf", 0.5)
    P.img(c.ball, 20, 100, 30, 30, S.photo, 0.4)
    P.ring(35, 115, 19, 2, S.ink, 0.6)
    P.text("5 STICKERS", 88, 104, 9, ink); P.text("COUPE 98", 88, 115, 9, ink, "Roboto-BlackItalic.ttf")
    for i in range(30):
        w_ = 1 if (i * 7) % 3 else 2; P.rect(22 + i * 3, 140, w_, 16, ink, 0.2)
    P.text("0 9 8 0 7 1 2 0 0 5", 67, 158, 7, ink)
    for i in range(14): P.rect(13 + i * 8, 134, 4, 1, ink, 0)
    seals(P, S); stars(P, S, 67, 18, S.hi)


def c13(P, S, c):  # Shirt Front
    P.fill(S.base); P.pattern("lines")
    for i in range(0, BW, 6): P.rect(i, T, 1, B - T, S.base2, 0)
    P.poly([(30, T), (104, T), (67, 58)], S.ink2, 0.5); P.poly([(40, T), (94, T), (67, 46)], S.ink, 0.4); P.poly([(46, T), (88, T), (67, 38)], S.dark, 0.1)
    P.line([(0, 30), (24, 60), (16, 120)], 2, S.base2, 0.4); P.line([(BW, 30), (110, 60), (118, 120)], 2, S.base2, 0.4)
    P.line([(0, 34), (22, 62)], 2, S.ink, 0.4); P.line([(BW, 34), (112, 62)], 2, S.ink, 0.4)
    sh = [(80, 60), (104, 60), (104, 80), (92, 90), (80, 80)]
    P.poly([(x + (1 if x > 92 else -1), y + (1 if y > 70 else -1)) for x, y in sh], S.hi, 0.9); P.poly(sh, S.dark, 0.3)
    P.img(c.ball, 85, 63, 14, 14, S.photo, 0.8)
    P.text("98", 92, 78, 7, S.hi, "Roboto-Black.ttf", 0.8)
    P.rect(0, 100, BW, 28, S.ink, 0.1); P.rect(0, 100, BW, 2, S.ink2, 0.5); P.rect(0, 126, BW, 2, S.ink2, 0.5)
    P.title(S.name, 67, 106, S.ink2 if S.key != "gold" else S.hi, 1.0, outline=S.dark)
    P.text("5", 67, 132, 30, S.txt, "Roboto-Black.ttf", 0.8, outline=S.dark)
    seals(P, S); brand(P, S, 30, 62, S.on, S.dark); stars(P, S, 67, 174, S.hi, outline=S.dark)


def c14(P, S, c):  # Club Crest
    P.fill(S.base); P.pattern("diamond", 67, 86)
    for i in range(-8, 16):
        P.poly([(i * 14, T), (i * 14 + 7, T), (i * 14 + 40, B), (i * 14 + 33, B)], S.base2, 0)
    for side in (-1, 1):                                              # a laurel of leaves along two arcs
        for k in range(10):
            a = math.radians(212 - k * 12) if side < 0 else math.radians(-32 + k * 12)
            x, y = 67 + 52 * math.cos(a), 90 - 52 * math.sin(a)
            tx, ty = -math.sin(a), -math.cos(a)
            ln, wd = 6.5, 2.6; nx_, ny_ = -ty, tx
            P.poly([(x - tx * ln, y - ty * ln), (x + nx_ * wd, y + ny_ * wd), (x + tx * ln, y + ty * ln), (x - nx_ * wd, y - ny_ * wd)], S.hi, 0.6)
    sh = [(30, 46), (104, 46), (104, 98), (67, 132), (30, 98)]
    P.poly([(x + (2 if x > 67 else -2 if x < 67 else 0), y + (2 if y > 90 else -2)) for x, y in sh], S.hi, 1.0); P.poly(sh, S.panel if S.key != "gold" else S.dark, 0.4)
    P.poly([(67, 46), (104, 46), (104, 98), (67, 98)], S.ink, 0.4); P.poly([(30, 98), (67, 98), (67, 132)], S.ink, 0.4)
    P.img(c.ball, 37, 54, 26, 26, S.photo, 0.8)
    if c.flag is not None: P.img(c.flag, 72, 102, 22, 14, S.photo, 0.7)
    P.text("98", 85, 56, 22, S.ink2, "Roboto-Black.ttf", 1.0)
    stars(P, S, 67, 36, S.hi, r=5, gap=12, outline=S.dark)
    ribbon(P, 67, 148, 100, 22, S.ink, S.hi, S.name, S.txt if S.key != "gold" else (METAL, (255, 230, 140)))
    seals(P, S); brand(P, S, 67, 166, S.on, S.dark)


def c15(P, S, c):  # Speed Lines
    P.fill(S.base); P.pattern("burst", 150, 40)
    for i in range(30):
        a = math.radians(150 + i * 3.2); P.poly([(150, 40), (150 + 260 * math.cos(a), 40 + 260 * math.sin(a)), (150 + 260 * math.cos(a + 0.025), 40 + 260 * math.sin(a + 0.025))], S.base2 if i % 2 else S.mid, 0)
    for i in range(6): P.line([(10 + i * 4, 98 - i * 5), (62, 70 - i * 4)], 3 - i * 0.3, S.ink2, 0.2)
    P.img(c.ball, 58, 34, 58, 58, S.photo, 0.8)
    pts = []
    for i in range(22):
        r = 22 if i % 2 == 0 else 13; a = i * math.pi / 11
        pts.append((36 + r * math.cos(a), 40 + r * math.sin(a)))
    P.poly([(x + 1.5, y + 1.5) for x, y in pts], S.dark, 0.3); P.poly(pts, S.hi, 0.8)
    P.text("5!", 36, 28, 22, S.ink, "Roboto-BlackItalic.ttf", 1.0)
    P.poly([(0, 116), (BW, 104), (BW, 140), (0, 152)], S.dark, 0.2); P.poly([(0, 114), (BW, 102), (BW, 106), (0, 118)], S.ink, 0.6)
    tb = glyph_mask(S.name)
    sk = np.zeros((tb.shape[0], tb.shape[1] + 9), bool)
    for r_ in range(tb.shape[0]): o = (tb.shape[0] - r_) // 2; sk[r_, o:o + tb.shape[1]] = tb[r_]
    P.bits(sk, 67 - sk.shape[1] / 2, 117, S.txt, 1.0, outline=S.dark)
    seals(P, S); brand(P, S, 67, 160, S.on); stars(P, S, 104, 146, S.hi, outline=S.dark)


def c16(P, S, c):  # Hexagone
    P.fill(S.base); P.pattern("rings", 66, 90)
    for i in range(10): P.ring(66, 90, 14 + i * 9, 1, S.base2, 0)
    fr = [(52, 0), (62, 8), (78, 14), (95, 26), (90, 42), (88, 50), (84, 58), (90, 70), (94, 82), (80, 86), (70, 88), (60, 86),
          (52, 96), (35, 94), (22, 90), (25, 72), (22, 60), (20, 52), (14, 46), (8, 42), (0, 36), (10, 30), (22, 32), (26, 22),
          (30, 30), (40, 26), (46, 16)]
    hx = [(22 + x * 0.92, 38 + y * 0.98) for x, y in fr]
    P.poly([(66 + (x - 66) * 1.05, 85 + (y - 85) * 1.05) for x, y in hx], S.hi, 0.9); P.poly(hx, S.panel if S.key != "prestige" else S.dark, 0.4)
    cc = {"PARIS": (52, 32), "ST-DENIS": (51, 29), "LENS": (55, 10), "NANTES": (21, 46), "BORDEAUX": (28, 72), "TOULOUSE": (44, 86),
          "MONTPELLIER": (62, 84), "MARSEILLE": (73, 85), "LYON": (75, 62), "ST-ETIENNE": (70, 67)}
    city = {k: (22 + x * 0.92, 38 + y * 0.98) for k, (x, y) in cc.items()}
    pts = list(city.values())
    for a_, b_ in zip(pts, pts[1:] + pts[:1]): P.line([a_, b_], 0.8, S.ink, 0.2)
    for nm, (x, y) in city.items(): P.ell(x, y, 2.3, 2.3, S.dark, 0.6); P.ell(x, y, 1.3, 1.3, S.ink, 0.8)
    P.img(c.ball, 62, 57, 14, 14, S.photo, 0.9)
    P.title(S.name, 67, 146, S.txt, 1.0, outline=S.dark)
    P.text("10 VILLES  ·  5 STICKERS", 67, 167, 8, S.txt if S.key != "gold" else S.panel, emb=0.4)
    seals(P, S); brand(P, S, 67, 16, S.on, S.dark)


def c17(P, S, c):  # Chrome 98
    P.fill(S.dark); P.pattern("lines")
    for i in range(14):
        y = T + i * 12.5; P.rect(0, y, BW, 6 + (i % 3), S.base if i % 2 else S.base2, 0)
    P.poly([(0, 40), (BW, 22), (BW, 92), (0, 110)], S.dark, 0)
    chrome = (METAL, (226, 230, 240)) if S.key != "classic" else S.ink2
    w, h = P.text("98", 67, 22, 72, S.hi if S.key == "classic" else chrome, "Roboto-BlackItalic.ttf", 1.0, outline=S.ink)
    P.rect(0, 70, BW, 1, S.dark, None, alpha=0.6)
    fl = (GLOSS, (255, 255, 255)) if S.key != "classic" else S.ink2
    star(P, 104, 34, 9, fl, 0.6, 4, 0.18); P.ell(104, 34, 2, 2, fl, 0.6)
    brand(P, S, 67, 100, S.txt)
    P.img(c.ball, 50, 116, 34, 34, S.photo, 0.5)
    P.rect(0, 152, BW, 2, S.ink, 0.5)
    P.title(S.name, 67, 157, S.txt, 1.0, outline=S.ink)
    seals(P, S); stars(P, S, 67, 177 - 1, S.hi)


def c18(P, S, c):  # Scrapbook
    P.fill(S.base); P.pattern("weave")
    for i in range(0, 200, 4): P.rect(0, i, BW, 1, S.base2, None, alpha=0.4)
    shots = [("2067", (0, 0, 2560, 1358), -9, 44, 58), ("2068", (300, 0, 2400, 1358), 8, 92, 80), ("2040", (400, 0, 2300, 1358), -4, 52, 112)]
    for name, crop, ang, x, y in shots:
        s = Pt(62, 56); s.rect(0, 0, 62, 56, (S.photo, (246, 244, 236)) if S.key != "prestige" else S.frame, 0.3)
        s.img(bg(name), 4, 4, 54, 40, S.photo, 0.1, crop=crop); s.rect(4, 4, 54, 40, (GLOSS, (255, 255, 255)), None, alpha=0.0)
        P.paste(s, x, y, ang)
        P.rect(x - 10, y - 32, 20, 7, (GLOSS, (250, 240, 200)), 0.2, alpha=0.6)
    P.poly([(4, 140), (130, 136), (128, 168), (6, 172)], S.panel if S.key != "prestige" else S.dark, 0.3)
    P.title(S.name, 67, 145, S.ink if S.key != "prestige" else S.hi, 1.0)
    seals(P, S); brand(P, S, 67, 16, S.on, S.dark); stars(P, S, 110, 28, S.hi, outline=S.dark)


def c19(P, S, c):  # Rising Ball
    sky = (S.base[0], mix(S.dark[1], (0, 0, 0), 0.1)); P.fill(sky); P.pattern("rings", 67, 128)
    dgrad(P, 0, T, BW, 120, sky, S.base, 6)
    for r in (70, 60, 50): P.ring(67, 128, r, 1.2, S.hi, 0.3, alpha=0.5 + (70 - r) / 60)
    for i in range(30): P.rect((i * 41) % 128 + 3, T + 3 + (i * 29) % 50, 1, 1, S.hi, 0.3)
    b_ = ball("night_orange") if S.key in ("classic", "nation") else c.ball
    P.img(b_, 25, 86, 84, 84, S.photo, 0.5)
    for i in range(24):
        x = i * 6 - 2; y = 132 + 3 * math.sin(i * 1.7)
        P.ell(x + 3, y, 3.2, 3.6, S.dark, 0); P.rect(x - 0.5, y + 2, 7, 30, S.dark, 0)
    for x in (16, 52, 96): P.rect(x, 116, 1, 18, S.mid, 0); P.rect(x + 1, 116, 12, 8, S.ink, 0.3)
    P.title(S.name, 67, 150, S.txt, 1.0, outline=S.dark)
    seals(P, S); brand(P, S, 67, 20, S.txt); stars(P, S, 67, 40, S.hi)


def c20(P, S, c):  # Peek Window
    P.fill(S.base); P.pattern("scales")
    for j in range(12):
        for i in range(8):
            x, y = i * 18 + (j % 2) * 9, T + j * 16
            P.ell(x, y, 4, 4, S.base2, 0.25); P.ell(x, y, 1.5, 1.5, S.mid, 0.25)
    P.rrect(18, 26, 98, 116, 10, S.hi, 1.0); P.rrect(21, 29, 92, 110, 8, S.dark, 0)
    st = sticker(S, c.ports[0], 80, 104, flagim=c.pnat[0])
    P.paste(st, 67, 84, 0)
    P.poly([(21, 64), (60, 29), (78, 29), (21, 82)], (GLOSS, (255, 255, 255)), None, alpha=0.28)
    P.poly([(21, 96), (100, 29), (106, 29), (21, 102)], (GLOSS, (255, 255, 255)), None, alpha=0.22)
    P.rect(0, 146, BW, 30, S.dark, 0); P.rect(0, 146, BW, 1.5, S.hi, 0.6)
    P.title(S.name, 67, 151, S.txt, 1.0, outline=S.dark)
    seals(P, S); brand(P, S, 67, 14, S.on, S.dark); stars(P, S, 67, 174 + 1, S.hi)


CONCEPTS = [
    ("01", "ribbon_sweep", "Ribbon Sweep", c01, "A tricolour ribbon sweeps up the wrapper and a ball bursts out of it; the name sits on a dark band."),
    ("02", "sticker_fan", "Sticker Fan", c02, "Three real stickers fanned over a sunburst, a ribbon banner and '5 STICKERS' underneath."),
    ("03", "stadium_window", "Stadium Window", c03, "A framed window onto the owner's stadium painting (a night match for Prestige), name below."),
    ("04", "starburst", "Starburst", c04, "A 1990s ray burst behind a big 1998 ball, a '5' seal and a printed name band."),
    ("05", "hero_portrait", "Hero Portrait", c05, "One star's portrait fills the wrapper over a giant '98' and halftone shade."),
    ("06", "album_grid", "Album Grid", c06, "The pack is an album page: eight stickers and one mystery slot in the middle."),
    ("07", "newsprint", "Newsprint", c07, "A 1998 sports paper: masthead, halftone photo, columns, and the tier as the headline."),
    ("08", "pitch_plan", "Pitch Plan", c08, "A top-down pitch in mown stripes with the ball on the spot and the name on halfway."),
    ("09", "flag_parade", "Flag Parade", c09, "All 32 flags tiled across the wrapper (one flag for a national pack) around a framed plate."),
    ("10", "floodlight_night", "Floodlight Night", c10, "Night sky, two floodlight towers throwing beams over the crowd from the owner's night stadium."),
    ("11", "art_deco", "Art Deco", c11, "Paris deco: a rising fan of rays, chevrons and an octagon nameplate, very foil-friendly."),
    ("12", "match_ticket", "Match Ticket", c12, "A 1998 match ticket: perforations, tribune/row/seat, stamp, barcode."),
    ("13", "shirt_front", "Shirt Front", c13, "The pack is a shirt: pinstripes, V collar, a crest, the tier across the chest like a sponsor."),
    ("14", "club_crest", "Club Crest", c14, "A big quartered shield in a laurel wreath with stars and a ribbon scroll."),
    ("15", "speed_lines", "Speed Lines", c15, "Comic action: speed lines, a ball with a motion trail, a '5!' burst and slanted lettering."),
    ("16", "hexagone", "Hexagone", c16, "The map of France with the ten host cities joined up, the ball pinned on Saint-Denis."),
    ("17", "chrome_98", "Chrome 98", c17, "A late-90s game box: banded stripes, a huge chrome '98' with a lens flare."),
    ("18", "scrapbook", "Scrapbook", c18, "Taped snapshots from the owner's scenes (fans, cafe, tunnel) with a torn paper label."),
    ("19", "rising_ball", "Rising Ball", c19, "A ball rises like the moon over a crowd of silhouettes and pennants."),
    ("20", "peek_window", "Peek Window", c20, "A die-cut clear window shows the top sticker inside the pack."),
]
FAMILY = "02"   # the concept whose Rookie, Icon and France packs are previewed in the gallery


def draw(cid, key, nation=None):
    con = next(k for k in CONCEPTS if k[0] == cid or k[1] == cid)
    c = Ctx(key, nation); P = Pt(); P.dk = c.S.dark; con[3](P, c.S, c)
    seed = int(cid[:2]) if cid[:2].isdigit() else 0
    return render(P, seed=seed * 0.7)


# ------------------------------------------------------------------------------------------------ presentation sheets
def backdrop(w, h):
    im = bg("2021").convert("RGB")
    sc = max(w / im.width, h / im.height); im = im.resize((int(im.width * sc) + 1, int(im.height * sc) + 1), Image.LANCZOS)
    im = im.crop(((im.width - w) // 2, (im.height - h) // 2, (im.width - w) // 2 + w, (im.height - h) // 2 + h))
    a = np.asarray(im, np.float32) / 255
    a = a * 0.32 + np.array([0.02, 0.03, 0.08]) * 0.68
    yy = np.linspace(0, 1, h)[:, None, None]; a = a * (1.05 - 0.35 * yy)
    th = np.tile(BAYER, (h // 4 + 1, w // 4 + 1))[:h, :w]
    a = np.floor(a * 24 + th[..., None] * 0.9 + 0.5) / 24
    return Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).convert("RGBA")


def label(im, txt, cx, y, col=(255, 214, 84)):
    b = glyph_mask(txt); h, w = b.shape; x0 = int(cx - w / 2)
    a = np.asarray(im).copy()
    o = np.zeros((h + 2, w + 2), bool)
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1): o[1 + dy:1 + dy + h, 1 + dx:1 + dx + w] |= b
    a[y - 1:y + h + 1, x0 - 1:x0 + w + 1][o] = (12, 10, 26, 255)
    grad = np.linspace(1.08, 0.72, h)[:, None]
    for i in range(3): a[y:y + h, x0:x0 + w, i] = np.where(b, np.clip(col[i] * grad, 0, 255), a[y:y + h, x0:x0 + w, i])
    return Image.fromarray(a)


def shelf(packs, names, gap=10):
    w = len(packs) * NW + (len(packs) + 1) * gap; h = NH + 40
    im = backdrop(w, h); d = ImageDraw.Draw(im)
    for i, (p, nm) in enumerate(zip(packs, names)):
        x = gap + i * (NW + gap)
        sh = Image.new("L", (NW, 16), 0); ImageDraw.Draw(sh).ellipse([18, 3, NW - 18, 13], fill=150)
        im.paste(Image.new("RGBA", sh.size, (0, 0, 6, 255)), (x, NH - 6), sh)
        im.alpha_composite(p, (x, 2))
        im = label(im, nm, x + NW // 2, NH + 12)
    return im


def x2(im): return im.resize((im.width * 2, im.height * 2), Image.NEAREST)


def ideas(out):
    os.makedirs(out, exist_ok=True); man = []
    for cid, slug, name, fn, desc in CONCEPTS:
        d = os.path.join(out, f"{cid}_{slug}"); os.makedirs(d, exist_ok=True); packs = []
        for key in ("classic", "gold", "prestige"):
            p = draw(cid, key); x2(p).save(os.path.join(d, f"{key}.png")); packs.append(p)
        x2(shelf(packs, ["CLASSIC", "GOLD", "PRESTIGE"])).save(os.path.join(d, "trio.png"))
        man.append({"id": cid, "slug": slug, "name": name, "desc": desc, "dir": f"{cid}_{slug}"}); print(cid, name, flush=True)
    fam = family(FAMILY); fam.save(os.path.join(out, f"family_{FAMILY}.png"))
    json.dump({"family": FAMILY, "concepts": man}, open(os.path.join(out, "concepts.json"), "w"), indent=1)


def family(cid, nation="france"):
    keys = [("rookie", None, "ROOKIE"), ("classic", None, "CLASSIC"), ("gold", None, "GOLD"), ("prestige", None, "PRESTIGE"), ("icon", None, "ICON"), ("nation", nation, NAT[nation]["short"])]
    packs = [draw(cid, k, n) for k, n, _ in keys]
    return x2(shelf(packs, [n for *_, n in keys]))


def render_all(cid, out):
    con = next(k for k in CONCEPTS if k[0] == cid or k[1] == cid)
    out = out or os.path.join(ROOT, "ArtWork", "coupe", "packs", f"{con[0]}_{con[1]}"); os.makedirs(out, exist_ok=True)
    for key in ("classic", "gold", "prestige", "rookie", "icon"):
        x2(draw(con[0], key)).save(os.path.join(out, f"{key}.png")); print(key, flush=True)
    os.makedirs(os.path.join(out, "nation"), exist_ok=True)
    for n in NATS:
        x2(draw(con[0], "nation", n["id"])).save(os.path.join(out, "nation", f"{n['id']}.png")); print(n["id"], flush=True)


# the owner's picks (2026-12-04): "chrome 98 for the regular packs getting random players, sticker fan for nation
# specific packs, and flag parade are the promo packs to pull special cards"
GAME_PICKS = {"tiers": "17", "nation": "02", "promo": "09"}


def render_game(out=None):
    """the chosen art straight into the game: GameData/UI/packs/<tier>.png, nation_<id>.png, promo_<group>.png"""
    out = out or os.path.join(G, "UI", "packs"); os.makedirs(out, exist_ok=True)
    for key in ("rookie", "classic", "gold", "prestige", "icon"):
        x2(draw(GAME_PICKS["tiers"], key)).save(os.path.join(out, f"{key}.png")); print(key, flush=True)
    for n in NATS:
        x2(draw(GAME_PICKS["nation"], "nation", n["id"])).save(os.path.join(out, f"nation_{n['id']}.png")); print(n["id"], flush=True)
    for g in sorted({n["group"] for n in NATS}):
        x2(draw(GAME_PICKS["promo"], "promo", g)).save(os.path.join(out, f"promo_{g.lower()}.png")); print("promo", g, flush=True)


if __name__ == "__main__":
    a = sys.argv[1:] or ["ideas"]
    if a[0] == "list": [print(c[0], c[1], "-", c[2]) for c in CONCEPTS]
    elif a[0] == "ideas": ideas(a[1] if len(a) > 1 else os.path.join(ROOT, "ArtWork", "coupe", "packs_ideas"))
    elif a[0] == "game": render_game(a[1] if len(a) > 1 else None)
    elif a[0] == "render": render_all(a[1], a[2] if len(a) > 2 else None)
    elif a[0] == "one":   # quick look: one <NN> <tier> [nation] <out.png>
        x2(draw(a[1], a[2], a[3] if len(a) > 4 else None)).save(a[-1])
