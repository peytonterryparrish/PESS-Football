"""The sticker portraits: cut every man out of his sheet frame (no navy, no tag, no flag) at source resolution.

  python Tools/wc98/ui/portraits.py               -> GameData/Portraits/<nation>_<place>.png (22 a nation) + portraits_report.json
  python Tools/wc98/ui/portraits.py --sheet X ... -> also contact sheets in folder X (and only the nations named)
  python Tools/wc98/ui/portraits.py --out D ...   -> somewhere other than GameData/Portraits

Every portrait then goes through portraits_px.finish(): the face moved and scaled onto the same lines on every sticker and
the whole picture put on one grid of 5 px blocks (Belgium's), so all 704 have the same pixel size and the same framing.

- every portrait canvas is 280 x 420: the shirt runs off both sides and the bottom, the head is centred on x 140
- maker's marks on shoulders (two white bars, Denmark's chevrons) become one plain band / plain sleeves
- JAPAN only exists as a 512 px preview: it is rebuilt on its own pixel grid, so it is crisp but coarser
- ITALY has no sheet: 22 heads from other squads, mirrored and with other hair, in a blue shirt with a white collar
- short squads (Spain, Bulgaria, Belgium, South Korea, Germany, Netherlands, Mexico, Paraguay's keepers) are topped up the same way
Places follow the squad file: each man gets a portrait of his own position (GK / DF / MF / FW), then whatever is left."""
import os, sys, json
import numpy as np, cv2
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import portraits_find as F
import portraits_px as PX
CW, CH = 280, 420
OUT = "GameData/Portraits"
# two parallel white bars on the shoulder read too much like a maker's mark: they become one plain band
BAND = ("yugoslavia", "france", "norway", "morocco")


def clean(a): return cv2.fastNlMeansDenoisingColored(a, None, 3, 3, 5, 11)


def fix_shirts(im, nation):
    rgb = im[..., :3].astype(int)
    if nation in BAND:
        for x0, x1 in ((0, 58), (CW - 58, CW)):
            P = im[232:316, x0:x1]; q = P[..., :3].astype(int); m = ((q.min(2) > 138) & (q.max(2) - q.min(2) < 90) & (P[..., 3] > 0)).astype(np.uint8)
            c = cv2.morphologyEx(m, cv2.MORPH_CLOSE, np.ones((19, 5), np.uint8)); c = cv2.morphologyEx(c, cv2.MORPH_OPEN, np.ones((9, 5), np.uint8)) & (P[..., 3] > 0); P[c == 1, :3] = (248, 248, 252)
    if nation == "denmark":   # chevrons off: plain white raglan sleeves
        for x0, x1 in ((0, 62), (CW - 62, CW)):
            P = im[236:330, x0:x1]; q = rgb[236:330, x0:x1]; red = (q[..., 0] > q[..., 1] + 25) & (P[..., 3] > 0)
            white = (q.min(2) > 150) & (P[..., 3] > 0)
            for x in range(P.shape[1]):
                k = np.where(white[:, x])[0]
                if len(k) > 3: m = red[k[0]:k[-1] + 1, x]; P[k[0]:k[-1] + 1, x][m] = (244, 244, 248, 255)


def cut(a, box, nation):
    x, y, w, h = box; f = a[y:y + h, x:x + w]
    my = h // 3                                                    # the dark inside of the frame
    for ins in range(10, 30):
        if f[my, ins].astype(int).sum() < 90: break
    L = ins; R = w - ins
    for r in range(w - 10, w - 30, -1):
        if f[my, r].astype(int).sum() < 90: R = r; break
    T = 18; B = h - 18
    mid = f[:, w // 2 - 20:w // 2 + 20].astype(int).mean(1)        # the bottom: up until the gold and its black rule are behind us
    for b in range(h - 10, h - 40, -1):
        if mid[b].sum() < 110: B = b - 5; break
    c = f[T:B, L + 4:R - 4]; c = clean(c); H, W = c.shape[:2]
    b, gr, r = [c[..., i].astype(int) for i in range(3)]
    side = np.concatenate([c[70:150, 4:14].reshape(-1, 3), c[70:150, W - 14:W - 4].reshape(-1, 3), c[2:10, W // 2 - 40:W // 2 + 40].reshape(-1, 3)])
    side = side[(side[:, 0].astype(int) - side[:, 2] > 12) & (side[:, 2] < 34)]
    bgc = np.median(side, axis=0) if len(side) > 50 else np.array((48, 18, 5))
    navy = (np.abs(c.astype(int) - bgc).max(2) < 20) & (b - r > 12)
    tag = np.zeros((H, W), bool); th = int(h * .112); tw = int(w * (.34 if nation == "scotland" and y > 900 else .225)); fh = int(h * .118); fw = int(w * .215)
    th += 7; fh += 6; tw += 5; fw += 5; tag[:th, :tw] = True; tag[:fh, W - fw:] = True                 # tag and flag in the corners count as background
    bg = cv2.morphologyEx((navy | tag).astype(np.uint8), cv2.MORPH_OPEN, np.ones((3, 3), np.uint8)) | tag.astype(np.uint8)
    n, lab = cv2.connectedComponents(bg, connectivity=4)
    keep = set(lab[0]) | set(lab[:int(H * .70), :6].ravel()) | set(lab[:int(H * .70), W - 6:].ravel()); keep.discard(0)
    al = (~np.isin(lab, list(keep))).astype(np.uint8)
    # frame rules and loose specks: keep what is thicker than a rule, and whatever touches it closely
    al[:int(H * .56), :3] = 0; al[:int(H * .56), W - 3:] = 0; al[:4] = 0
    core = cv2.morphologyEx(al, cv2.MORPH_OPEN, np.ones((6, 6), np.uint8)); al = al & cv2.dilate(core, np.ones((11, 11), np.uint8))
    n, lab, st, _ = cv2.connectedComponentsWithStats(al, connectivity=8)
    if n > 1: al = (lab == 1 + np.argmax(st[1:, 4])).astype(np.uint8)
    # big hair that runs under the tag or the flag: finish its round shape with its own curls
    if (tag & (cv2.dilate(al, np.ones((9, 9), np.uint8)) > 0)).sum() > 500:
        hd = al.copy(); hd[int(H * .5):] = 0; hull = np.zeros_like(al); cv2.fillConvexPoly(hull, cv2.convexHull(cv2.findNonZero(hd)), 1)
        for yy, xx in zip(*np.where((hull == 1) & tag)):
            q = yy + 64
            if q < H and al[q, xx] == 1: c[yy, xx] = c[q, xx]; al[yy, xx] = 2
        al[al == 2] = 1
    # gaps of navy inside the curls are real gaps when they are big enough
    inner = ((bg == 1) & ~tag & (al == 1) & (np.arange(H)[:, None] < H * .62)).astype(np.uint8); n, lab, st, _ = cv2.connectedComponentsWithStats(inner, connectivity=4)
    for k in range(1, n):
        if st[k, 4] >= 40: al[lab == k] = 0
    rgb = c[..., ::-1].copy()
    # fringe: navy bleeding into the edge pixels goes to the figure's own black outline
    edge = (al == 1) & (cv2.erode(al, np.ones((3, 3), np.uint8)) == 0); bl = rgb.astype(int)
    rgb[edge & (bl[..., 2] - bl[..., 0] > 8) & (bl.sum(2) < 170)] = (10, 9, 9)
    s = CW / W; hh = round(H * s)
    im = np.dstack([cv2.resize(rgb, (CW, hh), interpolation=cv2.INTER_CUBIC), np.where(cv2.resize(al * 255, (CW, hh), interpolation=cv2.INTER_LINEAR) > 127, 255, 0)]).astype(np.uint8)
    o = np.zeros((CH, CW, 4), np.uint8); hh = min(CH, hh); o[:hh] = im[:hh]
    if hh < CH: o[hh:] = im[hh - 1:hh]
    # the last of the tag's border: long flat rules beside the head
    t = o[:90, :, 3].copy(); op = cv2.morphologyEx(t, cv2.MORPH_OPEN, np.ones((8, 1), np.uint8)); op[:, 108:172] = t[:, 108:172]; o[:90, :, 3] = op
    return o


def R(t):
    o = []
    for k in t.split(): o += [k[:2]] * int(k[2:] or 1)
    return o


ROLES = {k: R(v) for k, v in {
    "spain": "GK3 DF4 DF4 MF3 MF2 FW3", "nigeria": "GK3 DF2 MF2 FW1 DF2 MF5 -- DF1 MF4 FW2", "paraguay": "GK1 DF2 MF3 FW2 DF3 MF2 FW1 MF1 FW1 MF3 FW3", "bulgaria": "GK3 DF4 DF1 MF4 FW1 DF1 DF1 MF1 DF1 MF1 FW1",
    "netherlands": "GK3 DF3 MF2 DF3 MF3 FW2 FW5", "belgium": "GK3 DF4 DF2 MF3 FW2 FW5", "south-korea": "GK3 DF4 DF3 MF4 FW5", "mexico": "GK3 DF4 DF3 MF4 MF3 FW4", "germany": "GK3 DF4 DF3 MF4 FW6",
    "usa": "GK3 DF3 MF2 DF2 MF5 FW1 FW1 MF1 FW4", "yugoslavia": "GK3 DF5 DF1 MF7 MF1 FW5", "iran": "GK3 DF2 MF1 FW2 DF4 MF4 MF4 FW2", "romania": "GK3 DF1 MF2 FW2 DF3 MF4 FW1 MF3 FW3",
    "colombia": "GK3 DF3 MF2 MF2 DF1 MF4 FW1 MF3 FW3", "england": "GK3 DF5 DF1 MF7 MF1 FW5", "tunisia": "GK3 DF1 MF3 FW1 DF3 MF4 FW1 MF3 FW3", "argentina": "GK3 DF5 DF3 MF3 FW2 FW1 MF1 DF1 FW3",
    "japan": "GK3 DF5 DF3 MF5 MF3 FW3", "jamaica": "GK3 DF5 DF3 MF5 FW6", "croatia": "GK3 DF5 DF3 MF5 FW6", "brazil": "GK3 DF5 DF1 MF4 FW3 FW6", "scotland": "GK3 DF5 DF1 MF7 FW6", "morocco": "GK3 DF5 DF1 MF5 FW2 FW6",
    "norway": "GK3 DF5 MF8 FW6", "chile": "GK3 DF5 DF3 MF5 FW6", "cameroon": "GK3 DF5 DF1 MF6 FW1 FW6", "austria": "GK3 DF5 DF3 MF5 FW6", "france": "GK3 DF5 DF1 MF1 DF1 MF4 FW1 FW6",
    "south-africa": "GK3 DF5 DF2 MF5 FW1 FW3 MF1 FW2", "saudi-arabia": "GK3 DF5 DF3 MF4 FW1 FW6", "denmark": "GK3 DF5 DF2 MF6 MF1 FW5"}.items()}
# heads borrowed for squads whose sheet is short (and for the whole of Italy): (nation, index on its sheet from 0, hair colour or None)
BR, BK, FB, GR = (70, 44, 26), (34, 30, 32), (150, 108, 58), (112, 104, 100)
ITALY = [("argentina", 2, BK), ("bulgaria", 1, BR), ("saudi-arabia", 1, BK), ("argentina", 7, BR), ("croatia", 8, BK), ("yugoslavia", 12, BR), ("spain", 6, BR), ("chile", 6, BK), ("paraguay", 9, BK), ("bulgaria", 6, BR), ("croatia", 11, BR),
         ("france", 14, BK), ("brazil", 8, BR), ("mexico", 12, BK), ("chile", 14, BR), ("yugoslavia", 14, BK), ("argentina", 12, BR), ("paraguay", 17, BK), ("croatia", 16, BR), ("france", 17, BK), ("argentina", 15, FB), ("austria", 6, BR)]
ITROLE = ("GK",) * 3 + ("DF", "DF", "DF", "MF", "MF", "FW", "DF", "DF", "MF", "MF", "FW", "FW", "DF", "MF", "MF", "FW", "FW", "DF", "MF")
EXTRA = {"spain": [("argentina", 8, BR), ("chile", 18, BK), ("paraguay", 14, BR)], "bulgaria": [("yugoslavia", 10, BR), ("croatia", 12, BK), ("argentina", 10, BR)], "belgium": [("netherlands", 4, FB), ("england", 14, BR), ("denmark", 12, FB)],
         "south-korea": [("south-korea", 4, BR), ("south-korea", 12, BR), ("south-korea", 16, BR)], "netherlands": [("belgium", 11, FB)], "mexico": [("paraguay", 15, BK)], "germany": [("norway", 13, BR), ("denmark", 10, FB)],
         "paraguay": [("mexico", 2, BK), ("romania", 2, BK)]}
NEED = {"spain": ("MF", "FW", "MF"), "bulgaria": ("FW", "FW", "MF"), "belgium": ("MF", "MF", "DF"), "south-korea": ("MF", "MF", "DF"), "paraguay": ("GK", "GK")}
CACHE = {}


def japan():
    """the preview has about one pixel for each art pixel: blow it up in hard blocks, so it stays pixel art instead of a blur"""
    s = cv2.imread(f"{F.SRC}/IMG_{F.SHEETS['japan']}.JPG"); s = cv2.bilateralFilter(s, 5, 14, 2)
    bl = cv2.GaussianBlur(s, (0, 0), 1.0); s = np.clip(s.astype(np.float32) * 1.55 - bl.astype(np.float32) * .55, 0, 255).astype(np.uint8)
    return cv2.resize(s, (2752, 1536), interpolation=cv2.INTER_NEAREST)


def squad(nation):
    """the men of one sheet, in sheet order"""
    if nation not in CACHE:
        o, k, a = F.boxes(F.SHEETS[nation]); a = japan() if nation == "japan" else a; CACHE[nation] = []
        for i, bx in enumerate(o):
            im = cut(a, bx, nation)
            if i >= (1 if nation == "paraguay" else 3): fix_shirts(im, nation)
            CACHE[nation].append(im)
    return CACHE[nation]


def skin(q):
    r, g, b = [q[..., i].astype(int) for i in range(3)]
    return (r > g) & (g >= b) & (r - b > 18) & (r - b < 135) & (r > 48) & (g * 100 > r * 46) & (g * 100 < r * 82)


V = np.zeros((CH, CW), np.uint8); cv2.fillPoly(V, [np.array([(74, 0), (206, 0), (206, 262), (186, 292), (140, 340), (94, 292), (74, 262)])], 1)


SHORT = {"chile": 5, "spain": 5, "bulgaria": 5, "belgium": 4, "south-korea": 5, "netherlands": 5, "mexico": 8, "germany": 5}   # a short-haired man whose shirt is all visible


def blank_body(nation, keeper=None):
    """one man's shirt with the neck hole open"""
    m = squad(nation)[SHORT[nation] if keeper is None else keeper].copy(); body = m[..., 3] > 127
    sk = skin(m[..., :3]); tone = m[..., :3].astype(int); flesh = sk | ((tone[..., 0] > tone[..., 1] + 4) & (tone[..., 1] >= tone[..., 2]) & (tone[..., 0] < 150) & (tone[..., 0] - tone[..., 1] < 60) & (tone[..., 0] > 40))
    hole = cv2.morphologyEx(((V == 1) & flesh).astype(np.uint8), cv2.MORPH_OPEN, np.ones((3, 3), np.uint8)); hole[200:340] = cv2.morphologyEx(hole[200:340], cv2.MORPH_CLOSE, np.ones((7, 7), np.uint8))
    n, lab, st, _ = cv2.connectedComponentsWithStats(hole)
    if n > 1: hole = (lab == 1 + np.argmax(st[1:, 4]))
    hole = hole.astype(bool); body &= ~hole
    # above the collar nothing of his own head stays: the collar is what lies below the jaw and outside the neck
    top = np.full(CW, 228); body &= (np.arange(CH)[:, None] >= top[None])
    n, lab, st, _ = cv2.connectedComponentsWithStats(body.astype(np.uint8)); body = lab == 1 + np.argmax(st[1:, 4])
    m[..., 3] = np.where(body, 255, 0); return m


def transplant(body, donor, col):
    """another man's head and neck, mirrored, in this squad's shirt"""
    nation, i = donor; S = squad(nation); d = S[i][:, ::-1].copy(); out = np.zeros_like(d); q = d[..., :3].astype(int)
    flesh = skin(d[..., :3]) | ((q[..., 0] > q[..., 1] + 4) & (q[..., 1] >= q[..., 2] - 2) & (q[..., 0] < 170) & (q[..., 0] - q[..., 2] < 95) & (q[..., 0] > 30))
    head = d.copy(); keep = V == 1; keep[:232] = True; head[..., 3] = np.where(keep, head[..., 3], 0)
    tone = np.median(d[262:284, 120:160, :3].reshape(-1, 3), axis=0); nk = keep & ((q[..., 2] >= q[..., 0] - 6) | (q.min(2) > 150) | (q[..., 0] - q[..., 1] > 105) | (q[..., 1] > q[..., 0])) & (q.sum(2) > 90); nk[:248] = False; nk[:, :78] = False; nk[:, 202:] = False
    head[nk, :3] = tone * .80; head[nk, 3] = 255
    wing = ~flesh & (q.sum(2) > 110); wing[:224] = False; wing[:, 92:188] = False; head[wing & ~nk, 3] = 0
    lock = np.zeros((CH, CW), bool)
    if i >= 3:
        # hair that falls over the shoulders lies on top of the new shirt
        med = np.median(np.stack(S[3:]), axis=0)[:, ::-1]
        lock = (np.abs(q - med[..., :3]).sum(2) > 90) & (q.sum(2) < 330) & (q.max(2) - q.min(2) < 62) & (d[..., 3] > 0); lock[:222] = False; lock[330:] = False; lock[:, 84:196] = False
        lock = cv2.morphologyEx(lock.astype(np.uint8), cv2.MORPH_OPEN, np.ones((7, 7), np.uint8)); n, lab, st, _ = cv2.connectedComponentsWithStats(lock)
        lock = np.isin(lab, [k for k in range(1, n) if st[k, 1] <= 240 and st[k, 4] > 250])
    for lay, m in ((head, head[..., 3] > 0), (body, body[..., 3] > 0), (d, lock)): out[m] = lay[m]
    # no daylight between neck and collar
    al = (out[..., 3] > 0).astype(np.uint8); cl = cv2.morphologyEx(al, cv2.MORPH_CLOSE, np.ones((19, 19), np.uint8)); gap = (cl == 1) & (al == 0); gap[:214] = False; gap[345:] = False; gap[:, :66] = False; gap[:, 214:] = False
    out[gap] = (26, 18, 16, 255); return out


def azzurro(m):
    """Chile's red shirt with the white collar, in blue"""
    q = cv2.cvtColor(m[..., :3], cv2.COLOR_RGB2HSV).astype(int); red = ((q[..., 0] < 9) | (q[..., 0] > 165)) & (q[..., 1] > 120) & (m[..., 3] > 0)
    m[red, :3] = np.clip(np.array((28, 92, 206)) * (q[..., 2] / 212.)[red][:, None], 0, 255); return m


def build(nation):
    """[(picture, role, where it came from)]"""
    if nation == "italy":
        b, g = azzurro(blank_body("chile")), blank_body("croatia", 2)
        return [(transplant(g if i < 3 else b, d[:2], d[2]), ITROLE[i], f"redrawn from {d[0]} {d[1] + 1}") for i, d in enumerate(ITALY)]
    out = [(im, r, f"IMG_{F.SHEETS[nation]} no. {i + 1}") for i, (im, r) in enumerate(zip(squad(nation), ROLES[nation])) if r != "--"]
    ex = EXTRA.get(nation, [])
    if ex:
        b = blank_body(nation, 0 if nation == "paraguay" else None); need = NEED.get(nation, ("MF", "MF"))
        out += [(transplant(b, d[:2], d[2]), need[i], f"redrawn from {d[0]} {d[1] + 1}") for i, d in enumerate(ex)]
    return out


# a name that says where a family comes from gets a face to match: squad place (1..22) -> number on the sheet
FIXED = {"south-africa": {22: 1, 14: 6, 6: 12, 9: 10}}
POS = {"GK": "GK", "DEF": "DF", "MID": "MF", "FWD": "FW"}


def assign(nation, men):
    sq = json.load(open(f"GameData/Nations/squads/{nation}.json", encoding="utf8"))["players"]; want = [POS[p["position"]] for p in sq]
    left = list(range(len(men))); got = [None] * 22
    for pl, no in FIXED.get(nation, {}).items(): got[pl - 1] = no - 1; left.remove(no - 1)
    order = {"DF": ("DF", "MF", "FW"), "MF": ("MF", "FW", "DF"), "FW": ("FW", "MF", "DF"), "GK": ("GK",)}
    for pas in range(3):
        for i in range(22):
            if got[i] is not None or pas >= len(order[want[i]]): continue
            for k in left:
                if men[k][1] == order[want[i]][pas]: got[i] = k; left.remove(k); break
    return sq, got


if __name__ == "__main__":
    from PIL import Image
    d = sys.argv[sys.argv.index("--sheet") + 1] if "--sheet" in sys.argv else None
    only = [x for x in sys.argv[1:] if x in F.SHEETS or x == "italy"]; rep = {}
    if "--out" in sys.argv: OUT = sys.argv[sys.argv.index("--out") + 1]
    os.makedirs(OUT, exist_ok=True); T = np.load(PX.TPL)
    for nm in only or sorted(list(F.SHEETS) + ["italy"]):
        men = build(nm); sq, got = assign(nm, men); assert None not in got, (nm, got, len(men), [m[1] for m in men])
        rep[nm] = {str(i + 1): {"name": sq[i]["name"], "position": sq[i]["position"], "source": men[g][2], "sheet_role": men[g][1]} for i, g in enumerate(got)}
        for i, g in enumerate(got):
            a = men[g][0].copy(); bl = cv2.GaussianBlur(a[..., :3], (0, 0), 1.3); a[..., :3] = np.clip(a[..., :3].astype(np.float32) * 1.7 - bl.astype(np.float32) * .7, 0, 255)   # the art's hard edges back, so the close-up stays crisp
            # v0.15: the face on the common lines, the picture on the common 5 px grid, 96 colours (portraits_px.py)
            b, _ = PX.finish(a, T); Image.fromarray(b).save(f"{OUT}/{nm}_{i + 1}.png", optimize=True)
        if d:
            os.makedirs(d, exist_ok=True); W = Image.new("RGB", (8 * 290, 3 * 430), (90, 130, 210))
            for i, g in enumerate(got): p = Image.fromarray(men[g][0]); W.paste(p, ((i % 8) * 290, (i // 8) * 430), p)
            W.save(f"{d}/{nm}.png")
        print(nm, len(men), "redrawn", sum("redrawn" in men[g][2] for g in got), "other position", sum(men[g][1] != POS[sq[i]["position"]] for i, g in enumerate(got)))
    if not only: json.dump(rep, open("Tools/wc98/ui/portraits_report.json", "w", encoding="utf8"), indent=1, ensure_ascii=False)
