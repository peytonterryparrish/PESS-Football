"""Each nation's first kit in words, for PixelLab: from the colours the game holds (GameData/Nations/nations.json)."""
import os, json, colorsys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
PAT = {"argentina": "sky blue and white vertically striped jersey", "croatia": "red and white checkered jersey", "paraguay": "red and white vertically striped jersey", "germany": "white jersey with a black, red and gold chest band",
       "jamaica": "yellow jersey with a black and green zigzag side", "belgium": "red jersey with black and yellow flashes on one shoulder", "nigeria": "green jersey with black and white zigzag sides", "france": "blue polo jersey with a white collar and one red chest stripe"}
_N = None
def name(h):
    h = h.lstrip("#"); r, g, b = (int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)); H, L, S = colorsys.rgb_to_hls(r, g, b); H *= 360
    if L > .86: return "white"
    if L < .14: return "black"
    if S < .15: return "grey"
    n = "red" if H < 14 or H > 340 else "orange" if H < 38 else "yellow" if H < 70 else "green" if H < 170 else "sky blue" if H < 205 and L > .5 else "blue" if H < 260 else "purple"
    return ("dark " + n if L < .28 and n in ("red", "green", "blue") else n)
def words(n):
    global _N
    if _N is None: _N = {x["id"]: x for x in json.load(open(os.path.join(ROOT, "GameData", "Nations", "nations.json"), encoding="utf-8"))["items"]}
    k = _N[n]["kits"]["home"]; return "%s, %s shorts, long %s socks" % (PAT.get(n, name(k["shirt"]) + " jersey"), name(k["shorts"]), name(k["socks"]))
if __name__ == "__main__":
    for n in sorted(os.listdir(os.path.join(ROOT, "ArtSource", "WC98", "nations"))):
        if not n.endswith(".json"): print(n, "|", words(n))
