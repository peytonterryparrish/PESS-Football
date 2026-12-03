"""Find the framed portraits on each nation sheet (IMG_1953-1987): prints / returns the boxes of the gold frames."""
import os, sys, json
import numpy as np, cv2
SRC = "ArtSource/WC98/ui_incoming"
SHEETS = {"spain": 1953, "nigeria": 1954, "paraguay": 1955, "bulgaria": 1956, "netherlands": 1957, "belgium": 1958, "south-korea": 1959, "mexico": 1960, "germany": 1961, "usa": 1962,
          "yugoslavia": 1963, "iran": 1965, "romania": 1966, "colombia": 1967, "england": 1968, "tunisia": 1969, "argentina": 1970, "japan": 1972, "jamaica": 1973, "croatia": 1974, "brazil": 1975,
          "scotland": 1976, "morocco": 1977, "norway": 1978, "chile": 1981, "cameroon": 1982, "austria": 1983, "france": 1984, "south-africa": 1985, "saudi-arabia": 1986, "denmark": 1987}


def boxes(n):
    a = cv2.imread(f"{SRC}/IMG_{n}.JPG"); k = 1.0
    if a.shape[1] < 1000: k = 2752 / a.shape[1]; a = cv2.resize(a, (2752, 1536), interpolation=cv2.INTER_CUBIC)
    b, g, r = [a[..., i].astype(int) for i in range(3)]
    gold = ((r > 95) & (r > b + 30) & (r >= g) & (g > b)).astype(np.uint8)
    # a frame = a connected gold ring, about 290-360 wide and 440-480 high
    gold = cv2.morphologyEx(gold, cv2.MORPH_CLOSE, np.ones((5, 5), np.uint8))
    cn, _ = cv2.findContours(gold, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    out = [cv2.boundingRect(c) for c in cn]; out = [o for o in out if 250 < o[2] < 420 and 380 < o[3] < 560]
    out.sort(key=lambda o: (round(o[1] / 250), o[0]))
    return out, k, a


if __name__ == "__main__":
    for nm, n in SHEETS.items():
        o, k, a = boxes(n); print(nm, n, len(o), "w", sorted({x[2] for x in o})[:1], sorted({x[2] for x in o})[-1:], "h", sorted({x[3] for x in o})[:1], sorted({x[3] for x in o})[-1:])
