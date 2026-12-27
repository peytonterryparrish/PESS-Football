"""v0.31: what stands on the bare ground round the pitch in two of the mouse game's cameras (kiosks, dugouts, lamps), one picture a camera.
  Blender -b -P scene_bl.py renders the owner's 3D kit (D:/PFWork/run7/props, mk.py says what stands where); this brings it to the game's pixels.
  -> GameData/UI/ph29/props31_<camera>.png (not committed: made from the owner's pack), 1.5 picture pixels an atlas pixel, ground (0, 0) at ORG"""
from PIL import Image, ImageEnhance
import json, sys
S = 'D:/PFWork/run7/props/'
def warp(n, o, W, H, k):   # k picture pixels an atlas pixel
    J = json.load(open(S + n + '.json')); A = J['A']; d = A[0][0] * A[1][1] - A[0][1] * A[1][0]; i = [[A[1][1] / d, -A[0][1] / d], [-A[1][0] / d, A[0][0] / d]]; s = J['ss']; F = 2 * k
    a, b = i[0][0] * s / F, i[0][1] * s / F; c = (-i[0][0] * o[0] - i[0][1] * o[1] - J['x0']) * s; e, f = -i[1][0] * s / F, -i[1][1] * s / F; g = (J['y1'] + i[1][0] * o[0] + i[1][1] * o[1]) * s
    return Image.open(S + n + '.png').convert('RGBa').transform((int(W * F), int(H * F)), Image.AFFINE, (a, b, c, e, f, g), Image.NEAREST).resize((int(W * k), int(H * k)), Image.BOX).convert('RGBA')
for n, cam in (('near3', 3), ('near4', 4)):
    s = json.load(open(S + n + '_s.json')); m = warp(n, s['origin'], s['W'], s['H'], 1.5); a = m.getchannel('A')
    # crisp: a body is solid or not there; the shadows stay as they are
    solid = a.point(lambda v: 255 if v > 200 else 0); body = ImageEnhance.Color(ImageEnhance.Contrast(m.convert('RGB')).enhance(1.08)).enhance(1.25).quantize(72, dither=Image.Dither.NONE).convert('RGB'); body.putalpha(solid)
    sh = Image.new('RGBA', m.size, (6, 10, 18, 0)); sh.putalpha(a.point(lambda v: 0 if v > 200 else int(v * .75))); sh.alpha_composite(body); bb = sh.getbbox(); q = sh.crop(bb)
    org = (s['origin'][0] * 1.5 - bb[0], s['origin'][1] * 1.5 - bb[1]); q.save(f'GameData/UI/ph29/props31_{cam}.png', optimize=True); open(f'GameData/UI/ph29/props31_{cam}.txt', 'w').write('%.1f %.1f' % org); print(cam, q.size, 'ORG', org)
