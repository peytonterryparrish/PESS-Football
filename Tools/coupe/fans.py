"""Supporters in the nations' colours: GameData/Fans/<nation>.png, with the recolour of Tools/pipeline/fans.py.
  python -I Tools/coupe/fans.py"""
import importlib.util, json, os
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sp = importlib.util.spec_from_file_location("pf_fans", os.path.join(ROOT, "Tools", "pipeline", "fans.py")); m = importlib.util.module_from_spec(sp); sp.loader.exec_module(m)
for n in json.load(open(os.path.join(ROOT, "GameData", "Nations", "nations.json"), encoding="utf-8"))["items"]:
    m.club_sheet(n["id"], n["kits"]); print(n["id"], flush=True)
