"""contact sheet: python Tools/wc98/sheet.py out.png cell cat:NN[,NN] ...   (frames left to right)"""
import sys, os, json
from PIL import Image, ImageDraw
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "ArtWork", "wc98", "takes", "france")
def sheet(out, z, items, step=1):
    o = Image.new("RGB", (z * (15 // step + (step > 1)), z * len(items)), (70, 120, 70)); d = ImageDraw.Draw(o)
    for j, (c, i) in enumerate(items):
        p = os.path.join(R, c, i)
        if not os.path.exists(p + "/meta.json"): continue
        m = json.load(open(p + "/meta.json"))
        for q, k in enumerate(range(0, m["frames"], step)):
            im = Image.open(p + "/f%02d.png" % k).convert("RGBA").resize((z, z), Image.LANCZOS); o.paste(im, (q * z, j * z), im)
        d.text((3, j * z + 2), c + " " + i, fill=(255, 255, 255))
    o.save(out)
if __name__ == "__main__":
    it = [(a.split(":")[0], i) for a in sys.argv[3:] for i in a.split(":")[1].split(",")]; sheet(sys.argv[1], int(sys.argv[2]), it)
