# v0.28: the pitch for the fifteen views (PFView28): M_PFPitch with a perspective divide. Made from the source in make_assets.py,
# so the grass is the same grass; nothing else is touched. Run: Tools/ue/run_py.sh Tools/ue/make_pitch28.py pitch28
import os
here = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else "D:/PIXFootball/PESS-Football/Tools/ue"
src = open(os.path.join(here, "make_assets.py"), encoding="utf-8").read()
src = src[:src.rindex("\nmake_material()")]
src = src.replace('path = "/Game/PF/M_PFPitch"', 'path = "/Game/PF/M_PFPitch28"').replace('create_asset("M_PFPitch",', 'create_asset("M_PFPitch28",')
src = src.replace('"Stad", "Asz"):', '"Stad", "Asz", "Per"):')
exec(compile(src, "make_assets.py", "exec"), globals())
def sub(a, b):
    global PITCH_HLSL
    assert PITCH_HLSL.count(a) >= 1, a
    PITCH_HLSL = PITCH_HLSL.replace(a, b)
# Per = (centre x, centre y, share a pixel): a point r under the centre was drawn at r / (1 - Per.z * r.y), so it came from r / (1 + Per.z * r.y)
sub("float2 q = floor((sp + Cam.xy) / pix);", """float2 rr = sp - Per.xy;
float w0 = 1.0 + Per.z * rr.y;
if (w0 < 0.03) return float4(0, 0, 0, 0);
sp = Per.xy + rr / w0;
float2 q = floor((sp + Cam.xy) / pix);""")
sub("    v += w * float(h & 65535u) / 65535.0;\n}", "    v += w * float(h & 65535u) / 65535.0;\n}\nif (w0 < 0.75) v = lerp(0.5, v, saturate((w0 - 0.35) / 0.4));   // far off the speckle would only flicker\n"
    "float lw = max(0.06, 0.45 * length(GA.xy) / w0);   // a line is never thinner than a pixel\nif (Per.z > 0.0) lw = max(lw, 0.075);")
sub("d < 0.06", "d < lw")
make_pitch_material()
