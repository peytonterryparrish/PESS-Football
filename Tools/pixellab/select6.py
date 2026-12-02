"""Round 6 A/B: score the takes in ArtWork/c1_round6 with round 4's checks (select4.score_take: cut-off frames, a drawn
football, holes, stray pixels, size jumps), draw contact sheets, and keep the best 10 archetypes per action.
  python Tools/pixellab/select6.py score   -> scores.json + _sheets/<action>.png
  python Tools/pixellab/select6.py pick    -> selection.json (best seed per archetype, best 10 archetypes, in order)
The round 6 gallery was picked by eye after scoring (selection.json); running pick replaces that choice."""
import os, sys, json, glob
sys.path.insert(0, os.path.dirname(__file__))
import c1_motion6 as m5
import select4 as s4
s4.OUT = m5.OUT
OUT, ACTIONS = m5.OUT, m5.ACTIONS

if __name__ == "__main__":
    if sys.argv[1] == "score":
        res = {}
        for a, (who, *_r) in ACTIONS.items():
            ds = sorted(d for d in glob.glob(os.path.join(OUT, a, "*_s*")) if os.path.exists(os.path.join(d, "meta.json")))
            res[a] = [s4.score_take(d, who) for d in ds]
            if res[a]: s4.sheet(a, res[a])
            for r in res[a]: print(a, r["dir"], "bad", r["bad"], "ball", r["ball_frames"], "edge", r["edge"], "stray", r["stray"], "holes", r["holes"], "jumps", r["jumps"])
        json.dump(res, open(os.path.join(OUT, "scores.json"), "w"), indent=1)
    elif sys.argv[1] == "pick":
        res = json.load(open(os.path.join(OUT, "scores.json"))); excl = set(sys.argv[2:])   # action:NN_sK to leave out
        sel = {}
        for a, rows in res.items():
            best = {}
            for r in rows:
                if f"{a}:{r['dir']}" in excl: continue
                k = (r["ball_frames"] > 0, r["edge"] > 0, r["bad"])
                if r["arch"] not in best or k < best[r["arch"]][0]: best[r["arch"]] = (k, r["dir"])
            keep = sorted(best, key=lambda i: best[i][0])[:10]
            sel[a] = [best[i][1] for i in sorted(keep)]
            print(a, [(best[i][1], best[i][0]) for i in sorted(keep)])
        json.dump(sel, open(os.path.join(OUT, "selection.json"), "w"), indent=1)
