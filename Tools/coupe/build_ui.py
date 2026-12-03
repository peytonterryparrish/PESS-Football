"""COUPE 98 menu art, all drawn here (nothing traced, no official marks).

  python -I Tools/coupe/build_ui.py      -> GameData/UI/coupe/*.png + kit.json, GameData/UI/font_{disp,cond,mini}.*

The look: late-nineties French print. Blue, white and red; the hexagon (France's own nickname and the shape on a
football), the tricolour cockade, halftone dots and sticker-album paper. Fonts are baked from Roboto (Apache 2.0)."""
import json, math, os, random
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "GameData", "UI", "coupe"); UI = os.path.join(ROOT, "GameData", "UI")
FONTS = "D:/Epic Games/UE_5.8/Engine/Content/Slate/Fonts/"
BLEU, MID, SKY = (12, 34, 120), (24, 70, 200), (96, 150, 245)
BLANC, PAPER = (250, 250, 252), (244, 238, 222)
ROUGE, DARKR, INK = (220, 32, 46), (150, 14, 30), (8, 14, 44)
KIT = {}


def save(im, n): im.save(os.path.join(OUT, n + ".png"), optimize=True)
def rgba(c, a=255): return tuple(c) + (a,)


def hexagon(cx, cy, r, rot=0): return [(cx + r * math.cos(math.radians(60 * i + rot)), cy + r * math.sin(math.radians(60 * i + rot))) for i in range(6)]


def hexnet(size, r, col, w, seed=None, fill=None):
    im = Image.new("RGBA", size, (0, 0, 0, 0)); d = ImageDraw.Draw(im); rng = random.Random(seed or 1)
    dx, dy = r * 1.5, r * math.sqrt(3)
    for i in range(-1, int(size[0] / dx) + 2):
        for j in range(-1, int(size[1] / dy) + 2):
            x, y = i * dx, j * dy + (dy / 2 if i % 2 else 0); h = hexagon(x, y, r * .96)
            if fill and rng.random() < .16: d.polygon(h, fill=fill)
            d.line(h + [h[0]], fill=col, width=w)
    return im


BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]], np.float32) / 16 - .5


def dither(im, levels=10):
    a = np.asarray(im.convert("RGB")).astype(np.float32); h, w = a.shape[:2]
    t = np.tile(BAYER, (h // 4 + 1, w // 4 + 1))[:h, :w, None] * 255 / levels
    return Image.fromarray(np.clip(np.round((a + t) * levels / 255) * 255 / levels, 0, 255).astype(np.uint8))


def background():
    W, H, S = 960, 540, 2
    yy, xx = np.mgrid[0:H * S, 0:W * S].astype(np.float32); k = np.clip((xx / (W * S) * .7 + yy / (H * S) * .5), 0, 1)[..., None]
    im = Image.fromarray((np.array((30, 84, 222)) * (1 - k) + np.array((8, 22, 92)) * k).astype(np.uint8)).convert("RGBA")
    im.alpha_composite(hexnet(im.size, 74, (255, 255, 255, 26), 3, 4, (255, 255, 255, 12)))
    # the tricolour sweeps across like a scarf thrown in the air: a blue-white-red ribbon with a fold of shade
    rib = Image.new("RGBA", im.size, (0, 0, 0, 0)); d = ImageDraw.Draw(rib)
    def curve(t, o):
        x = t * W * S * 1.1 - 60; y = H * S * (.99 - .50 * t ** 1.5) + 74 * math.sin(t * 5.2 + .6) + o; return x, y
    n = 160
    for o0, o1, c in ((-96, -32, (60, 120, 250)), (-32, 34, BLANC), (34, 108, ROUGE)):
        for i in range(n):
            t0, t1 = i / n, (i + 1.6) / n; sh = .80 + .20 * math.sin(t0 * 12 + .9)
            d.polygon([curve(t0, o0 * (.7 + t0 * .9)), curve(t1, o0 * (.7 + t1 * .9)), curve(t1, o1 * (.7 + t1 * .9)), curve(t0, o1 * (.7 + t0 * .9))], fill=tuple(int(v * sh) for v in c) + (255,))
    shd = Image.new("RGBA", im.size, (4, 10, 50, 0)); shd.putalpha(rib.getchannel("A").filter(ImageFilter.GaussianBlur(14)).point(lambda v: int(v * .5)))
    im.alpha_composite(shd, (0, 18)); im.alpha_composite(rib)
    # halftone print dots growing toward the corner
    ht = Image.new("RGBA", im.size, (0, 0, 0, 0)); d = ImageDraw.Draw(ht)
    for j in range(0, H * S, 22):
        for i in range(0, W * S, 22):
            x = i + (11 if (j // 22) % 2 else 0); r = 9 * max(0, 1 - math.hypot((x - W * S) / 900, j / 620))
            if r > 1: d.ellipse([x - r, j - r, x + r, j + r], fill=(255, 255, 255, 42))
    im.alpha_composite(ht)
    dither(im.resize((W, H), Image.LANCZOS), 14).save(os.path.join(OUT, "bg.png"), optimize=True)
    # album paper
    a = Image.new("RGB", (W * S, H * S), PAPER).convert("RGBA"); a.alpha_composite(hexnet(a.size, 120, (30, 70, 180, 26), 4, 7, (30, 70, 180, 10)))
    d = ImageDraw.Draw(a)
    for i, c in enumerate((MID, BLANC, ROUGE)): d.rectangle([i * 12, 0, i * 12 + 11, H * S], fill=rgba(c))
    for i, c in enumerate((ROUGE, BLANC, MID)): d.rectangle([W * S - 12 * (i + 1), 0, W * S - 12 * i - 1, H * S], fill=rgba(c))
    npn = np.random.default_rng(3).normal(0, 3, (H * S, W * S, 1)); arr = np.asarray(a.convert("RGB")).astype(np.float32) + npn
    Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8)).resize((W, H), Image.LANCZOS).save(os.path.join(OUT, "bg_album.png"), optimize=True)


def skyline():
    W, H, S = 1920, 300, 2; im = Image.new("RGBA", (W * S, H * S), (0, 0, 0, 0)); d = ImageDraw.Draw(im); c = (6, 14, 62, 255); rng = random.Random(98)
    x = 0
    while x < W:            # mansard roofs and chimneys
        w = rng.randint(60, 130); h = rng.randint(56, 96); y = H - h
        d.polygon([((x) * S, y * S), ((x + 9) * S, (y - 22) * S), ((x + w - 9) * S, (y - 22) * S), ((x + w) * S, y * S), ((x + w) * S, H * S), (x * S, H * S)], fill=c)
        for k in range(rng.randint(1, 3)):
            q = x + rng.randint(12, max(13, w - 20)); d.rectangle([q * S, (y - 34) * S, (q + 7) * S, (y - 18) * S], fill=c)
        for wx in range(x + 12, x + w - 12, 18):
            for wy in range(y + 12, H - 8, 22):
                if rng.random() < .4: d.rectangle([wx * S, wy * S, (wx + 6) * S, (wy + 10) * S], fill=(255, 214, 110, 210))
        x += w
    tx = 1500                # the iron tower
    def tw(y): return 3 + 66 * (max(0, y - 8) / 292) ** 2.3
    for sg in (-1, 1):
        o = [(tx + sg * tw(y), y) for y in range(8, 301, 6)]; i = [(tx + sg * max(0, tw(y) - 5 - 17 * (y / 300) ** 1.4), y) for y in range(300, 7, -6)]
        d.polygon([(a * S, b * S) for a, b in o + i], fill=c)
    for y in range(20, 290, 13):
        w = tw(y); w2 = tw(y + 13); d.line([((tx - w) * S, y * S), ((tx + w2) * S, (y + 13) * S)], fill=c, width=3) if y < 190 else None; d.line([((tx + w) * S, y * S), ((tx - w2) * S, (y + 13) * S)], fill=c, width=3) if y < 190 else None
    d.rectangle([(tx - 1.5) * S, 0, (tx + 1.5) * S, 30 * S], fill=c)
    for y, w, h in ((118, 20, 8), (204, 42, 10)): d.rectangle([(tx - w) * S, y * S, (tx + w) * S, (y + h) * S], fill=c)
    d.arc([(tx - 44) * S, 214 * S, (tx + 44) * S, 330 * S], 180, 360, fill=c, width=6 * S)
    save(im.resize((W, H), Image.LANCZOS), "skyline")


def cockade():
    S = 4; im = Image.new("RGBA", (256 * S, 256 * S), (0, 0, 0, 0)); d = ImageDraw.Draw(im); c = 128 * S
    for rad, col, n in ((122, ROUGE, 44), (84, BLANC, 36), (46, MID, 26)):     # pleated ribbon rings
        for i in range(n):
            a0, a1 = 360 * i / n, 360 * (i + 1) / n; k = 1.0 if i % 2 else .82; r = rad * (1 if i % 2 else .965)
            d.pieslice([c - r * S, c - r * S, c + r * S, c + r * S], a0, a1 + .4, fill=tuple(int(v * k) for v in col) + (255,))
    d.ellipse([c - 15 * S, c - 15 * S, c + 15 * S, c + 15 * S], fill=rgba(BLEU)); d.polygon(hexagon(c, c, 10 * S), fill=rgba(BLANC))
    save(im.resize((256, 256), Image.LANCZOS), "cocarde")
    r = Image.new("RGBA", (1024, 1024), (0, 0, 0, 0)); d = ImageDraw.Draw(r)
    for i in range(24): d.polygon([(512, 512), (512 + 720 * math.cos(math.radians(i * 15 - 3.6)), 512 + 720 * math.sin(math.radians(i * 15 - 3.6))), (512 + 720 * math.cos(math.radians(i * 15 + 3.6)), 512 + 720 * math.sin(math.radians(i * 15 + 3.6)))], fill=(255, 255, 255, 255))
    yy, xx = np.mgrid[0:1024, 0:1024]; f = np.clip(1 - np.hypot(xx - 512, yy - 512) / 512, 0, 1); a = np.array(r); a[..., 3] = (a[..., 3] * f ** .8).astype(np.uint8)
    save(Image.fromarray(a, "RGBA").resize((512, 512), Image.LANCZOS), "rays")
    s = Image.new("RGBA", (64 * 4, 64 * 4), (0, 0, 0, 0)); d = ImageDraw.Draw(s); q = 128
    for rot, L, w in ((0, 124, 13), (45, 58, 11)):
        for i in range(4):
            a = math.radians(rot + 90 * i); b = a + math.pi / 2; d.polygon([(q + L * math.cos(a), q + L * math.sin(a)), (q + w * math.cos(b), q + w * math.sin(b)), (q - w * math.cos(b), q - w * math.sin(b))], fill=(255, 255, 255, 255))
    save(s.resize((64, 64), Image.LANCZOS), "spark")
    h = Image.new("RGBA", (512, 512), (0, 0, 0, 0)); ImageDraw.Draw(h).polygon(hexagon(256, 256, 250, 30), fill=(255, 255, 255, 255)); save(h.resize((128, 128), Image.LANCZOS), "hex")


def panels():
    """9-slice boxes: flat print colour, a fine tricolour top edge, a soft drop shadow"""
    def box(n, fill, edge, top=False, rad=14, grad=None, shadow=70):
        S = 4; W = 128; m = 10; im = Image.new("RGBA", (W * S, W * S), (0, 0, 0, 0)); sh = Image.new("L", im.size, 0)
        ImageDraw.Draw(sh).rounded_rectangle([m * S, (m + 4) * S, (W - m) * S, (W - m + 4) * S], rad * S, fill=shadow)
        im.putalpha(sh.filter(ImageFilter.GaussianBlur(4 * S))); im2 = Image.new("RGBA", im.size, (0, 0, 0, 0)); d = ImageDraw.Draw(im2)
        d.rounded_rectangle([m * S, m * S, (W - m) * S - 1, (W - m) * S - 1], rad * S, fill=edge)
        e = 3; inner = Image.new("L", im.size, 0); ImageDraw.Draw(inner).rounded_rectangle([(m + e) * S, (m + e) * S, (W - m - e) * S - 1, (W - m - e) * S - 1], (rad - e) * S, fill=255)
        body = Image.new("RGBA", im.size, fill); bd = ImageDraw.Draw(body)
        if grad:
            for y in range(W * S):
                k = y / (W * S); bd.line([(0, y), (W * S, y)], fill=tuple(int(a * (1 - k) + b * k) for a, b in zip(grad[0], grad[1])) + (fill[3],))
        if top:
            for i, c in enumerate((MID, BLANC, ROUGE)): bd.rectangle([0, (m + e + i * 3) * S, W * S, (m + e + i * 3 + 3) * S], fill=rgba(c))
        im2.paste(body, (0, 0), inner); im.alpha_composite(im2); save(im.resize((W, W), Image.LANCZOS), n); KIT[f"GameData/UI/coupe/{n}.png"] = {"m": [34, 34, 34, 34]}
    box("pan_navy", (10, 24, 88, 236), (255, 255, 255, 235), True)
    box("pan_paper", (250, 247, 238, 250), (16, 40, 130, 255), True)
    box("pan_plain", (10, 24, 88, 210), (120, 160, 245, 200))
    box("btn", (255, 255, 255, 244), (16, 40, 130, 255), rad=10, grad=((255, 255, 255), (222, 230, 248)))
    box("btn_sel", (220, 32, 46, 255), (255, 255, 255, 255), rad=10, grad=((240, 56, 64), (176, 14, 34)), shadow=120)
    box("btn_blue", (24, 70, 200, 255), (255, 255, 255, 255), rad=10, grad=((52, 104, 236), (14, 44, 150)))
    box("sel", (0, 0, 0, 0), (255, 214, 60, 255), rad=10, shadow=0)
    # "sel" is only a ring
    p = os.path.join(OUT, "sel.png"); a = np.array(Image.open(p)); a[14:-14, 14:-14, 3] = 0; Image.fromarray(a).save(p)
    b = Image.new("RGB", (1920 // 2, 52), BLEU).convert("RGBA"); b.alpha_composite(hexnet(b.size, 20, (255, 255, 255, 22), 1, 2)); save(b, "strip")


TIERS = [("blanc", (238, 240, 246), (196, 202, 216)), ("bronze", (214, 140, 82), (122, 66, 30)), ("argent", (214, 222, 232), (120, 132, 150)), ("or", (255, 214, 84), (186, 124, 14)),
         ("platine", (206, 240, 240), (88, 150, 164)), ("saphir", (74, 136, 255), (14, 40, 160)), ("rubis", (255, 74, 92), (140, 6, 34)), ("legende", (255, 255, 255), (255, 255, 255))]
SW, SH = 300, 400


def rmask(size, box, rad, S=3):
    m = Image.new("L", (size[0] * S, size[1] * S), 0); ImageDraw.Draw(m).rounded_rectangle([v * S for v in box], rad * S, fill=255); return m.resize(size, Image.LANCZOS)


def stickers():
    nat = json.load(open(os.path.join(ROOT, "GameData", "Nations", "nations.json"), encoding="utf-8"))["items"]
    h2 = lambda h: np.array([int(h[i:i + 2], 16) for i in (1, 3, 5)], np.float32)
    inner = rmask((SW, SH), [12, 12, SW - 13, SH - 13], 14)
    for n in nat:
        k = n["kits"]["home"]; a, b = h2(k["shirt"]), h2(k["trim"])
        if a.min() > 220: a, b = b, a
        yy, xx = np.mgrid[0:SH, 0:SW].astype(np.float32); t = np.clip(yy / SH, 0, 1)[..., None]
        im = Image.fromarray(np.clip(a * (1.12 - .55 * t) + 18 * (1 - t), 0, 255).astype(np.uint8)).convert("RGBA")
        im.alpha_composite(hexnet((SW, SH), 34, (255, 255, 255, 46), 2, 3, (255, 255, 255, 30)))
        ov = Image.new("RGBA", im.size, (0, 0, 0, 0)); d = ImageDraw.Draw(ov); bc = tuple(int(v) for v in b)
        d.polygon([(0, 250), (SW, 120), (SW, 168), (0, 298)], fill=bc + (150,)); d.polygon([(0, 304), (SW, 174), (SW, 184), (0, 314)], fill=(255, 255, 255, 130)); im.alpha_composite(ov)
        o = Image.new("RGBA", (SW, SH), (0, 0, 0, 0)); o.paste(im, (0, 0), inner); save(o, "back_" + n["id"])
    for i, (tn, hi, lo) in enumerate(TIERS):
        S = 2; im = Image.new("RGBA", (SW, SH), (0, 0, 0, 0)); outer = rmask((SW, SH), [1, 1, SW - 2, SH - 2], 20); hole = rmask((SW, SH), [17, 17, SW - 18, SH - 18], 11)
        yy, xx = np.mgrid[0:SH, 0:SW].astype(np.float32)
        u = (xx / SW * .55 + yy / SH) / 1.55
        if i == 7:
            h = (u * 1.6) % 1.0; r = np.stack([np.clip(np.abs((h * 6 + o) % 6 - 3) - 1, 0, 1) for o in (0, 4, 2)], -1); col = 255 * (.42 + .58 * r)
        else:
            k = (.5 + .5 * np.cos(u * 11))[..., None] if i else np.full(u.shape + (1,), .9)
            col = np.array(hi) * k + np.array(lo) * (1 - k)
        ring = np.clip(np.asarray(outer).astype(np.float32) - np.asarray(hole), 0, 255)
        arr = np.dstack([np.clip(col, 0, 255), ring]).astype(np.uint8); im = Image.fromarray(arr, "RGBA")
        w = rmask((SW, SH), [1, 1, SW - 2, SH - 2], 20); wi = rmask((SW, SH), [5, 5, SW - 6, SH - 6], 17)      # the white die-cut paper edge
        e = np.clip(np.asarray(w).astype(np.int32) - np.asarray(wi), 0, 255).astype(np.uint8); im.paste(Image.new("RGBA", (SW, SH), (255, 255, 255, 255)), (0, 0), Image.fromarray(e))
        d = ImageDraw.Draw(im)
        d.rectangle([17, 318, SW - 18, 372], fill=(250, 250, 252, 255)); d.rectangle([17, 372, SW - 18, SH - 19], fill=tuple(int(v) for v in (lo if i else MID)) + (255,) if i != 7 else (24, 20, 60, 255))
        for j, c in enumerate((MID, BLANC, ROUGE)): d.rectangle([17 + j * 89, 313, 17 + (j + 1) * 89, 317], fill=rgba(c))
        # re-round the bottom corners cut square by the name plate
        A = np.array(im); A[..., 3] = np.minimum(A[..., 3], np.asarray(outer)); im = Image.fromarray(A, "RGBA"); save(im, f"frame_{i}")
    m = rmask((SW, SH), [2, 2, SW - 3, SH - 3], 20); mi = rmask((SW, SH), [6, 6, SW - 7, SH - 7], 17)
    e = Image.new("RGBA", (SW, SH), (0, 0, 0, 0)); e.paste(Image.new("RGBA", (SW, SH), (30, 60, 160, 26)), (0, 0), m); r = np.clip(np.asarray(m).astype(int) - np.asarray(mi), 0, 255).astype(np.uint8)
    yy, xx = np.mgrid[0:SH, 0:SW]; r = np.where(((xx + yy) // 14) % 2 == 0, r, 0).astype(np.uint8); e.paste(Image.new("RGBA", (SW, SH), (30, 60, 160, 170)), (0, 0), Image.fromarray(r))
    ImageDraw.Draw(e).line(hexagon(150, 170, 84, 30) + [hexagon(150, 170, 84, 30)[0]], fill=(30, 60, 160, 90), width=5); save(e, "slot")
    bk = Image.new("RGBA", (SW, SH), (0, 0, 0, 0)); body = Image.new("RGB", (SW, SH), BLEU).convert("RGBA"); body.alpha_composite(hexnet((SW, SH), 30, (255, 255, 255, 40), 2, 5, (255, 255, 255, 22)))
    d = ImageDraw.Draw(body); d.polygon([(0, 70), (SW, 0), (SW, 40), (0, 110)], fill=rgba(BLANC)); d.polygon([(0, 110), (SW, 40), (SW, 90), (0, 160)], fill=rgba(ROUGE))
    co = Image.open(os.path.join(OUT, "cocarde.png")).resize((170, 170), Image.LANCZOS); body.alpha_composite(co, (65, 150)); bk.paste(body, (0, 0), rmask((SW, SH), [1, 1, SW - 2, SH - 2], 20)); bk.paste(Image.new("RGBA", (SW, SH), (255, 255, 255, 255)), (0, 0), Image.fromarray(np.clip(np.asarray(rmask((SW, SH), [1, 1, SW - 2, SH - 2], 20)).astype(int) - np.asarray(rmask((SW, SH), [8, 8, SW - 9, SH - 9], 15)), 0, 255).astype(np.uint8))); save(bk, "dos")
    # foil: a wrapping rainbow (additive) and a wrapping white sheen
    n = 256; yy, xx = np.mgrid[0:n, 0:n].astype(np.float32) / n; h = (xx + yy) % 1.0
    rb = np.stack([np.clip(np.abs((h * 6 + o) % 6 - 3) - 1, 0, 1) for o in (0, 4, 2)], -1); hexa = np.asarray(hexnet((n, n), 16, (255, 255, 255, 255), 2).getchannel("A")).astype(np.float32) / 255
    k = (.35 + .65 * (.5 + .5 * np.cos(2 * np.pi * (xx - yy) * 3)))[..., None] * (.75 + .5 * hexa[..., None])
    Image.fromarray(np.clip(rb * k * 255, 0, 255).astype(np.uint8)).convert("RGBA").save(os.path.join(OUT, "foil.png"))
    b = np.exp(-((((xx + yy * .5) % 1.0) - .5) / .06) ** 2) + .45 * np.exp(-((((xx + yy * .5) % 1.0) - .64) / .025) ** 2)
    Image.fromarray((np.clip(np.repeat(b[..., None], 3, 2), 0, 1) * 255).astype(np.uint8)).convert("RGBA").save(os.path.join(OUT, "sheen.png"))


def packs():
    """paper packets (pochettes): torn-edge top and bottom, the tricolour across, one colour each"""
    dis = ImageFont.truetype(FONTS + "Roboto-BlackItalic.ttf", 56); big = ImageFont.truetype(FONTS + "Roboto-BlackItalic.ttf", 92); sm = ImageFont.truetype(FONTS + "Roboto-BoldCondensed.ttf", 34)
    for i, (n, c0, c1, t) in enumerate((("CLASSIQUE", (60, 112, 240), (10, 30, 120), "5 VIGNETTES"), ("OR", (255, 208, 74), (176, 110, 10), "5 VIGNETTES"), ("PRESTIGE", (232, 44, 70), (90, 4, 26), "5 VIGNETTES"))):
        W, H = 420, 600; yy, xx = np.mgrid[0:H, 0:W].astype(np.float32); k = (yy / H)[..., None]; fold = (1 + .10 * np.sin(xx / W * 19 + yy / 90) * np.exp(-((xx - W / 2) / W) ** 2))[..., None]
        im = Image.fromarray(np.clip((np.array(c0) * (1 - k) + np.array(c1) * k) * fold, 0, 255).astype(np.uint8)).convert("RGBA"); im.alpha_composite(hexnet((W, H), 46, (255, 255, 255, 40), 3, 9 + i, (255, 255, 255, 26)))
        d = ImageDraw.Draw(im); d.polygon([(0, 372), (W, 300), (W, 342), (0, 414)], fill=rgba(MID)); d.polygon([(0, 414), (W, 342), (W, 384), (0, 456)], fill=rgba(BLANC)); d.polygon([(0, 456), (W, 384), (W, 426), (0, 498)], fill=rgba(ROUGE))
        co = Image.open(os.path.join(OUT, "cocarde.png")).resize((230, 230), Image.LANCZOS); im.alpha_composite(co, (95, 176))
        def ct(t, f, y, col):
            w = d.textlength(t, font=f); d.text(((W - w) / 2 + 4, y + 4), t, font=f, fill=(6, 12, 50, 170)); d.text(((W - w) / 2, y), t, font=f, fill=col)
        ct("COUPE", dis, 46, rgba(BLANC)); ct("98", big, 92, rgba(BLANC)); ct(n, dis, 462, rgba(BLANC)); ct(t, sm, 524, rgba(BLANC))
        for y in (0, H - 26): d.rectangle([0, y, W, y + 26], fill=(255, 255, 255, 70)); [d.line([(x, y), (x, y + 26)], fill=(0, 0, 0, 40), width=2) for x in range(0, W, 8)]
        m = Image.new("L", (W, H), 255); md = ImageDraw.Draw(m)
        for x in range(0, W, 14): md.polygon([(x, 0), (x + 14, 0), (x + 7, 8)], fill=0); md.polygon([(x, H), (x + 14, H), (x + 7, H - 9)], fill=0)
        im.putalpha(m); save(im, f"pochette_{i}")


def font(name, ttf, px, chars, hud=0):
    """hud: the match HUD's lettering keeps the old sheet's line height (the HUD layout is built on it) and half-step scales"""
    f = ImageFont.truetype(FONTS + ttf, px); asc, desc = f.getmetrics(); line = hud or asc + desc; up = (5 - .216 * px) if hud else 0; pad = max(3, px // 12); sw = 2048 if px > 60 else 1024
    x, y, rows, G = 2, 2, 0, {}
    cells = []
    for ch in chars:
        b = f.getbbox(ch); adv = f.getlength(ch); w = int(max(b[2], adv) - min(0, b[0]) + 2 * pad)
        if x + w + 2 > sw: x = 2; y += line + 4
        cells.append((ch, x, y)); G[str(ord(ch))] = [x, y, w, line, pad - min(0, b[0]), max(1, int(round(adv)) - 1)]; x += w + 2
    sh = 64
    while sh < y + line + 2: sh *= 2
    im = Image.new("L", (sw, sh), 0); d = ImageDraw.Draw(im)
    for ch, cx, cy in cells: d.text((cx + G[str(ord(ch))][4], cy + up), ch, font=f, fill=255)
    out = Image.new("RGBA", (sw, sh), (255, 255, 255, 0)); out.putalpha(im); out.save(os.path.join(UI, f"font_{name}.png"), optimize=True)
    json.dump({"line": line, ("aa" if hud else "smooth"): 1, "space": int(f.getlength(" ")), "sheet": [sw, sh], "glyphs": G}, open(os.path.join(UI, f"font_{name}.json"), "w"))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    background(); skyline(); cockade(); panels(); stickers(); packs()
    cap = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!?&%+-/.,:'()#*=<>ÀÂÇÈÉÊËÎÏÔÙÛŒÑÁÍÓÚÜÖÄØÅ·×°«»;_"
    font("disp", "Roboto-BlackItalic.ttf", 110, cap); font("cond", "Roboto-BoldCondensed.ttf", 56, cap + "abcdefghijklmnopqrstuvwxyzàâçèéêëîïôùûœñáíóúüöäøå")
    font("score", "Roboto-BlackItalic.ttf", 38, "".join(chr(c) for c in range(33, 127) if c not in (94, 96, 123, 125, 126)) + cap[cap.index("À"):] + "àâçèéêëîïôùûœñáíóúüöäøå£–—…€", hud=37)
    json.dump(KIT, open(os.path.join(OUT, "kit.json"), "w"), indent=1)
    print("coupe ui:", len(os.listdir(OUT)), "files")
