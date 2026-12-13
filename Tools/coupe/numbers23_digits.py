"""v0.22.1 number23: the numbers 0-99 (GameData/Sprites/W98A/numbers23.png), 10 x 10 cells of 96 x 96, drawn here from plain strokes
(no font). R = the figure, G = the figure and its outline, both as coverage. A cell holds the number's box with a fifth of it to
spare on every side: u, v of the box = cell * 1.4 - .2. Two figures fill the box; one stands in its middle.
    python Tools/coupe/numbers23_digits.py"""
import numpy as np
from PIL import Image, ImageDraw
C, SS = 96, 8                       # cell, supersampling
OUT = "GameData/Sprites/W98A/numbers23.png"
def strokes(d, k, c=.3):
    ring = lambda t, b: [(c, t), (1 - c, t), (1, t + k), (1, b - k), (1 - c, b), (c, b), (0, b - k), (0, t + k), (c, t), (1 - c, t)]
    if d == 0: return [ring(0, 1)]
    if d == 1: return [[(.08, .2), (.5, 0), (.5, 1)]]
    if d == 2: return [[(0, k + .03), (c, 0), (1 - c, 0), (1, k), (1, .36), (0, .82), (0, 1), (1, 1)]]
    if d == 3: return [[(0, k), (c, 0), (1 - c, 0), (1, k), (1, .48 - k), (1 - c, .48), (.38, .48)], [(1 - c, .48), (1, .48 + k), (1, 1 - k), (1 - c, 1), (c, 1), (0, 1 - k)]]
    if d == 4: return [[(.06, 0), (0, .62), (1, .62)], [(.86, .0), (.86, 1)]]
    if d == 5: return [[(1, 0), (0, 0), (0, .42), (1 - c, .42), (1, .42 + k), (1, 1 - k), (1 - c, 1), (c, 1), (0, 1 - k)]]
    if d == 6: return [[(1, k), (1 - c, 0), (c, 0), (0, k), (0, 1 - k), (c, 1), (1 - c, 1), (1, 1 - k), (1, .46 + k), (1 - c, .46), (0, .46)]]
    if d == 7: return [[(0, 0), (1, 0), (1, .14), (.36, 1)]]
    if d == 8: return [ring(0, .47), ring(.47, 1)]
    if d == 9: return [[(1 - x, 1 - y) for x, y in s] for s in strokes(6, k, c)]
def figure(dr, d, x0, w, h, s, y0, grow=0.):
    """strokes swept with a square whose corners are cut"""
    x0 += s / 2; w -= s; ih = h - s; y0 += s / 2; k = .3 * w / ih; r = s / 2 + grow; q = r * .55
    oc = [(-q, -r), (q, -r), (r, -q), (r, q), (q, r), (-q, r), (-r, q), (-r, -q)]
    for st in strokes(d, k):
        p = [(x0 + x * w, y0 + y * ih) for x, y in st]
        for a, b in zip(p, p[1:]):
            pts = [(a[0] + o[0], a[1] + o[1]) for o in oc] + [(b[0] + o[0], b[1] + o[1]) for o in oc]
            dr.polygon(hull(pts), fill=255)
def hull(P):
    P = sorted(set(P)); cr = lambda o, a, b: (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    def half(Q):
        H = []
        for p in Q:
            while len(H) > 1 and cr(H[-2], H[-1], p) <= 0: H.pop()
            H.append(p)
        return H[:-1]
    return half(P) + half(P[::-1])
def cell(n, grow):
    I = Image.new("L", (C * SS, C * SS)); dr = ImageDraw.Draw(I); B = C * SS / 1.4; m = .2 * B
    if n < 10: figure(dr, n, m + B * .22, B * .56, B, B * .19, m, grow * B)
    else:
        a, b = divmod(n, 10); w = {True: .34, False: .45}; wa, wb = w[a == 1], w[b == 1]; gap = .11; x = (1 - wa - wb - gap) / 2
        figure(dr, a, m + B * x, B * wa, B, B * .152, m, grow * B); figure(dr, b, m + B * (x + wa + gap), B * wb, B, B * .152, m, grow * B)
    return np.array(I.resize((C, C), Image.BOX))
if __name__ == "__main__":
    A = np.zeros((C * 10, C * 10, 4), np.uint8); A[..., 3] = 255
    for n in range(100):
        y, x = divmod(n, 10); A[y * C:(y + 1) * C, x * C:(x + 1) * C, 0] = cell(n, 0.); A[y * C:(y + 1) * C, x * C:(x + 1) * C, 1] = cell(n, .085)
    Image.fromarray(A).save(OUT); print(OUT, A.shape)
