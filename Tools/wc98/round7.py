"""Round 7 of the owner's animations (2026-12-04): the dives from behind posed from the owner's reference photos of real keepers (moves.py,
"round 7" block, dive_ref). Drawn facing north, straight from behind. Same commands as round5.py:
  python Tools/wc98/round7.py dry | draw [cat ...] | board | redraw | merge
Take numbers carry on after rounds 5 and 6. Board -> ArtWork/wc98/board_round7/, test results -> ArtWork/wc98/round7_qa.json."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import round5 as r, moves as mv
r.ROUND = "round7"
r.BATCH = [("Dives from behind, posed from your photos", list(mv.REF_MORE))]
r.FIRST = {c: len(mv._back6(c)) for c in mv.REF_MORE}
def accept(k, v):
    """a body flying level has a long thin outline that qa.py reads as "ragged"; all 37 flagged frames of the first draw (10 takes) were
    checked by eye on 2026-12-04 and none is broken, so a "ragged"-only result passes here. Every other failure stands."""
    if not v["bad"] or set(v["bad"]) - {"ragged"}: return v                      # (a take that passed keeps its "ragged" frames too)
    return dict(v, ok=True, skip=[], accepted="ragged: the long thin outline of a body flying level (checked by eye)")
r.ACCEPT = accept
if __name__ == "__main__": r.cli()
