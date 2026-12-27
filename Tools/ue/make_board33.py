# v0.33 sharp33: the mouse game's pitch again (M_PFBoard33), sharper and brighter (owner: "HDRI ... the field can be sharper ... more arcade looking"):
# make_board29.py's ground with clean-cut squares of mown grass, richer greens, whiter lines with a dark edge, blades that show, and far less haze
# Run: Tools/ue/run_py.sh Tools/ue/make_board33.py board33
s = open("D:/PIXFootball/PESS-Football/Tools/ue/make_board29.py", encoding="utf-8").read().replace("M_PFBoard29", "M_PFBoard33")
def r(a, b):
    global s
    assert s.count(a) == 1, a
    s = s.replace(a, b)
r("max(0.18, px) + 0.5);\nfloat cross_", "max(0.02, px) + 0.5);\nfloat cross_")
r("* 13.6 / max(0.3, px) + 0.5);", "* 13.6 / max(0.02, px) + 0.5);")
r("float3 col = lerp(float3(104, 158, 74), float3(116, 172, 82), band) * lerp(0.985, 1.015, cross_);",
  "float3 col = lerp(float3(92, 146, 62), float3(108, 166, 70), band) * lerp(0.972, 1.028, cross_);")
r("(big - 0.5) * 0.10 + grain * 0.07 * saturate(0.14 / max(px, 0.02));", "(big - 0.5) * 0.05 + grain * 0.10 * saturate(0.16 / max(px, 0.02)) + (Nz.H(floor(gn / max(px, 0.05))) - 0.5) * 0.045;")
r("if (!inside) col = float3(92, 136, 70)", "if (!inside) col = float3(74, 120, 54)")
r("float ln = saturate((max(0.075, 0.62 * pl) - d) / max(0.05, pl) + 0.5);\ncol = lerp(col, float3(246, 248, 242), ln * 0.95);",
  "float ln = saturate((max(0.085, 0.72 * pl) - d) / max(0.03, pl * 0.8) + 0.5);\ncol *= 1.0 - 0.22 * saturate((max(0.085, 0.72 * pl) + 1.1 * pl - d) / max(0.03, pl) + 0.5);\ncol = lerp(col, float3(255, 255, 250), ln);")
r("dk = max(sh, cl * 0.40);", "dk = max(sh, cl * 0.16);")
r("lit = lerp(1.06, lx < 0.5 ? 0.87 : 0.88, dk);", "lit = lerp(1.06, lx < 0.5 ? 0.90 : 0.90, dk);")
r("lit = 0.86 + 0.24 * saturate(pool);", "lit = 0.92 + 0.26 * saturate(pool);")
r("lit *= 1.0 - 0.10 * smoothstep(0.5, 1.3, dot(e, e));", "lit *= 1.0 - 0.05 * smoothstep(0.6, 1.4, dot(e, e));")
exec(compile(s, "make_board33.py", "exec"), globals())
