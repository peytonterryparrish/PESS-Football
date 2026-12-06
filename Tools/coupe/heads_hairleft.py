"""v0.18 anim-fix (owner: "fix the brown hair dives", "make sure all the hairs look good"): per drawing, the drawn (France)
head's hair the game still shows on a man who is not on the France head. With -pflooks the body is drawn through the look
map, so any texel of the drawn mullet the erase left is drawn in HIS hair colour in the mullet's shape: the "brown hair"
on a bald keeper's dive. Counted on the game's own files: the role's look map (G = hair weight) after the role's erase ops
(<role>_hdops.png), on every unique drawing of the set; a drawing with no head anchor keeps its whole drawn head.

  python -I Tools/coupe/heads_hairleft.py [--roles r,r] [--min N] [--out report.json]

Prints per set: drawings, drawings with no anchor (and the takes), drawings with N+ hair texels left after the erase.
"""
import json, os, re, sys, collections
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import heads as H
Image.MAX_IMAGE_PIXELS = None
W98A = H.W98A


def take_of(k):
    d, p = k.split("/"); m = re.match(r"(.+)_f(\d+)(_d[lr])?$", p)
    return (d, m.group(1) + (m.group(3) or "")) if m else None


def role_report(role, nmin=6):
    js = json.load(open(os.path.join(W98A, role + ".json")))
    hj = json.load(open(os.path.join(W98A, role + "_heads.json")))
    look = np.asarray(Image.open(os.path.join(W98A, role + "_looks.png")).convert("RGBA"))
    a = np.asarray(Image.open(os.path.join(W98A, role + ".png")).convert("RGBA"))
    ops = np.asarray(Image.open(os.path.join(W98A, role + "_hdops.png")).convert("RGBA"))
    byrk = collections.defaultdict(list)
    for k, v in js["frames"].items(): byrk[H.rk_of(v)].append(k)
    out = {}
    for rk, ks in byrk.items():
        x, y, w, h = map(int, rk.split(","))
        anc = any(k in hj["frames"] for k in ks)
        hair = (look[y:y + h, x:x + w, 1] >= 128) & (a[y:y + h, x:x + w, 3] >= 96)
        if anc:
            o = ops[y:y + h, x:x + w]
            gone = (o[..., 3] > 0) & (o[..., 0] == 1)
            cp = (o[..., 3] > 0) & (o[..., 0] == 2)
            # a copied texel takes the body texel it copies (its own look weight goes with it in the game's look map)
            left = hair & ~gone & ~cp
            ys, xs = np.nonzero(cp)
            if len(ys):
                sy = np.clip(ys + o[ys, xs, 2].astype(int) - 128, 0, h - 1); sx = np.clip(xs + o[ys, xs, 1].astype(int) - 128, 0, w - 1)
                left[ys, xs] = hair[sy, sx]
        else:
            left = hair
        out[rk] = dict(keys=sorted(ks), anchored=anc, hair=int(hair.sum()), left=int(left.sum()))
    return out


if __name__ == "__main__":
    args = sys.argv[1:]
    roles = None; nmin = 6; outp = None
    while args:
        t = args.pop(0)
        if t == "--roles": roles = args.pop(0).split(",")
        elif t == "--min": nmin = int(args.pop(0))
        elif t == "--out": outp = args.pop(0)
    roles = roles or [r for r in H.ROLES if os.path.exists(os.path.join(W98A, r + "_heads.json"))]
    rep = {}
    for role in roles:
        r = role_report(role, nmin); rep[role] = r
        noanc = [v for v in r.values() if not v["anchored"] and v["hair"] >= nmin]
        left = [v for v in r.values() if v["anchored"] and v["left"] >= nmin]
        tk = sorted({"/".join(take_of(k)) for v in noanc for k in v["keys"] if take_of(k)})
        tl = collections.Counter("/".join(take_of(k)) for v in left for k in v["keys"][:1] if take_of(k))
        print("%-40s drawings %5d | no anchor, drawn hair shown: %3d drawings in %3d takes | anchored, %d+ hair texels left: %3d (worst %d)" % (
            role, len(r), len(noanc), len(tk), nmin, len(left), max([v["left"] for v in r.values() if v["anchored"]] or [0])), flush=True)
        if noanc: print("    no anchor:", ", ".join(tk[:30]), "..." if len(tk) > 30 else "")
        if left: print("    hair left:", ", ".join("%s(%d)" % kv for kv in tl.most_common(16)))
    if outp: json.dump(rep, open(outp, "w"))
