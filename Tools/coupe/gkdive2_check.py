"""v0.17 heads_keepers: the dive checks of the Fable audit (D12-D14), from the atlases, every take-side of both sets.

  python -I Tools/coupe/gkdive2_check.py [suffix] [--out report.json]     suffix: _gkdive2 (default), _gkhold_a_gkdive2, ...

D12 line     the lying frames' body axis (pointing at the head) against the goal line (40.6 degrees: up-left for a dive to
             screen-left, down-right for screen-right); per take-side the median at most 5 degrees off and never more
             than 3 toward the goal side. The back set's head direction is folded onto the line (as the audit did).
D13 no back  front set, screen-right: at most 1 airborne frame with the head direction 20-72 degrees (up-right, at the net).
D14 contact  the ball against the nearest glove pixel at the save, redrawn against today, at most 10 texels worse.
             Where the ball is at the save and which frame is drawn then: ArtWork/wc98/gkdive2_contact.json (the gkdive2
             film logs, PFGKREEL contact + PFGKD2, keyed view/take_side so front and back no longer overwrite each other).

v0.17 dive mirror (owner, 2026-12-05: screen-right is "literally" the mirror of screen-left, he lands on his shadow, no
sliding, no teleporting). Screen-right is no longer a drawing of its own, so D12 / D13 are for screen-left only (the
mirrored screen-right reports them for information: a mirror of a dive up the goal line points up-right). New:
  python -I Tools/coupe/gkdive2_check.py --mirror [suffix] [--logs "Saved/Logs/gkdive2_m_*.log"] [--out report.json]
M1 mirror    every screen-right frame is its screen-left frame mirrored: the same atlas rectangle with the flip bit turned
             and the offset mirrored about the feet, and 0 texels different from the mirrored screen-left picture outside
             the head layer (the head is drawn from that rectangle's anchor, flipped with it)
M2 shadow    every frame from the landing (ground[1]) to the end of the take, both sides: the bottom of his body at his
             centre (v0.18: the columns within 4 texels of it; was his lowest texel) within 1 texel of the feet line the game
             draws his shadow on, and his centre within 1 texel of the feet (the shadow under him)
M3 glove     D14 again with the mirrored dives' own film logs (ArtWork/wc98/gkdive2_contact_mirror.json): the ball against
             the nearest glove pixel at the save, at most 10 texels worse than today (the approved dives, their own logs)
             (v0.18: the ball is logged from his feet point, which the landing fix moved down his path, gkdive2_land.py;
             each entry's ball moved with it, E(t) at the save, checked against 14 take-sides filmed again: 0.2 texels)
M4 no slide  the drawings: from the landing to the end of the take his centre and lowest texel move at most 1 texel (they
             are anchored on him); the game (film logs, PFGKD2 pos): from the landing to the last frame drawn before the
             get-up he does not move (at most 0.01 m)
M5 no snap   the dive's last frame down against the first frame of every get-up take (missed or held ball) and against the
             take's own get-up frame (parried): the ground point (centre, lowest texel) moves at most 1 texel; and the game
             does not move him from the dive's last frame to the get-up (film logs)
M6 set>dive  the hand-over from the set / ready stance into the take-off (coordinator, 2026-12-05): his planted foot when
             both drawings stand, else his body's centre (as v017-anim-moves measures a hand-over), jumps at most 16
             texels, against every gk_set_NN / gk_ready frame he can be in when the dive starts, both sides, every set.
             Art before the game's blend (m6_raw), after it (m6_game, from the set's gkdive2_feet), and in the films (the
             reel's PFGKD2B line: the stance drawn and pos0; PFGKD2T: his first dive tick, pose and position: m6_film)
"""
import json, math, os, re, sys, collections
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
W98 = os.path.join(ROOT, "GameData", "Sprites", "W98A")
CONTACT = os.path.join(ROOT, "ArtWork", "wc98", "gkdive2_contact.json")
SLOPE = 40.6
TAKE = re.compile(r"^(south|north)/(gk_(?:dive_high|dive_low|getup)_\d+)_f(\d+)_d([lr])$")
_sets = {}


def load(role):
    if role not in _sets:
        js = json.load(open(os.path.join(W98, role + ".json")))
        a = np.array(Image.open(os.path.join(W98, role + ".png")).convert("RGBA"))
        hp = os.path.join(W98, role + "_head.png"); hm = None
        if os.path.exists(hp):
            hm = np.array(Image.open(hp)); hm = (hm if hm.ndim == 2 else hm[..., -1]) > 127
            if hm.shape != a.shape[:2]: hm = None
        _sets[role] = (js, a, hm)
    return _sets[role]


def shown(js, e, mirror=False):
    """a frame as drawn: its pixels (flip applied), the offset of its top left from the feet, and its head mask"""
    x, y, fl, w, h, ox, oy = e[:7]
    return x, y, w, h, (fl > .5) != mirror, (-(ox + w) if mirror else ox), oy


def crop(role, e, mirror=False):
    js, a, hm = load(role)
    x, y, w, h, fl, ox, oy = shown(js, e, mirror)
    c = a[y:y + h, x:x + w]; m = hm[y:y + h, x:x + w] if hm is not None else None
    if fl: c = c[:, ::-1]; m = m[:, ::-1] if m is not None else None
    return c, m, ox, oy


def ball_dist(c, ox, oy, ball):
    """ball to the nearest drawn pixel and to the nearest glove-grey pixel (Tools/pipeline/gkdive2_films.py contact)"""
    ys, xs = np.nonzero(c[..., 3] > 96)
    if not len(xs): return 999., 999.
    px, py = xs + ox + .5, ys + oy + .5
    bx, by = ball
    d = np.sqrt((px - bx) ** 2 + (py - by) ** 2)
    rgb = c[ys, xs, :3].astype(int); grey = (np.abs(rgb - rgb.mean(1, keepdims=True)).max(1) < 14) & (rgb.mean(1) > 120)
    return float(d.min()), float(d[grey].min()) if grey.any() else 999.


def contact(new_role, view, take, side, con=None, frames=None):
    """glove distance at the save, today and redrawn (frames: an override of new_role's frames, for gkdive2.py's search)"""
    con = con or json.load(open(CONTACT))
    c = con.get("%s/%s_%s" % (view, take, side))
    if not c: return None
    sh = "north" if view == "back" else "south"
    old_role = "keeper_back" if view == "back" else "keeper"
    js0, _, _ = load(old_role)
    key = "%s/%s" % (sh, c["pose"])
    e0 = js0["frames"].get(key)
    if not e0: return None
    c0, _, ox0, oy0 = crop(old_role, e0, bool(c["right"]))
    b0, g0 = ball_dist(c0, ox0, oy0, c["ball"])
    fr = frames if frames is not None else load(new_role)[0]["frames"]
    e1 = fr.get(key + ("_dr" if c["right"] else "_dl"))
    if not e1: return None
    c1, _, ox1, oy1 = crop(new_role, e1)
    b1, g1 = ball_dist(c1, ox1, oy1, c["ball"])
    return dict(pose=c["pose"], right=c["right"], ball=c["ball"], body_now=round(b0, 1), glove_now=round(g0, 1), body=round(b1, 1), glove=round(g1, 1), dglove=round(g1 - g0, 1))


def head_dir(c, m):
    """the body axis as a screen direction pointing at his head (0 right, 90 up), and its length ratio"""
    op = c[..., 3] > 100
    ys, xs = np.nonzero(op)
    if len(xs) < 50: return None
    cx, cy = xs.mean(), ys.mean(); X = np.stack([xs - cx, ys - cy]); C = X @ X.T / len(xs); ev, vec = np.linalg.eigh(C)
    ax = vec[:, 1]; el = math.sqrt(ev[1] / max(ev[0], 1e-6))
    hd = (m & op) if m is not None else None
    if hd is None or hd.sum() < 15:
        r, g, b = [c[..., i].astype(int) for i in range(3)]
        hd = op & (r > 150) & (r > g + 25) & (g > b) & (g > 70)
    hy, hx = np.nonzero(hd)
    if len(hx) < 8: return None
    dv = np.array([hx.mean() - cx, hy.mean() - cy])
    conf = abs(ax @ dv) / (np.hypot(*dv) + 1e-6)
    if ax @ dv < 0: ax = -ax
    return math.degrees(math.atan2(-ax[1], ax[0])), el, float(conf)


def resolve(seq):
    """a take-side's head directions in frame order: where the head mask lies near the body's middle (weak, under 0.6 of
    its distance along the axis) the direction is taken the way round nearest the frame before (a head does not jump
    across the body between two frames)"""
    out = []
    for ang, el, conf in seq:
        if out and conf < .6:
            alt = wrap(ang + 180)
            if abs(wrap(alt - out[-1][0])) < abs(wrap(ang - out[-1][0])): ang = alt
        out.append((ang, el))
    return out


def wrap(a): return (a + 180) % 360 - 180


def axes(role, frames=None):
    """per (view, take, side): each frame's head direction"""
    js, _, _ = load(role)
    fr = frames if frames is not None else js["frames"]
    T = collections.defaultdict(dict)
    for k, v in fr.items():
        m = TAKE.match(k)
        if not m: continue
        c, hm, _, _ = crop(role, v)
        hdir = head_dir(c, hm)
        if hdir is None: continue
        view = "back" if m.group(1) == "north" else "front"
        T[(view, m.group(2), m.group(4).upper())][int(m.group(3))] = hdir
    return T


def line_check(view, side, angs, air=None):
    """D12 / D13 on one take-side's head directions (frame order); air: which frames are airborne (turned at all; default
    every frame after the first)"""
    ang = np.array([a for a, _ in angs])
    target = 180 - SLOPE if side == "L" else -SLOPE
    dev = np.array([((a - target + 90) % 180) - 90 for a in ang]) if view == "back" else np.array([wrap(a - target) for a in ang])
    stand = np.array([abs(((a - 90 + 90) % 180) - 90) < 20 for a in ang])
    lying = (np.abs(dev) <= 25) & ~stand
    gd = 49.6 if view == "front" else -130.4   # the net's direction on screen
    sign = 1 if abs(wrap(gd - (target + 1))) < abs(wrap(gd - (target - 1))) else -1
    med = float(np.median(dev[lying])) if lying.any() else float("nan")
    air = np.array(air, bool) if air is not None else (np.arange(len(ang)) >= 1)
    goal = int(((ang >= 20) & (ang <= 72) & air).sum()) if (view == "front" and side == "R") else 0
    return dict(n=len(ang), lying=int(lying.sum()), med=round(med, 1), toward=round(med * sign, 1) if med == med else None, goal=goal,
                angs=[int(round(a)) for a in ang])


def report(suffix="_gkdive2"):
    con = json.load(open(CONTACT))
    rows = []
    for view, base in (("front", "keeper"), ("back", "keeper_back")):
        role = base + suffix
        T = axes(role)
        meta = load(role)[0].get("gkdive2", {})
        for (vw, take, side), fr in sorted(T.items()):
            idx = sorted(fr)
            angs = resolve([fr[i] for i in idx])
            w = meta.get(take, {}).get("w_" + side.lower())
            air = [w[i] > .02 for i in idx] if w and len(w) > max(idx) else None
            fam = take.rsplit("_", 1)[0]
            if fam == "gk_getup": air = [False] * len(idx)   # getting up is not a dive: D13 is for the flight
            r = dict(view=vw, take=take, side=side, **line_check(vw, side, angs, air))
            c = contact(role, vw, take, side, con)
            if c: r.update(c)
            r["d12"] = fam == "gk_getup" or r["lying"] == 0 or (abs(r["med"]) <= 5 and (r["toward"] or 0) <= 3)
            r["d13"] = r["goal"] <= 1
            r["d14"] = c is None or r["dglove"] <= 10
            rows.append(r)
    return rows


CONTACT_M = os.path.join(ROOT, "ArtWork", "wc98", "gkdive2_contact_mirror.json")
DRAWN = re.compile(r"PFGKD2 pose (\S+) right (\d) ball (\S+) (\S+) z (\S+) pos (\S+) (\S+) t (\S+)")
SCENE = re.compile(r"PFGKREEL scene (\d+) \| view (\w+) \| cat (\S+) \| take (\S+) \|")
BEGIN = re.compile(r"PFGKD2B stance (\S+) takeoff (\S+) blend (\S+) (\S+) pos0 (\S+) (\S+)(?: draw0 (\S+) (\S+))?")
TICK1 = re.compile(r"PFGKD2T pose (\S+) pos (\S+) (\S+) t (\S+)(?: draw (\S+) (\S+))?")
SNAP_MAX = 16.          # M6: a boot (v017-anim-moves' limit for a planted foot: under it, it reads as the step drawn)
AX, AY, TEX = (21.889, -1.9595), (-10.298, -8.840), 0.2575   # the match camera: atlas units per metre; atlas units per texel


def foot(role, e):
    """where a frame stands, as drawn (v017-anim-moves PFGkMotion FootOf, so both branches measure alike): alpha > 96; the
    lowest drawn row and the runs of columns drawn within 3 rows of it (split by gaps of 3+) = his planted foot (or the
    body on the grass); the body's centre; standing = his lowest pixel at most 8 texels above the feet and the drawing
    72+ texels tall. Texels from the feet point: dict(bottom, cx [...], cen (x, y), stand)"""
    ck = (role, tuple(e[:7]))
    if ck in _feet: return _feet[ck]
    _feet[ck] = r = _foot(role, e)
    return r


_feet = {}


def _foot(role, e):
    c, _, ox, oy = crop(role, e)
    al = c[..., 3] > 96
    ys, xs = np.nonzero(al)
    if not len(xs): return None
    rb = int(ys.max()); h, w = al.shape
    band = al[max(0, rb - 3):rb + 1].any(axis=0)
    cx = []; st = -1; gap = 0
    for col in range(w + 1):
        if col < w and band[col]:
            if st < 0: st = col
            gap = 0
        elif st >= 0:
            gap += 1
            if gap >= 3 or col == w: cx.append(ox + (st + col - gap) * .5 + .5); st = -1; gap = 0
    bottom = oy + rb + 1
    return dict(bottom=float(bottom), cx=[float(x) for x in cx], cen=(float(ox + xs.mean() + .5), float(oy + ys.mean() + .5)),
                stand=bool(bottom >= -8 and cx and h >= 72))


def handover(a, b):
    """the hand-over from drawing a to drawing b, both from the same feet point: b's planted foot less a's (the nearest
    pair) when both stand, else b's centre less a's (texels, screen x right / y down) -> (dx, dy)"""
    if a["stand"] and b["stand"]:
        return min(((xb - xa, b["bottom"] - a["bottom"]) for xa in a["cx"] for xb in b["cx"]), key=lambda d: math.hypot(*d))
    return (b["cen"][0] - a["cen"][0], b["cen"][1] - a["cen"][1])


def feet_table(js, role, sh):
    """gkdive2.py --feet: every set / ready stance frame and every dive take-off frame (ground[0], both sides) of a set ->
    {pose: [bottom, centre x, centre y, standing 0/1, foot x ...]} (the game's FPFSpriteSet::D2Feet)"""
    fr = js["frames"]; out = {}
    keys = ["%s_f%02d" % (n, i) for n, A in js["anims"].items() if n.startswith(("gk_set", "gk_ready")) for i in range(A["n"])]
    keys += ["%s_f%02d_d%s" % (t, A["ground"][0], d) for t, A in js["anims"].items()
             if t.startswith(("gk_dive_high", "gk_dive_low")) and A.get("ground") and A["ground"][0] >= 0 for d in "lr"]
    for k in keys:
        e = fr.get("%s/%s" % (sh, k))
        f = foot(role, e) if e else None
        if f: out[k] = [round(f["bottom"], 2), round(f["cen"][0], 2), round(f["cen"][1], 2), int(f["stand"])] + [round(x, 2) for x in f["cx"]]
    return out


def feet_of(row):
    return dict(bottom=row[0], cen=(row[1], row[2]), stand=bool(row[3]), cx=list(row[4:]))


def m6(js, role, sh, take, side, logs=None):
    """M6 set -> take-off (coordinator, 2026-12-05): the take-off frame against every set / ready stance frame he can be in
    when the dive starts. raw: the jump the art makes (the game before the blend); game: what is left after the game's
    blend (PFMatch Dive2Begin moves the take-off onto the stance's planted foot / centre, from the set's gkdive2_feet, capped
    at 1.5 m, then eases it out over the first half of the flight), so 0 unless a frame has no feet data or the cap bites;
    film: the reel's own hand-over (PFGKD2B: stance drawn, take-off, pos0; the first dive frame drawn and his position then)"""
    ft = js.get("gkdive2_feet", {})
    A = js["anims"][take]; key = "%s_f%02d_d%s" % (take, A["ground"][0], side.lower())
    e = js["frames"].get("%s/%s" % (sh, key))
    t = foot(role, e) if e else None
    if not t: return None
    raw = 0.; raw_at = None; game = 0.; missing = 0
    cap = 1.5 * math.hypot(AX[0], AX[1]) / TEX   # 1.5 m along the line, in texels (about 128)
    for n, An in js["anims"].items():
        if not n.startswith(("gk_set_", "gk_ready")) or n == "gk_set": continue
        for i in range(An["n"]):
            k = "%s_f%02d" % (n, i); es = js["frames"].get("%s/%s" % (sh, k))
            s = foot(role, es) if es else None
            if not s: continue
            d = handover(s, t); j = math.hypot(*d)
            if j > raw: raw, raw_at = j, k
            if k not in ft or key not in ft: missing += 1; game = max(game, j); continue
            dg = handover(feet_of(ft[k]), feet_of(ft[key])); dg = (dg[0] * min(1., cap / max(1e-6, math.hypot(*dg))), dg[1] * min(1., cap / max(1e-6, math.hypot(*dg))))
            game = max(game, math.hypot(d[0] - dg[0], d[1] - dg[1]))
    r = dict(m6_raw=round(raw, 1), m6_raw_at=raw_at, m6_game=round(game, 1), m6_missing=missing)
    if logs:
        b = logs.get("begin"); q = logs.get("first")
        if b and q and b["stance"] in ft:
            es = js["frames"].get("%s/%s" % (sh, b["stance"])); eq = js["frames"].get("%s/%s_d%s" % (sh, q["pose"], side.lower()))
            s = foot(role, es) if es else None; f1 = foot(role, eq) if eq else None
            if s and f1:
                scr = lambda p: ((AX[0] * p[0] + AY[0] * p[1]) / TEX, (AX[1] * p[0] + AY[1] * p[1]) / TEX)
                # where each was drawn (v0.17 integration: v017-anim-moves draws the stance off his position by its pins;
                # draw0 / draw in the logs), else his position
                p0, p1 = scr(b.get("draw0") or b["pos0"]), scr(q.get("draw") or q["pos"])
                d = handover(s, f1)
                r["m6_film"] = round(math.hypot(d[0] + p1[0] - p0[0], d[1] + p1[1] - p0[1]), 1)
                r["m6_film_raw"] = round(math.hypot(*d), 1)
                r["m6_film_at"] = "%s>%s t %.3f" % (b["stance"], q["pose"], q["t"])
    r["m6"] = missing == 0 and game <= SNAP_MAX and r.get("m6_film", 0) <= SNAP_MAX
    return r


def body(c, ox, oy):
    """centre x, centre y and the ground point's row of a frame as drawn, texels from the feet. v0.18 anim-fix (item 13):
    the ground point's row is the bottom of his body in the columns within 4 texels of his centre (gkdive2_land.py: a man
    lying along the sloped goal line has his lowest texel at his feet, far below his middle; his middle lies on his
    shadow), was his lowest texel"""
    ys, xs = np.nonzero(c[..., 3] > 96)
    if not len(xs): return None
    cx = float(xs.mean() + .5)
    near = np.abs(xs + .5 - cx) <= 4.
    return cx + ox, float(ys.mean() + .5 + oy), float((ys[near].max() if near.any() else ys.max()) + 1 + oy)


def film_logs(pattern):
    """per (view, take, side): the PFGKD2 lines of the mirrored dives' films, in order (pose, ball, pos, t); the logs are
    read in name order, so a scene filmed again on its own (gkdive2_d2_<scene>.log) replaces its batch's film. The
    PFGKD2B lines (M6: the stance drawn when the dive began) go to film_logs.begins, same keys"""
    import glob
    out = collections.defaultdict(list); begins = {}; ticks = {}
    for path in sorted(glob.glob(pattern)):
        cur = None
        for line in open(path, encoding="utf-8", errors="replace"):
            m = SCENE.search(line)
            if m:
                cur = (m.group(2), m.group(4), m.group(3)[-1].upper() if m.group(3)[-1] in "LR" else None)
                out[cur] = []; begins.pop(cur, None); ticks.pop(cur, None)   # a scene filmed again (a later log) replaces the earlier film
                continue
            m = DRAWN.search(line)
            if m and cur:
                side = "R" if m.group(2) == "1" else "L"
                out[(cur[0], cur[1], side)].append(dict(pose=m.group(1), pos=(float(m.group(6)), float(m.group(7))), t=float(m.group(8))))
                continue
            m = BEGIN.search(line)
            if m and cur:   # M6: the stance he was drawn in when the dive began (PFMatch Dive2Begin, the reel's keeper)
                side = "R" if m.group(2).endswith("_dr") else "L"
                begins[(cur[0], cur[1], side)] = dict(stance=m.group(1), takeoff=m.group(2), blend=(float(m.group(3)), float(m.group(4))), pos0=(float(m.group(5)), float(m.group(6))),
                                                      draw0=(float(m.group(7)), float(m.group(8))) if m.group(7) else None)
                continue
            m = TICK1.search(line)
            if m and cur and cur[2]:   # M6: his first dive tick (the scene's side: cat dive_*_L / _R is the screen side)
                ticks[cur] = dict(pose=m.group(1), pos=(float(m.group(2)), float(m.group(3))), t=float(m.group(4)), draw=(float(m.group(5)), float(m.group(6))) if m.group(5) else None)
    film_logs.begins = begins; film_logs.ticks = ticks
    return out


def mirror_report(suffix="_gkdive2", logs=None):
    rows = []; con0 = json.load(open(CONTACT)); conm = json.load(open(CONTACT_M)) if os.path.exists(CONTACT_M) else {}
    L = film_logs(logs) if logs else {}
    for view, base in (("front", "keeper"), ("back", "keeper_back")):
        role = base + suffix
        js, a, hm = load(role)
        sh = "north" if view == "back" else "south"
        fr = js["frames"]
        # M1 over every screen-right frame of the set
        m1_bad = m1_px = m1_n = 0
        for k, e in fr.items():
            if not k.endswith("_dr") or k[:-1] + "l" not in fr: continue
            m1_n += 1; l = fr[k[:-1] + "l"]
            if not (e[0] == l[0] and e[1] == l[1] and e[3] == l[3] and e[4] == l[4] and (e[2] > .5) != (l[2] > .5) and abs(e[5] + l[5] + l[3]) < .02 and e[6] == l[6]): m1_bad += 1
            cr, mr, _, _ = crop(role, e); cl, ml, _, _ = crop(role, l)
            diff = np.any(cr != cl[:, ::-1], axis=2)
            if mr is not None: diff &= ~mr
            m1_px += int(diff.sum())
        gets = {n: A for n, A in js["anims"].items() if n.startswith("gk_getup")}
        g0 = {}
        for n, A in gets.items():
            e = fr.get("%s/%s_f00_dl" % (sh, n))
            if e: g0[n] = body(*(lambda c, m, ox, oy: (c, ox, oy))(*crop(role, e)))
        for take, A in sorted(js["anims"].items()):
            if not take.startswith(("gk_dive_high", "gk_dive_low")) or take not in js.get("gkdive2_path", {}): continue
            S, Ld, G = A["ground"]; n = A["n"]
            for side in "LR":
                d = side.lower()
                bs = []
                for i in range(Ld, n):
                    e = fr.get("%s/%s_f%02d_d%s" % (sh, take, i, d))
                    if not e: continue
                    c, _, ox, oy = crop(role, e)
                    b = body(c, ox, oy)
                    if b: bs.append((i, b))
                if not bs: continue
                cx = [b[0] for _, b in bs]; yl = [b[2] for _, b in bs]
                r = dict(view=view, take=take, side=side, land=Ld, getup=G,
                         m2_low=round(max(abs(y) for y in yl), 2), m2_centre=round(max(abs(x) for x in cx), 2),
                         m4_art=round(max(max(cx) - min(cx), max(yl) - min(yl)), 2))
                r["m2"] = r["m2_low"] <= 1 and r["m2_centre"] <= 1
                last = dict(bs).get(G - 1) or bs[-1][1]
                # M5: against every get-up take's first frame (screen-left frames: a screen-right pair is the same mirrored)
                snaps = {gn: (abs(last[0] - (gb[0] if side == "L" else -gb[0])), abs(last[2] - gb[2]), abs(last[1] - gb[1])) for gn, gb in g0.items() if gb}
                own = dict(bs).get(G)
                if own: snaps["own"] = (abs(last[0] - own[0]), abs(last[2] - own[2]), abs(last[1] - own[1]))
                r["m5_ground"] = round(max(max(v[0], v[1]) for v in snaps.values()), 2) if snaps else None
                r["m5_centre_y"] = round(max(v[2] for v in snaps.values()), 1) if snaps else None
                r["m5"] = r["m5_ground"] is None or r["m5_ground"] <= 1
                r["m4"] = r["m4_art"] <= 1
                # M3: the glove at the save, the mirrored dives' own logs against today's
                c0 = con0.get("%s/%s_%s" % (view, take, side)); cm = conm.get("%s/%s_%s" % (view, take, side))
                if c0 and cm:
                    js0, _, _ = load(base)
                    e0 = js0["frames"].get("%s/%s" % (sh, c0["pose"]))
                    e1 = fr.get("%s/%s_d%s" % (sh, cm["pose"], d))
                    if e0 and e1:
                        cc0, _, ox0, oy0 = crop(base, e0, bool(c0["right"])); _, gl0 = ball_dist(cc0, ox0, oy0, c0["ball"])
                        cc1, _, ox1, oy1 = crop(role, e1); _, gl1 = ball_dist(cc1, ox1, oy1, cm["ball"])
                        r.update(glove_now=round(gl0, 1), glove=round(gl1, 1), dglove=round(gl1 - gl0, 1))
                r["m3"] = "dglove" not in r or r["dglove"] <= 10
                # M4 / M5 in the game: where he stands, frame by frame, from the landing to the get-up
                lg = L.get((view, take, side))
                if lg:
                    fl = .45 if "high" in take else .29
                    down = [q for q in lg if q["t"] >= fl - 1e-3 and ("_f%02d" % G) not in q["pose"] and q["pose"].startswith(take)]
                    after = [q for q in lg if q["t"] >= fl - 1e-3]
                    mv = lambda qs: max((math.hypot(q["pos"][0] - qs[0]["pos"][0], q["pos"][1] - qs[0]["pos"][1]) for q in qs), default=0.)
                    r["m4_game_m"] = round(mv(down), 4) if down else None
                    r["m5_game_m"] = round(mv(after), 4) if after else None
                    r["m4"] = r["m4"] and (r["m4_game_m"] or 0) <= .01
                    r["m5"] = r["m5"] and (r["m5_game_m"] or 0) <= .01
                # M6: set / ready stance -> take-off (next to M5's landing -> get-up)
                fb = getattr(film_logs, "begins", {}).get((view, take, side))
                first = getattr(film_logs, "ticks", {}).get((view, take, side)) or next((q for q in (lg or []) if q["pose"].startswith(take)), None)
                r.update(m6(js, role, sh, take, side, dict(begin=fb, first=first) if fb else None) or {"m6": False, "m6_missing": -1})
                rows.append(r)
        rows.append(dict(view=view, set=role, m1_frames=m1_n, m1_entry_bad=m1_bad, m1_px=m1_px, m1=m1_bad == 0 and m1_px == 0))
    return rows


if __name__ == "__main__" and "--mirror" in sys.argv:
    av = sys.argv[1:]
    suffix = next((a for a in av if a.startswith("_")), "_gkdive2")
    logs = av[av.index("--logs") + 1] if "--logs" in av else None
    rows = mirror_report(suffix, logs)
    out = av[av.index("--out") + 1] if "--out" in av else None
    if out: json.dump(rows, open(out, "w"), indent=0)
    for r in rows:
        if "set" in r: print("%s M1 mirror: %d screen-right frames, %d entries not the mirror, %d texels different outside the head layer -> %s" % (r["set"], r["m1_frames"], r["m1_entry_bad"], r["m1_px"], "ok" if r["m1"] else "FAIL"))
    tk = [r for r in rows if "take" in r]
    for key in ("m2", "m3", "m4", "m5", "m6"):
        bad = [r for r in tk if not r[key]]
        for r in bad[:12]: print("  %s FAIL %s %s %s %s" % (key.upper(), r["view"], r["take"], r["side"], {k: v for k, v in r.items() if k.startswith(key)} | ({"glove_now": r.get("glove_now"), "glove": r.get("glove")} if key == "m3" else {})))
    f = lambda k: max((r[k] for r in tk if r.get(k) is not None), default=None)
    print("%s: %d take-sides | M2 shadow fail %d (worst lowest texel %s, centre %s) | M3 glove fail %d of %d filmed (worst %+s) | M4 slide fail %d (art %s texels, game %s m) | M5 snap fail %d (ground %s texels, centre height %s, game %s m) | M6 set>take-off fail %d (art %s texels before the blend, game %s after, %d filmed: worst %s)" % (
        suffix, len(tk), sum(not r["m2"] for r in tk), f("m2_low"), f("m2_centre"), sum(not r["m3"] for r in tk), sum("dglove" in r for r in tk), f("dglove"),
        sum(not r["m4"] for r in tk), f("m4_art"), f("m4_game_m"), sum(not r["m5"] for r in tk), f("m5_ground"), f("m5_centre_y"), f("m5_game_m"),
        sum(not r["m6"] for r in tk), f("m6_raw"), f("m6_game"), sum("m6_film" in r for r in tk), f("m6_film")))
    sys.exit(0)

if __name__ == "__main__":
    av = sys.argv[1:]
    suffix = next((a for a in av if a.startswith("_")), "_gkdive2")
    rows = report(suffix)
    out = av[av.index("--out") + 1] if "--out" in av else None
    if out: json.dump(rows, open(out, "w"), indent=0)
    bad = [r for r in rows if not (r["d12"] and r["d13"] and r["d14"])]
    for r in bad:
        print("%-5s %-17s %s  D12 %s (med %+.1f toward %s, %d lying)  D13 %s (%d at the net)  D14 %s (glove %s -> %s, %+s)" % (
            r["view"], r["take"], r["side"], "ok" if r["d12"] else "FAIL", r["med"] if r["med"] == r["med"] else 0, r["toward"], r["lying"],
            "ok" if r["d13"] else "FAIL", r["goal"], "ok" if r["d14"] else "FAIL", r.get("glove_now"), r.get("glove"), r.get("dglove")))
    n = len(rows); filmed = sum(1 for r in rows if "glove" in r)
    print("%s: %d take-sides (%d with contact): D12 fail %d, D13 fail %d, D14 fail %d" % (suffix, n, filmed, sum(not r["d12"] for r in rows),
          sum(not r["d13"] for r in rows), sum(not r["d14"] for r in rows)))
