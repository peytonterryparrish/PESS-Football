"""free check: does every take fit the canvas, and do all prompts avoid the banned words?  python Tools/wc98/fit_check.py france"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import moves as mv, generate as g
bad = 0
for c in mv.CATS:
    f = []
    for i, t in enumerate(mv.takes(c)):
        mv.clean_words(t[1]); fr = t[0] if mv.CATS[c][5] else g.smooth(t[0], 14)[0]
        try: g.place(sys.argv[1], mv.CATS[c][0], fr, mv.facing(c))
        except ValueError as e: f.append((i, str(e)))
    if f: bad += len(f); print(c, len(f), f[:3])
print("do not fit:", bad)
