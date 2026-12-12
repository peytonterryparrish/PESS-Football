"""Draws a -pftrace csv (Tools/ue/sim.sh <name> 2 -pftrace=<file>): a film of one match from above, and the sides' average
places with and without the ball.   python Tools/ue/trace_plot.py <csv> <out_dir> [match] [from_row] [rows]"""
import sys, csv, os
from PIL import Image, ImageDraw
src, out = sys.argv[1], sys.argv[2]; M = int(sys.argv[3]) if len(sys.argv) > 3 else 0
R0 = int(sys.argv[4]) if len(sys.argv) > 4 else 100; RN = int(sys.argv[5]) if len(sys.argv) > 5 else 150
rows = [r for r in csv.reader(open(src)) if int(r[0]) == M]; os.makedirs(out, exist_ok=True)
S = 7; W, H = int(109 * S), int(72 * S)
def px(x, y): return (x + 54.5) * S, (y + 36) * S
def pitch():
    im = Image.new('RGB', (W, H), (46, 110, 52)); d = ImageDraw.Draw(im)
    def box(x0, y0, x1, y1): d.rectangle([*px(x0, y0), *px(x1, y1)], outline=(210, 230, 210))
    box(-52.5, -34, 52.5, 34); box(-52.5, -20.16, -36, 20.16); box(36, -20.16, 52.5, 20.16); box(-52.5, -9.16, -47, 9.16); box(47, -9.16, 52.5, 9.16)
    d.line([*px(0, -34), *px(0, 34)], fill=(210, 230, 210)); d.ellipse([*px(-9.15, -9.15), *px(9.15, 9.15)], outline=(210, 230, 210))
    return im, d
def P(r): return [(float(r[7 + 3 * i]), float(r[8 + 3 * i]), int(r[9 + 3 * i])) for i in range((len(r) - 7) // 3)]
def dot(d, x, y, c, r, t=None, run=False):
    a, b = px(x, y); d.ellipse([a - r, b - r, a + r, b + r], fill=c, outline=(255, 255, 0) if run else (0, 0, 0))
    if t: d.text((a - 4, b - 5), t, fill=(0, 0, 0) if sum(c) > 380 else (255, 255, 255))
A, B = (230, 60, 60), (70, 120, 255)
fr = []
for r in rows[R0:R0 + RN]:
    im, d = pitch(); p = P(r); ow = int(r[2])
    for i, (x, y, k) in enumerate(p): dot(d, x, y, A if i < 11 else B, 8, str(i % 11 + 1), k != 0)
    dot(d, float(r[4]), float(r[5]), (255, 255, 255), 4); d.text((6, 4), f"{r[1]}'  ball {'red' if 0 <= ow < 11 else 'blue' if ow >= 11 else 'loose'}; red attacks {'right' if int(r[3]) > 0 else 'left'}; yellow ring = on a run", fill=(255, 255, 255)); fr.append(im)
if fr: fr[0].save(f'{out}/film_{M}.gif', save_all=True, append_images=fr[1:], duration=120, loop=0)
# average places, red attacking right
for nm, want in (('with_ball', True), ('without_ball', False)):
    im, d = pitch(); acc = [[0, 0, 0] for _ in range(22)]
    for r in rows:
        ow = int(r[2])
        if ow < 0: continue
        s = int(r[3]); p = P(r); red = ow < 11
        for i, (x, y, k) in enumerate(p):
            if ((i < 11) == red) == want: acc[i][0] += x * s; acc[i][1] += y * s; acc[i][2] += 1
    for i, (x, y, n) in enumerate(acc):
        if n: dot(d, x / n, y / n, A if i < 11 else B, 9, str(i % 11 + 1))
    d.text((6, 4), f'average places {nm} (red attacks right)', fill=(255, 255, 255)); im.save(f'{out}/{nm}_{M}.png')
# a strip of six moments
if fr:
    k = max(1, len(fr) // 6); st = Image.new('RGB', (W * 2, H * 3))
    for i in range(6):
        if i * k < len(fr): st.paste(fr[i * k], ((i % 2) * W, (i // 2) * H))
    st.save(f'{out}/strip_{M}.png')
print(len(rows), 'rows')
