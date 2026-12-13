"""v0.17 heads_keepers: the Fable audit's acceptance checks D1-D11 for -pfheads, on the game's files (GameData/Sprites/W98A)
through a Python replica of the game's draw (PFMatch DrawHead): the upper part before the body unless the frame's flag
bit 0, the hanging hair after it unless bit 1 (its tilt held within 30 degrees, none past 120), a keeper's cell drawn at
the role's head scale about the neck point, and a man on the France head ("mullet") drawn as drawn: the body after the
erase with the drawn-head overlay over it (what PFHeads::BuildOrig copies).

  python -I Tools/coupe/heads_checks.py [--roles r,r,...] [--out report.json] [--snap | --drop | --fix] [--heads h,h,...]

  --snap adds to ArtWork/heads/heads_snap_<role>.json each drawing's D2 offset (1.5 to 24 texels) or, for a floating head
  on the drawn head, its pull toward the body (at most 2.5 texels): heads.py finalize moves the neck point back by it.
  Rounds: finalize + write + --snap, three times (the offsets converge), then --drop.
  --drop writes ArtWork/heads/heads_drop_<role>.json: the takes with a frame that fails D2 (anchor more than 3 texels off
  the drawn head) or D6 (head floating); heads.py finalize then leaves those whole takes on the drawn head (H3 (4)), and
  the check runs again.

Checks (the audit's section D; run on every unique drawing with the heads short, bald, afro_big, dreads_headband):
 D1 head on the neck (art)      skull box centre x minus neck x against the France head: <= 1.0 S / N, <= 1.5 elsewhere
 D2 anchor on the drawn head    pasted France-head centroid against the erased head's: <= 2.0 for 99.5%, never > 3.0
 D3 no jump                     neighbouring frames' D2 offsets differ < 2.0; facing runs >= 3 frames; tilt steps <= 15
                                unless the drawn head turned 20 or more
 D4 no leftovers                0 detached texels after the erase; <= 2 texels of erased-hair colour within 4 px of it
 D5 no holes                    0 transparent texels enclosed within 3 px on all 4 sides inside 7 px of the neck point
 D6 no floating / hidden head   head to body < 1.5 texels; at most 50% of the head under the body unless flagged hidden
 D7 every frame anchored        no take with a mix of anchored and unanchored frames
 D8 head scale                  per role, median erased head area / pasted France-head area in 0.95 .. 1.15 (the pasted
                                area is the cell's at scale 1 times the scale squared, as the game draws it)
 D9 head art                    opaque area per facing within 35% of the head's median; 0 texels within 12 of the France
                                collar colours; no near-white pixel lost above the chin line
 D10 mullet identity            a man on the France head renders as the drawing (byte-identical apart from copied pixels
                                under a soft edge)
 D11 data                       every distinctive head on exactly 1 man; nobody on flat_top; japan_1 / japan_12 hair black;
                                nigeria_2 / nigeria_6 skin 4 or darker
 DH double heads                (the Fable sign-off) 0 anchored drawings, not flagged hidden, with under 30 texels erased or
                                none of them under the pasted France head (heads.py drop_doubles; --drop drops their takes)
"""
import json, math, os, re, sys, collections
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
import heads as H

W98A = H.W98A
Image.MAX_IMAGE_PIXELS = None
HEADS4 = ["short", "bald", "afro_big", "dreads_headband"]
_lib = {}


def lib():
    if not _lib:
        _lib["js"] = json.load(open(os.path.join(W98A, "heads.json")))
        _lib["a"] = np.asarray(Image.open(os.path.join(W98A, "heads.png")).convert("RGBA"))
    return _lib["js"], _lib["a"]


def cell(head, d, ang, lower, scale=1.0):
    """(rgba, P) of a head cell, nearest tilt, at the role's scale (bilinear about P, as the game's filtered draw)"""
    js, a = lib(); angs = js["angles"]
    bi = min(range(len(angs)), key=lambda i: abs((ang - angs[i] + 180) % 360 - 180))
    r = js["heads"][head][d * len(angs) + bi][1 if lower else 0]
    if not r: return None
    x, y, w, h, px, py = r
    img = a[y:y + h, x:x + w]
    if abs(scale - 1) > 1e-3:
        f = img.astype(np.float32) / 255.; f[..., :3] *= f[..., 3:4]
        W2, H2 = max(1, int(round(w * scale))), max(1, int(round(h * scale)))
        ch = [np.asarray(Image.fromarray(f[..., k]).resize((W2, H2), Image.BILINEAR)) for k in range(4)]
        al = np.clip(ch[3], 0, 1); rgb = np.stack(ch[:3], -1) / np.maximum(al[..., None], 1e-6)
        img = (np.clip(np.dstack([rgb, al]), 0, 1) * 255).astype(np.uint8)
        px, py = px * W2 / w, py * H2 / h
    return img, (px, py)


class Role:
    def __init__(self, role):
        self.role = role; self.base = H.base_role(role)
        self.js, self.a, self.hm = H.load_role(role)
        hj = json.load(open(os.path.join(W98A, role + "_heads.json")))
        self.fr = hj["frames"]; self.scale = hj.get("scale", 1.0)
        self.ops = np.asarray(Image.open(os.path.join(W98A, role + "_hdops.png")).convert("RGBA"))
        self.final = json.load(open(os.path.join(H.HEADS_ART, "heads_final_%s.json" % role)))["final"]
        self.byrk = {}
        for k, v in self.js["frames"].items(): self.byrk.setdefault(H.rk_of(v), k)

    def crop(self, rk):
        x, y, w, h = map(int, rk.split(","))
        return self.a[y:y + h, x:x + w], self.hm[y:y + h, x:x + w], self.ops[y:y + h, x:x + w]


def ops_apply(img, ops):
    o = img.copy(); m = ops[..., 3] > 0
    if not m.any(): return o
    ys, xs = np.nonzero(m); op = ops[ys, xs, 0]; dx = ops[ys, xs, 1].astype(int) - 128; dy = ops[ys, xs, 2].astype(int) - 128
    cp = op == 2
    o[ys[cp], xs[cp]] = img[np.clip(ys[cp] + dy[cp], 0, img.shape[0] - 1), np.clip(xs[cp] + dx[cp], 0, img.shape[1] - 1)]
    o[ys[~cp], xs[~cp]] = 0
    return o


def fin8(out):
    al = np.clip(out[..., 3:4], 1e-6, 1); rgb = np.where(out[..., 3:4] > 0, out[..., :3] / al, 0)
    return (np.clip(np.dstack([rgb, out[..., 3:4]]), 0, 1) * 255).astype(np.uint8)


def render(R, rk, head, pad=30, keep_mullet=True):
    """the game's draw of drawing rk (unflipped) with a head type: dict(img, body, upper, lower, orig, anc)"""
    from scipy.ndimage import binary_dilation
    crop, hm, ops = R.crop(rk)
    h, w = crop.shape[:2]
    key = R.byrk[rk]; anc = R.fr.get(key)
    out = np.zeros((h + 2 * pad, w + 2 * pad, 4), np.float32)
    body = ops_apply(crop, ops) if anc else crop
    L = {}
    def put(lower, layer):
        if not anc: return
        ang = anc[1]
        if lower:
            if abs(ang) > 120: return
            ang = max(-30, min(30, ang))
        c = cell(head, anc[0], ang, lower, R.scale)
        if c is None: return
        im, (px, py) = c
        at = (int(round(anc[2] + pad - px)), int(round(anc[3] + pad - py)))
        H.paste(out, im, at)
        t = np.zeros_like(out); H.paste(t, im, at); L[layer] = fin8(t)
    fl = anc[4] if anc and len(anc) > 4 else 2
    if anc and head == "mullet" and keep_mullet:
        H.paste(out, body, (pad, pad))
        e = ops[..., 3] > 0
        m = e | (binary_dilation(e, np.ones((3, 3), bool)) & (crop[..., 3] == 255))   # PFHeads::BuildOrig: the erased texels and the opaque ring
        ov = np.where(m[..., None], crop, 0).astype(np.uint8)
        H.paste(out, ov, (pad, pad))
    else:
        if not fl & 1: put(False, "upper")
        if fl & 2: put(True, "lower")
        H.paste(out, body, (pad, pad))
        if fl & 1: put(False, "upper")
        if not fl & 2: put(True, "lower")
    o = np.zeros_like(out); H.paste(o, crop, (pad, pad))
    b = np.zeros_like(out); H.paste(b, body, (pad, pad))
    hmp = np.zeros(out.shape[:2], bool); hmp[pad:pad + h, pad:pad + w] = hm
    opsp = np.zeros(out.shape[:2], np.uint8); opsp[pad:pad + h, pad:pad + w] = np.where(ops[..., 3] > 0, ops[..., 0], 0)
    return dict(img=fin8(out), body=fin8(b), orig=fin8(o), hm=hmp, ops=opsp, anc=anc, flags=fl, **L)


def cen(m):
    ys, xs = np.nonzero(m); return (float(xs.mean()), float(ys.mean())) if len(xs) else None


def enclosed(T, C, n=3):
    Hh, Ww = C.shape; ok = np.ones_like(T)
    for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
        hit = np.zeros_like(T)
        for s in range(1, n + 1):
            sh = np.zeros_like(C)
            ys0, ys1 = max(0, dy * s), Hh + min(0, dy * s); xs0, xs1 = max(0, dx * s), Ww + min(0, dx * s)
            sh[ys0 - dy * s:ys1 - dy * s, xs0 - dx * s:xs1 - dx * s] = C[ys0:ys1, xs0:xs1]
            hit |= sh
        ok &= hit
    return T & ok


def measure(R, rk, heads=HEADS4, pad=30):
    """per drawing: D2 offset e, D4 specks / leftovers, D8 areas, D10 identity, and per head D5 holes, D6 gap / hidden"""
    from scipy.ndimage import binary_dilation, distance_transform_edt, label
    out = {}
    d = render(R, rk, "mullet", pad, keep_mullet=False)
    if not d["anc"]: return None
    E1 = d["ops"] == 1; Eall = d["ops"] > 0
    U = d["upper"][..., 3] > 100 if "upper" in d else np.zeros_like(E1)
    cE, cU = cen(E1), cen(U)
    out["e"] = [cU[0] - cE[0], cU[1] - cE[1]] if cE and cU else None
    out["e1"] = int(E1.sum()); out["ov"] = int((U & E1).sum())   # DH: texels erased, and of them under the pasted France head
    out["small"] = bool((R.final.get(rk) or {}).get("small"))   # (v0.18 heads.py refit: a drawn head showing only a little, cleared whole)
    # D8's pasted area as the game draws it: the tile is the cell times the head scale (Cl.Px * HS, PFMatch DrawHead), not
    # rounded to whole texels as cell() must; with the rounding a 16 texel cell at 1.03 stays 16 and D8 jumps in steps
    c1 = cell("mullet", d["anc"][0], d["anc"][1], False, 1.0) if "upper" in d else None
    out["areaE"] = int(E1.sum()); out["areaU"] = float((c1[0][..., 3] > 100).sum()) * R.scale ** 2 if c1 else 0.
    B = d["body"][..., 3] > 0
    lab, n = label(B, np.ones((3, 3)))
    out["speck_px"] = 0
    if n > 1:
        sz = np.bincount(lab.ravel()); sz[0] = 0; main = sz.argmax()
        lo, no = label(d["orig"][..., 3] > 0, np.ones((3, 3))); so = np.bincount(lo.ravel()); so[0] = 0; mainO = lo == so.argmax()
        sp = B & (lab != main) & mainO & (sz[lab] < 40)
        out["speck_px"] = int(sp.sum())
    hh, ch, l = H.hsv(d["orig"]); brown = (hh < 35) & (l > .10) & (l < .42) & (ch > .08)
    out["left_px"] = 0; out["left_hm"] = 0
    if Eall.any():
        pal = d["orig"][Eall & brown][:, :3].astype(int)
        cand = binary_dilation(Eall, np.ones((3, 3), bool), iterations=4) & B & ~Eall & brown
        if len(pal) and cand.any():
            px = d["body"][cand][:, :3].astype(int); pal = pal[::max(1, len(pal) // 200)]
            hit = np.abs(px[:, None, :] - pal[None]).sum(-1).min(1) <= 24
            out["left_px"] = int(hit.sum())
            # of those, the old head's own texels (inside its head mask, not skin): hair the erase left, not the body's
            # brown shading (the neck's shadow, an arm's or a fist's outline next to the erased head)
            ys, xs = np.nonzero(cand); own = d["hm"][ys, xs] & ~H.is_skin(d["orig"])[ys, xs]
            out["left_hm"] = int((hit & own).sum())
    # D10: the France head kept as drawn
    k = render(R, rk, "mullet", pad, keep_mullet=True)
    diff = np.abs(k["img"].astype(int) - d["orig"].astype(int)).max(-1) > 2
    soft = (d["orig"][..., 3] < 250) & (d["ops"] == 2)
    out["mullet_diff"] = int((diff & ~soft).sum()); out["mullet_soft"] = int((diff & soft).sum())
    P = (d["anc"][2] + pad, d["anc"][3] + pad)
    yy, xx = np.mgrid[:E1.shape[0], :E1.shape[1]]; near = np.hypot(xx - P[0], yy - P[1]) <= 7
    Bm = d["body"][..., 3] > 100
    dt, dti = distance_transform_edt(~Bm, return_indices=True) if Bm.any() else (None, None)
    Co = d["orig"][..., 3] > 100; hole0 = enclosed(~Co, Co, 3) & near
    for hd in heads:
        r = render(R, rk, hd, pad)
        C = r["img"][..., 3] > 100
        # the audit's measure (any transparent texel with the figure within 3 px on all 4 sides: it also counts the open notch
        # between a narrower jaw and the shoulder) and a closed hole (grass seen through a ring of the figure)
        lab_t, _ = label(~C)
        border = set(np.unique(np.concatenate([lab_t[0], lab_t[-1], lab_t[:, 0], lab_t[:, -1]])))
        closed = ~C & ~np.isin(lab_t, list(border))
        hn = enclosed(~C, C, 3) & near
        # hole_new: the holes the head change made (not a gap the drawing has itself, between a fist and the chin)
        m = {"hole_neck": int(hn.sum()), "hole_closed": int((closed & near).sum()), "hole_new": int((hn & ~hole0).sum())}
        Uh = r["upper"][..., 3] > 100 if "upper" in r else None
        if Uh is not None and Uh.any() and dt is not None:
            m["gap"] = round(float(dt[Uh].min()), 2); m["hidden"] = round(float((Uh & Bm).sum() / Uh.sum()), 3)
            # pull: from the head's texel nearest the body to that body texel (what a floating head moves by, --snap)
            ys, xs = np.nonzero(Uh); i = int(dt[ys, xs].argmin())
            m["pull"] = [int(dti[1][ys[i], xs[i]] - xs[i]), int(dti[0][ys[i], xs[i]] - ys[i])]
            if r["flags"] & 1: m["hidden"] = 0.0   # drawn after the body: nothing covers it
        out[hd] = m
    out["flags"] = d["flags"]
    return out


def head_axis(m):
    ys, xs = np.nonzero(m)
    if len(xs) < 8: return None
    X = np.stack([xs - xs.mean(), ys - ys.mean()]); ev, vec = np.linalg.eigh(X @ X.T / len(xs))
    return math.degrees(math.atan2(vec[1, 1], vec[0, 1])) % 180


def d1():
    """per head and facing: skull box centre x minus neck x, against the France head (the audit's headoff2)"""
    js, A = lib(); na = len(js["angles"]); ref = {}; rows = {}
    for h in ["mullet"] + [k for k in js["heads"] if k != "mullet"]:
        row = []
        for d in range(8):
            r = js["heads"][h][d * na + 12][0]; x, y, w, hh, px, py = r; a = A[y:y + hh, x:x + w]; op = a[..., 3] > 100
            ys, xs = np.nonzero(op); cut = ys.min() + 0.6 * (py - ys.min()); m = ys < cut
            cx = (xs[m].min() + xs[m].max() + 1) / 2 - px
            if h == "mullet": ref[d] = cx
            row.append(round(cx - ref[d], 2))
        rows[h] = row
    lim = [1.0 if d in (0, 4) else 1.5 for d in range(8)]
    fails = {h: [H.DIRS8[d] for d in range(8) if abs(r[d]) > lim[d]] for h, r in rows.items()}
    fsn = {h: f for h, f in fails.items() if any(x in ("south", "north") for x in f)}
    return dict(rows=rows, fail=sum(1 for f in fails.values() if f), fail_sn=len(fsn), fails=fails)


def d9():
    """head art: area per facing within 35% of the head's median; texels within 12 of the France collar colours"""
    js, A = lib(); na = len(js["angles"])
    base = H.load_fig(os.path.join(H.HEADS_ART, "base", "player", "south.png"))
    _, yc, _ = H.collar_line(base, "blue")
    _, white = H.is_kit(base, "blue")
    col = base[yc:yc + 6][white[yc:yc + 6]][:, :3].astype(int)
    col = np.unique(col, axis=0)[:64] if len(col) else np.zeros((0, 3), int)
    out = {}
    for h in js["heads"]:
        areas = []; ncol = 0
        for d in range(8):
            r = js["heads"][h][d * na + 12][0]; x, y, w, hh, px, py = r; a = A[y:y + hh, x:x + w]
            op = a[..., 3] > 100; areas.append(int(op.sum()))
            if len(col) and h != "mullet":
                px_ = a[op][:, :3].astype(int)
                if len(px_): ncol += int((np.abs(px_[:, None] - col[None]).sum(-1).min(1) <= 12).sum())
        med = float(np.median(areas))
        bad = [H.DIRS8[d] for d in range(8) if abs(areas[d] - med) > .35 * med]
        out[h] = dict(areas=areas, off=bad, collar_px=ncol)
    return out


def d11():
    sys.path.insert(0, HERE); from heads_catalogue import HEADS
    hp = json.load(open(os.path.join(W98A, "heads_players.json")))
    c = collections.Counter(hp["players"].values())
    distinct = [h for h in HEADS if not HEADS[h].get("basic") and h in c]
    shared = {h: n for h, n in c.items() if h not in hp["basic"] and n != 1}
    looks = json.load(open(os.path.join(W98A, "looks.json")))
    pl = looks.get("players", {})
    g = lambda k: pl.get(k)
    return dict(distinct_shared=shared, flat_top=c.get("flat_top", 0), japan_1=g("japan_1"), japan_12=g("japan_12"),
                nigeria_2=g("nigeria_2"), nigeria_6=g("nigeria_6"), england_1=hp["players"].get("england_1"),
                colombia_8=hp["players"].get("colombia_8"), n_distinct=len(distinct))


def check_role(role, only_new=False, heads=HEADS4):
    R = Role(role)
    rks = sorted({H.rk_of(v) for v in R.js["frames"].values()})
    if only_new:
        src = H.HOLD.get(role) or H.DIVE2.get(role) or H.MOVES2.get(role)
        sj = json.load(open(os.path.join(W98A, src + ".json")))
        old = {H.rk_of(v) for v in sj["frames"].values()}
        rks = [rk for rk in rks if rk not in old]
    M = {}
    for i, rk in enumerate(rks):
        m = measure(R, rk, heads)
        if m: M[rk] = m
    # takes: D3, D7
    seqs = H.takes_v2(R.js)
    d3 = dict(pairs=0, jump=0, face_short=0, tilt=0); d7 = []; worst = []
    for key, seq in seqs.items():
        rs = [s[0] for s in seq]
        anc = [R.final.get(r) for r in rs]
        if any(anc) and not all(anc): d7.append("/".join(key))
        if not all(anc): continue
        if only_new and not any(r in M for r in rs): continue
        dirs = [a["dir"] for a in anc]
        i = 0
        while i < len(dirs):
            j = i
            while j + 1 < len(dirs) and dirs[j + 1] == dirs[i]: j += 1
            if j - i + 1 < 3 and not (i == 0 and j == len(dirs) - 1) and len(dirs) >= 3: d3["face_short"] += 1
            i = j + 1
        for i in range(1, len(rs)):
            ma, mb = M.get(rs[i - 1]), M.get(rs[i])
            if not ma or not mb or not ma["e"] or not mb["e"]: continue
            d3["pairs"] += 1
            jv = math.hypot(mb["e"][0] - ma["e"][0], mb["e"][1] - ma["e"][1])
            if jv >= 2.0: d3["jump"] += 1; worst.append((round(jv, 2), "/".join(key), i))
            dt = abs((anc[i]["ang"] - anc[i - 1]["ang"] + 180) % 360 - 180)
            if dt > 15:
                ha, hb = head_axis(R.crop(rs[i - 1])[1]), head_axis(R.crop(rs[i])[1])
                turn = abs((hb - ha + 90) % 180 - 90) if ha is not None and hb is not None else 0
                if turn < 20: d3["tilt"] += 1
    es = np.array([math.hypot(*m["e"]) for m in M.values() if m["e"]]) if M else np.zeros(0)
    bysrc = collections.defaultdict(list)
    for rk, m in M.items():
        if m["e"]: bysrc[R.final[rk]["src"].split("+")[0].split(":")[-1]].append(math.hypot(*m["e"]))
    rep = dict(role=role, drawings=len(rks), anchored=len(M), scale=R.scale)
    rep["D2"] = dict(p995=round(float(np.percentile(es, 99.5)), 2) if len(es) else None, over2=int((es > 2).sum()), over3=int((es > 3).sum()),
                     max=round(float(es.max()), 2) if len(es) else None,
                     by_src={s: dict(n=len(v), over3=int((np.array(v) > 3).sum())) for s, v in bysrc.items()})
    rep["D3"] = dict(d3, worst=sorted(worst, reverse=True)[:10])
    sp = np.array([m["speck_px"] for m in M.values()]); lp = np.array([m["left_px"] for m in M.values()])
    lh = np.array([m.get("left_hm", 0) for m in M.values()])
    rep["D4"] = dict(speck_drawings=int((sp > 0).sum()), speck_px=int(sp.sum()), left_over2=int((lp > 2).sum()), left_hm_over2=int((lh > 2).sum()))
    rep["D5"] = {hd: int(sum(1 for m in M.values() if m[hd]["hole_neck"] > 0)) for hd in heads}
    rep["D5_closed"] = {hd: int(sum(1 for m in M.values() if m[hd]["hole_closed"] > 0)) for hd in heads}
    rep["D5_px"] = {hd: int(sum(m[hd]["hole_neck"] for m in M.values())) for hd in heads}
    rep["D5_new"] = {hd: int(sum(1 for m in M.values() if m[hd]["hole_new"] > 0)) for hd in heads}
    rep["D5_3"] = {hd: int(sum(1 for m in M.values() if m[hd]["hole_neck"] >= 3)) for hd in heads}   # the audit's "3 or more"
    fl, hid = collections.Counter(), collections.Counter()
    for m in M.values():
        for hd in heads:
            g = m[hd].get("gap")
            if g is not None and g >= 1.5: fl[hd] += 1
            if m[hd].get("hidden", 0) > .5 and not m["flags"] & 4: hid[hd] += 1
    rep["D6"] = dict(floating=dict(fl), hidden=dict(hid))
    rep["D7"] = dict(mixed=len(d7), takes=d7[:20])
    dh = sorted(R.byrk[rk] for rk, m in M.items() if is_double(m))
    rep["DH"] = dict(double=len(dh), drawings=dh[:30])
    ratio = [m["areaE"] / m["areaU"] for m in M.values() if m["areaU"] > 20]
    rep["D8"] = round(float(np.median(ratio)), 3) if ratio else None
    rep["D10"] = dict(diff_drawings=int(sum(1 for m in M.values() if m["mullet_diff"] > 0)), diff_px=int(sum(m["mullet_diff"] for m in M.values())),
                      soft_px=int(sum(m["mullet_soft"] for m in M.values())))
    rep["flags"] = dict(front=int(sum(1 for m in M.values() if m["flags"] & 1)), hidden=int(sum(1 for m in M.values() if m["flags"] & 4)))
    return rep, M, R


def is_double(m):
    """DH (Fable sign-off, must-fix 1): an anchored drawing, not flagged hidden, with under heads.DBL_MIN texels erased or none
    of them under the pasted France head: the drawn head stays beside the new one (heads.py drop_doubles)"""
    return not m["flags"] & 4 and ((m.get("e1", 0) < H.DBL_MIN and not m.get("small")) or m.get("ov", 0) == 0)


def drop_list(R, M):
    """the takes with a frame failing D2 (> 3 texels) or floating (D6 gap) on any of the heads (a head half under his arms or
    body with no hidden flag is reported, not dropped: it is the big heads (afro_big) behind raised arms)"""
    bad = set()
    for rk, m in M.items():
        e = math.hypot(*m["e"]) if m["e"] else 0
        f6 = any((m[hd].get("gap") or 0) >= 1.5 for hd in m if isinstance(m[hd], dict) and "hole_neck" in m[hd])
        if e > 3 or f6 or is_double(m): bad.add(rk)
    out = []
    for key, seq in H.takes_v2(R.js).items():
        if any(s[0] in bad for s in seq): out.append(list(key))
    return out, bad


if __name__ == "__main__":
    av = sys.argv[1:]
    roles = av[av.index("--roles") + 1].split(",") if "--roles" in av else H.ROLES
    outp = av[av.index("--out") + 1] if "--out" in av else os.path.join(H.HEADS_ART, "heads_checks.json")
    heads = av[av.index("--heads") + 1].split(",") if "--heads" in av else HEADS4
    report = dict(D1=d1(), D9=d9(), D11=d11(), roles={})
    print("D1 heads off the neck: %d (in S or N: %d)" % (report["D1"]["fail"], report["D1"]["fail_sn"]), flush=True)
    print("D9 off-area heads: %s; collar-coloured texels: %d" % ([h for h, v in report["D9"].items() if v["off"]], sum(v["collar_px"] for v in report["D9"].values())), flush=True)
    print("D11", report["D11"], flush=True)
    for role in roles:
        only_new = role in H.HOLD or role in H.DIVE2 or role in H.MOVES2
        rep, M, R = check_role(role, only_new, heads)
        report["roles"][role] = rep
        print(json.dumps({k: v for k, v in rep.items() if k not in ("D3",)}, separators=(",", ":")), flush=True)
        print("  D3", {k: v for k, v in rep["D3"].items() if k != "worst"}, rep["D3"]["worst"][:4], flush=True)
        if "--snap" in av:
            # D2 offsets of 1.5 to 24 texels: the neck point moves back by them (heads.py snap, added to what moved it before);
            # a floating head on the drawn head moves toward the body by its gap less 0.8 (at most 2.5 texels: further
            # and D2 fails); past 24 the take keeps the drawn head. The last round (--drop) drops what still fails.
            sp = os.path.join(H.HEADS_ART, "heads_snap_%s.json" % role)
            S = json.load(open(sp)) if os.path.exists(sp) else {}
            bad = set(); ns = 0
            for rk, m in M.items():
                e = math.hypot(*m["e"]) if m["e"] else 0
                fh = [m[hd] for hd in m if isinstance(m[hd], dict) and (m[hd].get("gap") or 0) >= 1.5 and m[hd].get("pull")]
                if e > 24: bad.add(rk); continue
                if e > 1.5: mv = m["e"]
                elif fh:
                    w = max(fh, key=lambda h: h["gap"]); px, py = w["pull"]; L = math.hypot(px, py)
                    if L < 1e-6: continue
                    k = min(2.5, w["gap"] - 0.8) / L; mv = [-px * k, -py * k]
                else: continue
                o = S.get(rk, [0., 0.]); S[rk] = [round(o[0] + mv[0], 2), round(o[1] + mv[1], 2)]; ns += 1
            json.dump(S, open(sp, "w"))
            takes = [list(k) for k, seq in H.takes_v2(R.js).items() if any(s[0] in bad for s in seq)]
            dp = os.path.join(H.HEADS_ART, "heads_drop_%s.json" % role)
            old = json.load(open(dp)) if os.path.exists(dp) else []
            allt = sorted({tuple(t) for t in old} | {tuple(t) for t in takes})
            json.dump([list(t) for t in allt], open(dp, "w"))
            print("  snap: %d drawings moved (%d in all); drop: %d takes (%d drawings), %d in all" % (ns, len(S), len(takes), len(bad), len(allt)), flush=True)
        if "--fix" in av:         # v0.21.2: the rest of the offset after the refit, as it is (heads.py fix)
            fp = os.path.join(H.HEADS_ART, "heads_fix_%s.json" % role); S = json.load(open(fp)) if os.path.exists(fp) else {}; n = 0
            for rk, m in M.items():
                if m["e"] and 1.5 < math.hypot(*m["e"]) <= 24: o = S.get(rk, [0., 0.]); S[rk] = [round(o[0] + m["e"][0], 2), round(o[1] + m["e"][1], 2)]; n += 1
            json.dump(S, open(fp, "w")); print("  fix: %d drawings (%d in all)" % (n, len(S)), flush=True)
        if "--drop" in av:
            takes, bad = drop_list(R, M)
            dp = os.path.join(H.HEADS_ART, "heads_drop_%s.json" % role)
            old = json.load(open(dp)) if os.path.exists(dp) else []
            allt = sorted({tuple(t) for t in old} | {tuple(t) for t in takes})
            json.dump([list(t) for t in allt], open(dp, "w"))
            print("  drop: %d takes (%d drawings failing), %d in all" % (len(takes), len(bad), len(allt)), flush=True)
    json.dump(report, open(outp, "w"), indent=1)
