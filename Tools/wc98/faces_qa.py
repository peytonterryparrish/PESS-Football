"""Test the other facings of approved takes (ArtWork/wc98/takes/<nation>/<cat>/<NN>/<facing>/) with the same quality test and
trimming as the takes themselves.  python Tools/wc98/faces_qa.py france  -> ArtWork/wc98/faces_<nation>.json
{"cat/NN/facing": {"bad": {...}, "skip": [...], "ok": bool}}"""
import os, sys, json, glob
from concurrent.futures import ProcessPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import qa, trim
W = trim.W
def one(d):
    k = "/".join(d.replace("\\", "/").split("/")[-3:]); q = qa.take(d); key, t = trim.one((k, q["bad"], d)); return k, dict(t, bad=q["bad"])
if __name__ == "__main__":
    nat = sys.argv[1]; ds = sorted(os.path.dirname(m) for m in glob.glob("%s/takes/%s/*/[0-9][0-9]/*/meta.json" % (W, nat)))
    with ProcessPoolExecutor(14) as ex: r = dict(ex.map(one, ds, chunksize=4))
    json.dump(r, open("%s/faces_%s.json" % (W, nat), "w"), indent=0)
    bad = {k: v["bad"] for k, v in r.items() if not v["ok"]}
    print(len(r), "facings;", len(bad), "failed;", sum(bool(v["skip"]) for v in r.values()), "with a drawing left out")
    for k, v in bad.items(): print("  FAIL", k, v)
