"""COUPE 98 UI kit, cut from the owner's 1998 sheets (ArtSource/WC98/ui_incoming) at full source resolution.

  python Tools/wc98/ui/build_ui98.py [chrome] [icons] [font] [scenes]      (no argument = everything)

GameData/UI/c98/px/*.png   chrome on the game's 640x360 virtual pixel grid (drawn with hard pixels at x2 / x3 / x4): frames,
                           buttons, rows, ribbons, HUD shells. Each crop is brought back to its own pixel grid first, which
                           drops the JPEG noise; the sheet's navy grid is flood-filled away; kit.json holds the 9-slice margins.
GameData/UI/c98/ic/*.png   pictures at native size with clean edges: icons, tiles, grounds, controller glyphs, kit template
GameData/UI/c98/bg/*.jpg   the painted scenes, 2560x1358 (one to one on a 2560x1440 screen), lettering and marks painted out (marks.json)
GameData/UI/font_px98.*    the gold pixel alphabet of sheet 1939 rebuilt on a 17-pixel grid, with French accents"""
import os, sys, json, math
import numpy as np, cv2
from PIL import Image
SRC = "ArtSource/WC98/ui_incoming"; OUT = "GameData/UI/c98"; KIT = {}
ENCRE, NUIT, ROYAL, CIEL, ROUGE, PAPIER, LAV, ARD, OR, ORS = [tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) for h in ("050A1E", "0B1638", "1F3FB8", "4F8BFF", "E0262E", "F4F1E6", "A9B0D0", "4A5378", "F6B91C", "9A5A12")]
_c = {}; CUTS = {}; CUR = ["", None]


def sheet(n):
    CUR[0] = str(n)
    if n not in _c: _c[n] = np.asarray(Image.open(f"{SRC}/IMG_{n}.JPG").convert("RGB"))
    return _c[n]


def save(im, name):
    if CUR[0] and not name.startswith(("px/cup", "px/win", "px/hero", "px/sel", "px/ring", "px/btn", "px/row", "px/plate", "px/track", "px/paper", "px/slot", "px/tab")): CUTS.setdefault(CUR[0], []).append({"file": f"{OUT}/{name}", "box": list(CUR[1]) if CUR[1] else None})
    CUR[1] = None
    p = f"{OUT}/{name}"; os.makedirs(os.path.dirname(p), exist_ok=True); (im if isinstance(im, Image.Image) else Image.fromarray(im)).save(p, optimize=True)


def navy(a):
    """the sheets' navy backdrop and its grid lines"""
    r, g, b = [a[..., i].astype(int) for i in range(3)]
    return (b > r + 10) & (r < 46) & (g < 84) & (b < 138) & (b >= g + 8)


def flood(m):
    """the part of mask m that reaches the border"""
    n, lab = cv2.connectedComponents(m.astype(np.uint8), connectivity=4); e = set(lab[0]) | set(lab[-1]) | set(lab[:, 0]) | set(lab[:, -1]); e -= {0}
    k = np.isin(lab, list(e)) & m.astype(bool); return k


def grid(n, box, p):
    """a crop brought back to its own pixel grid (p source pixels a cell)"""
    x0, y0, x1, y1 = box; a = sheet(n)[y0:y1, x0:x1]; CUR[1] = box; H, W = a.shape[:2]; h, w = round(H / p), round(W / p); o = np.zeros((h, w, 3), np.uint8)
    for y in range(h):
        for x in range(w): o[y, x] = np.median(a[int(y * p + p * .25):int(y * p + p * .8) + 1, int(x * p + p * .25):int(x * p + p * .8) + 1].reshape(-1, 3), axis=0)
    return o


def snap(rgb, n=24):
    """few, clean colours; the muted lavender art is brought up to the vivid blue, red and gold of the other sheets"""
    q = np.asarray(Image.fromarray(rgb).quantize(n, method=Image.Quantize.MAXCOVERAGE, kmeans=3, dither=Image.Dither.NONE).convert("RGB")).copy()
    hsv = cv2.cvtColor(q, cv2.COLOR_RGB2HSV).astype(int); h, s, v = hsv[..., 0], hsv[..., 1], hsv[..., 2]
    viv = (s > 95) & (v > 70); hsv[..., 1] = np.where(viv, np.minimum(255, s * 1.22), s); hsv[..., 2] = np.where(viv & (v > 110), np.minimum(255, v * 1.10), v)
    return cv2.cvtColor(hsv.clip(0, 255).astype(np.uint8), cv2.COLOR_HSV2RGB)


def keyed(rgb, n=24):
    """chrome: the sheet's own backdrop colour and its grid lines only (blue edges and dark outlines stay), then snapped to a few colours"""
    e = np.concatenate([rgb[0], rgb[-1], rgb[:, 0], rgb[:, -1]]).astype(int); e = e[navy(e[None])[0]]; base = np.median(e, axis=0); q = rgb.astype(int)
    d = q - base; near = np.abs(d).max(2) < 13; line = (d[..., 2] > -4) & (d[..., 2] < 62) & (d[..., 0] < 20) & (d[..., 1] < 32) & (q[..., 2] > q[..., 1] + 14) & (q[..., 0] < 32) & (q[..., 2] < 96)
    bg = flood(near | line); bg = cv2.morphologyEx(bg.astype(np.uint8), cv2.MORPH_CLOSE, np.ones((2, 2), np.uint8)) > 0
    al = (~bg).astype(np.uint8); nn, lab, st, _ = cv2.connectedComponentsWithStats(al, connectivity=8)
    for i in range(1, nn):
        if st[i, 4] < 10: al[lab == i] = 0
    return np.dstack([snap(rgb, n), al * 255]).astype(np.uint8)


def trim(im, pad=0):
    a = im[..., 3] > 0; y = np.where(a.any(1))[0]; x = np.where(a.any(0))[0]; return im[max(0, y[0] - pad):y[-1] + 1 + pad, max(0, x[0] - pad):x[-1] + 1 + pad]


def nine(im, m, name, interior=None, seg=None):
    """a small 9-slice out of a big frame: the four corners, and one clean row / column for each edge"""
    L, T, R, B = m; H, W = im.shape[:2]; sx, sy = seg or (L + 1, T + 1)
    cols = list(range(L)) + [sx, sx] + list(range(W - R, W)); rows = list(range(T)) + [sy, sy] + list(range(H - B, H)); o = im[np.ix_(rows, cols)].copy()
    if interior is not None: o[T:T + 2, L:L + 2] = interior
    save(o, f"px/{name}.png"); KIT[f"GameData/UI/c98/px/{name}.png"] = {"m": [L, T, R, B]}; return o


def fill_in(im, col, a=236):
    """everything inside the frame in one flat colour"""
    H, W = im.shape[:2]; m = np.zeros((H, W), bool); c = im[H // 2, W // 2, :3].astype(int); near = np.abs(im[..., :3].astype(int) - c).sum(2) < 60
    n, lab = cv2.connectedComponents(near.astype(np.uint8), connectivity=4); m = lab == lab[H // 2, W // 2]; im[m] = (*col, a); return im


def rings(name, sides, interior, corner=None, m=None, size=None):
    """a frame drawn on the pixel grid after the sheet's own: rings from the outside in, each ring (top, right, bottom, left) colours"""
    n = len(sides); m = m or n; W = H = 2 * m + 2; o = np.zeros((H, W, 4), np.uint8); o[:] = interior if len(interior) == 4 else (*interior, 255)
    for i, r in enumerate(sides):
        t, rr, b, l = r if isinstance(r[0], tuple) else (r,) * 4; o[i, i:W - i] = (*t, 255); o[H - 1 - i, i:W - i] = (*b, 255); o[i:H - i, i] = (*l, 255); o[i:H - i, W - 1 - i] = (*rr, 255)
    if corner:
        for y, row in enumerate(corner[0]):
            for x, c in enumerate(row):
                if c != ".":
                    v = (*corner[1][c], 255) if c != "_" else (0, 0, 0, 0)
                    for yy, xx in ((y, x), (y, W - 1 - x), (H - 1 - y, x), (H - 1 - y, W - 1 - x)): o[yy, xx] = v
    else: o[0, 0] = o[0, -1] = o[-1, 0] = o[-1, -1] = 0
    save(o, f"px/{name}.png"); KIT[f"GameData/UI/c98/px/{name}.png"] = {"m": [m] * 4}


SIL = (214, 220, 240); SIL2 = (150, 158, 192); GL = (255, 226, 132); GM = (236, 174, 48); GD = (140, 84, 20); DK = (12, 18, 48)
BRK = (["_EEEEEEEE", "EGGGGGGGE", "EGLLLLMDE", "EGLMMMMDE", "EGLMDEEE.", "EGLMEE...", "EGMME....", "EGDDE....", "EEEEE...."], {"E": ENCRE, "G": GM, "L": GL, "M": GM, "D": GD})


def chrome():
    P = 4.48; Q = 5.733
    # frames: after 2073 window 1 (silver bevel, blue left edge, red right edge, gold corner brackets) and window 4 (gold keyline: the one that matters)
    E1 = (ENCRE,) * 4; blr = (CIEL, (236, 60, 66), ROYAL, (52, 96, 226)); bl2 = (ROYAL, (172, 24, 38), (24, 46, 140), ROYAL)
    rings("win", [E1, blr, bl2, E1, (SIL,) * 4, (SIL2,) * 4, E1], (*NUIT, 236), BRK, 10)
    rings("hero", [E1, (CIEL, CIEL, ROYAL, CIEL), (ROYAL,) * 4, E1, (GL, GM, GM, GL), (GM, GD, GD, GM), E1], (*NUIT, 240), BRK, 10)
    rings("ring", [(SIL2, SIL, SIL, SIL2), (ENCRE,) * 4], (0, 0, 0, 0), None, 4)
    rings("sel", [(OR,) * 4, (GL,) * 4, (ENCRE,) * 4], (0, 0, 0, 0))
    # buttons and rows: after 2042's bars and 2073's slots
    rings("btn", [E1, (LAV, (120, 128, 166), (96, 104, 146), LAV), ((52, 66, 124), (30, 40, 86), (22, 30, 70), (44, 58, 112))], (27, 37, 80), None, 4)
    rings("btn_sel", [(GL, GM, GD, GL), (GM, GD, GD, GM), E1, ((86, 138, 255), ROYAL, (20, 42, 130), CIEL)], (34, 68, 198), None, 5)
    rings("btn_dis", [E1, ((98, 106, 146), (64, 72, 108), (54, 62, 98), (90, 98, 136))], (70, 79, 118), None, 4)
    rings("row", [E1, ((54, 70, 128), (30, 42, 92), (24, 34, 78), (46, 60, 116))], (27, 40, 88), None, 3)
    rings("row_lit", [E1, ((232, 236, 250), SIL2, SIL2, SIL)], (186, 193, 222), None, 3)
    rings("row_dark", [E1], (14, 22, 56), None, 3)
    rings("plate", [E1, (GL, GM, GD, GL), E1, ((86, 138, 255), ROYAL, (20, 42, 130), CIEL)], (26, 50, 152), None, 5)
    rings("track", [(SIL2, SIL, SIL, SIL2), E1], (10, 14, 40), None, 3)
    rings("paper", [((214, 206, 184),) * 4, ((255, 253, 246),) * 4], PAPIER, None, 3)
    rings("slot", [(SIL2, ARD, ARD, SIL2), E1], (16, 26, 66), None, 3)
    # ribbons (call-outs): four tints with fixed meanings
    for name, x0 in (("rib_gold", 85), ("rib_red", 742), ("rib_blue", 1396), ("rib_grey", 2050)):
        im = trim(keyed(grid(2043, (x0, 1315, x0 + 620, 1460), P), 20)); H, W = im.shape[:2]; print(name, im.shape)
        # a flat deep interior with a clean dithered corner, so white letters read
        t0, t1 = {"rib_gold": ((168, 104, 10), (214, 144, 24)), "rib_red": ((150, 14, 30), (214, 34, 46)), "rib_blue": ((24, 56, 176), (48, 94, 232)), "rib_grey": ((46, 56, 98), (84, 96, 146))}[name]
        x0i, x1i, y0i, y1i = 17, W - 18, 5, 20
        for y in range(y0i, y1i):
            for x in range(x0i, x1i):
                k = min(x - x0i, x1i - 1 - x); im[y, x] = (*(t1 if (k < (y1i - y) * .9 + 2 and (x + y) % 2) or k < 2 else t0), 255)
        save(im, f"px/{name}.png"); KIT[f"GameData/UI/c98/px/{name}.png"] = {"m": [42, 8, 42, 10]}
    im = trim(keyed(grid(2074, (612, 740, 1462, 838), P), 12)); H, W = im.shape[:2]; left = im[:, :22]; mid = im[:, 40:42]; o = np.concatenate([left, mid, left[:, ::-1]], axis=1); o[4:-4, 16:-16] = (34, 40, 78, 255)
    save(o, "px/shell.png"); KIT["GameData/UI/c98/px/shell.png"] = {"m": [22, 5, 22, 5]}; print("shell", o.shape)
    # hex tab for panel titles, after 2073's: a gold-rimmed hexagon
    H, W = 17, 40; t = np.zeros((H, W, 4), np.uint8)
    for y in range(H):
        k = abs(y - 8)
        for x in range(W):
            d = min(x, W - 1 - x) - k; e = min(y, H - 1 - y)
            if d >= 0: t[y, x] = (*(ENCRE if d == 0 or e == 0 else (GL if y < 8 else GM) if d == 1 or e == 1 else GD if d == 2 or e == 2 else ENCRE if d == 3 or e == 3 else (40, 56, 128) if y < 8 else (28, 40, 98)), 255)
    save(t, "px/tab.png"); KIT["GameData/UI/c98/px/tab.png"] = {"m": [14, 4, 14, 4]}
    # small parts, all on the pixel grid
    for name, n, box, p in (("ball", 2042, (2478, 1243, 2660, 1418), Q), ("knob", 2042, (368, 903, 478, 1014), Q), ("st_l", 2042, (1718, 915, 1860, 1062), Q), ("st_r", 2042, (1888, 915, 2032, 1062), Q),
                            ("hand", 2042, (2030, 1228, 2200, 1426), Q), ("arrow", 2042, (2262, 1228, 2395, 1426), Q), ("swoosh", 2074, (1472, 78, 2136, 314), P), ("arc", 2074, (100, 74, 756, 350), P),
                            ("star", 2073, (382, 518, 452, 570), P), ("coq", 2073, (1040, 510, 1105, 574), P)):
        im = trim(keyed(grid(n, box, p), 24)); save(im, f"px/{name}.png"); print(name, im.shape)
    cup()


def cup():
    """an invented cup: a tall two-handled vase in three golds with a tricolour band and a hexagon-stitched ball on top"""
    W, H = 120, 170; a = np.zeros((H, W, 4), np.uint8); G = [(92, 48, 6), (154, 90, 18), (206, 138, 24), (246, 185, 28), (255, 222, 110), (255, 247, 206)]; cx = 59.5
    def prof(y):
        if y < 44: return 0
        if y < 48: return 37
        if y < 98: t = (y - 48) / 50; return 35 - 24 * t ** 2.6
        if y < 112: return 10 - 4 * math.sin((y - 98) / 14 * math.pi)
        if y < 118: return 13
        if y < 134: return 8 + (y - 118) ** 1.5 * .22
        if y < 140: return 26
        if y < 160: return 30
        return 34
    def shade(u): return (.22 + .78 * max(0, math.cos((u + .38) * 1.75))) if u < .9 else .2
    for y in range(H):
        r = prof(y)
        for x in range(W):
            if r and abs(x - cx) <= r:
                u = (x - cx) / max(1, r); s = shade(u); c = G[min(5, int(s * 5.6))]
                if 64 <= y < 76: c = [tuple(int(v * (.45 + .55 * s)) for v in k) for k in ((31, 63, 184), (244, 241, 230), (224, 38, 46))][min(2, int((y - 64) / 4))]
                if 140 <= y < 160: c = tuple(int(v * (.4 + .6 * s)) for v in (24, 44, 120)) if 143 <= y < 157 else c
                if y in (48, 63, 76, 112, 134): c = G[1]
                a[y, x] = (*c, 255)
    for sx in (-1, 1):   # handles
        for t in np.linspace(0, math.pi, 500):
            X, Y = cx + sx * (34 - 12 * (t / math.pi) ** 3 + 20 * math.sin(t)), 55 + 32 * (1 - math.cos(t)) / 2
            for k in range(-2, 3):
                for j in range(-2, 3):
                    if k * k + j * j <= 5:
                        xx, yy = int(round(X + k)), int(round(Y + j))
                        if 0 <= xx < W and not (prof(yy) and abs(xx - cx) <= prof(yy)): a[yy, xx] = (*G[3 if (k + j) * 1 < 0 else 2 if k + j < 2 else 1], 255)
    for y in range(4, 48):   # the ball
        for x in range(W):
            dx, dy = (x - cx) / 22, (y - 26) / 22; d = dx * dx + dy * dy
            if d <= 1:
                z = math.sqrt(1 - d); s = max(0, -dx * .45 - dy * .55 + z * .75); sc = 3.1; X, Y = dx / (z + .55) * sc, dy / (z + .55) * sc
                q = Y / 1.5; rr = round(q); off = (rr % 2) * .866; hx = round((X - off) / 1.732); ex, ey = X - (hx * 1.732 + off), Y - rr * 1.5; e = max(abs(ex) * 1.0 / .866, (abs(ex) * .5 + abs(ey) * .866) / .866)
                c = G[1] if e > .88 else G[min(5, 1 + int(s * 4.6))]; a[y, x] = (*c, 255)
    al = a[..., 3] > 0; ring = (cv2.dilate(al.astype(np.uint8), np.ones((3, 3), np.uint8)) > 0) & ~al; a[ring] = (*ENCRE, 255); save(a, "px/cup.png")


def icon(n, box, name, bgc=None, tol=26, sz=None):
    """a picture with the sheet behind it removed (navy grid, or the flat panel colour bgc)"""
    x0, y0, x1, y1 = box; CUR[1] = box; c = cv2.fastNlMeansDenoisingColored(sheet(n)[y0:y1, x0:x1], None, 2, 2, 5, 9)
    m = navy(c) if bgc is None else (np.abs(c.astype(int) - np.array(bgc)).max(2) < tol); m |= c.astype(int).sum(2) < 0
    bg = flood(m); al = (~bg).astype(np.uint8); k = np.ones((3, 3), np.uint8); al = cv2.morphologyEx(al, cv2.MORPH_OPEN, k)
    nn, lab, st, _ = cv2.connectedComponentsWithStats(al, connectivity=8)
    for i in range(1, nn):
        if st[i, 4] < 60: al[lab == i] = 0
    # half a pixel of softness, colours of the rim taken from inside
    core = cv2.erode(al, k); rgb = c.copy(); ed = (al == 1) & (core == 0); bl = cv2.blur(np.where(core[..., None] == 1, c, 0).astype(np.float32), (5, 5)); w = cv2.blur(core.astype(np.float32), (5, 5)); ok = ed & (w > .05); rgb[ok] = (bl[ok] / w[ok][:, None]).clip(0, 255)
    im = trim(np.dstack([rgb, cv2.GaussianBlur(al * 255, (3, 3), .6)]), 1); save(im, f"ic/{name}.png"); return im


def S(x0, y0, x1, y1): return tuple(int(v / .72) for v in (x0, y0, x1, y1))


def icons():
    I = [("face_5", 55, 22, 228, 245), ("face_4", 253, 75, 422, 245), ("face_3", 450, 75, 620, 245), ("face_2", 645, 75, 812, 245), ("face_1", 842, 75, 1010, 245), ("card_y", 1048, 85, 1168, 235), ("card_r", 1193, 85, 1310, 235), ("medic", 1556, 98, 1686, 232),
         ("sun", 54, 338, 232, 522), ("rain", 246, 340, 440, 516), ("wind", 666, 350, 864, 512), ("clock", 882, 336, 1034, 516), ("whistle", 1062, 364, 1232, 508), ("gear", 1444, 352, 1606, 516),
         ("pad_a", 62, 644, 186, 774), ("pad_b", 204, 644, 326, 774), ("pad_x", 342, 644, 464, 774), ("pad_y", 482, 644, 606, 774), ("pad_l1", 48, 874, 198, 1008), ("pad_r1", 212, 874, 360, 1008), ("pad_l2", 376, 874, 524, 1008), ("pad_r2", 540, 874, 688, 1008),
         ("dpad", 1018, 606, 1216, 810), ("key_enter", 716, 876, 904, 1008), ("key_esc", 932, 876, 1124, 1008), ("ar_up", 1594, 652, 1762, 846), ("ar_l", 1160, 846, 1348, 1024), ("ar_r", 1372, 846, 1560, 1024)]
    for nm, *b in I: icon(1940, S(*b), nm)
    key = sheet(1940)[S(726, 880, 0, 0)[1]:S(0, 1004, 0, 0)[1] if False else 1394, 1004:1250]   # an empty key is made from Enter: its face colour over the word
    k = np.asarray(Image.open(f"{OUT}/ic/key_enter.png")).copy(); H, W = k.shape[:2]; y0, y1, x0, x1 = int(H * .2), int(H * .70), int(W * .12), int(W * .88); k[y0:y1, x0:x1, :3] = k[y0:y1, x0:x0 + 1, :3]; save(k, "ic/key.png")
    KIT["GameData/UI/c98/ic/key.png"] = {"m": [int(W * .14), int(H * .2), int(W * .14), int(H * .28)]}
    for nm, *b in (("wx_sun", 560, 356, 742, 528), ("wx_night", 786, 356, 968, 528), ("wx_rain", 1012, 356, 1194, 528), ("wx_cloud", 1236, 356, 1420, 528)):
        x0, y0, x1, y1 = S(*b); CUR[1] = (x0, y0, x1, y1); sheet(2048); save(cv2.fastNlMeansDenoisingColored(sheet(2048)[y0:y1, x0:x1], None, 2, 2, 5, 9), f"ic/{nm}.png")
    for i, nm in enumerate(("back", "play", "pause", "next", "fast")):
        x0 = (54, 205, 356, 506, 656)[i]; a, b, c, d = S(x0, 644, x0 + 128, 768); CUR[1] = (a, b, c, d); save(sheet(2050)[b:d, a:c], f"ic/deck_{nm}.png")
    # the ten host grounds, without their captions
    G = {"saint-denis": (2046, 40, 435), "marseille": (2046, 540, 956), "paris": (2046, 1030, 1442), "lyon": (2046, 1524, 1936), "nantes": (2048, 40, 432), "toulouse": (2048, 540, 952), "lens": (2048, 1030, 1438), "bordeaux": (2048, 1521, 1934), "montpellier": (2049, 40, 432), "saint-etienne": (2049, 540, 952)}
    for nm, (n, a, b) in G.items():
        x0, y0, x1, y1 = S(a + 2, 48, b - 8, 255); CUR[1] = (x0, y0, x1, y1); save(cv2.fastNlMeansDenoisingColored(sheet(n)[y0:y1, x0:x1], None, 2, 2, 5, 9), f"ic/ground_{nm}.png")
    # menu tiles: the painted part of the gold mode boards (their baked words stay behind)
    T = {"tile_cup": (2051, 82, 178, 614, 378), "tile_play": (2050, 762, 178, 1298, 376), "tile_nation": (2055, 82, 178, 614, 380), "tile_editor": (2055, 766, 178, 1298, 380)}
    for nm, (n, x0, y0, x1, y1) in T.items(): CUR[1] = (x0, y0, x1, y1); save(cv2.fastNlMeansDenoisingColored(sheet(n)[y0:y1, x0:x1], None, 2, 2, 5, 9), f"ic/{nm}.png")
    g = sheet(2050)[178:376, 762:1298]; col = np.median(np.concatenate([g[:, 8:60], g[:, -60:-8]], axis=1), axis=1); save(np.repeat(col[:, None], 536, axis=1).astype(np.uint8), "ic/tile_blank.png")   # the bare gold
    # pitch for the team screens and the map of France
    a = sheet(1944)[58:824, 40:1292].astype(int); g = (a[..., 1] > a[..., 0] + 30) & (a[..., 1] > a[..., 2] + 30); ys, xs = np.where(g.sum(1) > 400)[0], np.where(g.sum(0) > 300)[0]
    c = cv2.fastNlMeansDenoisingColored(a[ys[0] + 3:ys[-1] - 2, xs[0] + 3:xs[-1] - 2].astype(np.uint8), None, 3, 3, 5, 11); save(np.rot90(c).copy(), "ic/pitch.png")
    kits()


def kits():
    """one plain strip as grey plates (shirt, stripes, hoops, halves, trim, shorts, socks, outline): the game tints them with any nation's kit colours"""
    x0, y0, x1, y1 = S(836, 612, 1026, 828); a = sheet(1949)[y0 - 10:y1 + 4, x0:x1].copy(); H, W = a.shape[:2]; bg = flood(navy(a)); al = cv2.morphologyEx((~bg).astype(np.uint8), cv2.MORPH_OPEN, np.ones((4, 4), np.uint8)) > 0
    n, lab, st, _ = cv2.connectedComponentsWithStats(al.astype(np.uint8)); al = np.isin(lab, [i for i in range(1, n) if st[i, 4] > 400])
    r, g, b = [a[..., i].astype(int) for i in range(3)]; lum = a.max(2).astype(int); yy, xx = np.mgrid[0:H, 0:W]
    white = (a.min(2) > 120) & (np.abs(r - b) < 70); orange = (r - b > 60) & (r > 60); sh = al & (yy < 170) & (xx < 225) & ~((yy > 158) & (a.min(2) > 110)); so = al & (xx > 182) & (yy > 160); st2 = al & ~sh & ~so
    crest = (slice(54, 92), slice(130, 160)); a[crest] = np.median(a[60:88, 100:126].reshape(-1, 3), axis=0); lum = a.max(2).astype(int); r = a[..., 0].astype(int)
    save(np.dstack([a, (al * 255).astype(np.uint8)]), "ic/_kitraw.png")   # for looking at: the strip with its crest painted out
    ol = al & (lum < 62); cuff = sh & ~ol & (yy > 40) & ((xx < 38) | (xx > 188)) & (a[..., 2] > 78); neck = sh & ~ol & (yy < 52) & (xx > 84) & (xx < 148) & (r < 236); neck = cv2.morphologyEx(neck.astype(np.uint8), cv2.MORPH_CLOSE, np.ones((5, 5), np.uint8)) > 0
    hollow = neck & (lum < 170) & (yy < 42) & (yy > 14); neck &= ~hollow & sh; sock = so & ~ol & (a[..., 2] > 60) & (yy < 215)
    def plate(m, ref, name): v = np.clip(lum * 255 / ref, 0, 255).astype(np.uint8); save(np.dstack([v, v, v, np.where(m, 255, 0).astype(np.uint8)]), f"ic/kit_{name}.png")
    body = sh & ~ol & ~hollow; plate(body, 255, "shirt"); plate(cuff | neck | sock, 250, "trim"); plate(st2 & ~ol, 255, "shorts"); plate(so & ~ol & ~sock, 255, "socks")
    u = xx - 115; plate(body & ~neck & ((u + 11) % 44 < 22) & (np.abs(u) < 62), 255, "stripes"); plate(body & ~neck & (yy % 44 < 22), 255, "hoops"); plate(body & ~neck & (xx > 115), 255, "halves")
    o = np.zeros((H, W, 4), np.uint8); o[ol] = (*ENCRE, 255); o[hollow] = (60, 40, 34, 255); save(o, "ic/kit_line.png"); KIT["kit_size"] = {"w": W, "h": H}


def font():
    """the gold alphabet of sheet 1939 on a 17-pixel grid (px98_glyphs.json), with punctuation and French accents drawn to match"""
    G = f"{os.path.dirname(os.path.abspath(__file__))}/px98_glyphs.json"
    if not os.path.exists(G): alphabet(G)
    R = {k: np.array([[c == "#" for c in r] for r in v]) for k, v in json.load(open(G)).items()}; N = 17
    def put(w, *rects): m = np.zeros((N, w), bool); [m.__setitem__((slice(y0, y1), slice(x0, x1)), True) for x0, y0, x1, y1 in rects]; return m
    def diag(w, up): m = np.zeros((N, w), bool); [m.__setitem__((y, slice(max(0, x), x + 4)), True) for y in range(N) for x in [round((w - 4) * ((N - 1 - y) if up else y) / (N - 1))]]; return m
    R.update({".": put(4, (0, 13, 4, 17)), ",": put(4, (0, 13, 4, 17), (0, 17, 2, 17)), ":": put(4, (0, 3, 4, 7), (0, 11, 4, 15)), "!": put(4, (0, 0, 4, 11), (0, 13, 4, 17)), "'": put(4, (0, 0, 4, 6)), "-": put(8, (0, 7, 8, 11)), "+": put(12, (0, 7, 12, 11), (4, 3, 8, 15)),
              "/": diag(11, True), "\u00b7": put(4, (0, 7, 4, 11)), "?": put(13, (0, 0, 13, 4), (0, 0, 4, 6), (9, 0, 13, 9), (5, 7, 13, 11), (5, 7, 9, 12), (5, 13, 9, 17)), "(": put(7, (1, 1, 5, 16), (3, 0, 7, 3), (3, 14, 7, 17)), ")": put(7, (2, 1, 6, 16), (0, 0, 4, 3), (0, 14, 4, 17)),
              "%": put(17, (0, 0, 7, 7), (10, 10, 17, 17)) | diag(17, True), "<": np.array([[abs(y - 8) <= x <= abs(y - 8) + 4 for x in range(13)] for y in range(N)]), ">": np.array([[abs(y - 8) <= 12 - x <= abs(y - 8) + 4 for x in range(13)] for y in range(N)]), "&": np.array([[c == "#" for c in r] for r in ("..######.....", ".########....", "####..####...", "####..####...", "####..####...", ".########....", "..######.....", ".#######.....", "#########.###", "####.########", "###...######.", "###....#####.", "###....#####.", "####..#######", "#############", ".########.###", "..#####....##")]), "\u00b0": put(7, (0, 0, 7, 7))})
    R["%"][2:5, 2:5] = False; R["%"][12:15, 12:15] = False; R["\u00b0"][2:5, 2:5] = False
    AC = {"acute": ["....###", "...###.", "..###.."], "grave": ["###....", ".###...", "..###.."], "circ": ["..###..", ".#####.", "##...##"], "diar": ["##...##", "##...##", "......."], "tilde": [".##..##", "#######", "##..##."], "ring": [".####..", ".#..#..", ".####.."]}
    cells = {k: (v, None) for k, v in R.items()}
    for base, accs in {"E": "\u00c9acute \u00c8grave \u00cacirc \u00cbdiar", "A": "\u00c0grave \u00c1acute \u00c2circ \u00c4diar \u00c3tilde \u00c5ring", "I": "\u00cecirc \u00cfdiar \u00cdacute", "O": "\u00d4circ \u00d6diar \u00d3acute", "U": "\u00dbcirc \u00d9grave \u00dcdiar \u00daacute", "N": "\u00d1tilde", "C": "\u00c7ced"}.items():
        for t in accs.split(): cells[t[0]] = (R[base], t[1:])
    top, bot = 5, 4; LH = top + N + bot + 2
    for name, face in (("px98", [(255, 244, 170), (255, 226, 96), (252, 200, 44), (240, 164, 24)]), ("px98w", [(255, 255, 255), (255, 255, 255), (226, 232, 250), (196, 206, 238)])):
        W = 900; sh = np.zeros((LH * 8, W, 4), np.uint8); x = y = 0; J = {}
        for ch, (g, ac) in sorted(cells.items()):
            gw = g.shape[1]; m = np.zeros((LH, gw + 5), bool); m[top + 1:top + 1 + N, 1:1 + gw] = g
            if ac == "ced": m[top + N + 1:top + N + 3, 1 + gw // 2 - 1:1 + gw // 2 + 3] = True; m[top + N + 3:top + N + 4, 1 + gw // 2 - 3:1 + gw // 2 + 2] = True
            elif ac: A = np.array([[c == "#" for c in r] for r in AC[ac]]); ax = 1 + max(0, (gw - 7) // 2); m[1:4, ax:ax + 7] |= A[:, :min(7, gw + 3)]
            shd = np.zeros_like(m); shd[2:, 2:] = m[:-2, :-2]; s1 = np.zeros_like(m); s1[1:, 1:] = m[:-1, :-1]; shd = (shd | s1) & ~m; full = (m | shd).astype(np.uint8); ol = (cv2.dilate(full, np.ones((3, 3), np.uint8)) > 0) & ~m & ~shd
            c = np.zeros((LH, gw + 5, 4), np.uint8); c[ol] = (*ENCRE, 255); c[shd] = (*((122, 40, 14) if name == "px98" else (24, 44, 128)), 255)
            for yy in range(LH): k = min(3, max(0, int((yy - top - 1) * 4 / N))); c[yy][m[yy]] = (*face[k], 255)
            if x + gw + 6 > W: x = 0; y += LH
            sh[y:y + LH, x:x + gw + 5] = c; J[str(ord(ch))] = [x, y, gw + 5, LH, 1, gw + 1]; x += gw + 6
        Image.fromarray(sh[:y + LH]).save(f"GameData/UI/font_{name}.png", optimize=True); json.dump({"line": LH, "space": 7, "sheet": [W, y + LH], "pixel": 1, "glyphs": J}, open(f"GameData/UI/font_{name}.json", "w"))
    print("font", len(cells), "glyphs")


def scenes():
    """the painted scenes: cut out of their navy border, marks and lettering painted out, 2560 x 1358"""
    M = json.load(open("Tools/wc98/ui/marks.json")); os.makedirs(f"{OUT}/bg", exist_ok=True); big = 0
    for n in [k for k in sorted(M) if int(k) not in (2066,)]:
        a = cv2.imread(f"{SRC}/IMG_{n}.JPG"); H, W = a.shape[:2]
        g = np.abs(np.diff(a.astype(np.float32).mean(2), axis=1))[200:-200].mean(0); gy = np.abs(np.diff(a.astype(np.float32).mean(2), axis=0))[:, 200:-200].mean(1)
        x0, y0 = 65 + int(np.argmax(g[60:130])), 65 + int(np.argmax(gy[60:130])); x1, y1 = max(2655, W - 133 + int(np.argmax(g[W - 130:W - 60]))), H - 133 + int(np.argmax(gy[H - 130:H - 60]))
        a = a[y0:y1, x0:x1].copy(); m = np.zeros(a.shape[:2], np.uint8)
        if n in ("2038", "2039", "2040", "2067", "2068"):
            # the thin white lines across the blue shirts go too
            op = cv2.morphologyEx(a, cv2.MORPH_OPEN, np.ones((25, 1), np.uint8)); bl, gr, rd = [op[..., i].astype(int) for i in range(3)]; wh = a.min(2) > 168
            t = wh & (bl > rd + 50) & (bl > 90) & (gr < 110) & (cv2.dilate(a, np.ones((1, 1), np.uint8)).min(2) > 168); t = cv2.dilate(t.astype(np.uint8), np.ones((5, 3), np.uint8)) > 0; t &= (bl > rd + 40) & (gr < 115); t[:620 if n == '2067' else 0] = False; a[t] = op[t]
        for b in M[n]:
            x, y, w, h = [int(v) for v in b["box"]]; x -= x0; y -= y0; w += min(0, x); h += min(0, y); x = max(0, x); y = max(0, y); R = a[y:y + h, x:x + w]
            if w < 2 or h < 2 or R.size == 0: continue
            if b.get("fix") == "flat": q = R.reshape(-1, 3); q = q[q.sum(1) > 90]; R[:] = np.median(q if len(q) else R.reshape(-1, 3), axis=0); continue
            if b.get("fix") == "stripes":
                # thin light stripes on cloth or leather: the cloth's own colour closes over them
                g = cv2.cvtColor(R, cv2.COLOR_BGR2GRAY); base = cv2.morphologyEx(R, cv2.MORPH_OPEN, np.ones((13, 13), np.uint8)); t = (g.astype(int) - cv2.cvtColor(base, cv2.COLOR_BGR2GRAY) > 46); hsv = cv2.cvtColor(R, cv2.COLOR_BGR2HSV)
                sk = (hsv[..., 0] < 20) & (hsv[..., 1] > 60) & (hsv[..., 1] < 190) & (hsv[..., 2] > 70); R[t & ~sk] = base[t & ~sk]
            elif w * h > 1500 and b.get("kind") != "crest": k = 14; R[:] = cv2.resize(cv2.resize(R, (max(1, w // (k * 2)), max(1, h // k)), interpolation=cv2.INTER_AREA), (w, h), interpolation=cv2.INTER_NEAREST)   # lettering to plain blocks of its own colours
            elif "scoreboard" in b.get("what", "").lower(): R[:] = (24, 18, 12); R[2:-2:8, 2:-2] = (40, 32, 20)
            else: m[max(0, y - 3):y + h + 3, max(0, x - 3):x + w + 3] = 1
        if m.any():
            f = cv2.inpaint(a, m, 5, cv2.INPAINT_TELEA); k = 4   # keep the pixel look: the filled parts in 4-pixel blocks
            H, W = f.shape[:2]; bl = cv2.resize(cv2.resize(f, (W // k, H // k), interpolation=cv2.INTER_AREA), (W, H), interpolation=cv2.INTER_NEAREST); a[m == 1] = bl[m == 1]
        c = a; c = cv2.bilateralFilter(c, 3, 12, 1); c = cv2.resize(c, (2560, 1358), interpolation=cv2.INTER_CUBIC) if c.shape[:2] != (1358, 2560) else c
        cv2.imwrite(f"{OUT}/bg/{n}.jpg", c, [cv2.IMWRITE_JPEG_QUALITY, 90, cv2.IMWRITE_JPEG_SAMPLING_FACTOR, cv2.IMWRITE_JPEG_SAMPLING_FACTOR_444]); big += os.path.getsize(f"{OUT}/bg/{n}.jpg"); print(n, a.shape, len(M[n]))
    print("scenes", big // 1048576, "MB")


def alphabet(G):
    a = sheet(1939).astype(int); gold = (a[..., 0] > 190) & (a[..., 1] > 120) & (a[..., 2] < 150)
    R = {}; N = 17
    def glyphs(y0, y1, x0, x1, chars, minw=12):
        m = gold[y0:y1, x0:x1].astype(np.uint8); m = cv2.morphologyEx(m, cv2.MORPH_CLOSE, np.ones((3, 3), np.uint8)); cols = m.sum(0) > 1; runs = []; s = None
        for x, c in enumerate(list(cols) + [False]):
            if c and s is None: s = x
            if not c and s is not None:
                if x - s >= minw: runs.append((s, x))
                s = None
        print(len(runs), len(chars), chars)
        for (s, e), ch in zip(runs, chars):
            if ch == "_" or ch in R: continue
            q = m[:, s:e]; yy = np.where(q.any(1))[0]; q = q[yy[0]:yy[-1] + 1]; p = q.shape[0] / N; w = max(3, round(q.shape[1] / p)); R[ch] = cv2.resize(q * 255, (w, N), interpolation=cv2.INTER_AREA) > 120
    glyphs(85, 246, 70, 2700, "ABCDEFGHIJKLMN"); glyphs(284, 444, 200, 2600, "OPQRSTUVWXYZ"); glyphs(540, 650, 80, 2000, "0122334567" + "89" if False else "01223_456789"[:12])
    for k, v in R.items(): print(k, v.shape, end=" ")
    json.dump({k: ["".join("#" if c else "." for c in r) for r in v] for k, v in R.items()}, open(G, "w"), indent=0)


if __name__ == "__main__":
    todo = sys.argv[1:] or ["chrome", "icons", "font", "scenes"]
    for t in todo:
        if t in globals(): globals()[t]()
    if os.path.exists(f"{OUT}/kit.json"): old = json.load(open(f"{OUT}/kit.json")); old.update(KIT); KIT = old
    json.dump(KIT, open(f"{OUT}/kit.json", "w"), indent=1)
    if CUTS:
        cf = f"{os.path.dirname(os.path.abspath(__file__))}/cuts.json"; old = json.load(open(cf)) if os.path.exists(cf) else {}
        new = {c["file"] for v in CUTS.values() for c in v}
        for k in old: old[k] = [c for c in old[k] if c["file"] not in new]
        for k, v in CUTS.items(): old[k] = old.get(k, []) + v
        json.dump({k: v for k, v in old.items() if v}, open(cf, "w"), indent=1)
