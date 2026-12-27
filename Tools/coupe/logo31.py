"""v0.31: the owner's BONJOUR FOOTBALL 98 logo (the pixel one, ArtSource/own31/logo/IMG_2964.PNG) off its white ground -> GameData/UI/c98/logo/bf98.png
and a small one for the menu's head (bf98_s.png). The drawing itself is not touched: only the white that can be reached from the edge goes."""
import numpy as np, os
from PIL import Image, ImageFilter
os.makedirs('GameData/UI/c98/logo', exist_ok=True)
for src, out in (('IMG_2964', 'bf98'), ('IMG_2884', 'bf98_gloss')):
    m = Image.open(f'ArtSource/own31/logo/{src}.PNG').convert('RGB'); a = np.array(m).astype(int); h, w = a.shape[:2]
    pale = (a.min(2) > 205) & (a.max(2) - a.min(2) < 26); bg = np.zeros((h, w), bool); bg[0] = pale[0]; bg[-1] = pale[-1]; bg[:, 0] = pale[:, 0]; bg[:, -1] = pale[:, -1]
    while True:
        n = bg.copy(); n[1:] |= bg[:-1]; n[:-1] |= bg[1:]; n[:, 1:] |= bg[:, :-1]; n[:, :-1] |= bg[:, 1:]; n &= pale
        for _ in range(12): q = n.copy(); n[1:] |= q[:-1]; n[:-1] |= q[1:]; n[:, 1:] |= q[:, :-1]; n[:, :-1] |= q[:, 1:]; n &= pale
        if n.sum() == bg.sum(): break
        bg = n
    fg = ~bg; e = fg.copy(); e[1:] &= fg[:-1]; e[:-1] &= fg[1:]; e[:, 1:] &= fg[:, :-1]; e[:, :-1] &= fg[:, 1:]   # one pixel in: no white rim
    al = Image.fromarray((e * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(.6)); r = m.convert('RGBA'); r.putalpha(al); box = Image.fromarray((e * 255).astype(np.uint8)).getbbox(); r = r.crop(box); r.save(f'GameData/UI/c98/logo/{out}.png', optimize=True); print(out, r.size, 'cut', round(100 * bg.mean()), '%')
big = Image.open('GameData/UI/c98/logo/bf98.png'); big.resize((900, round(900 * big.height / big.width)), Image.LANCZOS).save('GameData/UI/c98/logo/bf98_t.png', optimize=True); big.resize((300, round(300 * big.height / big.width)), Image.LANCZOS).save('GameData/UI/c98/logo/bf98_s.png', optimize=True)
os.remove('GameData/UI/c98/logo/bf98.png'); os.remove('GameData/UI/c98/logo/bf98_gloss.png')   # (the glossy one waits: the owner wants the pixel one first)
# the program's icon: the ball and the 98
os.makedirs('Build/Windows', exist_ok=True); from PIL import ImageDraw
c = big.crop((850, 336, 1246, 668)); q = np.array(c).astype(int); gold = (q[..., 0] > 60) & (q[..., 1] > q[..., 2] + 25) & (q[..., 1] > 35); gold[:, 200:] = False; gold[70:] = False; g2 = gold.copy()
for _ in range(9): g2[1:] |= g2[:-1].copy(); g2[:-1] |= g2[1:].copy(); g2[:, 1:] |= g2[:, :-1].copy(); g2[:, :-1] |= g2[:, 1:].copy()
q[g2 & (np.arange(q.shape[0])[:, None] < 46), 3] = 0; c = Image.fromarray(q.astype(np.uint8)); s = Image.new('RGBA', (440, 440), (0, 0, 0, 0)); d = ImageDraw.Draw(s); d.rounded_rectangle((0, 0, 439, 439), 70, fill=(244, 241, 230, 255)); d.rounded_rectangle((14, 14, 425, 425), 58, fill=(16, 34, 120, 255))
s.alpha_composite(c, (24, 58)); s.save('Build/Windows/Application.ico', sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)]); s.save('D:/PFWork/run7/cat/icon.png')
