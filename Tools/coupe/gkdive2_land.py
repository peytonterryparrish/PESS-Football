"""v0.18 anim-fix (owner, item 13): "On the south side of the field, the goalkeeper dives going to the left and to the right
could be a little bit better. When they finish diving, they completely land on the ground and then get back up; right now
they're kind of still floating in the air."

Why he floats: gkdive2.py anchor_pass puts a lying frame's anchor (the game's ground point: his shadow, where he lies, the
turf he throws up) at his body's centre across and his LOWEST texel down. A man lying along the goal line, which the camera
shows as a 40.6-degree slope, has his lowest texel at his feet (screen-left dive) far below his middle, so the shadow sat
under his middle at the height of his feet: 15-30 texels of grass between his body and his shadow on every landed frame,
both ends (the back set at the south end reads worst: the drawings are the flight pose seen from behind).

The fix, on the gkdive2 sets' data only (no drawing changes, no engine change):
  - landed frames (the take's ground[1] to its last frame): the anchor is his body's centre across and the bottom of his
    body in the columns at that centre (CONTACT texels either side), so his middle lies on his shadow;
  - flight frames (take-off to landing): the anchor's line comes down to that new landing line, slowly at first (u squared),
    so he is still well above his shadow in the air and comes down onto it at the landing;
  - the take's ground path ("a", the take-off to the landing) and the lying outline ("ext", the points nearest / furthest
    from the net, for the push out of the net) follow; screen-right stays the mirror of screen-left (_dr = _dl mirrored);
  - the get-ups that follow a dive: their first frame takes the same anchor (so the get-up starts where the dive left
    him), the frames he still lies in keep his middle on the line, and by the frame he sits up on the anchor is back on his
    lowest row (the drawing's own place, as gkdive2 had it) at 6 texels a frame at most: no slide, no jump.
The picture of a dive is where it was: the game moves him with the anchor (Dive2Pos follows "a"). His position, and so his
shadow, sits that much nearer his middle. Saves are unchanged (they are judged at DiveVPos). The take-off frame and the
set > take-off hand-over (gkdive2_feet) are not touched. Run it again: it changes nothing (idempotent).

  python -I Tools/coupe/gkdive2_land.py [--dry] [--roles keeper_gkdive2,...]
"""
import json, os, re, sys
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
W98A = os.path.join(ROOT, "GameData", "Sprites", "W98A")
Image.MAX_IMAGE_PIXELS = None
CONTACT = 4.0
GETUP_SIT = 2.0    # texels: a get-up frame whose middle's bottom is this near its lowest row sits (or kneels) on it
GETUP_STEP = 6.0   # texels a frame at most the get-up's drop goes to nothing at (more only if it must: its first frame's)
WX = (0.04137, -0.04819)   # = gkdive2.WX: world x per screen texel direction (which end of him is nearest the net)
ROLES = [r + s for r in ("keeper", "keeper_back", "keeper_gkhold_a", "keeper_back_gkhold_a", "keeper_gkhold_c", "keeper_back_gkhold_c")
         for s in ("_gkdive2", "_gkdive2_moves2")]


def ease(u):
    """how much of the landing's new line a flight frame takes: little early on (he is high in the air over his shadow),
    all of it as he comes down (u squared over take-off .. landing)"""
    return u * u


def flip_entry(e):
    return [e[0], e[1], 0 if e[2] > .5 else 1, e[3], e[4], round(-(e[5] + e[3]), 2), e[6]]


def body(atlas, e):
    """a frame as drawn (flip applied), texels from its anchor: centre x, lowest row, the bottom of the body at the centre
    (the lowest texel's bottom edge in the columns within CONTACT of the centre), the bottom contour (per column)"""
    c = atlas[e[1]:e[1] + e[4], e[0]:e[0] + e[3]]
    if e[2] > .5: c = c[:, ::-1]
    ys, xs = np.nonzero(c[..., 3] > 96)
    if not len(xs): return None
    bot = np.full(c.shape[1], -1); np.maximum.at(bot, xs, ys)
    cols = np.nonzero(bot >= 0)[0]
    cx = float(xs.mean() + .5)
    near = cols[np.abs(cols + .5 - cx) <= CONTACT]
    ycon = float(bot[near].max() + 1) if len(near) else float(ys.max() + 1)
    return dict(cx=cx + e[5], ylow=float(ys.max() + 1 + e[6]), ycon=ycon + e[6],
                cont=np.stack([cols + .5 + e[5], bot[cols] + 1. + e[6]], 1))


def keys_of(js, name):
    out = {}
    for k in js["frames"]:
        d, p = k.split("/")
        m = re.match(re.escape(name) + r"_f(\d+)_dl$", p)
        if m: out[int(m.group(1))] = k
    return out


def land(role, dry=False):
    jp = os.path.join(W98A, role + ".json")
    js = json.load(open(jp))
    if "gkdive2_path" not in js: return None
    atlas = np.asarray(Image.open(os.path.join(W98A, role + ".png")).convert("RGBA"))
    fr = js["frames"]; path = js["gkdive2_path"]
    st = dict(dives=0, getups=0, gap_before=[], gap_after=[], moved=[])
    for name, A in js["anims"].items():
        ks = keys_of(js, name)
        if not ks: continue
        if name.startswith("gk_getup"):
            # gkdive2 anchors every get-up frame at its body's centre across and its lowest row. The first frame takes the
            # landing's line (his middle on his shadow, as the dive's last frame: the hand-over); while he lies the drop of
            # each frame (its middle's bottom above its lowest row) is kept, and it goes to nothing by the frame he sits up
            # on (the drop GETUP_SIT or less: his seat is his lowest row) at GETUP_STEP texels a frame at most. Kneeling and
            # standing frames are as gkdive2 drew them (their middle's bottom is the gap between his legs, not the grass).
            # (v0.18 first cut took each frame's own drop: the picture jumped up to 25 texels a frame as he knelt up)
            B = {i: body(atlas, fr[k]) for i, k in ks.items()}
            if any(B[i] is None or abs(B[i]["cx"]) >= .6 for i in B): continue
            I = sorted(B); g = {i: B[i]["ylow"] - B[i]["ycon"] for i in I}
            fm = next((i for i in I[1:] if g[i] <= GETUP_SIT), I[-1] + 1)
            s = {i: (g[i] if i < fm else 0.) for i in I}
            step = max(GETUP_STEP, g[I[0]] / max(1, fm - I[0]))
            for j in range(len(I) - 2, -1, -1): s[I[j]] = min(s[I[j]], s[I[j + 1]] + step)
            for j in range(1, len(I)): s[I[j]] = min(s[I[j]], s[I[j - 1]] + step)
            for i in I:
                k = ks[i]; e = list(fr[k])
                # (lowest row on the anchor, as gkdive2 had it, then this frame's drop: run again, it changes nothing)
                e6 = round(e[6] - B[i]["ylow"] + s[i], 2)
                if abs(e6 - e[6]) < .005: continue
                e[6] = e6; fr[k] = e
            st["getups"] += 1
            continue
        g = A.get("ground")
        if not g or name not in path or g[1] < 0: continue
        S, L, _ = g
        B = {i: body(atlas, fr[k]) for i, k in ks.items() if i >= S}
        if L not in B or not B[L]: continue
        dyL = B[L]["ycon"]   # (the landed frames' lowest row is on the anchor: ylow = 0, so this is the gap)
        st["gap_before"] += [B[i]["ylow"] - B[i]["ycon"] for i in B if i >= L and B[i]]
        for i, k in ks.items():
            if i <= S or i not in B or not B[i]: continue
            dy = ease((i - S) / max(1, L - S)) * dyL if i < L else B[i]["ycon"]
            if abs(dy) < .005: continue
            e = list(fr[k]); e[6] = round(e[6] - dy, 2); fr[k] = e
            if i >= L: st["moved"].append(-dy)
        a = path[name]["a"]
        for j in range(len(a)):
            a[j] = [a[j][0], round(a[j][1] + ease(j / max(1, L - S)) * dyL, 2)]
        pts = []
        for i, k in ks.items():
            if i < L: continue
            b = body(atlas, fr[k])
            if b: pts.append(b["cont"]); st["gap_after"].append(b["ylow"] - b["ycon"])
        P = np.concatenate(pts) if pts else np.zeros((1, 2))
        ext = []
        for sx in (1, -1):
            Q = P * np.array([sx, 1.]); w = Q[:, 0] * WX[0] + Q[:, 1] * WX[1]
            ext += [[round(float(Q[np.argmax(w), 0]), 1), round(float(Q[np.argmax(w), 1]), 1)], [round(float(Q[np.argmin(w), 0]), 1), round(float(Q[np.argmin(w), 1]), 1)]]
        path[name]["ext"] = ext
        st["dives"] += 1
    for k in [k for k in fr if k.endswith("_dr")]:
        if k[:-1] + "l" in fr: fr[k] = flip_entry(fr[k[:-1] + "l"])
    if not dry: json.dump(js, open(jp, "w"), separators=(",", ":"))
    mv = np.array(st["moved"]) if st["moved"] else np.zeros(1)
    print("%-36s dives %3d get-ups %d | landed frames: his middle's bottom above his shadow's line before median %.1f max %.1f texels; "
          "anchor moved up median %.1f max %.1f" % (role, st["dives"], st["getups"], np.median(st["gap_before"] or [0]), max(st["gap_before"] or [0]),
                                                    float(np.median(mv)), float(mv.max())), flush=True)
    return st


if __name__ == "__main__":
    args = sys.argv[1:]; dry = "--dry" in args
    roles = ROLES
    if "--roles" in args: roles = args[args.index("--roles") + 1].split(",")
    for r in roles:
        if os.path.exists(os.path.join(W98A, r + ".json")): land(r, dry)
