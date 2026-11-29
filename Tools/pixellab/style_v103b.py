"""v0.10.3b: art-style consistency audit. Every approved take (ArtWork/raw_12/<body>/<dir>/<anim>) is measured against
that direction's base rotation (ArtWork/raw_base_n/<body>/rot12_<dir>.png): figure height/width, head height, outline
darkness, colours off the reference palette, saturation, contrast, pixel noise. Contact sheets (reference + frames, all
7 drawn directions per anim, on grass, 3x) go to ArtWork/audit_v103b/sheets/.
  python Tools/pixellab/style_v103b.py [--sheets] [--out=metrics.json] [anim ...]"""
import os, sys, json, glob, colorsys, math
from PIL import Image, ImageDraw

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
RAW12 = os.path.join(ROOT, "ArtWork", "raw_12"); BASE = os.path.join(ROOT, "ArtWork", "raw_base_n")
AUD = os.environ.get("PF_AUD") or os.path.join(ROOT, "ArtWork", "audit_v103b")
DRAWN = ["south", "a030", "a060", "east", "a120", "a150", "north"]
GRASS = (58, 120, 52, 255)

def ref(body, d):
    return Image.open(os.path.join(BASE, body, f"rot12_{d}.png")).convert("RGBA")

def pix(im):
    px = im.load(); W, H = im.size
    return [(x, y, px[x, y]) for y in range(H) for x in range(W) if px[x, y][3] >= 128]

def lum(c): return 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2]

def is_blue(c): return c[2] > 80 and c[2] > c[0] + 40 and c[2] > c[1] + 20

def feats(im, refpal=None):
    p = pix(im)
    if not p: return None
    bb = im.getbbox(); W, H = im.size; a = im.load()
    h = bb[3] - bb[1]; w = bb[2] - bb[0]
    solid = {(x, y): c for x, y, c in p}
    # outline: opaque pixels with a transparent 4-neighbour
    edge = [c for (x, y), c in solid.items() if any((x + dx, y + dy) not in solid for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))]
    edge_l = sum(lum(c) for c in edge) / len(edge)
    dark_edge = sum(1 for c in edge if lum(c) < 70) / len(edge)
    ls = [lum(c) for c in solid.values()]; ml = sum(ls) / len(ls); sd = math.sqrt(sum((l - ml) ** 2 for l in ls) / len(ls))
    sat = sum(colorsys.rgb_to_hsv(*[v / 255 for v in c[:3]])[1] for c in solid.values()) / len(solid)
    cols = len(set(c[:3] for c in solid.values()))
    # noise: pixel unlike all its 4 neighbours (colour distance > 40)
    def dist(c1, c2): return abs(c1[0] - c2[0]) + abs(c1[1] - c2[1]) + abs(c1[2] - c2[2])
    noise = 0
    for (x, y), c in solid.items():
        nb = [solid.get((x + dx, y + dy)) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))]
        nb = [n for n in nb if n]
        if len(nb) >= 3 and all(dist(c, n) > 60 for n in nb): noise += 1
    # head: rows from the top to the first row with shirt blue
    head = None
    for y in range(bb[1], bb[3]):
        if sum(1 for x in range(bb[0], bb[2]) if (x, y) in solid and is_blue(solid[(x, y)])) >= 3: head = y - bb[1]; break
    # head width: widest non-blue row above the shirt; torso: widest run of shirt blue in one row; shorts green / skin tone
    hw = max((sum(1 for x in range(bb[0], bb[2]) if (x, y) in solid) for y in range(bb[1], bb[1] + head)), default=0) if head else None
    tw = max(sum(1 for x in range(bb[0], bb[2]) if (x, y) in solid and is_blue(solid[(x, y)])) for y in range(bb[1], bb[3]))
    gr = [c for c in solid.values() if c[1] > 90 and c[1] > c[0] + 40 and c[1] > c[2] + 30]
    green_l = sum(lum(c) for c in gr) / len(gr) if gr else None
    sk = [c for c in solid.values() if c[0] > 150 and c[0] > c[1] + 20 and c[1] > c[2] and c[1] > 90]
    skin_l = sum(lum(c) for c in sk) / len(sk) if sk else None
    off = None
    if refpal:
        far = sum(1 for c in solid.values() if min(dist(c, r) for r in refpal) > 45)
        off = far / len(solid)
    return {"h": h, "w": w, "n": len(solid), "edge_l": edge_l, "dark_edge": dark_edge, "lum": ml, "contrast": sd, "sat": sat,
            "cols": cols, "noise": noise / len(solid), "head": head, "off": off, "hw": hw, "tw": tw, "green_l": green_l, "skin_l": skin_l}

def take_frames(body, d, anim):
    return [Image.open(f).convert("RGBA") for f in sorted(glob.glob(os.path.join(RAW12, body, d, anim, "f*.png")))]

def measure(body, anim):
    out = {}
    for d in DRAWN:
        fr = take_frames(body, d, anim)
        if not fr: continue
        r = ref(body, d); rp = list(set(c[:3] for _, _, c in pix(r)))
        rf = feats(r)
        fs = [f for f in (feats(im, rp) for im in fr) if f]
        if not fs: continue
        avg = {k: sum(f[k] for f in fs if f[k] is not None) / max(1, sum(1 for f in fs if f[k] is not None)) for k in fs[0]}
        avg["hmax"] = max(f["h"] for f in fs)
        out[d] = {"ref": rf, "take": avg, "nframes": len(fr)}
    return out

def cell(im, s=3, box=None, cw=240, ch=252):
    """the frame on grass, cropped to box (default: the middle of a 96 canvas), scaled s times, bottom-centred"""
    g = Image.new("RGBA", im.size, GRASS); g.alpha_composite(im)
    if box is None:
        box = (8, 10, 88, 94) if im.size == (96, 96) else None
    if box is None:
        bb = im.getbbox() or (0, 0, im.width, im.height); cx = (bb[0] + bb[2]) // 2
        box = (cx - cw // (2 * s), max(0, bb[3] + 2 - ch // s), cx + cw // (2 * s), bb[3] + 2)
    g = g.crop(box).resize(((box[2] - box[0]) * s, (box[3] - box[1]) * s), Image.NEAREST)
    out = Image.new("RGBA", (cw, ch), GRASS); out.paste(g, ((cw - g.width) // 2, ch - g.height)); return out

def sheet(body, anim, path, maxf=8, label="", rows=None):
    rows = rows or DRAWN
    data = []
    for d in rows:
        fr = take_frames(body, d, anim) if not isinstance(d, tuple) else d[1]
        name = d if not isinstance(d, tuple) else d[0]
        if not fr: continue
        if len(fr) > maxf: fr = [fr[round(i * (len(fr) - 1) / (maxf - 1))] for i in range(maxf)]
        rd = name.split(":")[0]
        data.append((name, [ref(body, rd)] + fr))
    if not data: return
    cw, ch = 240, 252
    ncol = max(len(x[1]) for x in data)
    S = Image.new("RGBA", (40 + ncol * (cw + 4), 20 + len(data) * (ch + 4)), (30, 30, 30, 255)); dr = ImageDraw.Draw(S)
    dr.text((4, 4), f"{body} {anim} {label}  (col 0 = base rotation)", fill=(255, 255, 255, 255))
    for r, (name, ims) in enumerate(data):
        y = 20 + r * (ch + 4)
        for li, part in enumerate(name.replace("|", ":").split(":")): dr.text((2, y + 4 + 12 * li), part[:6], fill=(255, 255, 0, 255))
        for c, im in enumerate(ims):
            S.paste(cell(im), (40 + c * (cw + 4), y))
    os.makedirs(os.path.dirname(path), exist_ok=True); S.convert("RGB").save(path)

def anims(body):
    return sorted(set(os.path.basename(p) for p in glob.glob(os.path.join(RAW12, body, "*", "*")) if os.path.isdir(p)))

if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    outp = next((a[6:] for a in sys.argv if a.startswith("--out=")), os.path.join(AUD, "metrics.json"))
    res = {}
    for body in ("N01", "NK1"):
        for a in anims(body):
            if args and a not in args: continue
            res[f"{body}/{a}"] = measure(body, a)
            if "--sheets" in sys.argv: sheet(body, a, os.path.join(AUD, "sheets", f"{body}_{a}.png"))
            print(body, a, flush=True)
    json.dump(res, open(outp, "w"), indent=1)
