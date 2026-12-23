# v0.29 THE BOARD's pitch (M_PFBoard29): the ground of the mouse game, made to be read from far off. No one-pixel speckle, no stripes as
# wide as a man: broad mown bands, soft even turf, lines that are smoothed to the pixel, a soft stand shadow with a cool shade, drifting
# cloud shade, sun coming over the roof or four pools of floodlight. Same parameters as M_PFPitch28, and "Fx" = (time, cloud, -, -).
# Run: Tools/ue/run_py.sh Tools/ue/make_board29.py board29
import os
here = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else "D:/PIXFootball/PESS-Football/Tools/ue"
src = open(os.path.join(here, "make_assets.py"), encoding="utf-8").read()
src = src[:src.rindex("\nmake_material()")]
src = src.replace('path = "/Game/PF/M_PFPitch"', 'path = "/Game/PF/M_PFBoard29"').replace('create_asset("M_PFPitch",', 'create_asset("M_PFBoard29",')
src = src.replace('"Stad", "Asz"):', '"Stad", "Asz", "Per", "Fx"):')
exec(compile(src, "make_assets.py", "exec"), globals())
PITCH_HLSL = r"""
float2 sp = UV * P1.xy;
float2 rr = sp - Per.xy;
float w0 = 1.0 + Per.z * rr.y;
if (w0 < 0.03) return float4(0, 0, 0, 0);
sp = Per.xy + rr / w0;
float2 g = G0.xy + sp.x * GA.xy + sp.y * GB.xy;
float2 fw = float2(length(float2(GA.x, GB.x)), length(float2(GA.y, GB.y))) / w0;   // metres a pixel, each way
float px = max(length(GA.xy), length(GB.xy)) / w0;
bool inside = abs(g.x) <= 52.6 && g.y >= -34.1 && g.y <= 34.05;
if (!inside)
{
    if (abs(g.x) > 58.0 || g.y < -38.0 || g.y > 36.0) return float4(0, 0, 0, 0);
    float2 auv = (Stad.xy + sp / Stad.z) / Asz.xy;
    float3 s = Texture2DSampleLevel(Tex, TexSampler, auv, 0).rgb;
    if (!(s.g > s.r + 0.05 && s.g > s.b + 0.05)) return float4(0, 0, 0, 0);
}
struct FNz { float H(float2 p) { p = frac(p * float2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return frac((p.x + p.y) * p.x * 7.13 + p.y * 3.7); }
           float V(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3.0 - 2.0 * f); return lerp(lerp(H(i), H(i + float2(1, 0)), f.x), lerp(H(i + float2(0, 1)), H(i + float2(1, 1)), f.x), f.y); } }; FNz Nz;
float2 gn = g + 200.0;
// bands 5.25 m wide, their edges a hand's width soft; a second, fainter mowing across them
float bx = (g.x + 52.5) / 10.5;
float band = saturate((abs(frac(bx) - 0.5) - 0.25) * 10.5 / max(0.18, px) + 0.5);
float cross_ = saturate((abs(frac((g.y + 34.0) / 13.6) - 0.5) - 0.25) * 13.6 / max(0.3, px) + 0.5);
float3 col = lerp(float3(104, 158, 74), float3(116, 172, 82), band) * lerp(0.985, 1.015, cross_);
// turf: broad unevenness, and a grain that is only as strong as the picture can carry
float big = Nz.V(gn * 0.11) * 0.6 + Nz.V(gn * 0.31) * 0.4;
float grain = Nz.V(gn * float2(5.0, 2.2)) - 0.5;
col *= 1.0 + (big - 0.5) * 0.10 + grain * 0.07 * saturate(0.14 / max(px, 0.02));
if (!inside) col = float3(92, 136, 70) * (1.0 + (big - 0.5) * 0.10);
float ax = abs(g.x), ay = abs(g.y);
float wear = saturate(1.0 - length(float2((ax - 49.5) / 4.0, ay / 5.5)));
wear = max(wear, 0.5 * saturate(1.0 - length(g) / 3.5)); wear = max(wear, 0.35 * saturate(1.0 - length(float2(ax - 41.5, ay)) / 1.6));
if (inside) col = lerp(col, float3(158, 152, 98), wear * (0.25 + 0.45 * Nz.V(gn * 1.7)));
float L = 52.44, Wd = 33.94, d = 1e9;
#define HSEG(Y0, A, B) d = min(d, length(float2(max(max((A) - ax, ax - (B)), 0.0), ay - (Y0))))
#define VSEG(X0, A, B) d = min(d, length(float2(ax - (X0), max(max((A) - ay, ay - (B)), 0.0))))
HSEG(Wd, 0.0, L); VSEG(L, 0.0, Wd); VSEG(0.0, 0.0, Wd);
VSEG(36.06, 0.0, 20.16); HSEG(20.16, 36.06, L); VSEG(47.06, 0.0, 9.16); HSEG(9.16, 47.06, L);
d = min(d, abs(length(g) - 9.15));
if (ax < 36.0) d = min(d, abs(length(float2(ax - 41.5, ay)) - 9.15));
if (ax <= 52.5 && ay <= 34.0) d = min(d, abs(length(float2(ax - 52.5, ay - 34.0)) - 0.94));
d = min(d, max(length(g) - 0.16, 0.0)); d = min(d, max(length(float2(ax - 41.5, ay)) - 0.16, 0.0));
float pl = length(GA.xy) / w0;
float ln = saturate((max(0.075, 0.62 * pl) - d) / max(0.05, pl) + 0.5);
col = lerp(col, float3(246, 248, 242), ln * 0.95);
// ---- light. Light.x = 0 daylight, 1 sunset, 2 floodlit night
float lx = Light.x; float lit = 1.0; float3 hue = float3(1, 1, 1);
if (lx < 1.5)
{
    float reach = lx < 0.5 ? 7.0 : 16.0;
    float sh = smoothstep(-0.6, 0.9, reach - (34.0 - g.y));
    // the roof's supports let bars of sun through at the shadow's edge
    float cl = smoothstep(0.52, 0.78, Nz.V((gn + float2(Fx.x * 1.1, Fx.x * 0.35)) * 0.045) * 0.75 + Nz.V((gn + float2(Fx.x * 1.3, 0)) * 0.13) * 0.25) * Fx.y;
    float dk = max(sh, cl * 0.40);
    lit = lerp(1.06, lx < 0.5 ? 0.87 : 0.88, dk); hue = lerp(lx < 0.5 ? float3(1.03, 1.01, 0.94) : float3(1.10, 0.98, 0.82), float3(0.90, 0.97, 1.12), dk);
    // where the sun falls full: a warm lift toward the near side
    lit *= lerp(1.05, 0.97, saturate((g.y + 34.0) / 68.0));
}
else
{
    float pool = 0.0;
    pool += exp(-dot(g - float2(-34, 18), g - float2(-34, 18)) / 620.0); pool += exp(-dot(g - float2(34, 18), g - float2(34, 18)) / 620.0);
    pool += exp(-dot(g - float2(-34, -18), g - float2(-34, -18)) / 620.0); pool += exp(-dot(g - float2(34, -18), g - float2(34, -18)) / 620.0);
    lit = 0.86 + 0.24 * saturate(pool); hue = float3(0.94, 1.0, 1.08);
}
float2 e = g / float2(60.0, 42.0); lit *= 1.0 - 0.10 * smoothstep(0.5, 1.3, dot(e, e));
float3 tint = lerp(float3(1, 1, 1), Tint.rgb, 0.5 * (1.0 - 0.6 * ln));
float3 sc = saturate(col / 255.0 * lit * hue * tint);
sc += (frac(52.9829189 * frac(dot(UV * P1.xy, float2(0.06711056, 0.00583715)))) - 0.5) / 255.0;
float3 o = sc <= 0.04045 ? sc / 12.92 : pow(max(sc + 0.055, 0) / 1.055, 2.4);
return float4(o, 1.0);
"""
make_pitch_material()
