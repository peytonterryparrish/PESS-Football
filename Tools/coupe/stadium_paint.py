"""COUPE 98 Team screen stadium: paint the Blender renders into 960x540 pixel art + the kit tint layer.

    python Tools/coupe/stadium_paint.py <render_dir>

Reads <render_dir>/clay.png (1920x1080 lit clay) and id.png (960x540, 16-bit: R = kind/32, G = u, B = v),
writes GameData/UI/Squad3D/stadium_base.png, stadium_tint.png, stadium_flag_rect.json.

The pitch, its lines and the goals are drawn analytically from camera.json (not from the render), so they
land exactly where the game projects formation spots.

stadium_tint.png channels:  R = weight of the kit's primary colour, G = weight of the secondary colour
(R + G = 255 wherever A > 0), B = light/shade the game multiplies in (128 = flat), A = coverage.
See composite() for the exact formula.
"""
import json, math, os, sys, zlib
import numpy as np
import cv2
from PIL import Image

sys.path.insert(0, os.path.dirname(__file__))
from stadium_camera import load as load_cam, basis, project, ROOT  # noqa: E402

OUTDIR = os.path.join(ROOT, 'GameData', 'UI', 'Squad3D')
W, H = 960, 540
(K_GRASS, K_LOWER, K_UPPER, K_FRONT, K_BOXES, K_FLAT, K_BACK, K_ROOF, K_FASCIA, K_UNDER, K_BOARD, K_BOARDB, K_MAST,
 K_LAMP, K_SCREEN, K_SFRAME, K_TUNNEL, K_GROUND) = range(1, 19)
ALBEDO = {K_GRASS: 0.42, K_LOWER: 0.6, K_UPPER: 0.6, K_FRONT: 0.7, K_BOXES: 0.55, K_FLAT: 0.7, K_BACK: 0.65, K_ROOF: 0.85,
          K_FASCIA: 0.75, K_UNDER: 0.5, K_BOARD: 0.8, K_BOARDB: 0.5, K_MAST: 0.6, K_LAMP: 1.0, K_SCREEN: 0.3, K_SFRAME: 0.4,
          K_TUNNEL: 0.3, K_GROUND: 0.45}
# the bowl plan (must match stadium_blender.py)
A0, B0, NEXP = 63.0, 45.0, 4.5

BAYER4 = (np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) + 0.5) / 16.0
JJ, II = np.mgrid[0:H, 0:W]
BAY = BAYER4[JJ % 4, II % 4]


def hsh(*a):
    """integer hash -> [0,1) (vectorised)"""
    h = np.uint64(1469598103934665603)
    out = np.full(np.broadcast(*a).shape, h, dtype=np.uint64)
    for x in a:
        out = (out ^ np.asarray(x).astype(np.int64).astype(np.uint64)) * np.uint64(1099511628211)
        out ^= out >> np.uint64(29)
    return (out & np.uint64(0xFFFFFF)).astype(np.float64) / float(0x1000000)


def vnoise(scale, seed):
    """smooth value noise over the 960x540 grid, roughly in [-1, 1]"""
    gw, gh = int(W / scale) + 3, int(H / scale) + 3
    rng = np.random.default_rng(seed)
    g = rng.uniform(-1, 1, (gh, gw)).astype(np.float32)
    return cv2.resize(g, (int(gw * scale), int(gh * scale)), interpolation=cv2.INTER_CUBIC)[:H, :W].astype(np.float64)


def dq(s, n):
    """ordered-dither a continuous ramp position s into an integer index 0..n-1"""
    i = np.floor(s); f = s - i
    return np.clip(i + (f > BAY), 0, n - 1).astype(int)


def ramp_pick(ramp, idx):
    return np.asarray(ramp, np.uint8)[idx]


def superellipse_arc(d, n=4096):
    """arc length table for the ring at offset d: (u_table, s_table) with u = 0 far centre, s signed metres"""
    t = np.linspace(-math.pi, math.pi, n + 1)
    c, s = np.cos(t), np.sin(t)
    x = (A0 + d) * np.sign(c) * np.abs(c) ** (2 / NEXP); y = (B0 + d) * np.sign(s) * np.abs(s) ** (2 / NEXP)
    seg = np.hypot(np.diff(x), np.diff(y)); acc = np.concatenate([[0], np.cumsum(seg)])
    u = t / (2 * math.pi)                 # -0.5..0.5, 0 = far centre (+x), +0.25 = screen right (+y)
    acc -= np.interp(0.0, u, acc)
    return u, acc, acc[-1] - acc[0]


# ------------------------------------------------------------------------------------------- pixel font
FONT = {
    'A': '01110 10001 10001 11111 10001 10001 10001', 'B': '11110 10001 11110 10001 10001 10001 11110',
    'C': '01111 10000 10000 10000 10000 10000 01111', 'D': '11110 10001 10001 10001 10001 10001 11110',
    'E': '11111 10000 11110 10000 10000 10000 11111', 'F': '11111 10000 11110 10000 10000 10000 10000',
    'G': '01111 10000 10000 10111 10001 10001 01111', 'H': '10001 10001 11111 10001 10001 10001 10001',
    'I': '11111 00100 00100 00100 00100 00100 11111', 'K': '10001 10010 11100 10010 10001 10001 10001',
    'L': '10000 10000 10000 10000 10000 10000 11111', 'M': '10001 11011 10101 10001 10001 10001 10001',
    'N': '10001 11001 10101 10011 10001 10001 10001', 'O': '01110 10001 10001 10001 10001 10001 01110',
    'P': '11110 10001 10001 11110 10000 10000 10000', 'Q': '01110 10001 10001 10001 10101 10010 01101',
    'R': '11110 10001 10001 11110 10010 10001 10001', 'S': '01111 10000 01110 00001 00001 00001 11110',
    'T': '11111 00100 00100 00100 00100 00100 00100', 'U': '10001 10001 10001 10001 10001 10001 01110',
    'V': '10001 10001 10001 10001 01010 01010 00100', 'X': '10001 01010 00100 00100 01010 10001 10001',
    'Z': '11111 00010 00100 01000 10000 10000 11111', 'Y': '10001 01010 00100 00100 00100 00100 00100',
    '9': '01110 10001 01111 00001 00001 00010 01100', '8': '01110 10001 01110 10001 10001 10001 01110',
    ' ': '00000 00000 00000 00000 00000 00000 00000', '-': '00000 00000 00000 11111 00000 00000 00000',
}


def text_bitmap(txt, sx=1, sy=1):
    rows = []
    glyphs = [np.array([[c == '1' for c in r] for r in FONT[ch].split()]) for ch in txt.upper()]
    bm = np.concatenate([np.pad(g, ((0, 0), (0, 1))) for g in glyphs], 1)[:, :-1]
    return np.kron(bm, np.ones((sy, sx), bool))


# invented brands only (no real marks): (text, background, ink, accent)
BRANDS = [
    ('VOLTARI', (24, 40, 120), (250, 250, 250), (240, 200, 40)),
    ('LUMIOR', (250, 214, 40), (30, 30, 40), (200, 40, 40)),
    ('CAFE MARCEL', (110, 40, 30), (250, 230, 190), (250, 230, 190)),
    ('TELE SOLEIL', (240, 120, 20), (255, 255, 255), (40, 40, 120)),
    ('PNEUS ROCA', (20, 20, 24), (250, 220, 40), (250, 220, 40)),
    ('AQUAFLO', (40, 150, 220), (255, 255, 255), (20, 60, 140)),
    ('ZEPHIRO', (230, 230, 230), (200, 20, 40), (20, 20, 120)),
    ('COUPE 98', (16, 40, 100), (250, 250, 250), (220, 30, 40)),
    ('GALOPIN', (20, 120, 60), (255, 240, 80), (255, 255, 255)),
    ('KRONO 98', (200, 20, 30), (255, 255, 255), (255, 255, 255)),
]


def board_atlas(total_m, ppm=10, h=11):
    """the whole run of boards as one strip: ppm pixels a metre, h pixels tall (0.9 m)"""
    Wd = int(total_m * ppm) + 1
    img = np.zeros((h, Wd, 3), np.uint8)
    panel = 9.0
    n = int(math.ceil(total_m / panel))
    for i in range(n):
        x0, x1 = int(i * panel * ppm), int(min(total_m, (i + 1) * panel) * ppm)
        name, bg, ink, acc = BRANDS[(i * 7 + 3) % len(BRANDS)]
        img[:, x0:x1] = bg
        img[0, x0:x1] = acc; img[-1, x0:x1] = tuple(int(c * 0.6) for c in bg)
        bm = text_bitmap(name)
        bh, bw = bm.shape
        if bw > (x1 - x0) - 4:
            bm = bm[:, :(x1 - x0) - 4]; bw = bm.shape[1]
        ox, oy = x0 + ((x1 - x0) - bw) // 2, (h - bh) // 2
        sub = img[oy:oy + bh, ox:ox + bw]
        sub[bm] = ink
        img[:, x0] = (12, 12, 16)
    return img


# ------------------------------------------------------------------------------------------- main painter
def paint(render_dir):
    cam = load_cam()
    scene = json.load(open(os.path.join(render_dir, 'scene.json')))
    idr = cv2.imread(os.path.join(render_dir, 'id.png'), cv2.IMREAD_UNCHANGED)[..., ::-1].astype(np.float64) / 65535.0
    kind = np.rint(idr[..., 0] * 32).astype(int)
    U = idr[..., 1]; V = idr[..., 2]
    uu = U - 0.5                                 # 0 = far end centre, +0.25 screen right, -0.25 screen left
    clay = np.asarray(Image.open(os.path.join(render_dir, 'clay.png')).convert('L'), np.float64) / 255.0
    clay = clay.reshape(H, 2, W, 2).mean((1, 3))
    alb = np.vectorize(lambda k: ALBEDO.get(int(k), 0.5))(kind)
    irr = (clay ** 2.2) / (alb ** 1.0)
    lit_ref = np.percentile(irr[(kind == K_LOWER) | (kind == K_UPPER)], 92)
    light = np.clip(irr / lit_ref, 0, 1.4)       # ~1 in sunlight, ~0.25-0.45 in roof shadow

    base = np.zeros((H, W, 3), np.uint8)
    tint = np.zeros((H, W, 4), np.uint8)
    # v0.16 the living crowd (stadium_crowd.png): every pixel of a fan, for the game to move in pixel steps.
    # R = the fan's own random byte (all his pixels share it), G = part (1 body, 2 head) + 4 upper tier + 8 neutral shirt,
    # B = where round the bowl (0..255, 128 = the far end's middle) for waves, A = 255 on a fan
    crowd = np.zeros((H, W, 4), np.uint8)
    blot = vnoise(14, 1) * 0.6 + vnoise(5, 2) * 0.4    # painterly low-frequency variation
    fleck = hsh(JJ, II, 7)

    def put(mask, rgb):
        base[mask] = rgb[mask] if rgb.ndim == 3 else rgb

    # shade level shared by base greys and the tint B channel: 5 posterised levels, ordered-dithered
    SHADE_B = np.array([60, 84, 108, 128, 150])
    shade_pos = np.clip((light - 0.18) / (1.05 - 0.18), 0, 1) * 3.6 + 0.2 + blot * 0.35
    shade_i = dq(shade_pos, 5)

    # ---------------------------------------------------------------- stands (crowd)
    for tier, kk in ((0, K_LOWER), (1, K_UPPER)):
        m = kind == kk
        dmid = 10.5 if tier == 0 else 34.5
        ut, st, per = superellipse_arc(dmid)
        s = np.interp(uu, ut, st)                         # signed arc metres from the far centre
        NR = 26 if tier == 0 else 27
        rowf = V * NR
        row = np.floor(rowf).astype(int); rf = rowf - row
        colf = s / 0.55
        col = np.floor(colf).astype(int); cf = colf - col
        SECT = 12.0
        sect = np.floor(s / SECT + 0.5).astype(int)
        aisle = np.abs(s - sect * SECT) < 0.65
        # seat-colour pattern per tier, 1998 club style
        if tier == 0:
            pat_primary = (sect % 2 == 0)                 # alternating blocks between the stairways
        else:
            band = (row % 9 >= 6)                          # upper tier: primary with secondary hoops of 3 rows
            pat_primary = ~band
        occ = 0.95 if tier == 0 else 0.86 - 0.18 * np.clip((V - 0.75) / 0.25, 0, 1)
        h1 = hsh(row, col, 11 + tier); h2 = hsh(row, col, 23 + tier); h3 = hsh(row, col, 37 + tier)
        fan = (h1 < occ) & ~aisle
        # where in the seat the pixel lands
        gap = rf < 0.16
        head = (rf > 0.64) & (np.abs(cf - 0.5) < 0.32)
        body = ~gap & ~head
        # shirts: most follow the block colour, some wear the other, some neutral colours
        follow = h2 < 0.66
        other = (h2 >= 0.66) & (h2 < 0.80)
        neutral = h2 >= 0.80
        shirt_primary = np.where(follow, pat_primary, ~pat_primary)
        sh = np.clip(shade_i - (h3 < 0.22) + (h3 > 0.93), 0, 4)
        GREY = np.array([[54, 56, 64], [86, 88, 98], [118, 120, 130], [150, 152, 160], [178, 180, 188]])
        SEAT = np.array([[50, 54, 62], [76, 80, 90], [104, 108, 118], [128, 132, 142], [150, 154, 164]])
        STEP = np.array([[26, 26, 34], [38, 38, 48], [50, 52, 62], [64, 66, 76], [78, 80, 90]])
        CONC = np.array([[70, 72, 80], [98, 100, 108], [128, 130, 136], [160, 160, 164], [190, 190, 192]])
        NEUT = np.array([[236, 236, 230], [36, 44, 96], [186, 40, 40], [226, 194, 60], [28, 28, 32], [110, 160, 214], [236, 236, 230], [200, 110, 30]])
        SKIN = np.array([[218, 182, 156], [188, 146, 118], [140, 102, 80], [98, 70, 56], [204, 170, 146]])
        HAIR = np.array([[40, 28, 20], [72, 50, 30], [206, 176, 96], [20, 20, 24], [120, 70, 40]])
        rgb = np.zeros((H, W, 3), np.uint8)
        A = np.zeros((H, W), np.uint8); R = np.zeros((H, W), np.uint8); G = np.zeros((H, W), np.uint8)
        Bv = SHADE_B[sh].astype(np.uint8)
        # empty seats and fans' bodies in team colours
        seat_px = m & ~aisle & ~fan & ~gap
        teamshirt = m & fan & body & (follow | other)
        team = seat_px | teamshirt
        prim = np.where(seat_px, pat_primary, shirt_primary)
        rgb[seat_px] = SEAT[sh][seat_px]
        rgb[teamshirt] = GREY[sh][teamshirt]
        A[team] = 255; R[team & prim] = 255; G[team & ~prim] = 255
        # neutral shirts (colour flecks), heads, gaps, stairways: base only
        ne = m & fan & body & neutral
        dim = np.clip(sh, 1, 4)[..., None] / 4.0
        rgb[ne] = (NEUT[(h3 * 8).astype(int) % 8] * (0.55 + 0.45 * dim))[ne]
        hd = m & fan & head
        is_hair = (rf > 0.86) | (h3 > 0.8)
        hv = np.where(is_hair[..., None], HAIR[(h1 * 50).astype(int) % 5], SKIN[(h2 * 50).astype(int) % 5]) * (0.6 + 0.4 * dim)
        rgb[hd] = hv[hd]
        g = m & gap & ~aisle
        rgb[g] = STEP[sh][g]
        ai = m & aisle
        rgb[ai] = CONC[np.clip(sh + (rf < 0.3) * -1, 0, 4)][ai]
        # vomitories: dark mouths in the lower tier at every other stairway
        if tier == 0:
            vom = m & (np.abs(s - sect * SECT) < 1.6) & (sect % 2 == 1) & (V > 0.52) & (V < 0.63)
        else:
            vom = m & (np.abs(s - sect * SECT) < 1.6) & (sect % 3 == 0) & (V < 0.07)
        rgb[vom] = (18, 18, 24); A[vom] = 0
        rgb[vom & (V > (0.615 if tier == 0 else 0.06))] = (60, 62, 70)
        base[m] = rgb[m]
        tint[m, 0] = R[m]; tint[m, 1] = G[m]; tint[m, 2] = Bv[m]; tint[m, 3] = A[m]
        cm = m & fan & (head | body) & ~vom & ~gap
        crowd[cm, 0] = (hsh(row, col, 61 + tier) * 255).astype(np.uint8)[cm]
        crowd[cm, 1] = (np.where(head, 2, 1) + tier * 4 + np.where(neutral, 8, 0)).astype(np.uint8)[cm]
        crowd[cm, 2] = np.clip(np.rint((uu + 0.5) * 255), 0, 255).astype(np.uint8)[cm]
        crowd[cm, 3] = 255

    # ---------------------------------------------------------------- walls, boxes, banners
    def concrete(mask, ramp, extra=0.0):
        s_ = np.clip(light * 2.6 + 0.4 + blot * 0.5 + extra, 0, len(ramp) - 1)
        idx = dq(s_, len(ramp))
        base[mask] = np.asarray(ramp, np.uint8)[idx][mask]

    ut, st, _ = superellipse_arc(0.0)
    s_front = np.interp(uu, ut, st)
    m = kind == K_FRONT
    concrete(m, [(28, 32, 48), (40, 46, 66), (54, 62, 86), (70, 80, 106)])
    m = kind == K_FLAT
    concrete(m, [(84, 86, 94), (112, 114, 120), (140, 142, 146), (168, 170, 172)])
    m = kind == K_BACK
    concrete(m, [(56, 60, 72), (78, 82, 94), (100, 104, 116), (124, 128, 138)])
    vents = m & (np.abs(((s_front / 6.0) % 1.0) - 0.5) < 0.12) & (V > 0.3) & (V < 0.7)
    base[vents] = (24, 26, 34)

    # hospitality boxes: a glass ribbon, mullions, lit interiors
    ut2, st2, _ = superellipse_arc(22.4)
    s_box = np.interp(uu, ut2, st2)
    m = kind == K_BOXES
    glass = m & (V > 0.18) & (V < 0.78)
    concrete(m & ~glass, [(70, 72, 82), (98, 100, 110), (128, 130, 138), (156, 158, 164)])
    gl = np.clip(light * 1.6 + blot * 0.4, 0, 2.99)
    GL = np.array([[18, 26, 48], [30, 44, 76], [48, 66, 104]])
    base[glass] = GL[dq(gl, 3)][glass]
    mull = glass & (np.abs(((s_box / 2.2) % 1.0) - 0.5) > 0.42)
    base[mull] = (120, 126, 140)
    lamp = glass & (hsh(np.floor(s_box / 2.2), 5) < 0.45) & (V > 0.36) & (V < 0.5) & ~mull
    base[lamp] = np.where((fleck[lamp] < 0.5)[:, None], np.array([232, 200, 120]), np.array([180, 150, 90]))

    # supporter banners: on the lower tier's front wall and hung over the boxes; team colours via the tint layer
    def banners(mask, s_arr, v_arr, every, wmin, wmax, v0, v1, seed):
        idx = np.floor(s_arr / every).astype(int)
        h_a = hsh(idx, seed); h_b = hsh(idx, seed + 1); h_c = hsh(idx, seed + 2)
        w = wmin + (wmax - wmin) * h_a
        x = s_arr - idx * every - (every - w) * 0.5           # 0..w inside the banner
        inb = mask & (x >= 0) & (x < w) & (v_arr >= v0) & (v_arr < v1) & (h_c < 0.8)
        fx = x / np.maximum(w, 1e-6); fy = (v_arr - v0) / (v1 - v0)
        style = (h_b * 5).astype(int)
        # 0 horizontal halves, 1 vertical tricolour (P / white / S), 2 primary with secondary border, 3 hoops, 4 white with primary text strokes
        prim = np.zeros_like(fx, bool); white = np.zeros_like(fx, bool); sec = np.zeros_like(fx, bool)
        s0 = style == 0; prim |= s0 & (fy >= 0.5); sec |= s0 & (fy < 0.5)
        s1 = style == 1; prim |= s1 & (fx < 0.34); white |= s1 & (fx >= 0.34) & (fx < 0.66); sec |= s1 & (fx >= 0.66)
        s2 = style == 2; brd = (fx < 0.08) | (fx > 0.92) | (fy < 0.18) | (fy > 0.82); sec |= s2 & brd; prim |= s2 & ~brd
        s3 = style == 3; hp = (np.floor(fy * 4) % 2) == 0; prim |= s3 & hp; sec |= s3 & ~hp
        s4 = style == 4; strokes = (np.abs(fy - 0.5) < 0.22) & (fx > 0.1) & (fx < 0.9) & (hsh(np.floor(fx * w * 3), idx, 3) < 0.7)
        prim |= s4 & strokes; white |= s4 & ~strokes
        team = inb & (prim | sec)
        wl = np.clip(light, 0.35, 1.2)
        base[inb & white] = np.clip(np.array([236, 236, 228]) * wl[..., None], 0, 255).astype(np.uint8)[inb & white]
        base[team] = (np.array([150, 152, 160]) * np.clip(wl, 0.4, 1.0)[..., None]).astype(np.uint8)[team]
        fold = (np.floor(fx * w * 1.4) % 2 == 0)
        bshade = np.where(fold, SHADE_B[np.clip(shade_i, 1, 4)], SHADE_B[np.clip(shade_i - 1, 0, 4)])
        tint[team, 0] = np.where(prim, 255, 0)[team]; tint[team, 1] = np.where(prim, 0, 255)[team]
        tint[team, 2] = bshade[team]; tint[team, 3] = 255
        edge = inb & ((x < 0.25) | (x > w - 0.25))
        base[edge] = (30, 30, 36); tint[edge, 3] = 0
        return inb

    banners(kind == K_FRONT, s_front, V, 7.5, 3.0, 6.0, 0.12, 0.95, 101)
    banners(kind == K_BOXES, s_box, V, 19.0, 6.0, 11.0, 0.1, 0.9, 211)

    # ---------------------------------------------------------------- roof
    ut3, st3, _ = superellipse_arc(30.0)
    s_roof = np.interp(uu, ut3, st3)
    m = kind == K_ROOF
    rs = np.clip(light * 2.4 + 0.9 + blot * 0.25, 0, 3.999)
    RM = np.array([[132, 138, 152], [168, 174, 186], [204, 208, 216], [232, 234, 238]])
    base[m] = RM[dq(rs, 4)][m]
    rib = m & (np.abs(((V * 6.0) % 1.0) - 0.5) > 0.45)
    base[rib] = (base[rib].astype(int) * 0.86).astype(np.uint8)
    seam = m & (np.abs(((s_roof / 7.0) % 1.0) - 0.5) > 0.44)
    base[seam] = (base[seam].astype(int) * 0.78).astype(np.uint8)
    m = kind == K_UNDER
    concrete(m, [(30, 32, 42), (44, 46, 58), (60, 62, 76)])
    m = kind == K_FASCIA
    ut4, st4, _ = superellipse_arc(13.0)
    s_fas = np.interp(uu, ut4, st4)
    concrete(m, [(40, 44, 58), (60, 64, 80), (84, 88, 104)])
    lamps = m & (np.abs(((s_fas / 3.2) % 1.0) - 0.5) > 0.38) & (V < 0.55)
    base[lamps] = (255, 248, 214)
    # floodlight glow: a dithered warm halo around each lamp
    glow = cv2.GaussianBlur(lamps.astype(np.float32), (0, 0), 2.2) * 3.0
    gmask = (glow > BAY * 1.2) & ~lamps & (kind != K_GROUND) & (kind > 0)
    base[gmask] = np.clip(base[gmask].astype(int) * 0.5 + np.array([255, 236, 180]) * 0.5, 0, 255).astype(np.uint8)
    tint[gmask, 3] = (tint[gmask, 3] * 0.5).astype(np.uint8)

    # ---------------------------------------------------------------- boards, screen, frames, masts
    total = scene['boards_total_m']
    atlas = board_atlas(total)
    m = kind == K_BOARD
    ax = np.clip((U * total * 10).astype(int), 0, atlas.shape[1] - 1)
    ay = np.clip(((1 - V) * atlas.shape[0]).astype(int), 0, atlas.shape[0] - 1)
    bc = atlas[ay, ax].astype(np.float64) * np.clip(0.55 + 0.45 * light, 0.5, 1.05)[..., None]
    base[m] = np.clip(bc, 0, 255).astype(np.uint8)[m]
    base[kind == K_BOARDB] = (26, 30, 40)
    back = m & (U > scene['boards_near_from'])
    BK = np.array([[30, 34, 46], [44, 48, 62]])
    base[back] = BK[((np.floor(U * total / 1.2) % 2) == 0).astype(int)][back]
    base[back & (V > 0.8)] = (60, 64, 80)

    m = kind == K_SCREEN
    base[m] = (14, 16, 22)
    # top band: the team's colours (tint), bottom: amber dot-matrix COUPE 98
    top = m & (V > 0.62)
    stripe = (np.floor(U * 9) % 2 == 0)
    tint[top, 0] = np.where(stripe, 255, 0)[top]; tint[top, 1] = np.where(stripe, 0, 255)[top]
    tint[top, 2] = 150; tint[top, 3] = 255
    base[top] = (150, 150, 150)
    txt = text_bitmap('COUPE 98')
    th_, tw_ = txt.shape
    tx = ((U - 0.08) / 0.84 * tw_).astype(int); ty = ((0.56 - V) / 0.42 * th_).astype(int)
    inside = m & (tx >= 0) & (tx < tw_) & (ty >= 0) & (ty < th_)
    on = np.zeros_like(m)
    on[inside] = txt[ty[inside], tx[inside]]
    base[on] = (255, 176, 40)
    base[m & ~on & ~top & (BAY < 0.25)] = (40, 30, 18)
    sf = kind == K_SFRAME
    base[sf] = (58, 64, 82)
    rim = sf & ~np.roll(sf, 1, axis=0)
    base[rim] = (132, 140, 160)
    base[kind == K_TUNNEL] = (14, 14, 20)
    base[kind == K_MAST] = (110, 116, 128)
    base[kind == K_LAMP] = (255, 248, 220)
    base[kind == 0] = (96, 120, 168)

    # ---------------------------------------------------------------- pitch, lines, goals (analytic)
    paint_pitch(cam, kind, light, base, tint)

    # ---------------------------------------------------------------- flag rect: the far stand's upper tier, right of centre
    ut_, st_, _ = superellipse_arc(34.5)
    s_up = np.interp(uu, ut_, st_)
    cand = (kind == K_UPPER) & (s_up > 13.0) & (s_up < 27.0) & (V > 0.30) & (V < 0.72)
    cand &= JJ >= 58                 # v0.16: below the screen's 101-unit header bar (the zoomed camera puts this tier at the top)
    if cand.sum() < 600:
        # v0.16: the zoomed camera sees only the foot of the upper tier: the far lower tier's back rows hold it up instead
        ut5, st5, _ = superellipse_arc(10.5)
        s_lo = np.interp(uu, ut5, st5)
        cand = (kind == K_LOWER) & (s_lo > 9.0) & (s_lo < 30.0) & (V > 0.5) & (V < 0.97) & (JJ >= 58)
    ys, xs = np.nonzero(cand)
    x0, x1, y0, y1 = xs.min(), xs.max(), ys.min(), ys.max()
    # 3:2, centred in the patch, a whole number of pixels
    hh = min(y1 - y0 + 1, int((x1 - x0 + 1) / 1.5)); ww = int(round(hh * 1.5))
    cxp, cyp = (x0 + x1) // 2, (y0 + y1) // 2
    fr = [int(cxp - ww // 2), int(cyp - hh // 2), int(ww), int(hh)]
    fx0, fy0, fw, fh = fr
    # base: a pale draped cloth with fold shading and a dark outline one pixel outside; the game paints the flag inside
    yy, xx = np.mgrid[fy0:fy0 + fh, fx0:fx0 + fw]
    fold = np.sin((xx - fx0) / fw * math.pi * 3.0 + (yy - fy0) / fh * 0.8)
    cloth = np.where(fold[..., None] > 0.3, np.array([226, 226, 220]), np.where(fold[..., None] > -0.4, np.array([204, 204, 200]), np.array([176, 176, 174])))
    base[fy0 - 1:fy0 + fh + 1, fx0 - 1:fx0 + fw + 1] = (20, 20, 26)
    base[fy0:fy0 + fh, fx0:fx0 + fw] = cloth.astype(np.uint8)
    tint[fy0 - 1:fy0 + fh + 1, fx0 - 1:fx0 + fw + 1, 3] = 0
    # two poles holding it up
    for px_ in (fx0 - 2, fx0 + fw + 1):
        base[fy0 - 3:fy0 + fh + 2, px_] = (210, 210, 214)
        tint[fy0 - 3:fy0 + fh + 2, px_, 3] = 0
    crowd[fy0 - 3:fy0 + fh + 2, fx0 - 2:fx0 + fw + 2] = 0      # nobody to move behind the flag
    fold_px = {'x': fx0, 'y': fy0, 'w': fw, 'h': fh}
    return base, tint, fold_px, crowd, kind, light


# ------------------------------------------------------------------------------------------- v0.16 light
def light_map(render_dir, kind):
    """stadium_light.png: what the game multiplies the composited stadium by (RGB, 128 = 1.0): a floodlit evening.
    The floodlights' pools on the pitch (flood.png, blurred soft), darker stands, a vignette round the middle of the
    pitch, warm light and cool shade; ordered-dithered in 1/32 steps so it stays pixel art."""
    fl = cv2.imread(os.path.join(render_dir, 'flood.png'), cv2.IMREAD_UNCHANGED).astype(np.float64) / 65535.0
    alb = np.vectorize(lambda k: ALBEDO.get(int(k), 0.5))(kind)
    irr = fl.mean(2) / np.maximum(alb, 0.2)
    pitch = kind == K_GROUND
    irr /= max(1e-6, np.percentile(irr[pitch], 96))
    soft = cv2.GaussianBlur(irr.astype(np.float32), (0, 0), 22).astype(np.float64)
    soft = soft / max(1e-6, np.percentile(soft[pitch], 97))
    pool = np.clip(soft, 0, 1.25)
    m = np.where(pitch, 0.80 + 0.30 * pool, 0.62 + 0.30 * np.clip(pool, 0, 1))
    # vignette: an ellipse round the formation's middle (x 1234, y 600 in 1920 units)
    vx = (II + 0.5 - 617.0) / 470.0; vy = (JJ + 0.5 - 300.0) / 330.0
    r = np.sqrt(vx * vx + vy * vy)
    vig = 1.0 - 0.38 * np.clip((r - 0.55) / 0.75, 0, 1) ** 1.5
    m = m * vig
    t = np.clip((m - 0.72) / 0.42, 0, 1)[..., None]
    cool = np.array([0.88, 0.94, 1.10]); warm = np.array([1.07, 1.01, 0.90])
    rgb = m[..., None] * (cool * (1 - t) + warm * t)
    steps = rgb * 32.0
    q = np.floor(steps) + ((steps - np.floor(steps)) > BAY[..., None])
    return np.clip(q * 4.0, 0, 255).astype(np.uint8)


def beams_map(render_dir):
    """stadium_beams.png: the floodlights' shafts in the haze (Blender beams_<bank>.png), one bank a channel (R the far
    roof, G the right, B the left), each 0..255 in 8 ordered-dithered levels. The game adds them over the stadium, each
    bank breathing on its own."""
    out = np.zeros((H, W, 3), np.uint8)
    for b in range(3):
        a = cv2.imread(os.path.join(render_dir, f'beams_{b}.png'), cv2.IMREAD_UNCHANGED).astype(np.float64) / 65535.0
        a = cv2.GaussianBlur(a.mean(2).astype(np.float32), (0, 0), sigmaX=1.2, sigmaY=3.0).astype(np.float64)
        a = np.clip(a / max(1e-9, np.percentile(a, 99.6)), 0, 1) ** 0.85
        # the haze slabs end in straight sides: feather every edge of the lit area over ~24 px so no hard line shows
        # (the frame's own border is not an edge: a shaft running off screen stays lit to it)
        lit = (a > 0.03).astype(np.uint8)
        dist = cv2.distanceTransform(lit, cv2.DIST_L2, 5)
        f = np.clip(dist / 24.0, 0, 1)
        a *= f * f * (3 - 2 * f)
        out[..., b] = (dq(a * 7.0, 8) * (255 // 7)).astype(np.uint8)
    return out


def lit_preview(img, light, beams, k=(0.55, 0.45, 0.45)):
    """what the game shows (still): img x light / 128 + the beams (warm white) at strengths k"""
    o = img.astype(np.float64) * light.astype(np.float64) / 128.0
    add = sum(beams[..., b].astype(np.float64)[..., None] * k[b] for b in range(3)) * np.array([1.0, 0.94, 0.80]) * 0.55
    return np.clip(o + add, 0, 255).astype(np.uint8)


def paint_pitch(cam, kind, light, base, tint):
    f, r, u = basis(cam['eye'], cam['target'])
    e = np.asarray(cam['eye'], float); foc = cam['focal_px']

    def ground(dx, dy):
        """world X, Y on z=0 for the 960 grid pixel (i + 0.5 + dx, j + 0.5 + dy)"""
        px = (II + 0.5 + dx) * 2.0; py = (JJ + 0.5 + dy) * 2.0
        a = (px - cam['cx']) / foc; b = -(py - cam['cy']) / foc
        D = f[None, None] + a[..., None] * r + b[..., None] * u
        t = -e[2] / D[..., 2]
        return e[0] + t * D[..., 0], e[1] + t * D[..., 1], t * np.linalg.norm(D, axis=-1)

    X, Y, dist = ground(0, 0)
    Xu, Yu, _ = ground(0, -0.5); Xd, Yd, _ = ground(0, 0.5); Xl, Yl, _ = ground(-0.5, 0); Xr, Yr, _ = ground(0.5, 0)
    g = (kind == K_GROUND)
    fpx = np.abs(Xd - Xu)                       # metres of X a pixel covers vertically

    # ISS-style mowing: 18 stripes across the pitch (the halfway line on a stripe edge), dithered edges
    STRIPE = 105.0 / 18.0
    p = (X + 52.5) / STRIPE
    idx = np.floor(p); fr = p - idx
    dist_edge = np.minimum(fr, 1 - fr) * STRIPE
    band = np.maximum(0.45, 1.3 * fpx)
    own = 0.5 + 0.5 * np.clip(dist_edge / band, 0, 1)
    light_stripe = (idx % 2 == 0)
    is_light = np.where(own > BAY, light_stripe, ~light_stripe)
    LIGHT = [(60, 154, 40), (78, 178, 50), (100, 198, 64), (130, 212, 84)]
    DARK = [(28, 100, 28), (36, 118, 32), (48, 136, 38), (62, 152, 46)]
    hf = hsh(JJ, II, 3)
    tex = vnoise(3, 9) * 0.45 + vnoise(9, 10) * 0.3
    gs = 1.15 + tex + (hf - 0.5) * 0.9
    shadow = np.clip((light - 0.55) * 1.2, -1.2, 0)
    gs = gs + shadow
    gi = dq(np.clip(gs, 0, 3), 4)
    col = np.where(is_light[..., None], np.asarray(LIGHT, np.uint8)[gi], np.asarray(DARK, np.uint8)[gi])
    # outside the boards: darker unstriped grass
    outer = (np.abs(X) > 57.2) | (np.abs(Y) > 38.2)
    OUT = [(24, 78, 30), (32, 94, 34), (42, 108, 40)]
    oi = dq(np.clip(0.9 + tex + (hf - 0.5) * 0.7 + shadow, 0, 2), 3)
    col = np.where(outer[..., None], np.asarray(OUT, np.uint8)[oi], col)
    base[g] = col[g]
    tint[g] = 0

    # ---- lines: a pixel is on a line if the line's signed distance changes sign across the pixel
    # (tested along the axis where it changes fastest), widened by the line's half width
    WL = 0.07
    lines = np.zeros((H, W), bool)

    def line_field(fn, mask_fn):
        fc = fn(X, Y)
        fu, fd, fl, frr = fn(Xu, Yu), fn(Xd, Yd), fn(Xl, Yl), fn(Xr, Yr)
        vert = np.abs(fd - fu) >= np.abs(frr - fl)
        lo = np.where(vert, np.minimum(fu, fd), np.minimum(fl, frr))
        hi = np.where(vert, np.maximum(fu, fd), np.maximum(fl, frr))
        return (lo <= WL) & (hi >= -WL) & mask_fn(X, Y)

    HL, HW = 52.5, 34.0
    segs = []
    # goal lines, halfway, boxes (constant X)
    for x0, ylim in [(-HL, HW), (HL, HW), (0.0, HW), (-HL + 16.5, 20.16), (HL - 16.5, 20.16), (-HL + 5.5, 9.16), (HL - 5.5, 9.16)]:
        segs.append((lambda X_, Y_, x0=x0: X_ - x0, lambda X_, Y_, yl=ylim: np.abs(Y_) <= yl + WL))
    # touchlines and box sides (constant Y)
    for y0, xa, xb in [(-HW, -HL, HL), (HW, -HL, HL)] + [(sy * 20.16, sx * HL, sx * (HL - 16.5)) for sx in (-1, 1) for sy in (-1, 1)] + \
            [(sy * 9.16, sx * HL, sx * (HL - 5.5)) for sx in (-1, 1) for sy in (-1, 1)]:
        lo_, hi_ = min(xa, xb), max(xa, xb)
        segs.append((lambda X_, Y_, y0=y0: Y_ - y0, lambda X_, Y_, lo_=lo_, hi_=hi_: (X_ >= lo_ - WL) & (X_ <= hi_ + WL)))
    # centre circle, penalty arcs, corner arcs
    segs.append((lambda X_, Y_: np.hypot(X_, Y_) - 9.15, lambda X_, Y_: np.ones_like(X_, bool)))
    for sx in (-1, 1):
        segs.append((lambda X_, Y_, sx=sx: np.hypot(X_ - sx * (HL - 11), Y_) - 9.15, lambda X_, Y_, sx=sx: sx * X_ < HL - 16.5))
        for sy in (-1, 1):
            segs.append((lambda X_, Y_, sx=sx, sy=sy: np.hypot(X_ - sx * HL, Y_ - sy * HW) - 1.0,
                         lambda X_, Y_, sx=sx, sy=sy: (sx * X_ <= HL) & (sy * Y_ <= HW)))
    for fn, mk in segs:
        lines |= line_field(fn, mk)
    # spots: the pixel under the centre spot and the penalty spots (2x1 when close)
    for sp in [(0, 0), (HL - 11, 0), (-HL + 11, 0)]:
        q, _ = project(cam, [[sp[0], sp[1], 0]])
        qx, qy = int(q[0, 0] / 2), int(q[0, 1] / 2)
        lines[qy, qx] = True
        if sp[0] < 0: lines[qy, qx + 1] = True
    lines &= g
    LW = np.array([236, 244, 230]); LWs = np.array([206, 220, 200])
    base[lines] = np.where((light[lines] < 0.5)[:, None], LWs, LW)

    # ---- goals: nets (ray-cast planes, a 12 cm mesh, dithered when finer than a pixel) and posts
    def rays(dx=0, dy=0):
        px = (II + 0.5 + dx) * 2.0; py = (JJ + 0.5 + dy) * 2.0
        a = (px - cam['cx']) / foc; b = -(py - cam['cy']) / foc
        return f[None, None] + a[..., None] * r + b[..., None] * u

    D = rays()
    np.seterr(divide='ignore', invalid='ignore')
    pixang = 2.0 / foc
    NET = np.array([214, 222, 220]); NETD = np.array([150, 160, 160])
    for sx in (1, -1):
        gx, bx = sx * HL, sx * (HL + 2.0)
        planes = []
        # back: X = bx, |Y| <= 3.66, 0 <= z <= 1.9 ; params (Y, z)
        planes.append(('x', bx, lambda P: (np.abs(P[..., 1]) <= 3.66) & (P[..., 2] >= 0) & (P[..., 2] <= 1.9), (1, 2)))
        # sides: Y = +-3.66, X between gx and bx, z under the slope
        for sy in (-1, 1):
            planes.append(('y', sy * 3.66, lambda P, gx=gx, bx=bx: (np.minimum(gx, bx) <= P[..., 0]) & (P[..., 0] <= np.maximum(gx, bx)) &
                           (P[..., 2] >= 0) & (P[..., 2] <= 2.44 - 0.54 * np.abs(P[..., 0] - gx) / 2.0), (0, 2)))
        # roof: from the crossbar (gx, 2.44) back to (bx, 1.9)
        planes.append(('roof', None, None, (0, 1)))
        net = np.zeros((H, W), bool); netd = np.zeros((H, W), bool); netdepth = np.full((H, W), np.inf)
        for kind_, c0, inside, (pa, pb) in planes:
            if kind_ == 'x':
                t = (c0 - e[0]) / D[..., 0]
            elif kind_ == 'y':
                t = (c0 - e[1]) / D[..., 1]
            else:
                # plane through (gx, y, 2.44) and (bx, y, 1.9): z = 2.44 - 0.27 * sx * (X - gx)
                k = -0.27 * sx
                t = (2.44 + k * (e[0] - gx) - e[2]) / (D[..., 2] - k * D[..., 0])
                inside = lambda P, gx=gx, bx=bx: (np.minimum(gx, bx) <= P[..., 0]) & (P[..., 0] <= np.maximum(gx, bx)) & (np.abs(P[..., 1]) <= 3.66)
            P = e + t[..., None] * D
            ok = (t > 0) & inside(P)
            fp = t * np.linalg.norm(D, axis=-1) * pixang
            cell = 0.12
            a_ = P[..., pa] / cell; b_ = P[..., pb] / cell
            da = np.abs(a_ - np.round(a_)) * cell; db = np.abs(b_ - np.round(b_)) * cell
            fine = fp > cell * 0.8
            mesh = np.where(fine, BAY < 0.22, (da < np.maximum(0.012, fp * 0.5)) | (db < np.maximum(0.012, fp * 0.5)))
            hit = ok & mesh
            net |= hit
            netd |= ok & ~mesh & ((II + JJ) % 2 == 0) & ~fine & (kind_ == 'x')
            netdepth = np.where(ok, np.minimum(netdepth, t), netdepth)
        # posts and crossbar in screen space
        posts = np.zeros((H, W), bool)
        for a3, b3 in [((gx, -3.66, 0), (gx, -3.66, 2.44)), ((gx, 3.66, 0), (gx, 3.66, 2.44)), ((gx, -3.66, 2.44), (gx, 3.66, 2.44))]:
            q, z = project(cam, np.array([a3, b3]))
            q = q / 2.0
            wpx = max(1.0, 0.12 / (float(z.mean()) * pixang))
            p0, p1 = q[0], q[1]
            dvec = p1 - p0; L2 = float(dvec @ dvec)
            cxp = II + 0.5; cyp = JJ + 0.5
            tt = np.clip(((cxp - p0[0]) * dvec[0] + (cyp - p0[1]) * dvec[1]) / L2, 0, 1)
            dd = np.hypot(cxp - (p0[0] + tt * dvec[0]), cyp - (p0[1] + tt * dvec[1]))
            posts |= dd <= max(0.5, wpx / 2)
        if sx == 1:   # far goal: nets behind the frame
            base[netd] = (np.asarray(base[netd], float) * 0.85).astype(np.uint8)
            base[net] = (np.asarray(base[net], float) * 0.35 + NET * 0.65).astype(np.uint8); base[posts] = (250, 250, 248)
        else:         # our goal: the net is between the camera and the frame
            base[posts] = (250, 250, 248)
            base[net] = np.where(posts[net][:, None], NET, NETD)
        tint[net | posts | netd] = 0


def composite(base, tint, primary, secondary):
    """THE formula (integer maths, per channel c; P, S = kit colours 0..255):
        kit_c = (R * P_c + G * S_c + 127) // 255
        lit_c = min(255, (kit_c * B + 64) // 128)
        out_c = (base_c * (255 - A) + lit_c * A + 127) // 255
    """
    b = base.astype(np.int64); t = tint.astype(np.int64)
    P = np.asarray(primary, np.int64); S = np.asarray(secondary, np.int64)
    kit = (t[..., 0:1] * P + t[..., 1:2] * S + 127) // 255
    lit = np.minimum(255, (kit * t[..., 2:3] + 64) // 128)
    A = t[..., 3:4]
    return ((b * (255 - A) + lit * A + 127) // 255).astype(np.uint8)


def hexrgb(h):
    h = h.lstrip('#'); return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def kit_colours(nation_id):
    """primary = home shirt; secondary = home trim, or the shorts when the trim is too close to the shirt"""
    d = json.load(open(os.path.join(ROOT, 'GameData', 'Nations', 'nations.json')))
    n = next(x for x in d['items'] if x['id'] == nation_id)
    k = n['kits']['home']
    P, T, Sh = hexrgb(k['shirt']), hexrgb(k['trim']), hexrgb(k['shorts'])
    S = T if sum(abs(a - b) for a, b in zip(P, T)) >= 90 else Sh
    return P, S


if __name__ == '__main__':
    rd = sys.argv[1]
    base, tint, flag, crowd, kind, _ = paint(rd)
    light = light_map(rd, kind)
    beams = beams_map(rd)
    os.makedirs(OUTDIR, exist_ok=True)
    Image.fromarray(base, 'RGB').save(os.path.join(OUTDIR, 'stadium_base.png'), optimize=True)
    Image.fromarray(tint, 'RGBA').save(os.path.join(OUTDIR, 'stadium_tint.png'), optimize=True)
    Image.fromarray(crowd, 'RGBA').save(os.path.join(OUTDIR, 'stadium_crowd.png'), optimize=True)
    Image.fromarray(light, 'RGB').save(os.path.join(OUTDIR, 'stadium_light.png'), optimize=True)
    Image.fromarray(beams, 'RGB').save(os.path.join(OUTDIR, 'stadium_beams.png'), optimize=True)
    print('crowd pixels', int((crowd[..., 3] > 0).sum()), 'light mean', float(light.mean()) / 128.0)
    json.dump({'comment': 'Rectangle (960x540 pixels, top-left x/y, width/height) on the far stand where the game paints the '
                          "nation's flag, 3:2. Multiply by 2 for 1920x1080 units. The tint layer's A is 0 inside it.",
               **flag}, open(os.path.join(OUTDIR, 'stadium_flag_rect.json'), 'w'), indent=2)
    print('flag rect', flag)
    prev = os.path.join(ROOT, 'ArtWork', 'coupe', 'squad3d_v015')
    os.makedirs(prev, exist_ok=True)
    for nid in ('france', 'brazil', 'germany', 'nigeria'):
        P, S = kit_colours(nid)
        out = composite(base, tint, P, S)
        Image.fromarray(out).save(os.path.join(prev, f'stadium_{nid}.png'))
        Image.fromarray(out).resize((1920, 1080), Image.NEAREST).save(os.path.join(prev, f'stadium_{nid}_1080.png'))
        Image.fromarray(lit_preview(out, light, beams)).resize((1920, 1080), Image.NEAREST).save(os.path.join(prev, f'stadium_{nid}_lit_1080.png'))
        print(nid, P, S)
