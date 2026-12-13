"""v0.22.1 number23: /Game/PF/M_PFNumber23, the tile that writes a man's own number on his shirt and shorts (PFNumber23.cpp).

Map = <role>_num23.png (Tools/coupe/numbers23.py): R, G = the place in the number's box (u * 255 = (x + .2) / 1.4; v the same over
0..123 on the shirt, 132..255 on the shorts), B = the cloth's light (128 = as drawn), A = the cloth in sight. Digits = numbers23.png
(numbers23_digits.py): 10 x 10 cells, R the figures, G the figures with an edge round them. The tile's colour says the number (red =
number / 255, PFNum23::Say), so all the numbers of a kit go out in one batch: the engine sets a whole view up for each batch. Ink,
Edge: the shirt's number and its edge, sRGB as drawn (edge alpha 0: none); Ink2, Edge2: the shorts'. A tile drawn mirrored (its U runs
to the left) reads the box the other way round, so the number is never back to front.
Only this new asset is written. Run headless: Tools/ue/run_py.sh Tools/ue/make_number_material.py make_number
"""
import unreal

AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary

HLSL = r"""
float4 m = Texture2DSample(Map, MapSampler, UV);
bool s = m.g > 0.5;
float2 q = float2(m.r, (s ? m.g * 255.0 - 132.0 : m.g * 255.0) / 123.0);
if (ddx(UV.x) < 0.0) q.x = 1.0 - q.x;
q = clamp(q, 0.004, 0.996);
float n = round(Num.r * 255.0);
float2 cell = float2(n - 10.0 * floor(n / 10.0 + 0.001), floor(n / 10.0 + 0.001));
float2 d = Texture2DSampleBias(Digits, DigitsSampler, (cell + q) / 10.0, -0.7).rg;
d = saturate((d - 0.5) * 1.25 + 0.5);
float4 ink = s ? Ink2 : Ink;
float4 edge = s ? Edge2 : Edge;
float e = d.g * edge.a;
float a = max(d.r, e);
float3 c = lerp(edge.rgb, ink.rgb, a > 0.001 ? saturate(d.r / a) : 1.0);
c *= clamp(0.5 + 0.5 * m.b * 255.0 / 128.0, 0.62, 1.05);
return float4(saturate(c), a * m.a);
"""

def make():
    path = "/Game/PF/M_PFNumber23"
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    m = AT.create_asset("M_PFNumber23", "/Game/PF", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_UI)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    ins = {"UV": MEL.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -900, -400)}
    ins["Num"] = MEL.create_material_expression(m, unreal.MaterialExpressionVertexColor, -900, -550)
    y = -250
    for n in ("Map", "Digits"):
        e = MEL.create_material_expression(m, unreal.MaterialExpressionTextureObjectParameter, -900, y); y += 150
        e.set_editor_property("parameter_name", n); e.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/DefaultTexture"))
        e.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR); ins[n] = e
    for n in ("Ink", "Edge", "Ink2", "Edge2"):
        e = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -900, y); y += 200
        e.set_editor_property("parameter_name", n); e.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 0))
        k = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -750, y - 200)   # rgb and alpha put together again, whatever the parameter's own pin carries
        for c, v in zip("rgba", (True, True, True, False)): k.set_editor_property(c, v)
        p = MEL.create_material_expression(m, unreal.MaterialExpressionAppendVector, -600, y - 200)
        MEL.connect_material_expressions(e, "", k, ""); MEL.connect_material_expressions(k, "", p, "A"); MEL.connect_material_expressions(e, "A", p, "B"); ins[n] = p
    cust = MEL.create_material_expression(m, unreal.MaterialExpressionCustom, -400, 0)
    cust.set_editor_property("code", HLSL); cust.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4); cust.set_editor_property("description", "PFNumber23")
    cin = []
    for n in ins:
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", n); cin.append(ci)
    cust.set_editor_property("inputs", cin)
    for n, e in ins.items(): MEL.connect_material_expressions(e, "", cust, n)
    def mask(y, r, g, b, a):
        k = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -150, y)
        for c, v in zip("rgba", (r, g, b, a)): k.set_editor_property(c, v)
        MEL.connect_material_expressions(cust, "", k, ""); return k
    MEL.connect_material_property(mask(-50, True, True, True, False), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(mask(100, False, False, False, True), "", unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(m)
    EAL.save_asset(path)
    unreal.log("[PF] number material ok")

make()
