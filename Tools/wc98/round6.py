"""Round 6 of the owner's animations (2026-12-04), from the notes on the round 5 board: the run and sprint again with the arms across the chest
(and the sprint with less lunge), and more realistic dives seen from behind (the long dive had no Best). Same commands as round5.py:
  python Tools/wc98/round6.py dry | draw [cat ...] | board | redraw | merge
Categories: run_nat2, sprint_nat2 and the extra takes of gk_long/low/mid/short_right_back (moves.py, "round 6" block; take numbers carry on
after the round 5 ones). Board -> ArtWork/wc98/board_round6/, test results -> ArtWork/wc98/round6_qa.json."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import round5 as r, moves as mv
r.ROUND = "round6"
r.BATCH = [("1. Run and sprint, arms across the chest", ["run_nat2", "sprint_nat2"]),
           ("2. Dives from behind, more realistic", list(mv.REAL_MORE))]
r.COUNT = dict(run_nat2=12, sprint_nat2=12)
r.FIRST = {c: len(mv._back5(c)) for c in mv.REAL_MORE}                  # only the new takes (the round 5 ones are on that board)
def accept(k, v):
    """running toward the viewer (south, south-east), the foot coming through is hidden behind the other shin: a "noshoe" alone is not a fault
    there (checked by eye on run_nat2 00 and 05, 2026-12-04). Every other failure stands."""
    p = k.split("/")
    if v["ok"] or not p[0].startswith(("run_nat", "sprint_nat")) or len(p) < 3 or p[2] not in ("south", "south-east"): return v
    if set(v["bad"]) - {"noshoe"}: return v
    return dict(v, ok=True, skip=[], accepted="noshoe: the back foot is hidden behind the front shin when he runs toward the viewer")
r.ACCEPT = accept
if __name__ == "__main__": r.cli()
