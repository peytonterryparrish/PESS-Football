"""v0.22.1 away23 (-pfnoawaykits23 puts the old away kits back): the nations' away kits, from the owner's 31 away sheets (13 Dec 2026,
"1998 world cup away kits", IMG_2715-2746; kept outside the repository). Until now all but Croatia's were derived from the home kits.
Same 64 x 64 strips, coordinates and layers as kits2 / kits3 (Tools/coupe/kits2_designs.py), at the scale the match draws them: the shirt is
about 27 x 25 pixels, so each sheet is drawn again by hand with what shows at that size. The crest is the two-colour dab the home kits have;
maker's marks, federation badges and the sheets' tournament logo are never drawn.

    python -I Tools/kits3/away23_designs.py [nation ...]   -> GameData/Kits/away23/<nation>_away.png and away23.json
Iran has no sheet (the owner's numbering skips IMG_2737) and keeps its kit. Pixel (0, 56) is the shirt's number colour as before; new: (1, 56)
magenta says (2, 56) is the shorts' number colour (PFNumber23.cpp reads both)."""
import json, os, sys
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(HERE, "..", "coupe"))
import kits2_designs as KD
from kits2_designs import Kit, hx, vstripes, band, sides, region, collar, checks, chevrons, crest, line, ring, sl_band, sl_zig, sl_flame
from kits3_designs import curve, side_panel, edge, teeth, sl_teeth
OUT = os.path.join(KD.ROOT, "GameData", "Kits", "away23")
W, K = "#F6F6F6", "#181818"
D = {}

def vneck(top, *rows):
    """the collar as the sheets draw it: its main colour over two rows, the V's stripes under it at the front"""
    L = [region(c, (lambda i: lambda p, v: abs(p) < 22 - 5 * i and .065 + .03 * i <= v < .10 + .03 * i - abs(p) * .0012)(i)) for i, c in enumerate(rows)]
    return L + [lambda p, v: top if v < .065 else None]
def both(col, pts, w): return [curve(col, pts, w), curve(col, [(-p, v) for p, v in pts], w)]
def cuffs(*bands):
    """bands round the cuff, (colour, width) from the cuff's edge upwards"""
    out = []; a = 1.01
    for c, w in bands: out.append(sl_band(c, a - w, a)); a -= w
    return out
def stripes(*bands, at=77.):
    """the stripes down the side of the shorts, (colour, degrees) from the front to the seam; the last one runs round the seam"""
    out = []; a = at
    for i, (c, w) in enumerate(bands): out.append(sides(c, a, a + w if i < len(bands) - 1 else 180 - at if a < 90 else a + w)); a += w
    return out
def tops(*bands):
    """the sock's bands from its top down, (colour, height)"""
    out = []; v = 0.
    for c, h in bands: out.append(band(c, v, v + h)); v += h
    return out
def sash(c1, c2, vl, vr, t1, t2):
    """two bands side by side across the front, from height vl at his right (the viewer's left) to vr at his left"""
    def f(p, v):
        if abs(p) > 100: return None
        d = v - (vl + (vr - vl) * (p + 90) / 180.)
        return c1 if 0 <= d < t1 else c2 if t1 <= d < t1 + t2 else None
    return f
def weave(col, per=.26, w=.08, slope=.42): return chevrons(col, per, w, slope, .34, 1.01, (-84, 84))
def add(nat, img, number, shorts_number, *a, **k):
    D[nat] = (Kit(*a, number=number, src="IMG_%d" % img, **k), hx(shorts_number))

# ---- blue, red and dark shirts
B = "#0C44C8"
add("brazil", 2715, W, B, B, [weave("#0A3AB0"), *vneck(W, W), crest("#F8DC1C", "#0A8A3C")], sleeve_l=cuffs((W, .10), (B, .05), (W, .05)), shorts=W,
    shorts_l=stripes((B, 5), (W, 4), (B, 6)), socks=B, socks_l=tops((W, .09), (B, .03), (W, .04)), trim=W)
B, O = "#0C46BE", "#F47018"
add("netherlands", 2731, W, W, B, [weave("#0A3AA4"), *vneck(W, W), region(O, lambda p, v: 24 < abs(p) < 40 and v < .065), crest(O, K)],
    sleeve_l=cuffs((W, .06), (O, .08), (W, .06)), shorts=B, shorts_l=stripes((W, 4), (O, 6), (W, 5)), socks=B, socks_l=tops((O, .06), (W, .04), (O, .03)), trim=O)
B, R = "#0C42C0", "#E02028"
add("paraguay", 2729, W, B, B, [sash(W, R, .36, .19, .09, .11), *vneck(W, W), region(R, lambda p, v: 24 < abs(p) < 40 and v < .065), crest("#F0C818", W)],
    sleeve_l=cuffs((B, .05), (W, .05), (R, .05), (W, .05)), shorts=W, shorts_l=stripes((B, 5), (W, 4), (R, 6)), socks=B,
    socks_l=tops((B, .03), (W, .04), (R, .04), (W, .04)), trim=W)
B, Y = "#0C36A8", "#F8DC18"
add("colombia", 2741, Y, B, B, [weave("#0A2E90"), *vneck(Y, Y), region(R, lambda p, v: 24 < abs(p) < 42 and v < .065), crest(Y, R)],
    sleeve_l=cuffs((Y, .07), (R, .07), (Y, .06)), shorts=W, shorts_l=stripes((B, 4), (R, 5), (Y, 6)), socks=B, socks_l=tops((B, .03), (Y, .06), (R, .05)), trim=Y)
B, BL = "#0C42C0", "#2A66E8"
add("south-korea", 2734, W, W, B, [region(BL, lambda p, v: abs(p) < 88 and v > .4 and (p * .8 + 170 * v) % 52 < 9), *both(W, [(34, .06), (88, .20)], 13.),
    *both(R, [(40, .04), (88, .15)], 8.), *vneck(R, W, R), crest(R, W)], sleeve_l=[sl_teeth(R, W, .0, .62, 2), *cuffs((R, .05), (W, .06), (B, .05), (W, .03))],
    shorts=B, shorts_l=stripes((W, 4), (R, 6), (W, 5)), socks=B, socks_l=tops((B, .03), (W, .04), (R, .04), (W, .04)), trim=W)
B = "#0C3CBC"
def hr_edge(v): return -24 - v / .36 * 54 if v < .36 else -78 if v < .42 else -78 + (v - .42) / .58 * 82
def hr_torso(p, v):
    if not (-118 < p < hr_edge(v)): return None
    return R if (int(np.floor((p + 180) / 17.)) + int(np.floor(v / .095))) % 2 == 0 else W
add("croatia", 2744, W, W, B, [hr_torso, *vneck(B, W), region(R, lambda p, v: 26 < abs(p) < 40 and v < .065), crest(R, "#E8B020")],
    sleeve_l=[lambda a, p: (R if (int(a * 4.6) + int((p + 180) / 30)) % 2 == 0 else W) if p < 0 and a < .82 else None, *cuffs((W, .06), (R, .05), (W, .05))], shorts=B,
    shorts_l=[lambda p, v: (R if (int(abs(p) / 8) + int(v / .16)) % 2 == 0 else W) if 78 < abs(p) < 102 else None], socks=B,
    socks_l=[checks(R, W, 30., .07, -180., 180., .0, .14)], trim=R)
N, S = "#0C2454", "#7CC4F0"
add("argentina", 2743, W, N, N, [region("#123068", lambda p, v: .42 < v and np.hypot(p / 60., (v - .72) / .34) < 1 and int((np.degrees(np.arctan2(v - .72, p / 180.)) + 180) / 15) % 2 == 0),
    *both(S, [(26, .03), (58, .08), (90, .16)], 7.), *vneck(S, W), crest(S, "#E8B020")], sleeve_l=cuffs((S, .05), (N, .04), (W, .05), (S, .05)), shorts=W,
    shorts_l=stripes((N, 4), (W, 3), (S, 8)), socks=N, socks_l=tops((N, .03), (W, .04), (S, .05), (W, .03)), trim=S)
N, R = "#102850", "#E01C30"
add("usa", 2738, W, W, N, [band(W, .27, .30), band(R, .30, .37), band(W, .37, .40), region("#183468", lambda p, v: v > .52 and abs(p) < 88 and (p * .5 + 180 * v) % 40 < 8),
    *vneck(W, R, W), region(R, lambda p, v: 24 < abs(p) < 40 and v < .065), crest(W, R, v=(.10, .25))], sleeve_l=cuffs((W, .06), (R, .08), (W, .06)), shorts=N,
    shorts_l=stripes((W, 4), (R, 6), (W, 5)), socks=N, socks_l=tops((N, .03), (W, .03), (R, .05), (W, .03)), trim=R)
add("austria", 2722, W, K, "#1E1E1E", [weave("#2C2C2C"), *vneck(W, W), crest("#D02028", W)], sleeve_l=cuffs((W, .06), (K, .05), (W, .06)), shorts=W,
    shorts_l=stripes((K, 5), (W, 3), (K, 7)), socks="#1C1C1C", socks_l=tops((W, .08), (K, .03), (W, .03)), trim=W)
G = "#0A6E3A"
add("saudi-arabia", 2726, W, W, G, [weave("#085C30"), *vneck(W, W), crest(W, "#085C30")], sleeve_l=cuffs((W, .07), (G, .05), (W, .05)), shorts=G,
    shorts_l=stripes((W, 4), (G, 3), (W, 8)), socks=G, socks_l=tops((G, .03), (W, .04), (G, .03), (W, .04)), trim=W)
G = "#08683C"
add("germany", 2735, W, K, G, [weave("#065632"), band(K, .28, .32), band("#D82820", .32, .36), band("#F4C820", .36, .40), *vneck(W, W), crest(W, K, v=(.09, .25))],
    sleeve_l=cuffs((W, .07), (G, .05), (W, .05)), shorts=W, shorts_l=stripes((G, 5), (W, 3), (G, 7)), socks=G, socks_l=tops((W, .07), (G, .03), (W, .05)), trim=W)
G, Y = "#0A8444", "#F4D818"
def jm(p, v):
    """the black field under his left shoulder's diagonal, its yellow and green teeth"""
    if abs(p) > 100: return None
    d = v - (.20 + (p + 84) / 168. * .86)   # (a little lower than on the sheet: the number is on plain green)
    if d < 0: return None
    if abs(p) < 34 and v < .77: return Y if d < .045 else K                # behind the number: no teeth
    t = abs((((p + 180 * v) / 34.) % 1.) - .5) * 2
    if d < .045: return Y
    if d < .20: return Y if .085 + .07 * t < d < .085 + .07 * t + .045 else K
    if d < .24: return Y
    if d < .46: return Y if .30 + .08 * t < d < .30 + .08 * t + .045 else G if d >= .30 + .08 * t + .045 else K
    return Y if d < .50 else K if t > .5 else G
add("jamaica", 2745, Y, Y, G, [jm, *vneck(Y, K, Y), crest(Y, K)], sleeve_l=[sl_band(K, .46, 1.01), sl_zig(Y, .56, .66, .10, 60.), sl_band(G, .84, .88), sl_band(Y, .92, .96)],
    shorts="#1C1C1C", shorts_l=stripes((G, 5), (Y, 5), (G, 5)), socks="#1C1C1C", socks_l=tops((G, .05), (Y, .05), (G, .05)), trim=Y)
R, N = "#E00C18", "#182C64"
def eng(p, v, lo): a = abs(p); return .26 < v < .84 and a > lo + abs(v - .55) * 62 and a < 180 - lo
add("england", 2739, W, N, R, [weave("#C80A14", .24, .07), region(W, lambda p, v: eng(p, v, 58)), region(N, lambda p, v: eng(p, v, 65)), *vneck(W, N),
    region(N, lambda p, v: 26 < abs(p) < 38 and v < .065), crest(W, N)], sleeve_l=cuffs((W, .05), (N, .06), (W, .05)), shorts=W,
    shorts_l=stripes((N, 5), (W, 3), (R, 7)), socks=R, socks_l=tops((W, .06), (N, .04), (W, .04)), trim=N)
R, G = "#DC0810", "#08703C"
add("bulgaria", 2730, W, W, R, [chevrons("#C00810", .22, .07, .5, .3, 1.01, (-84, 84)), *both(W, [(24, .02), (58, .07), (90, .16)], 9.), *both(G, [(22, .00), (58, .035), (90, .11)], 5.),
    *vneck(W, G, W), region(G, lambda p, v: 26 < abs(p) < 40 and v < .065), crest("#E8B020", G)], sleeve_l=cuffs((R, .04), (G, .07), (W, .07)), shorts=G,
    shorts_l=stripes((W, 4), (R, 6), (W, 5)), socks=R, socks_l=tops((G, .04), (W, .04), (G, .04)), trim=G)
R = "#E00C14"
add("tunisia", 2742, W, W, R, [weave("#C60A12"), *vneck(W, W), crest(W, "#E8B020")], sleeve_l=cuffs((W, .05), (R, .05), (W, .05), (R, .03), (W, .03)), shorts=R,
    shorts_l=stripes((W, 4), (R, 3), (W, 8)), socks=R, socks_l=tops((R, .03), (W, .04), (R, .03), (W, .04)), trim=W)
Y, R, G = "#FCE008", "#E41C24", "#086038"
add("cameroon", 2721, R, Y, Y, [weave("#EEC800", .26, .10), *vneck(G, R, G), region(R, lambda p, v: 26 < abs(p) < 40 and v < .065), crest(G, R)],
    sleeve_l=cuffs((G, .07), (R, .06), (Y, .04), (G, .04)), shorts=R, shorts_l=stripes((Y, 5), (G, 10)), socks=Y, socks_l=tops((G, .05), (R, .05), (G, .03)), trim=G)

# ---- white shirts
N, Y = "#122C60", "#F4DC20"
add("scotland", 2716, N, W, W, [band(N, .26, .29), band(Y, .29, .315), band(N, .315, .37), band(Y, .37, .395), band(N, .395, .42), *vneck(N, Y, N),
    region(Y, lambda p, v: 28 < abs(p) < 42 and v < .065), crest(Y, "#D02028", v=(.12, .30))], sleeve_l=cuffs((N, .06), (Y, .05), (N, .06)), shorts=N,
    shorts_l=stripes((W, 4), (N, 3), (W, 8)), socks=W, socks_l=tops((N, .05), (W, .03), (N, .05)), trim=N)
G, R = "#086038", "#E01C28"
add("morocco", 2717, R, R, W, [*both(G, [(28, .03), (60, .08), (92, .18)], 12.), *both(R, [(24, .00), (60, .03), (92, .10)], 6.), *vneck(G, R, G), crest(G, R)],
    sleeve_l=[sl_band(G, .0, .42), sl_band(R, .0, .12), *cuffs((R, .04), (W, .04), (G, .06))], shorts=W, shorts_l=stripes((G, 15), at=76.), socks=W,
    socks_l=tops((G, .04), (R, .04), (W, .03), (G, .04)), trim=G)
N, R = "#0E2654", "#E01C30"
add("norway", 2718, N, W, W, [*both(N, [(26, .04), (58, .10), (92, .20)], 5.), *both(R, [(25, .01), (58, .055), (92, .14)], 6.), *vneck(N, W, N), crest(R, N)],
    sleeve_l=[sl_band(R, .0, .12), sl_band(N, .12, .22), *cuffs((N, .08), (W, .05), (N, .05))], shorts=N, shorts_l=stripes((W, 4), (R, 6), (W, 5)), socks=W,
    socks_l=tops((N, .04), (R, .05), (W, .02), (N, .04)), trim=N)
B = "#0C56D4"
add("italy", 2719, B, W, W, [weave("#ECEEF0"), *vneck(B, W, B), crest(B, "#108A50")], sleeve_l=cuffs((B, .05), (W, .04), (B, .07)), shorts=B,
    shorts_l=stripes((W, 4), (B, 3), (W, 8)), socks=W, socks_l=tops((B, .05), (W, .03), (B, .07)), trim=B)
B, R = "#0C40C4", "#E41C24"
add("chile", 2720, B, W, W, [sash(B, R, .34, .12, .11, .10), *vneck(B, W, B), region(R, lambda p, v: 26 < abs(p) < 42 and v < .065), crest(B, W)],
    sleeve_l=cuffs((B, .05), (R, .05), (W, .04), (B, .04)), shorts=B, shorts_l=stripes((W, 4), (R, 6), (W, 5)), socks=W, socks_l=tops((B, .05), (R, .04), (W, .03), (B, .04)), trim=B)
B, R = "#0E2EA4", "#E01C28"
add("france", 2723, B, B, W, [band(B, .84, .885), band(W, .885, .91), band(R, .91, .96),   # (lower than on the sheet, so they pass under the number)
    sides(R, 74, 79, .22), sides(W, 79, 83, .22), sides(B, 83, 97, .22),
    *both(R, [(24, .01), (58, .055), (92, .14)], 5.), *both(B, [(26, .045), (58, .10), (92, .20)], 4.), *vneck(W, B), region(R, lambda p, v: 26 < abs(p) < 34 and v < .065),
    region(B, lambda p, v: 34 <= abs(p) < 44 and v < .065), crest(B, R)], sleeve_l=[sl_band(R, .0, .10), *cuffs((R, .05), (W, .04), (B, .06))], shorts=W,
    shorts_l=stripes((B, 5), (W, 3), (R, 7)), socks=W, socks_l=tops((B, .04), (R, .04), (W, .03), (B, .04)), trim=B)
R = "#DC1018"
def dk(p, v): a = abs(p); lo = 90 - (v - .28) / .16 * 26 if v < .44 else 64 + (v - .44) * 16; return v > .28 and lo < a < 180 - lo
add("denmark", 2724, R, R, W, [vstripes("#EDEEF0", 24., 7.), region(R, dk), *vneck(R, W, R), crest(R, W)], sleeve_l=cuffs((R, .10), (W, .04), (R, .05)), shorts=W,
    shorts_l=stripes((R, 8), (K, 2), (R, 5)), socks=R, socks_l=tops((R, .03), (W, .04), (R, .03), (W, .04)), trim=R)
G, Y = "#08643C", "#F4B418"
def za(p, v):
    a = abs(p)
    if a < 62 - 6 * np.sin(v * 9) or a > 122 or v < .14: return None
    q = (v * 180 - a * 1.1) % 62
    return G if q < 22 else Y if q < 34 else K if q < 48 else W if q < 52 else Y
add("south-africa", 2725, G, W, W, [za, *vneck(G, W, G), region(Y, lambda p, v: 26 < abs(p) < 42 and v < .065), crest(G, Y)],
    sleeve_l=[lambda a, p: (K, Y, G, W, Y, K)[int(a / .8 * 6)] if a < .78 else None, *cuffs((G, .08), (W, .05), (Y, .05))], shorts=G,
    shorts_l=stripes((W, 4), (Y, 11)), socks=W, socks_l=tops((W, .02), (G, .04), (Y, .04)), trim=G)
N, R = "#102A5C", "#E01C28"
def es(p, v):
    a = abs(p); lo = 88 - (v - .22) / .2 * 26 if v < .42 else 62
    if v < .22 or a < lo or a > 180 - lo: return None
    if v < .74: return R if a > 62 + max(0., (.74 - v)) * 62 + 4 and v > .34 else N
    return R if v > .88 and a > 62 + (1 - v) * 130 else N
add("spain", 2727, N, W, W, [es, *vneck(N, R), region(R, lambda p, v: 26 < abs(p) < 44 and v < .065), crest(R, "#F0C018")], sleeve_l=cuffs((N, .06), (W, .03), (R, .07)), shorts=N,
    shorts_l=stripes((R, 4), ("#F0C018", 6), (R, 5)), socks=N, socks_l=tops((N, .03), (R, .04), ("#F0C018", .05), (R, .03)), trim=N)
G = "#0C7A3C"
add("nigeria", 2728, G, G, W, [region(G, lambda p, v: 50 < abs(p) < 128 and v < .10 + (abs(p) - 50) / 40 * .16 + .05 * (int(abs(p) / 9) % 2)),
    region(K, lambda p, v: 50 < abs(p) < 128 and .10 + (abs(p) - 50) / 40 * .16 + .05 * (int(abs(p) / 9) % 2) <= v < .145 + (abs(p) - 50) / 40 * .16 + .05 * (int(abs(p) / 9) % 2)),
    *vneck(W, G, K), region(G, lambda p, v: 28 < abs(p) < 42 and v < .065), crest(G, W)], sleeve_l=[sl_teeth(G, K, .0, .70, 3), *cuffs((G, .05), (W, .05), (G, .05))], shorts=W,
    shorts_l=stripes((K, 4), (W, 3), (G, 8)), socks=W, socks_l=tops((G, .04), (W, .03), (G, .04)), trim=G)
G, R = "#086038", "#E02830"
def mx(p, v):
    if abs(p) > 88: return None
    c = "#A9D6BE" if p < 0 else "#F4B8B8"; r = np.hypot(p / 62., (v - .62) / .34)
    if abs(r - .95) < .08 or abs(r - .60) < .07: return c
    if .68 < r < .86 and int((np.degrees(np.arctan2((v - .62) / .34, p / 62.)) + 180) / 20) % 2 == 0: return c
    return c if r < .26 else None
add("mexico", 2732, G, W, W, [mx, *vneck(G, W), region(R, lambda p, v: 26 < abs(p) < 36 and v < .065), crest(G, R)], sleeve_l=cuffs((G, .07), (R, .04), (W, .03), (G, .04)), shorts=G,
    shorts_l=stripes((W, 4), (R, 6), (W, 5)), socks=W, socks_l=tops((G, .05), (W, .03), (R, .04), (G, .02)), trim=G)
Y, R = "#F8CC10", "#E01820"
add("belgium", 2733, K, K, W, [band(K, .27, .315), band(Y, .315, .365), band(R, .365, .41), *vneck(K, W, K), region(Y, lambda p, v: 26 < abs(p) < 34 and v < .065),
    region(R, lambda p, v: 34 <= abs(p) < 44 and v < .065), crest(K, Y, v=(.09, .24))], sleeve_l=cuffs((R, .06), (Y, .06), (K, .06)), shorts=W, shorts_l=stripes((Y, 6), (R, 9)), socks=W,
    socks_l=tops((K, .04), (R, .04), (W, .03), (K, .05)), trim=K)
N, R = "#12307C", "#E41C24"
def yu(p, v):
    a = abs(p); d = v - (a - 44) / 46. * .16
    return None if a < 44 or a > 136 else N if d < .05 else R if d < .16 else None
add("yugoslavia", 2736, N, W, W, [yu, *vneck(N, W, N), region(R, lambda p, v: 26 < abs(p) < 40 and v < .065), crest(N, R)],
    sleeve_l=[sl_band(N, .0, .18), sl_band(R, .18, .50), *cuffs((R, .05), (W, .03), (N, .07))], shorts=N, shorts_l=stripes((W, 4), (R, 6), (W, 5)), socks=W,
    socks_l=tops((N, .04), (W, .02), (R, .04), (W, .02), (N, .04)), trim=N)
B, Y, R = "#0E40B0", "#F4CC18", "#E01C28"
def ro(p, v):
    a = abs(p); d = v - (a - 40) / 50. * .10
    return None if a < 40 or a > 140 else Y if d < .045 else B if d < .10 else R if d < .155 else None
add("romania", 2740, "#10246C", "#10246C", W, [ro, *vneck(B, Y, B), region(Y, lambda p, v: 26 < abs(p) < 34 and v < .065), region(R, lambda p, v: 34 <= abs(p) < 44 and v < .065), crest(Y, R)],
    sleeve_l=[sl_band(Y, .0, .16), sl_band(B, .16, .32), sl_band(R, .32, .48), *cuffs((Y, .06), (W, .04), (B, .06))], shorts=W, shorts_l=stripes((B, 5), (W, 2), (Y, 8)), socks=W,
    socks_l=tops((W, .02), (Y, .05), (W, .02), (B, .05)), trim=B)
B, R = "#1028A8", "#E01C28"
add("japan", 2746, "#10186C", "#10186C", W, [*both(B, [(66, .04), (92, .16)], 8.), *vneck(W, B), region(R, lambda p, v: 26 < abs(p) < 34 and v < .065), region(B, lambda p, v: 34 <= abs(p) < 42 and v < .065), crest("#F0C018", K)],
    sleeve_l=[sl_flame(B, R, .0, .88), *cuffs((R, .04), (W, .04))], shorts=W,
    shorts_l=[region(B, lambda p, v: 72 + 7 * np.sin(v * 9) < abs(p) < 80 + 7 * np.sin(v * 9)), region(R, lambda p, v: 84 + 5 * np.sin(v * 9) < abs(p) < 90 + 5 * np.sin(v * 9)), sides(B, 92, 100)], socks=W,
    socks_l=[*tops((W, .02), (B, .04), (R, .04), (B, .04)), region(B, lambda p, v: .22 < v < .52 and abs(abs(p) - 70 - 24 * np.sin(v * 16)) < 14), region(R, lambda p, v: .26 < v < .48 and abs(abs(p) - 100 - 24 * np.sin(v * 16)) < 9)], trim=B)

def strip(nat):
    k, s = D[nat]; S = k.strip(); S[56, 1, :3] = (255, 0, 255); S[56, 2, :3] = s; return S
def write(nations=None):
    os.makedirs(OUT, exist_ok=True); mp = os.path.join(OUT, "away23.json"); meta = json.load(open(mp)).get("nations", {}) if os.path.exists(mp) else {}; h = lambda c: "#%02X%02X%02X" % tuple(c)
    for nat, (k, s) in D.items():
        if nations and nat not in nations: continue
        Image.fromarray(strip(nat), "RGBA").save(os.path.join(OUT, nat + "_away.png"), optimize=True); first, second, two = k.dominant()
        meta[nat] = dict(away=dict(shirt=h(first), trim=h(k.trim or second), shorts=h(k.shorts), socks=h(k.socks), number=h(k.number), pattern="solid", source=k.src))
    json.dump({"about": "v0.22.1 away23 (-pfnoawaykits23): the away strips' colours for the kit clash test, the referee and the HUD; Tools/kits3/away23_designs.py", "nations": meta}, open(mp, "w"), indent=1)
    bad = []
    for nat, (k, s) in D.items():   # the keeper must not look like his own men
        a = k.dominant()[0]; b = KD.D[nat]["keeper"].dominant()[0]; d = sum(abs(int(x) - int(y)) for x, y in zip(a, b)) / 255.
        if d < .6: bad.append("%s keeper %s near away %s" % (nat, h(b), h(a)))
    print(len(meta), "away kits;", "missing: " + ", ".join(sorted(set(KD.D) - set(D))), "|", bad or "every keeper stands apart")
if __name__ == "__main__": write(sys.argv[1:] or None)
