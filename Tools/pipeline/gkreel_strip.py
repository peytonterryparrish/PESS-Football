"""A strip of one keeper take's frames as drawn, placed from the feet (the red cross = where his feet were at the start),
for looking at a take outside the match: python -I Tools/pipeline/gkreel_strip.py <repo> <keeper|keeper_back> <take> <out.png> [scale]
"""
import json
import sys

from PIL import Image, ImageDraw


def strip(root, fn, take, out, scale=2):
    d = json.load(open(f'{root}/GameData/Sprites/W98A/{fn}.json'))
    im = Image.open(f'{root}/GameData/Sprites/W98A/{fn}.png').convert('RGBA')
    a = d['anims'][take]
    view = 'south' if fn == 'keeper' else 'north'
    keys = [k for k in d['frames'] if k.endswith(f'/{take}_f00')]
    if keys and not any(k.startswith(view + '/') for k in keys):
        view = keys[0].split('/')[0]
    W, H, FX, FY = 230, 170, 150, 120
    sheet = Image.new('RGBA', (W * a['n'], H), (60, 110, 50, 255))
    dr = ImageDraw.Draw(sheet)
    for i in range(a['n']):
        x, y, fl, w, h, ox, oy = d['frames'][f'{view}/{take}_f{i:02d}']
        fr = im.crop((x, y, x + w, y + h))
        if fl > 0.5:
            fr = fr.transpose(Image.FLIP_LEFT_RIGHT)
        bx, by = W * i + FX, FY
        sheet.alpha_composite(fr, (int(round(bx + ox)), int(round(by + oy))))
        dr.line((bx - 6, by, bx + 6, by), fill=(255, 0, 0, 255))
        dr.line((bx, by - 6, bx, by + 6), fill=(255, 0, 0, 255))
        dr.line((W * i, FY, W * (i + 1), FY), fill=(255, 255, 255, 60))
        dr.text((W * i + 4, 4), f'f{i:02d}', fill=(255, 255, 255, 255))
    sheet = sheet.resize((sheet.width * scale // 2, sheet.height * scale // 2), Image.NEAREST)
    sheet.save(out)


if __name__ == '__main__':
    strip(sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], int(sys.argv[5]) if len(sys.argv) > 5 else 2)
