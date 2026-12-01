"""v0.11 round 3: drop a loose ball PixelLab drew away from the figure: a detached island of at most 260 px at least
6 px from the body (or 4-6 px and mostly white/grey) (a glove the model drew a pixel off the hand is kept).
  python Tools/pixellab/loose_ball.py ArtWork/c1_round3"""
import os, sys, glob
from PIL import Image

def wg(c): return max(c[:3]) - min(c[:3]) < 40 and max(c[:3]) >= 90

def islands(px, W, H):
    seen = set(); out = []
    for y in range(H):
        for x in range(W):
            if (x, y) in seen or px[x, y][3] < 100: continue
            st = [(x, y)]; c = []; seen.add((x, y))
            while st:
                a, b = st.pop(); c.append((a, b))
                for dx in (-1, 0, 1):
                    for dy in (-1, 0, 1):
                        q = (a + dx, b + dy)
                        if 0 <= q[0] < W and 0 <= q[1] < H and q not in seen and px[q][3] >= 100: seen.add(q); st.append(q)
            out.append(c)
    return out

def strip(im):
    px = im.load(); W, H = im.size; n = 0
    comps = islands(px, W, H)
    if len(comps) < 2: return 0
    body = max(comps, key=len); bs = set(body)
    for c in comps:
        if c is body or len(c) > 260: continue
        near = lambda r: any((q[0] + dx, q[1] + dy) in bs for q in c for dx in range(-r, r + 1) for dy in range(-r, r + 1))
        if near(4): continue                                   # a limb drawn a pixel or two off: keep
        if near(6) and sum(1 for q in c if wg(px[q])) < .6 * len(c): continue
        for q in c: px[q] = (0, 0, 0, 0)
        n += 1
    return n

if __name__ == "__main__":
    tot = 0
    for f in glob.glob(os.path.join(sys.argv[1], "*", "[0-9][0-9]", "f*.png")):
        im = Image.open(f).convert("RGBA"); n = strip(im)
        if n: im.save(f); tot += n; print(os.path.relpath(f, sys.argv[1]), n)
    print("loose balls removed:", tot)
