"""15 mock-ups of a 3D squad-management screen for COUPE 98 (for the owner to pick one; nothing here is in the game).

  python Tools/wc98/ui/squad_mockups.py <outdir>

A small software renderer on the game's own 640x360 pixel grid (scaled 3x, nearest, to 1920x1080): a perspective pitch,
a plain pixel stadium in the chosen nation's colours (the far stand's crowd makes the nation's flag), and the squad's real
portraits as stickers you pick up and drop on a position. Panels, ribbons and the gold alphabet are the game's own art."""
import sys, os, json, math, random
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

W, H, S = 640, 360, 3
G = "GameData/"
FONTS = "D:/Epic Games/UE_5.8/Engine/Content/Slate/Fonts/"
HERE = os.path.dirname(os.path.abspath(__file__))
_n = json.load(open(G + "Nations/nations.json", encoding="utf8"))
NAT = {n["id"]: n for n in (next(iter(_n.values())) if isinstance(_n, dict) else _n)}
KIT = json.load(open(G + "UI/c98/kit.json"))
GLY = json.load(open(f"{HERE}/px98_glyphs.json", encoding="utf8"))
FC = {s: ImageFont.truetype(FONTS + "Roboto-BoldCondensed.ttf", s) for s in (16, 18, 20, 22, 24, 26, 30, 34, 40)}
FI = {s: ImageFont.truetype(FONTS + "Roboto-BlackItalic.ttf", s) for s in (24, 30, 38)}


def rgb(h): h = h.lstrip("#"); return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))
def mix(a, b, t): return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))
def V(*a): return np.array(a, float)


# ------------------------------------------------------------------------------------------------ camera and renderer
class Cam:
    def __init__(s, eye, tgt, fov, cx=W / 2, cy=H / 2):
        s.e = V(*eye); f = V(*tgt) - s.e; s.f = f / np.linalg.norm(f)
        r = np.cross(s.f, V(0, 0, 1)); s.r = r / np.linalg.norm(r); s.u = np.cross(s.r, s.f)
        s.F = (W / 2) / math.tan(math.radians(fov) / 2); s.cx, s.cy = cx, cy

    def c(s, p): d = np.asarray(p, float) - s.e; return (float(d @ s.r), float(d @ s.u), float(d @ s.f))
    def p(s, c): return (s.cx + c[0] / c[2] * s.F, s.cy - c[1] / c[2] * s.F)
    def pt(s, p): c = s.c(p); return s.p(c) + (c[2],) if c[2] > 0.5 else None

    def clip(s, pts, zn=0.5):
        cs = [s.c(p) for p in pts]; out = []
        for i in range(len(cs)):
            a, b = cs[i], cs[(i + 1) % len(cs)]
            if a[2] >= zn: out.append(a)
            if (a[2] >= zn) != (b[2] >= zn):
                t = (zn - a[2]) / (b[2] - a[2]); out.append(tuple(a[k] + (b[k] - a[k]) * t for k in range(3)))
        return out


class R3:
    def __init__(s, cam, sky):
        s.cam = cam; s.img = np.zeros((H, W, 3), np.uint8); s.zb = np.full((H, W), 1e9, np.float32)
        for y in range(H): s.img[y] = mix(sky[0], sky[1], min(1, y / (H * 0.55)))
        s.lbl = []

    def _mask(s, q):
        xs = [a for a, _ in q]; ys = [b for _, b in q]
        x0, x1 = max(0, int(math.floor(min(xs)))), min(W, int(math.ceil(max(xs))) + 1)
        y0, y1 = max(0, int(math.floor(min(ys)))), min(H, int(math.ceil(max(ys))) + 1)
        if x0 >= x1 or y0 >= y1: return None
        m = Image.new("L", (x1 - x0, y1 - y0)); ImageDraw.Draw(m).polygon([(a - x0, b - y0) for a, b in q], fill=1)
        return x0, y0, x1, y1, np.asarray(m, bool)

    def ground(s, pts, col, k=None):
        """on the ground: painted in order, under everything standing (k: darken / lighten what is there instead)"""
        cs = s.cam.clip(pts)
        if len(cs) < 3: return
        m = s._mask([s.cam.p(c) for c in cs])
        if not m: return
        x0, y0, x1, y1, a = m; reg = s.img[y0:y1, x0:x1]
        if k is None: reg[a] = col
        else: reg[a] = np.clip(reg[a].astype(np.float32) * k + (np.array(col) if col else 0), 0, 255).astype(np.uint8)

    def gline(s, a, b, col, w=1):
        cs = s.cam.clip([a, b, b])
        if len(cs) < 2: return
        p = [s.cam.p(c) for c in cs]; im = Image.fromarray(s.img); ImageDraw.Draw(im).line(p[:2] if len(p) < 3 else [p[0], p[1]], fill=col, width=w); s.img = np.array(im)

    def poly(s, pts, col, bias=0.):
        cs = s.cam.clip(pts)
        if len(cs) < 3: return
        z = sum(c[2] for c in cs) / len(cs) - bias
        m = s._mask([s.cam.p(c) for c in cs])
        if not m: return
        x0, y0, x1, y1, a = m; zs = s.zb[y0:y1, x0:x1]; ok = a & (z < zs)
        zs[ok] = z; s.img[y0:y1, x0:x1][ok] = col

    def sprite(s, im, x, y, z, ax=0.5, ay=1.0):
        w, h = im.size; x0, y0 = int(round(x - w * ax)), int(round(y - h * ay))
        a = np.asarray(im.convert("RGBA")); sx0, sy0 = max(0, -x0), max(0, -y0); sx1, sy1 = min(w, W - x0), min(h, H - y0)
        if sx0 >= sx1 or sy0 >= sy1: return
        a = a[sy0:sy1, sx0:sx1]; zs = s.zb[y0 + sy0:y0 + sy1, x0 + sx0:x0 + sx1]; ok = (a[..., 3] > 127) & (z < zs)
        zs[ok] = z; s.img[y0 + sy0:y0 + sy1, x0 + sx0:x0 + sx1][ok] = a[..., :3][ok]

    def quadimg(s, im, pts, bias=0.):
        """an image laid on a 3D quad (corners: top-left, top-right, bottom-right, bottom-left)"""
        P = [s.cam.pt(p) for p in pts]
        if any(p is None for p in P): return
        z = sum(p[2] for p in P) / 4 - bias; w, h = im.size
        co = coeffs([(p[0], p[1]) for p in P], [(0, 0), (w, 0), (w, h), (0, h)])
        t = np.asarray(im.convert("RGBA").transform((W, H), Image.PERSPECTIVE, co, Image.NEAREST))
        ok = (t[..., 3] > 127) & (z < s.zb); s.zb[ok] = z; s.img[ok] = t[..., :3][ok]

    def pil(s): return Image.fromarray(s.img).convert("RGBA")


def coeffs(dst, src):
    A = []
    for (x, y), (u, v) in zip(dst, src): A += [[x, y, 1, 0, 0, 0, -u * x, -u * y], [0, 0, 0, x, y, 1, -v * x, -v * y]]
    return np.linalg.solve(np.array(A, float), np.array([c for p in src for c in p], float)).tolist()


# ------------------------------------------------------------------------------------------------ the ground and the stadium
HL, HW = 52.5, 34.0


def pitch(r, o):
    g1, g2 = o.get("grass", ((58, 128, 52), (48, 112, 44)))
    r.ground([(-200, -200, 0), (200, -200, 0), (200, 200, 0), (-200, 200, 0)], o.get("runoff", (40, 92, 40)) if not o.get("table") else (0, 0, 0))
    if o.get("table"): r.ground([(-HL - 40, -HW - 44, 0), (HL + 40, -HW - 44, 0), (HL + 40, HW + 44, 0), (-HL - 40, HW + 44, 0)], mix(g2, (20, 30, 20), .4))
    r.ground([(-HL - 4, -HW - 4, 0), (HL + 4, -HW - 4, 0), (HL + 4, HW + 4, 0), (-HL - 4, HW + 4, 0)], mix(g2, (0, 0, 0), .1))
    pat = o.get("mow", "stripes"); nx, ny = 14, 10
    for i in range(nx):
        for j in range(ny):
            x0 = -HL + i * 2 * HL / nx; y0 = -HW + j * 2 * HW / ny; x1 = x0 + 2 * HL / nx; y1 = y0 + 2 * HW / ny
            if pat == "checks": c = g1 if (i + j) % 2 else g2
            elif pat == "rings": c = g1 if int(math.hypot((x0 + x1) / 2, (y0 + y1) / 2) / 9) % 2 else g2
            else: c = g1 if i % 2 else g2
            sh = o.get("shade")
            if sh and sh((x0 + x1) / 2, (y0 + y1) / 2): c = mix(c, (10, 20, 30), .35)
            r.ground([(x0, y0, 0), (x1, y0, 0), (x1, y1, 0), (x0, y1, 0)], c)
    L = (236, 240, 226)
    def ln(a, b): r.gline((a[0], a[1], 0), (b[0], b[1], 0), L)
    def rect(x0, y0, x1, y1): ln((x0, y0), (x1, y0)); ln((x1, y0), (x1, y1)); ln((x1, y1), (x0, y1)); ln((x0, y1), (x0, y0))
    def arc(cx, cy, rad, a0, a1, n=28):
        p = [(cx + rad * math.cos(math.radians(a0 + (a1 - a0) * k / n)), cy + rad * math.sin(math.radians(a0 + (a1 - a0) * k / n))) for k in range(n + 1)]
        for a, b in zip(p, p[1:]): ln(a, b)
    rect(-HL, -HW, HL, HW); ln((0, -HW), (0, HW)); arc(0, 0, 9.15, 0, 360, 40)
    for s in (-1, 1):
        rect(s * HL, -20.16, s * (HL - 16.5), 20.16); rect(s * HL, -9.16, s * (HL - 5.5), 9.16)
        arc(s * (HL - 11), 0, 9.15, 180 - 53 if s > 0 else -53, 180 + 53 if s > 0 else 53)
        for t in (-1, 1): arc(s * HL, t * HW, 1, 0, 360, 8)


def stadium(r, nat, o):
    k = nat["kits"]["home"]; sh, tr, so = rgb(k["shirt"]), rgb(k["trim"]), rgb(k["shorts"])
    flag = Image.open(f"{G}Nations/flags/{nat['id']}.png").convert("RGB"); fa = np.asarray(flag)
    rnd = random.Random(7); night = o.get("night")
    roof = o.get("roofcol", mix(so, (40, 40, 50), .45)); wall = mix(sh, (30, 30, 40), .55); conc = (88, 86, 92) if not night else (30, 30, 42)
    def crowd(c, sparkle=.16):
        q = rnd.random()
        if q < sparkle: c = rnd.choice([(240, 236, 226), (220, 180, 140), (150, 100, 70), (60, 50, 50)])
        c = mix(c, (0, 0, 0), rnd.uniform(0, .28))
        if night: c = mix(c, (0, 0, 10), .45)
        if night and rnd.random() < .012: c = (255, 255, 230)   # camera flashes
        return c
    def pat(side, u, v):
        p = o.get("tifo", "flag")
        if side == o.get("tifo_side", "far"):
            if p == "flag": return tuple(int(c) for c in fa[min(fa.shape[0] - 1, int(v * fa.shape[0])), min(fa.shape[1] - 1, int(u * fa.shape[1]))])
            if p == "checks": return (230, 30, 40) if (int(u * 26) + int(v * 8)) % 2 else (244, 244, 244)
            if p == "stripes": return [sh, (240, 240, 240), tr][int(v * 3) % 3]
        return [sh, tr, sh, (230, 230, 230)][int(u * 9) % 4] if rnd.random() < .7 else mix(sh, tr, rnd.random())
    sides = {"far": ((0, HW, 0), (1, 0, 0), (0, 1, 0), 2 * HL + 56, 7), "near": ((0, -HW, 0), (-1, 0, 0), (0, -1, 0), 2 * HL + 56, 7),
             "right": ((HL, 0, 0), (0, -1, 0), (1, 0, 0), 2 * HW + 14, 9), "left": ((-HL, 0, 0), (0, 1, 0), (-1, 0, 0), 2 * HW + 14, 9)}
    for name, (O, a, n, L, d0) in sides.items():
        if name in o.get("hide", ()): continue
        O, a, n = V(*O), V(*a), V(*n)
        P = lambda s_, d, z: tuple(O + a * s_ + n * d + V(0, 0, z))
        tiers = [(d0, 1.4, d0 + 15, 9.5)] + ([(d0 + 17, 12, d0 + 29, 21)] if name in o.get("upper", ("far",)) else [])
        back = tiers[-1][2] + 1.5; top = tiers[-1][3] + 3.5
        ns = int(L / 1.6)
        for ti, (da, za, db, zb_) in enumerate(tiers):
            rows = int((db - da) / 1.15)
            for i in range(ns):
                s0 = -L / 2 + i * L / ns; s1 = s0 + L / ns
                for j in range(rows):
                    d1 = da + j * (db - da) / rows; d2 = d1 + (db - da) / rows; z1 = za + j * (zb_ - za) / rows; z2 = z1 + (zb_ - za) / rows
                    u = 1 - (i + .5) / ns if name in ("far", "right") else (i + .5) / ns
                    v = 1 - ((j + .5) / rows * (.55 if len(tiers) > 1 else 1) + (.45 if ti == 0 and len(tiers) > 1 else 0)) if len(tiers) > 1 else 1 - (j + .5) / rows
                    if len(tiers) > 1: v = 1 - ((ti == 0) * .45 + (j + .5) / rows * (.45 if ti == 0 else .55)) if ti == 0 else 1 - (.45 + (j + .5) / rows * .55)
                    if ti == 1 or len(tiers) == 1: v = 1 - (j + .5) / rows * (1 if len(tiers) == 1 else 1)
                    c = crowd(pat(name, u, v))
                    r.poly([P(s0, d1, z1), P(s1, d1, z1), P(s1, d2, z2), P(s0, d2, z2)], c)
                    r.poly([P(s0, d1, z1 - 0.01), P(s1, d1, z1 - .01), P(s1, d1, z2), P(s0, d1, z2)], mix(c, (0, 0, 0), .35), bias=-.05)
            r.poly([P(-L / 2, da - .2, 0), P(L / 2, da - .2, 0), P(L / 2, da - .2, za), P(-L / 2, da - .2, za)], wall)   # front wall
            if ti == 1:
                r.poly([P(-L / 2, da - .3, tiers[0][3]), P(L / 2, da - .3, tiers[0][3]), P(L / 2, da - .3, za), P(-L / 2, da - .3, za)], mix(tr, (20, 20, 30), .3))
        r.poly([P(-L / 2, back, 0), P(L / 2, back, 0), P(L / 2, back, top), P(-L / 2, back, top)], conc)
        fr = d0 + (8 if len(tiers) > 1 else 4)
        for i in range(12):   # roof in strips (lit edge at the front)
            s0 = -L / 2 + i * L / 12; s1 = s0 + L / 12
            r.poly([P(s0, fr, top - .6), P(s1, fr, top - .6), P(s1, back, top), P(s0, back, top)], roof if i % 2 else mix(roof, (0, 0, 0), .12))
        r.poly([P(-L / 2, fr, top - .6), P(L / 2, fr, top - .6), P(L / 2, fr, top - 1.6), P(-L / 2, fr, top - 1.6)], tr)
        for e in (-1, 1):   # end walls
            r.poly([P(e * L / 2, d0, 0), P(e * L / 2, back, 0), P(e * L / 2, back, top), P(e * L / 2, fr, top - .6), P(e * L / 2, d0, tiers[0][1])], mix(conc, (0, 0, 0), .2))
    # floodlight towers
    for sx in (-1, 1):
        for sy in (-1, 1):
            if (sy < 0 and "near" in o.get("hide", ())) and not o.get("towers_all"): continue
            bx, by = sx * (HL + 34), sy * (HW + 38); hgt = 52
            for dx in (-.6, .6):
                r.poly([(bx + dx, by, 0), (bx + dx + .5, by, 0), (bx + dx + .5, by, hgt), (bx + dx, by, hgt)], (70, 74, 82) if not night else (40, 40, 52))
            nx_, ny_ = -sx, -sy; m = math.hypot(nx_, ny_); px_, py_ = -ny_ / m, nx_ / m
            for i in range(6):
                for j in range(3):
                    c = (255, 250, 210) if night or o.get("lights") else (205, 210, 214)
                    if (i + j) % 2: c = mix(c, (60, 60, 70), .5 if not night else .15)
                    q = [(bx + px_ * (-6 + i * 2), by + py_ * (-6 + i * 2), hgt + j * 2), (bx + px_ * (-4 + i * 2), by + py_ * (-4 + i * 2), hgt + j * 2),
                         (bx + px_ * (-4 + i * 2), by + py_ * (-4 + i * 2), hgt + j * 2 + 2), (bx + px_ * (-6 + i * 2), by + py_ * (-6 + i * 2), hgt + j * 2 + 2)]
                    r.poly(q, c)
    # boards around the pitch: the nation's colours and a white rule
    for (x0, y0, x1, y1) in ((-HL - 2, HW + 3.5, HL + 2, HW + 3.5), (HL + 4.5, -HW, HL + 4.5, HW), (-HL - 4.5, HW, -HL - 4.5, -HW), (HL + 2, -HW - 3.5, -HL - 2, -HW - 3.5)):
        n = 16
        for i in range(n):
            a0 = (x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n); a1 = (x0 + (x1 - x0) * (i + 1) / n, y0 + (y1 - y0) * (i + 1) / n)
            c = [sh, tr, (240, 240, 236), so][i % 4] if not night else mix([sh, tr, (240, 240, 236), so][i % 4], (255, 255, 255), .15)
            r.poly([(a0[0], a0[1], .9), (a1[0], a1[1], .9), (a1[0], a1[1], 0), (a0[0], a0[1], 0)], c)
            r.poly([(a0[0], a0[1], .55), (a1[0], a1[1], .55), (a1[0], a1[1], .4), (a0[0], a0[1], .4)], mix(c, (255, 255, 255), .6), bias=.02)
    # goals
    for s in (-1, 1):
        if ("left" if s < 0 else "right") in o.get("hide", ()): continue
        x = s * HL; xb = s * (HL + 2)
        for y in (-3.66, 3.66):
            r.poly([(x, y - .06, 0), (x, y + .06, 0), (x, y + .06, 2.44), (x, y - .06, 2.44)], (250, 250, 250))
            r.poly([(x, y, 2.44), (xb, y, 1.2), (xb, y, 0), (x, y, 0)], (200, 204, 210) if not night else (120, 120, 140), bias=-.5)
        r.poly([(x, -3.72, 2.5), (x, 3.72, 2.5), (x, 3.72, 2.38), (x, -3.72, 2.38)], (250, 250, 250))
        r.poly([(x, -3.66, 2.44), (x, 3.66, 2.44), (xb, 3.66, 1.2), (xb, -3.66, 1.2)], (190, 194, 200) if not night else (110, 110, 130), bias=-.5)
        r.poly([(xb, -3.66, 1.2), (xb, 3.66, 1.2), (xb, 3.66, 0), (xb, -3.66, 0)], (176, 180, 188) if not night else (100, 100, 120), bias=-.5)


# ------------------------------------------------------------------------------------------------ the squad and its stickers
def squad(nid):
    d = json.load(open(f"{G}Nations/squads/{nid}.json", encoding="utf8"))["players"]
    return [dict(p, place=i + 1) for i, p in enumerate(d)]


def slots(form):
    L = [int(c) for c in form.split("-")]
    xs = np.linspace(-31, 22, len(L)); out = [(-46.5, 0.0, "GK")]
    for i, n in enumerate(L):
        w = 54 if n >= 5 else 46 if n == 4 else 34 if n == 3 else 20 if n == 2 else 0
        ys = [0.0] if n == 1 else list(np.linspace(-w / 2, w / 2, n))
        role = "DEF" if i == 0 else "FWD" if i == len(L) - 1 else "MID"
        for y in ys: out.append((float(xs[i]), float(y), role))
    return out


def lineup(nid, form):
    sq = squad(nid); sl = slots(form); used = set(); xi = []
    for x, y, role in sl:
        c = [p for p in sq if p["position"] == role and p["place"] not in used] or [p for p in sq if p["place"] not in used and p["position"] != "GK"]
        p = c[0]; used.add(p["place"]); xi.append((x, y, role, p))
    return xi, [p for p in sq if p["place"] not in used]


_card = {}


def card(nid, p, h, glow=False):
    key = (nid, p["place"], h, glow)
    if key in _card: return _card[key]
    nat = NAT[nid]; k = nat["kits"]["home"]; sh, tr = rgb(k["shirt"]), rgb(k["trim"])
    W0, H0 = 120, 168; c = Image.new("RGBA", (W0, H0)); d = ImageDraw.Draw(c)
    d.rectangle([0, 0, W0 - 1, H0 - 1], fill=(246, 240, 222, 255), outline=(26, 20, 14, 255))
    g = Image.new("RGBA", (W0 - 14, H0 - 44)); gd = ImageDraw.Draw(g)
    for y in range(g.size[1]): gd.line([(0, y), (g.size[0], y)], fill=mix(mix(sh, (255, 255, 255), .35), mix(sh, (0, 0, 0), .3), y / g.size[1]) + (255,))
    pr = Image.open(f"{G}Portraits/{nid}_{p['place']}.png").convert("RGBA").resize((W0 - 14, int((W0 - 14) * 1.5)), Image.LANCZOS)
    g.alpha_composite(pr.crop((0, 0, g.size[0], g.size[1]))); c.alpha_composite(g, (7, 7))
    d.rectangle([7, H0 - 37, W0 - 8, H0 - 8], fill=tr + (255,)); d.rectangle([7, H0 - 37, W0 - 8, H0 - 35], fill=(212, 162, 40, 255))
    d.rectangle([4, 4, W0 - 5, H0 - 5], outline=(212, 162, 40, 255), width=2)
    w = max(4, round(h * W0 / H0)); im = c.resize((w, h), Image.LANCZOS)
    a = np.asarray(im).copy(); a[..., 3] = np.where(a[..., 3] > 110, 255, 0); im = Image.fromarray(a)
    if glow:
        o = Image.new("RGBA", (w + 4, h + 4)); ImageDraw.Draw(o).rectangle([0, 0, w + 3, h + 3], fill=(255, 214, 60, 255)); o.alpha_composite(im, (2, 2)); im = o
    _card[key] = im; return im


def token(nid, p, d_):
    nat = NAT[nid]; tr = rgb(nat["kits"]["home"]["trim"]); sh = rgb(nat["kits"]["home"]["shirt"])
    B = 96; c = Image.new("RGBA", (B, B)); dr = ImageDraw.Draw(c)
    dr.ellipse([0, 0, B - 1, B - 1], fill=(212, 162, 40, 255)); dr.ellipse([5, 5, B - 6, B - 6], fill=sh + (255,))
    pr = Image.open(f"{G}Portraits/{nid}_{p['place']}.png").convert("RGBA").resize((B - 4, int((B - 4) * 1.5)), Image.LANCZOS).crop((0, 4, B - 4, B))
    m = Image.new("L", (B, B)); ImageDraw.Draw(m).ellipse([7, 7, B - 8, B - 8], fill=255); face = Image.new("RGBA", (B, B)); face.paste(pr, (2, 0)); face.putalpha(Image.fromarray(np.minimum(np.asarray(m), np.asarray(face)[..., 3])))
    c.alpha_composite(face); dr.arc([5, 5, B - 6, B - 6], 0, 360, fill=tr + (255,), width=3)
    im = c.resize((d_, d_), Image.LANCZOS); a = np.asarray(im).copy(); a[..., 3] = np.where(a[..., 3] > 110, 255, 0); return Image.fromarray(a)


def surname(p): return p["name"].split(". ", 1)[-1].upper()


# ------------------------------------------------------------------------------------------------ chrome on the 640x360 grid
def nine(name, w, h):
    im = Image.open(f"{G}UI/c98/px/{name}.png").convert("RGBA"); l, t, r_, b = KIT[f"{G}UI/c98/px/{name}.png"]["m"]; iw, ih = im.size
    o = Image.new("RGBA", (w, h))
    xs = [(0, l, 0, l), (l, iw - r_, l, w - r_), (iw - r_, iw, w - r_, w)]; ys = [(0, t, 0, t), (t, ih - b, t, h - b), (ih - b, ih, h - b, h)]
    for sx0, sx1, dx0, dx1 in xs:
        for sy0, sy1, dy0, dy1 in ys:
            if dx1 > dx0 and dy1 > dy0 and sx1 > sx0 and sy1 > sy0: o.paste(im.crop((sx0, sy0, sx1, sy1)).resize((dx1 - dx0, dy1 - dy0), Image.NEAREST), (dx0, dy0))
    return o


def part(name): return Image.open(f"{G}UI/c98/px/{name}.png").convert("RGBA")


GOLD = [(255, 248, 196), (255, 238, 150), (252, 222, 104), (248, 206, 72), (240, 190, 52), (232, 172, 40), (222, 156, 32), (210, 140, 28), (198, 124, 24)]


def pxtext(im, t, x, y, align="l", white=False):
    gl = [GLY.get(ch) for ch in t.upper()]; ws = [len(g[0]) if g else 6 for g in gl]; tw = sum(ws) + len(ws) - 1
    if align == "c": x -= tw // 2
    elif align == "r": x -= tw
    m = np.zeros((19, tw + 4), np.uint8); cx = 2
    for g, w_ in zip(gl, ws):
        if g:
            for j, row in enumerate(g):
                for i, ch in enumerate(row):
                    if ch == "#": m[1 + j, cx + i] = 1
        cx += w_ + 1
    o = np.zeros((19, tw + 4, 4), np.uint8); dil = np.zeros_like(m)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1): dil |= np.roll(np.roll(m, dy, 0), dx, 1)
    sh = np.roll(np.roll(dil, 1, 0), 1, 1)
    o[sh > 0] = (10, 8, 30, 255); o[dil > 0] = (44, 22, 4, 255)
    for j in range(19):
        c = (246, 246, 250) if white else GOLD[min(8, max(0, (j - 1) * 9 // 17))]
        o[j][m[j] > 0] = c + (255,)
    im.alpha_composite(Image.fromarray(o), (x - 2, y - 1))
    return tw


class Lbl:
    def __init__(s): s.l = []
    def t(s, x, y, txt, sz=20, col=(246, 240, 222), al="l", plate=None, f=None): s.l.append((x, y, txt, sz, col, al, plate, f))
    def draw(s, im):
        d = ImageDraw.Draw(im)
        for x, y, txt, sz, col, al, plate, f in s.l:
            fn = (f or FC)[sz]; b = d.textbbox((0, 0), txt, font=fn); w, h = b[2] - b[0], b[3] - b[1]
            X = x * S - (w / 2 if al == "c" else w if al == "r" else 0) - b[0]; Y = y * S - b[1]
            if plate: d.rectangle([X + b[0] - 6, Y + b[1] - 4, X + b[2] + 6, Y + b[3] + 5], fill=plate)
            d.text((X + 2, Y + 2), txt, font=fn, fill=(0, 0, 0)); d.text((X, Y), txt, font=fn, fill=col)


def header(im, L, nat, title, sub, right=""):
    k = nat["kits"]["home"]; d = ImageDraw.Draw(im)
    band = Image.new("RGBA", (W, 34), (8, 14, 42, 236)); im.alpha_composite(band, (0, 0))
    for i, c in enumerate([(30, 64, 170), (246, 246, 246), (206, 30, 44)]): d.rectangle([0, 34 + i, W, 34 + i], fill=c + (255,))
    pxtext(im, title, 12, 8)
    fl = Image.open(f"{G}Nations/flags/{nat['id']}.png").convert("RGBA").resize((30, 20), Image.LANCZOS); im.alpha_composite(fl, (W - 42, 7))
    d.rectangle([W - 43, 6, W - 12, 27], outline=(212, 162, 40, 255))
    L.t(16 + 230 / 1, 13.5, sub, 22, (190, 200, 236)); L.t(W - 50, 9, nat["name"].upper(), 26, (255, 230, 140), "r"); L.t(W - 50, 20, right, 20, (190, 200, 236), "r")


def hints(im, L, items):
    d = ImageDraw.Draw(im); d.rectangle([0, H - 18, W, H], fill=(6, 10, 32, 230))
    x = 12
    for g, t in items:
        col = {"A": (40, 170, 70), "B": (200, 40, 50), "X": (40, 90, 210), "Y": (230, 190, 30), "M": (120, 120, 140)}[g]
        d.ellipse([x, H - 15, x + 11, H - 4], fill=col + (255,), outline=(240, 240, 240, 255))
        L.t(x + 5.5, H - 13.6, "" if g == "M" else g, 18, (255, 255, 255), "c"); L.t(x + 15, H - 13.8, t, 20, (220, 226, 244)); x += 18 + len(t) * 3.1 + 10


def bars(im, L, x, y, w, p, keys=("pace", "passing", "shooting", "tackling", "control", "stamina"), cmp=None):
    d = ImageDraw.Draw(im)
    for i, k in enumerate(keys):
        v = p["stats"][k]; yy = y + i * 11
        L.t(x, yy - 1.5, k.upper(), 18, (200, 208, 236)); L.t(x + w, yy - 1.5, str(v), 18, (255, 230, 140), "r")
        d.rectangle([x + 30, yy + 1, x + w - 12, yy + 5], fill=(20, 26, 60, 255))
        d.rectangle([x + 30, yy + 1, x + 30 + int((w - 42) * v / 99), yy + 5], fill=(232, 176, 40, 255) if v >= 75 else (200, 206, 220, 255))
        if cmp:
            dv = v - cmp["stats"][k]; L.t(x + w + 4, yy - 1.5, f"{dv:+d}", 18, (120, 230, 120) if dv > 0 else (240, 110, 110) if dv < 0 else (200, 200, 200))


def player_panel(im, L, nid, p, x, y, w=150, h=196):
    im.alpha_composite(nine("win", w, h), (x, y))
    c = card(nid, p, 92); im.alpha_composite(c, (x + 10, y + 12))
    L.t(x + 82, y + 14, surname(p), 26, (255, 232, 150)); L.t(x + 82, y + 25, f"No {p['number']}  {p['position']}", 20)
    L.t(x + 82, y + 34, f"AGE {p['age']}", 20, (190, 200, 236))
    ovr = round(sum(p["stats"].values()) / len(p["stats"])); L.t(x + w - 12, y + 62, str(ovr), 40, (255, 222, 110), "r", f=None)
    L.t(x + w - 12, y + 80, "OVERALL", 18, (190, 200, 236), "r")
    bars(im, L, x + 10, y + 114, w - 20, p)


def bench(im, L, nid, subs, x, y, n=11, h=34, gap=3, vertical=False, cols=1, title="SUBSTITUTES"):
    w = round(h * 120 / 168)
    if vertical:
        rows = math.ceil(n / cols); bw, bh = cols * (w + gap) + 14, rows * (h + gap + 7) + 22
    else: bw, bh = n * (w + gap) + 14, h + 30
    im.alpha_composite(nine("win", bw, bh), (x, y)); L.t(x + 8, y + 4.5, title, 20, (255, 232, 150))
    for i, p in enumerate(subs[:n]):
        cx, cy = (x + 7 + (i % cols) * (w + gap), y + 17 + (i // cols) * (h + gap + 7)) if vertical else (x + 7 + i * (w + gap), y + 16)
        im.alpha_composite(card(nid, p, h), (cx, cy)); L.t(cx + w / 2, cy + h + .5, surname(p)[:9], 16, (230, 230, 240), "c")


def ring(r, x, y, rad, col, n=20, w=1):
    pts = [(x + rad * math.cos(2 * math.pi * k / n), y + rad * 0.999 * math.sin(2 * math.pi * k / n), 0) for k in range(n + 1)]
    for a, b in zip(pts, pts[1:]): r.gline(a, b, col, w)


def disc(r, x, y, rad, col=None, k=.6, n=16):
    r.ground([(x + rad * math.cos(2 * math.pi * i / n), y + rad * math.sin(2 * math.pi * i / n), 0) for i in range(n)], col, k)


def place(r, nid, xi, mode="stand", hgt=6.5, drag=None, sel=None, names=True, shadow=True, swap=()):
    """the eleven on the pitch; drag = index lifted off its spot (left as a dashed slot), sel = index picked (gold edge)"""
    items = []
    for i, (x, y, role, p) in enumerate(xi):
        if shadow and mode != "flat": disc(r, x + .6, y - .4, 1.3, None, .62)
        if i == drag or i in swap:
            ring(r, x, y, 2.4, (255, 214, 60)); ring(r, x, y, 2.0, (255, 214, 60)); continue
        if sel == i: ring(r, x, y, 2.4, (255, 214, 60))
        items.append((i, x, y, p))
    for i, x, y, p in items:
        if mode == "flat":
            w = hgt * 120 / 168; im = card(nid, p, 84, glow=(i == sel))
            r.quadimg(im, [(x - hgt / 2, y + w / 2, .05), (x - hgt / 2, y - w / 2, .05), (x + hgt / 2, y - w / 2, .05), (x + hgt / 2, y + w / 2, .05)][::1] if False else
                      [(x - w / 2, y + hgt / 2, .05), (x + w / 2, y + hgt / 2, .05), (x + w / 2, y - hgt / 2, .05), (x - w / 2, y - hgt / 2, .05)], bias=-.1)
            P = r.cam.pt((x, y - hgt / 2, 0))
            if names and P: r.lbl.t(P[0], P[1] + 1, surname(p), 16, (255, 255, 255), "c", (10, 14, 40))
            continue
        P = r.cam.pt((x, y, 0)); T = r.cam.pt((x, y, hgt))
        if not P or not T: continue
        hp = max(6, int(round(P[1] - T[1])))
        if mode == "token":
            im = token(nid, p, hp); r.sprite(im, P[0], P[1] + hp * .3, P[2])
        else:
            if mode == "standee":
                for (a, b) in (((x - 1.6, y - .5), (x + 1.6, y - .5)),):
                    r.poly([(x - 1.6, y - .6, .5), (x + 1.6, y - .6, .5), (x + 1.6, y - .6, 0), (x - 1.6, y - .6, 0)], (120, 80, 44))
                    r.poly([(x - 1.6, y - .6, .5), (x + 1.6, y - .6, .5), (x + 1.6, y + .6, .5), (x - 1.6, y + .6, .5)], (164, 116, 66))
                P = r.cam.pt((x, y, .5))
            r.sprite(card(nid, p, hp, glow=(i == sel)), P[0], P[1], P[2])
        if names: r.lbl.t(P[0], P[1] + 1.5, surname(p), 16 if hp < 28 else 18, (255, 255, 255), "c", (10, 14, 40))


def lifted(im, L, nid, p, x, y, h=58, tilt=-6, hand=True):
    c = card(nid, p, h, glow=True).rotate(tilt, Image.NEAREST, expand=True)
    sh = Image.new("RGBA", c.size, (0, 0, 0, 0)); sh.paste((0, 0, 0, 110), mask=c.split()[3]); im.alpha_composite(sh, (x + 6, y + 8)); im.alpha_composite(c, (x, y))
    if hand: im.alpha_composite(part("hand"), (x + c.size[0] // 2 - 4, y + c.size[1] // 2))
    L.t(x + c.size[0] / 2, y - 7, surname(p), 20, (255, 232, 150), "c", (10, 14, 40))


def finish(r, im, L, out, name, post=None):
    big = r.base.convert("RGB").resize((W * S, H * S), Image.NEAREST)
    r.lbl.draw(big); big = big.convert("RGBA"); big.alpha_composite(im.resize((W * S, H * S), Image.NEAREST)); big = big.convert("RGB"); L.draw(big)
    if post: post(big)
    big.save(f"{out}/{name}.png")
    big.resize((640, 360), Image.LANCZOS).save(f"{out}/thumb_{name}.jpg", quality=86)


SKY = {"day": ((70, 122, 206), (196, 220, 242)), "gold": ((60, 96, 170), (244, 200, 140)), "dusk": ((26, 30, 82), (226, 120, 84)), "night": ((4, 6, 16), (18, 26, 58)), "grey": ((110, 120, 134), (170, 178, 186))}


def clouds(r, seed=3):
    rnd = random.Random(seed)
    for _ in range(9):
        x, y, w = rnd.randint(0, W), rnd.randint(30, 110), rnd.randint(30, 80)
        for k in range(4):
            yy = y + k * 3; x0 = x + rnd.randint(-6, 6) + k * 2; ww = w - k * 6
            r.img[max(0, yy):yy + 3, max(0, x0):max(0, x0 + ww)] = (240, 244, 250) if k < 2 else (214, 222, 236)


def rain(im, seed=5, n=900):
    d = ImageDraw.Draw(im); rnd = random.Random(seed)
    for _ in range(n):
        x, y = rnd.randint(0, W), rnd.randint(0, H); d.line([(x, y), (x - 2, y + 5)], fill=(190, 200, 226, 150))


def bloom(r, thr=235):
    a = r.img.astype(np.float32); m = (a.min(2) > thr).astype(np.float32)
    g = np.asarray(Image.fromarray((m * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(6)), np.float32) / 255.
    r.img = np.clip(a + g[..., None] * np.array([255, 240, 190]) * 1.6, 0, 255).astype(np.uint8)


# ------------------------------------------------------------------------------------------------ the fifteen
def M(out, key, nid, cam, sky="day", **o):
    nat = NAT[nid]; form = o.get("form", nat["formation"]); xi, subs = lineup(nid, form)
    r = R3(cam, SKY[sky]); r.lbl = Lbl()
    if sky == "day" or sky == "gold": clouds(r)
    if o.get("table"):
        for y in range(H): r.img[y] = mix((36, 22, 14), (12, 8, 6), y / H)
    pitch(r, o)
    if o.get("ground_fx"): o["ground_fx"](r, xi)
    stadium(r, nat, o)
    if o.get("fx3d"): o["fx3d"](r, xi)
    place(r, nid, xi, o.get("mode", "stand"), o.get("hgt", 6.5), o.get("drag"), o.get("sel"), o.get("names", True), swap=o.get("swap", ()))
    if sky == "night" or o.get("lights"): bloom(r)
    r.base = r.pil(); im = Image.new("RGBA", (W, H)); L = Lbl()
    if o.get("rain"): rain(r.base)
    header(im, L, nat, o.get("title", "TEAM MANAGEMENT"), o.get("sub", "PICK UP A STICKER, DROP IT ON A POSITION"), f"{form}   OVERALL {round(sum(sum(p['stats'].values()) / 12 for *_, p in xi) / 11)}")
    o["ui"](im, L, nid, xi, subs, r)
    finish(r, im, L, out, key)
    return dict(key=key, nation=nat["name"], form=form)


def main(out):
    os.makedirs(out, exist_ok=True); res = []
    H_ = lambda *t: [("A", "PICK UP / DROP"), ("X", "SWAP"), ("Y", "FORMATION"), ("B", "BACK"), ("M", "MOUSE: DRAG")] if not t else list(t)

    # 1 broadcast: the TV camera on the main stand, bench along the bottom, the man picked up on the right
    def ui1(im, L, nid, xi, subs, r):
        player_panel(im, L, nid, xi[6][3], 482, 44); bench(im, L, nid, subs, 8, 274, 11, 36)
        lifted(im, L, nid, xi[6][3], 250, 150); hints(im, L, H_())
    res.append(M(out, "01_broadcast", "france", Cam((0, -92, 40), (0, 6, 0), 66, cx=W * .38, cy=H * .44), hide=("near",), drag=6, ui=ui1, upper=("far", "left", "right"), sub="DRAG A STICKER ONTO A POSITION"))

    # 2 behind the goal: the side seen from the keeper's end, subs in a column on the left
    def ui2(im, L, nid, xi, subs, r):
        bench(im, L, nid, subs, 6, 44, 10, 34, vertical=True, cols=2); player_panel(im, L, nid, xi[9][3], 484, 44); hints(im, L, H_())
    res.append(M(out, "02_behind_goal", "brazil", Cam((-96, 0, 28), (6, 0, 0), 60, cx=W * .52, cy=H * .40), sky="gold", hide=("left",), sel=9, ui=ui2, hgt=7.5,
                 shade=lambda x, y: y < -18 + x * .06))

    # 3 diorama: the whole ground as a model on the manager's table, stickers laid flat
    def ui3(im, L, nid, xi, subs, r):
        bench(im, L, nid, subs, 452, 46, 10, 34, vertical=True, cols=4, title="THE BENCH"); lifted(im, L, nid, subs[2], 300, 74, 50, 8); hints(im, L, H_())
    res.append(M(out, "03_table_model", "netherlands", Cam((-200, -205, 175), (-8, 4, -6), 31, cx=W * .38, cy=H * .52), sky="night", table=True, mode="flat", hgt=8, ui=ui3,
                 towers_all=True, sub="THE GROUND AS A MODEL ON YOUR TABLE", mow="checks"))

    # 4 floodlights: night, the picked position in a spotlight
    def g4(r, xi): [disc(r, x, y, 2.6, (40, 40, 20), 1.0) for i, (x, y, *_) in enumerate(xi) if i == 8]
    def ui4(im, L, nid, xi, subs, r):
        player_panel(im, L, nid, xi[8][3], 482, 44); bench(im, L, nid, subs, 8, 274, 11, 36); hints(im, L, H_())
    res.append(M(out, "04_floodlights", "argentina", Cam((0, -84, 54), (0, 8, 0), 62, cx=W * .38, cy=H * .46), sky="night", night=True, hide=("near",), sel=8, ui=ui4, ground_fx=g4,
                 grass=((40, 92, 44), (34, 80, 38)), runoff=(22, 50, 26), sub="UNDER THE LIGHTS: PICK YOUR ELEVEN"))

    # 5 low and wide: a 16-bit horizon, links between team-mates in the nation's colours
    def g5(r, xi):
        for a, b in ((1, 6), (2, 6), (3, 7), (4, 7), (5, 8), (6, 9), (7, 9), (8, 10), (6, 7), (7, 8), (9, 10)):
            if a < len(xi) and b < len(xi): r.gline((xi[a][0], xi[a][1], 0), (xi[b][0], xi[b][1], 0), (255, 214, 60) if (a + b) % 3 else (120, 230, 120))
    def ui5(im, L, nid, xi, subs, r):
        bench(im, L, nid, subs, 8, 274, 11, 36, title="SUBSTITUTES  -  GREEN LINK = THEY KNOW EACH OTHER'S GAME"); hints(im, L, H_())
    res.append(M(out, "05_low_horizon", "japan", Cam((0, -50, 14), (0, 2, 0), 70, cy=H * .40), hide=("near",), ui=ui5, ground_fx=g5, hgt=5.5, sub="LINKS BETWEEN TEAM-MATES"))

    # 6 album split: the pitch on the left, the album page with the squad's other stickers on the right
    def ui6(im, L, nid, xi, subs, r):
        x0 = 404; im.alpha_composite(nine("paper", 228, 236), (x0, 44)); d = ImageDraw.Draw(im)
        L.t(x0 + 114, 48, "YOUR ALBUM PAGE", 24, (30, 34, 70), "c")
        for i in range(12):
            cx, cy = x0 + 12 + (i % 4) * 53, 64 + (i // 4) * 70; w, h = 40, 56
            for k in range(0, w, 4): d.line([(cx + k, cy), (cx + k + 1, cy)], fill=(120, 110, 90, 255)); d.line([(cx + k, cy + h), (cx + k + 1, cy + h)], fill=(120, 110, 90, 255))
            for k in range(0, h, 4): d.line([(cx, cy + k), (cx, cy + k + 1)], fill=(120, 110, 90, 255)); d.line([(cx + w, cy + k), (cx + w, cy + k + 1)], fill=(120, 110, 90, 255))
            if i < len(subs) and i != 4: im.alpha_composite(card(nid, subs[i], 56), (cx, cy)); L.t(cx + 20, cy + 57, surname(subs[i])[:10], 16, (30, 34, 70), "c")
        lifted(im, L, nid, subs[4], 330, 120, 56, -8); hints(im, L, H_())
    res.append(M(out, "06_album_split", "italy", Cam((0, -72, 62), (0, 0, 0), 60, cx=W * .31, cy=H * .5), hide=("near",), ui=ui6, sub="FROM THE ALBUM TO THE PITCH"))

    # 7 standees: cardboard stickers on little wooden stands, low evening sun, long shadows
    def g7(r, xi):
        for x, y, *_ in xi: r.ground([(x - 1.4, y, 0), (x + 1.4, y, 0), (x + 1.4 + 9, y + 7, 0), (x - 1.4 + 9, y + 7, 0)], None, .6)
    def ui7(im, L, nid, xi, subs, r):
        player_panel(im, L, nid, xi[3][3], 482, 44); bench(im, L, nid, subs, 8, 274, 11, 36); hints(im, L, H_())
    res.append(M(out, "07_standees", "germany", Cam((-78, -66, 24), (2, 6, 0), 54, cx=W * .38, cy=H * .44), sky="dusk", mode="standee", hgt=7, sel=3, ui=ui7, ground_fx=g7, shadow=False,
                 hide=("near", "left"), grass=((70, 124, 50), (60, 110, 44)), sub="CARDBOARD ON THE GRASS AT SUNSET"))

    # 8 tifo: the far stand holds up a chequered mosaic; formation tabs across the top
    def ui8(im, L, nid, xi, subs, r):
        for i, f in enumerate(("4-4-2", "4-3-3", "3-5-2", "5-3-2", "4-5-1")):
            t = nine("btn_sel" if f == "5-3-2" else "btn", 54, 16); im.alpha_composite(t, (14 + i * 58, 42)); L.t(14 + i * 58 + 27, 44.5, f, 22, (255, 232, 150) if f == "5-3-2" else (220, 226, 244), "c")
        bench(im, L, nid, subs, 532, 42, 10, 30, vertical=True, cols=3); hints(im, L, H_())
    res.append(M(out, "08_tifo", "croatia", Cam((0, -80, 28), (-6, 10, 4), 62, cx=W * .42, cy=H * .52), hide=("near",), tifo="checks", ui=ui8, sub="THE FANS HOLD UP THE CHECKS"))

    # 9 tokens: almost straight down, round tokens with faces, zones shaded, runs drawn in
    def g9(r, xi):
        for x0, x1, c in ((-HL, -20, (60, 90, 200)), (-20, 12, (240, 240, 240)), (12, HL, (210, 40, 50))): r.ground([(x0, -HW, 0), (x1, -HW, 0), (x1, HW, 0), (x0, HW, 0)], tuple(int(v * .14) for v in c), .86)
        for x, y, role, p in xi:
            if role == "FWD": r.gline((x, y, 0), (x + 12, y * .6, 0), (255, 214, 60))
            if role == "MID" and abs(y) > 15: r.gline((x, y, 0), (x + 14, y * 1.1, 0), (255, 214, 60))
    def ui9(im, L, nid, xi, subs, r):
        player_panel(im, L, nid, xi[10][3], 482, 44); bench(im, L, nid, subs, 8, 274, 11, 36); hints(im, L, H_())
    res.append(M(out, "09_tokens", "england", Cam((0, -58, 118), (0, 2, 0), 60, cx=W * .38, cy=H * .47), mode="token", hgt=10, sel=10, ui=ui9, ground_fx=g9, names=True,
                 sub="ZONES AND RUNS FROM ABOVE", grass=((62, 132, 58), (54, 120, 50))))

    # 10 carousel: the substitutes stand on a curve in the foreground; the pitch behind
    def f10(r, xi):
        _, subs = lineup("nigeria", NAT["nigeria"]["formation"])
        for i, p in enumerate(subs[:9]):
            a = math.radians(-50 + i * 12.5); x, y = 34 * math.sin(a), -52 + 8 * (1 - math.cos(a)) * 3
            P = r.cam.pt((x, y, 0)); T = r.cam.pt((x, y, 5))
            if P and T:
                hp = int(P[1] - T[1]); r.sprite(card("nigeria", p, hp, glow=(i == 4)), P[0], P[1], P[2]); r.lbl.t(P[0], P[1] + 1, surname(p), 18, (255, 255, 255), "c", (10, 14, 40))
    def ui10(im, L, nid, xi, subs, r): hints(im, L, [("A", "BRING ON"), ("M", "SPIN THE BENCH"), ("X", "SWAP"), ("B", "BACK")])
    res.append(M(out, "10_bench_carousel", "nigeria", Cam((0, -98, 26), (0, 4, 0), 58, cy=H * .42), hide=("near",), fx3d=f10, ui=ui10, sel=9, sub="SPIN THE BENCH, BRING A MAN ON"))

    # 11 close up: the camera down by the back line, the whole side on a radar in the corner
    def ui11(im, L, nid, xi, subs, r):
        x0, y0 = 506, 44; im.alpha_composite(nine("win", 126, 92), (x0, y0)); d = ImageDraw.Draw(im)
        d.rectangle([x0 + 8, y0 + 8, x0 + 117, y0 + 82], fill=(40, 100, 44, 255), outline=(236, 240, 226, 255)); d.line([(x0 + 62, y0 + 8), (x0 + 62, y0 + 82)], fill=(236, 240, 226, 255))
        for i, (x, y, *_) in enumerate(xi): px, py = x0 + 62 + x * 1.03, y0 + 45 - y * 1.06; d.rectangle([px - 2, py - 2, px + 2, py + 2], fill=(255, 214, 60, 255) if i == 4 else (230, 40, 50, 255))
        d.rectangle([x0 + 8, y0 + 8, x0 + 62, y0 + 82], outline=(255, 214, 60, 255))
        player_panel(im, L, nid, xi[4][3], 482, 142, 150, 140) if False else None
        bench(im, L, nid, subs, 8, 274, 11, 36); hints(im, L, [("A", "PICK UP / DROP"), ("M", "RIGHT STICK: MOVE THE CAMERA"), ("X", "SWAP"), ("B", "BACK")])
    res.append(M(out, "11_close_up", "spain", Cam((-22, -74, 34), (-16, 2, 0), 50, cy=H * .42), hide=("near",), sel=4, ui=ui11, hgt=5.5, sub="THE CAMERA FOLLOWS YOUR HAND"))

    # 12 swap: two stickers lifted, an arrow between them, what changes
    def ui12(im, L, nid, xi, subs, r):
        a, b = xi[6][3], subs[3]
        lifted(im, L, nid, a, 170, 120, 54, -7, hand=False); lifted(im, L, nid, b, 300, 132, 54, 6)
        d = ImageDraw.Draw(im); d.arc([210, 100, 330, 150], 200, 340, fill=(255, 214, 60, 255), width=3)
        x0 = 456; im.alpha_composite(nine("win", 176, 150), (x0, 44)); L.t(x0 + 88, 49, f"{surname(b)} FOR {surname(a)}", 22, (255, 232, 150), "c")
        bars(im, L, x0 + 10, 66, 140, b, cmp=a); bench(im, L, nid, subs, 8, 274, 11, 36); hints(im, L, [("A", "MAKE THE SWAP"), ("B", "PUT THEM BACK")])
    res.append(M(out, "12_swap", "mexico", Cam((0, -86, 46), (0, 4, 0), 62, cx=W * .36, cy=H * .46), hide=("near",), swap=(6,), ui=ui12, sky="grey", sub="SWAP TWO MEN AND SEE WHAT CHANGES"))

    # 13 tunnel: standing at the mouth of the tunnel, line-up list on the left
    def ui13(im, L, nid, xi, subs, r):
        im.alpha_composite(nine("win", 150, 236), (6, 44)); L.t(14, 49, "STARTING ELEVEN", 22, (255, 232, 150))
        for i, (x, y, role, p) in enumerate(xi):
            yy = 62 + int(i * 19.5); im.alpha_composite(nine("row_sel" if i == 7 else "row", 134, 17), (14, yy)); L.t(20, yy + 3, str(p["number"]), 20, (255, 222, 110)); L.t(32, yy + 3, surname(p), 20); L.t(142, yy + 3, role, 18, (190, 200, 236), "r")
        hints(im, L, [("A", "PICK UP / DROP"), ("M", "DRAG FROM THE LIST OR THE PITCH"), ("B", "BACK")])
    res.append(M(out, "13_tunnel", "usa", Cam((-64, -42, 3.6), (0, 4, 1), 60, cx=W * .62, cy=H * .46), hide=("near", "left"), sel=7, ui=ui13, hgt=4.5, sub="FROM THE MOUTH OF THE TUNNEL"))

    # 14 rain at night: wet sheen, the lights in the puddles
    def g14(r, xi):
        rnd = random.Random(2)
        for _ in range(160):
            x, y = rnd.uniform(-HL, HL), rnd.uniform(-HW, HW); r.ground([(x, y, 0), (x + rnd.uniform(2, 6), y, 0), (x + rnd.uniform(2, 6), y + .5, 0), (x, y + .5, 0)], (30, 40, 50), 1.0)
    def ui14(im, L, nid, xi, subs, r):
        player_panel(im, L, nid, xi[5][3], 482, 44); bench(im, L, nid, subs, 8, 274, 11, 36); hints(im, L, H_())
    res.append(M(out, "14_rain_night", "denmark", Cam((46, -84, 42), (-4, 4, 0), 60, cx=W * .38, cy=H * .46), sky="night", night=True, rain=True, hide=("near",), sel=5, ui=ui14, ground_fx=g14,
                 grass=((36, 84, 46), (30, 74, 40)), runoff=(20, 44, 26), sub="A WET NIGHT: PICK YOUR ELEVEN"))

    # 15 big screen: the ground's screen shows the man you picked up
    def f15(r, xi):
        p = xi[2][3]; c = card("chile", p, 168)
        x = HL + 9 + 26; r.poly([(x + .5, -15, 14), (x + .5, 15, 14), (x + .5, 15, 36), (x + .5, -15, 36)], (20, 20, 26), bias=-1)
        fr = Image.new("RGBA", (300, 220), (6, 10, 30, 255)); fr.alpha_composite(c.resize((120, 168)), (16, 26)); dd = ImageDraw.Draw(fr)
        fr2 = fr.copy(); r.quadimg(fr2, [(x, 14, 35), (x, -14, 35), (x, -14, 15), (x, 14, 15)], bias=0)
        T = r.cam.pt((x, 0, 35))
        if T: r.lbl.t(T[0] + 6, T[1] + 9, surname(p), 24, (255, 232, 150), "l"); r.lbl.t(T[0] + 6, T[1] + 18, f"No {p['number']}  {p['position']}", 20, (220, 226, 244), "l")
    def ui15(im, L, nid, xi, subs, r):
        bench(im, L, nid, subs, 8, 274, 11, 36); lifted(im, L, nid, xi[2][3], 200, 150, 50, -5); hints(im, L, H_())
    res.append(M(out, "15_big_screen", "chile", Cam((-34, -84, 30), (40, 4, 14), 66, cx=W * .46, cy=H * .44), hide=("near",), drag=2, ui=ui15, fx3d=f15, sub="THE GROUND'S SCREEN SHOWS YOUR MAN"))
    json.dump(res, open(f"{out}/mockups.json", "w"), indent=1)
    print(len(res), "mock-ups in", out)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "mockups")
