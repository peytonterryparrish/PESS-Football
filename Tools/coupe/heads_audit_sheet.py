"""v0.18 anim-fix (owner, item 4: "go through all the animations ... the heads and the hair"): contact sheets of a set's takes as
the game draws them with -pfheads, through heads_checks.render (the game's draw replica), for looking at by eye.

  python -I Tools/coupe/heads_audit_sheet.py <role> <out_prefix> [--head bald] [--only text,text] [--flagged report.json]
                                             [--scale 1] [--width 2400] [--flagmin 6]

One row per take and facing (every frame, as drawn: flip applied), on grass. The default head is "bald": his scalp is skin,
so any brown left of the drawn (France) mullet shows. Marks: the drawn hair the erase left (the set's look map, G >= 128:
the game draws it in HIS hair colour) in magenta; a drawing with no head anchor (the drawn head kept) framed red; a frame
flagged hidden (the head under his arms or body) with a grey dot, drawn after the body (bit 0) with a cyan one.
--only: takes whose name has one of the texts; --flagged: only takes with a drawing listed in a heads_hairleft.py report
(--flagmin, default 6, texels left, or no anchor). Pages <out_prefix>_NN.png, at most 1600 rows of pixels each.
"""
import json, os, re, sys, collections
import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import heads as H, heads_checks as C
Image.MAX_IMAGE_PIXELS = None
FRAME = re.compile(r"^(.+)_f(\d+)(_d[lr])?$")


def rows_of(js, only=None):
    out = collections.defaultdict(list)
    for k in js["frames"]:
        d, p = k.split("/"); m = FRAME.match(p)
        if not m: continue
        take = m.group(1) + (m.group(3) or "")
        if only and not any(o in take for o in only): continue
        out[(take, d)].append((int(m.group(2)), k))
    return {key: [k for _, k in sorted(v)] for key, v in sorted(out.items())}


def tile(R, hair, k, head, sc):
    v = R.js["frames"][k]; rk = H.rk_of(v)
    R.byrk[rk] = k
    d = C.render(R, rk, head, 8, keep_mullet=False)
    im = d["img"].astype(np.float32)
    x, y, w, h = map(int, rk.split(","))
    crop, _, ops = R.crop(rk)
    hc = hair[y:y + h, x:x + w] & (crop[..., 3] >= 96)
    if d["anc"]:
        gone = (ops[..., 3] > 0)
        left = hc & ~gone
    else:
        left = hc
    lm = np.zeros(im.shape[:2], bool); lm[8:8 + h, 8:8 + w] = left
    im[lm] = (255, 0, 255, 255)
    if v[2] > .5: im = im[:, ::-1]
    bg = np.zeros(im.shape[:2] + (3,), np.float32); bg[:] = (58, 118, 58)
    al = im[..., 3:4] / 255.; c = (bg * (1 - al) + im[..., :3] * al).astype(np.uint8)
    t = Image.fromarray(c)
    if sc != 1: t = t.resize((t.size[0] * sc, t.size[1] * sc), Image.NEAREST)
    dr = ImageDraw.Draw(t)
    if not d["anc"]: dr.rectangle([0, 0, t.size[0] - 1, t.size[1] - 1], outline=(255, 0, 0), width=2)
    else:
        fl = d["flags"]
        if fl & 4: dr.ellipse([2, 2, 7, 7], fill=(170, 170, 170))
        if fl & 1: dr.ellipse([9, 2, 14, 2 + 5], fill=(0, 230, 230))
    return t, int(left.sum()), bool(d["anc"])


def main():
    av = sys.argv[1:]
    role, prefix = av[0], av[1]
    opt = lambda n, d=None: av[av.index(n) + 1] if n in av else d
    head = opt("--head", "bald"); sc = int(opt("--scale", "1")); W = int(opt("--width", "2400"))
    only = opt("--only"); only = only.split(",") if only else None
    R = C.Role(role)
    hair = H.look_hair(role)
    rows = rows_of(R.js, only)
    if opt("--flagged"):
        rep = json.load(open(opt("--flagged")))[role]; fm = int(opt("--flagmin", "6"))
        bad = set()
        for v in rep.values():
            if (not v["anchored"] and v["hair"] >= 6) or (v["anchored"] and v["left"] >= fm): bad |= set(v["keys"])
        rows = {key: ks for key, ks in rows.items() if any(k in bad for k in ks)}
    pages, cur, Y = [], [], 0
    stats = collections.Counter()
    for (take, d), ks in rows.items():
        ts = []
        for k in ks:
            t, nl, anc = tile(R, hair, k, head, sc); ts.append(t)
            stats["frames"] += 1; stats["no_anchor"] += not anc; stats["left6"] += nl >= 6
        # wrap a long take
        lines, line, X = [], [], 0
        for t in ts:
            if X + t.size[0] + 2 > W - 150 and line: lines.append(line); line, X = [], 0
            line.append(t); X += t.size[0] + 2
        if line: lines.append(line)
        for li, line in enumerate(lines):
            hh = max(t.size[1] for t in line)
            row = Image.new("RGB", (W, hh + 2), (16, 16, 16))
            dr = ImageDraw.Draw(row)
            if li == 0: dr.text((2, 2), "%s\n%s" % (d, take), fill=(255, 255, 255))
            X = 150
            for t in line: row.paste(t, (X, 0)); X += t.size[0] + 2
            if Y + row.size[1] > 1600 and cur: pages.append(cur); cur, Y = [], 0
            cur.append(row); Y += row.size[1]
    if cur: pages.append(cur)
    for i, pg in enumerate(pages):
        Hh = sum(r.size[1] for r in pg)
        sh = Image.new("RGB", (W, Hh), (16, 16, 16)); Y = 0
        for r in pg: sh.paste(r, (0, Y)); Y += r.size[1]
        sh.save("%s_%02d.png" % (prefix, i), optimize=True)
    print("%s: %d rows (take x facing), %d frames, %d pages; frames with no anchor %d, with 6+ drawn-hair texels left %d" % (
        role, len(rows), stats["frames"], len(pages), stats["no_anchor"], stats["left6"]), flush=True)


if __name__ == "__main__":
    main()
