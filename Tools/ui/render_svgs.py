"""Render every SVG of the NOV 28 UI packs to transparent PNG at 2x (headless Chrome, its own temp profile) into
ArtWork/ui_nov28/<same relative path>.png, plus a catalogue contact sheet per pack.
  python Tools/ui/render_svgs.py"""
import os, re, subprocess, concurrent.futures as cf, tempfile
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SRC = os.path.join(ROOT, "ArtSource", "Packs", "NOV28", "NEW ART ASSESTS NOV 28")
DST = os.path.join(ROOT, "ArtWork", "ui_nov28")
CHROME = r"C:\Program Files\Google\Chrome\Application\chrome.exe"
PROF = tempfile.mkdtemp(prefix="pf_svg_")

def size(path):
    head = open(path, encoding="utf-8", errors="ignore").read(2000)
    m = re.search(r'viewBox="\s*[-\d.]+[ ,]+[-\d.]+[ ,]+([\d.]+)[ ,]+([\d.]+)', head)
    if m: return round(float(m.group(1))), round(float(m.group(2)))
    w = re.search(r'width="([\d.]+)', head); h = re.search(r'height="([\d.]+)', head)
    return (round(float(w.group(1))), round(float(h.group(1)))) if w and h else (512, 512)

def one(i_path):
    i, path = i_path
    rel = os.path.relpath(path, SRC); out = os.path.join(DST, os.path.splitext(rel)[0] + ".png")
    if os.path.exists(out): return
    os.makedirs(os.path.dirname(out), exist_ok=True); w, h = size(path)
    subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--default-background-color=00000000",
                    "--force-device-scale-factor=2", f"--window-size={w},{h}", f"--user-data-dir={PROF}_{i % 6}",
                    f"--screenshot={out}", "file:///" + path.replace("\\", "/")], capture_output=True, timeout=90)

if __name__ == "__main__":
    svgs = [os.path.join(d, f) for d, _, fs in os.walk(SRC) for f in fs if f.lower().endswith(".svg")]
    with cf.ThreadPoolExecutor(6) as ex: list(ex.map(one, enumerate(svgs)))
    done = sum(1 for d, _, fs in os.walk(DST) for f in fs if f.endswith(".png"))
    print(len(svgs), "svgs,", done, "png")
