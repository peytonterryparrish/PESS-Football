"""v0.15: the load-time kit recolour (PFSprites.cpp RecolourTakes) in Python, to see the colour bleed per nation.
  python Tools/coupe/kit_bleed_check.py [nation ...] [--new]   -> ArtWork/coupe/kit_bleed_v015/<nation>.png
Each sheet: a few frames (walk, run, shot, idle) in four facings, France original on top, the nation below, 4x."""
import json, os, sys, colorsys
from PIL import Image
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
W = os.path.join(ROOT, "GameData", "Sprites", "W98A")
OUT = os.path.join(ROOT, "ArtWork", "coupe", "kit_bleed_v015")
def hexc(h): return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))
def skin(r, g, b):
    mx, mn = max(r, g, b), min(r, g, b); ch = (mx - mn) / 255; l = (mx + mn) / 510
    if ch <= .1 or l >= .8: return False
    d = mx - mn
    h = 60 * (((g - b) / d) % 6) if mx == r else 60 * ((b - r) / d + 2) if mx == g else 60 * ((r - g) / d + 4)
    return 12 <= h <= 45
def recolour_old(_, mp):
    mp = [(hexc(k), hexc(v)) for k, v in mp.items()]; cache = {}
    def f(c):
        if c in cache: return cache[c]
        r, g, b = c
        if not skin(r, g, b):
            bd, bm = 41, None
            for k, v in mp:
                d = abs(r - k[0]) + abs(g - k[1]) + abs(b - k[2])
                if d < bd: bd, bm = d, (k, v)
            if bm: k, v = bm; r, g, b = [max(0, min(255, c[i] + v[i] - k[i])) for i in range(3)]
        cache[c] = (r, g, b); return cache[c]
    return f
NATS = None
def part(r, g, b):
    """v0.15: which part of the France home kit a pixel belongs to: 0 shirt (blue), 2 shorts (white, numbers), 3 socks (red), -1 none"""
    mx, mn = max(r, g, b), min(r, g, b); ch = (mx - mn) / 255; l = (mx + mn) / 510
    if mx == mn: h = 0
    else:
        d = mx - mn
        h = 60 * (((g - b) / d) % 6) if mx == r else 60 * ((b - r) / d + 2) if mx == g else 60 * ((r - g) / d + 4)
    if 195 <= h <= 258 and ch >= .18 and l < .78: return 0
    if l >= .62 and (ch < .06 or (180 <= h <= 300 and ch < .3)): return 2
    if (h >= 340 or h <= 8) and ch >= .40: return 3
    return -1
def luma(c): return (.299 * c[0] + .587 * c[1] + .114 * c[2]) / 255
def recolour_new(nat, kind="home"):
    global NATS
    if NATS is None:
        NATS = {x["id"]: x for x in json.load(open(os.path.join(ROOT, "GameData", "Nations", "nations.json")))["items"]}
    fr = NATS["france"]["kits"]["home"]; nk = NATS[nat]["kits"][kind]
    keys = ["shirt", "trim", "shorts", "socks"]
    ref = {i: hexc(fr[k][1:]) for i, k in enumerate(keys)}; to = {i: hexc(nk[k][1:]) for i, k in enumerate(keys)}
    cache = {}
    def f(c):
        if c in cache: return cache[c]
        r, g, b = c; p = part(r, g, b)
        if p < 0: cache[c] = c; return c
        k = luma(c) / max(.05, luma(ref[p])); k = 1 + (k - 1) * .75; k = max(.3, min(1.3, k))
        o = tuple(max(0, min(255, int(to[p][i] * k + .5))) for i in range(3)); cache[c] = o; return o
    return f
NEW = None
def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]; new = "--new" in sys.argv
    km = json.load(open(os.path.join(W, "kitmaps.json"))); js = json.load(open(os.path.join(W, "player.json")))
    atlas = Image.open(os.path.join(W, "player.png")).convert("RGBA")
    picks = [(d, a) for a in ("walk_00_f03", "run_00_f04", "shot_00_f05", "idle_00_f00") for d in ("south", "east", "north", "north-west")]
    crops = []
    for d, a in picks:
        k = "%s/%s" % (d, a)
        if k not in js["frames"]: continue
        x, y, _, w, h = js["frames"][k][:5]; crops.append(atlas.crop((x, y, x + w, y + h)))
    os.makedirs(OUT, exist_ok=True)
    for nat in args or [n for n in km if n != "france"]:
        f = recolour_old(None, km[nat]["player"]) if not new else recolour_new(nat)
        cw = max(c.width for c in crops); ch = max(c.height for c in crops)
        sheet = Image.new("RGBA", (cw * len(crops), ch * 2), (60, 120, 60, 255))
        for i, c in enumerate(crops):
            sheet.alpha_composite(c, (i * cw, 0)); o = c.copy(); p = o.load()
            for yy in range(o.height):
                for xx in range(o.width):
                    r, g, b, a = p[xx, yy]
                    if a: p[xx, yy] = f((r, g, b)) + (a,)
            sheet.alpha_composite(o, (i * cw, ch))
        sheet = sheet.resize((sheet.width * 3, sheet.height * 3), Image.NEAREST)
        sheet.save(os.path.join(OUT, nat + (".new" if new else "") + ".png")); print(nat)
if __name__ == "__main__": main()
