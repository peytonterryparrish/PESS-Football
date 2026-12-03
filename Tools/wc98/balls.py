"""Original late-90s tricolour match balls (no real brand's pattern, no lettering): python Tools/wc98/balls.py"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "pixellab"))
import plclient as pl
from PIL import Image
D = os.path.join(pl.os.path.dirname(pl.__file__), "..", "..", "ArtSource", "WC98", "balls")
B = {"tricolour_waves": "white soccer ball, smooth curved blue and red ribbon waves around the seams, small gold dots",
     "cockade": "white soccer ball with round blue white red target rosettes on its panels",
     "classic_hex": "white soccer ball, classic hexagon panels, navy blue pentagons each with a thin red outline",
     "night_orange": "bright orange soccer ball for snow, classic hexagon panels, navy blue pentagons",
     "training_stripe": "white soccer ball with two wide parallel stripes, one blue and one red, wrapping round it"}
for k, w in B.items():
    f = os.path.join(D, k + ".png")
    if os.path.exists(f): continue
    r = pl._req("POST", "/create-image-pixflux", {"description": w + ", one single ball centred, plain, no text, no logo", "image_size": {"width": 128, "height": 128}, "no_background": True, "shading": "medium shading", "detail": "highly detailed", "seed": 98})
    pl.to_img(r["image"]).save(f); pl._log({"path": "/create-image-pixflux", "tag": "wc98_ball_" + k, "sync": True}); print(k)
o = Image.new("RGB", (256 * 5, 256), (70, 120, 70))
for j, k in enumerate(B): im = Image.open(os.path.join(D, k + ".png")).resize((256, 256), 0); o.paste(im, (j * 256, 0), im)
o.save(sys.argv[1])
