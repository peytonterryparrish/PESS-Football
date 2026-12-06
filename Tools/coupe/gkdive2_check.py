"""v0.17 heads_keepers: the dive checks of the Fable audit (D12-D14), from the atlases, every take-side of both sets.

  python -I Tools/coupe/gkdive2_check.py [suffix] [--out report.json]     suffix: _gkdive2 (default), _gkhold_a_gkdive2, ...

D12 line     the lying frames' body axis (pointing at the head) against the goal line (40.6 degrees: up-left for a dive to
             screen-left, down-right for screen-right); per take-side the median at most 5 degrees off and never more
             than 3 toward the goal side. The back set's head direction is folded onto the line (as the audit did).
D13 no back  front set, screen-right: at most 1 airborne frame with the head direction 20-72 degrees (up-right, at the net).
D14 contact  the ball against the nearest glove pixel at the save, redrawn against today, at most 10 texels worse.
             Where the ball is at the save and which frame is drawn then: ArtWork/wc98/gkdive2_contact.json (the gkdive2
             film logs, PFGKREEL contact + PFGKD2, keyed view/take_side so front and back no longer overwrite each other).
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
