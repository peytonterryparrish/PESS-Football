"""Flags frames where PixelLab drew a football: a small light disc (radius 3-6 px) whose rim is mostly empty space or
dark outline. Kit parts that are light (white shorts, socks, gloves) sit inside the body, so their rim is cloth or skin.
Used by round 4 to reject takes, never to repaint them.
  python Tools/pixellab/ball_detect.py <take dir> ...   -> prints per-frame scores"""
import sys, glob, os, math
from PIL import Image

def _lum(p): return .3 * p[0] + .59 * p[1] + .11 * p[2]

def score(im):
    """best ball-likeness in the frame (0..1) and where"""
    im = im.convert("RGBA"); W, H = im.size; px = im.load()
    best = (0, None)
    for r in (4, 5, 6):
        inner = [(dx, dy) for dx in range(-r, r + 1) for dy in range(-r, r + 1) if dx * dx + dy * dy <= (r - .5) ** 2]
        ring = [(round((r + 1.5) * math.cos(t)), round((r + 1.5) * math.sin(t))) for t in [k * math.pi / 12 for k in range(24)]]
        for cy in range(r + 2, H - r - 2):
            for cx in range(r + 2, W - r - 2):
                c = px[cx, cy]
                if c[3] < 100 or _lum(c) < 120: continue
                light = dark = 0
                for dx, dy in inner:
                    p = px[cx + dx, cy + dy]
                    if p[3] < 100: light = -99; break
                    l = _lum(p); sat = max(p[:3]) - min(p[:3])
                    if sat > 70 and l > 60: light = -99; break   # claret/sky kit or skin: not a ball
                    if l > 150 and sat < 45: light += 1
                    elif l < 70 and dx * dx + dy * dy <= (r - 1.5) ** 2: dark += 1   # patches inside, not an edge
                if light < 0: continue
                fl = light / len(inner)
                if fl < .55 or dark == 0: continue            # a ball is mostly white with some black patches
                rim = sum(1 for dx, dy in ring if not (0 <= cx + dx < W and 0 <= cy + dy < H) or
                          px[cx + dx, cy + dy][3] < 100 or _lum(px[cx + dx, cy + dy]) < 60) / len(ring)
                empty = sum(1 for dx, dy in ring if not (0 <= cx + dx < W and 0 <= cy + dy < H) or
                            px[cx + dx, cy + dy][3] < 100) / len(ring)
                s = min(fl, rim, empty + .25)
                if s > best[0]: best = (s, (cx, cy, r))
    return best

def take_score(d):
    out = []
    for f in sorted(glob.glob(os.path.join(d, "f*.png"))):
        out.append(score(Image.open(f))[0])
    return out

if __name__ == "__main__":
    for d in sys.argv[1:]:
        s = take_score(d)
        print(d, " ".join("%.2f" % x for x in s))
