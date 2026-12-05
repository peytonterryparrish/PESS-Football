"""v0.17 looks (-pflooks, owner approval pending): /Game/PF/M_PFSpriteLooks, the match players' own skin and hair.

The owner's takes (W98A) are drawn straight from their atlas (FCanvasTileItem with the texture). With -pflooks a match
player is drawn through this material instead: the same atlas sampled the same way (its own trilinear filter and mips),
plus the atlas's look map (GameData/Sprites/W98A/<role>_looks.png, Tools/coupe/looks.py: R skin, G hair, B and A their
levels), and his own ramps as 10 parameters: S0..S4 and H0..H4 = his skin and hair colours at levels 0, .25, .5, .75, 1,
linear light. colour = lerp(drawn, S(level), 2 x skin weight), then the same for the hair (the weight doubled so a
filtered texel half skin, at an edge, is his colour, not a rim of the France skin); a pixel of neither is drawn as it is.
The result is sRGB-encoded as the canvas's own texture draw encodes it (SimpleElementPixelShader GammaMain:
LinearToSrgb), so a kit pixel through this material is the same colour as without -pflooks.
Only this new asset is written (M_PFSprite and the others are untouched).
Run headless: Tools/ue/run_py.sh Tools/ue/make_looks_material.py make_looks
"""
import unreal

AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary

HLSL = r"""
float4 c = Texture2DSample(Atlas, AtlasSampler, UV);
float4 k = Texture2DSample(Look, LookSampler, UV);
float3 o = c.rgb;
if (k.r > 0.002)
{
    float x = saturate(k.b / k.r) * 4.0;
    float3 t = x < 1.0 ? lerp(S0, S1, x) : (x < 2.0 ? lerp(S1, S2, x - 1.0) : (x < 3.0 ? lerp(S2, S3, x - 2.0) : lerp(S3, S4, x - 3.0)));
    o = lerp(o, t, saturate(2.0 * k.r));
}
if (k.g > 0.002)
{
    float x = saturate(k.a / k.g) * 4.0;
    float3 t = x < 1.0 ? lerp(H0, H1, x) : (x < 2.0 ? lerp(H1, H2, x - 1.0) : (x < 3.0 ? lerp(H2, H3, x - 2.0) : lerp(H3, H4, x - 3.0)));
    o = lerp(o, t, saturate(2.0 * k.g));
}
o = saturate(o);
o = lerp(o * 12.92, 1.055 * pow(o, 1.0 / 2.4) - 0.055, step(0.0031308, o));
return float4(o, c.a);
"""

def make_looks_material():
    path = "/Game/PF/M_PFSpriteLooks"
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    m = AT.create_asset("M_PFSpriteLooks", "/Game/PF", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_UI)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)

    def tparam(name, y, st):
        e = MEL.create_material_expression(m, unreal.MaterialExpressionTextureObjectParameter, -900, y)
        e.set_editor_property("parameter_name", name)
        e.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/DefaultTexture"))
        e.set_editor_property("sampler_type", st)
        return e
    def vparam(name, y):
        e = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -900, y)
        e.set_editor_property("parameter_name", name)
        e.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 0))
        return e

    ins = {"UV": MEL.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -900, -400),
           "Atlas": tparam("Atlas", -250, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR),
           "Look": tparam("Look", -100, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)}
    y = 50
    for n in ("S0", "S1", "S2", "S3", "S4", "H0", "H1", "H2", "H3", "H4"):
        ins[n] = vparam(n, y); y += 150
    cust = MEL.create_material_expression(m, unreal.MaterialExpressionCustom, -400, 0)
    cust.set_editor_property("code", HLSL)
    cust.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    cust.set_editor_property("description", "PFSpriteLooks")
    cin = []
    for n in ins:
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", n); cin.append(ci)
    cust.set_editor_property("inputs", cin)
    for n, e in ins.items():
        if n[0] in "SH" and len(n) == 2:
            mask = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -650, e.get_editor_property("material_expression_editor_y"))
            mask.set_editor_property("r", True); mask.set_editor_property("g", True); mask.set_editor_property("b", True); mask.set_editor_property("a", False)
            MEL.connect_material_expressions(e, "", mask, "")
            MEL.connect_material_expressions(mask, "", cust, n)
        else:
            MEL.connect_material_expressions(e, "", cust, n)
    rgb = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -150, -50)
    rgb.set_editor_property("r", True); rgb.set_editor_property("g", True); rgb.set_editor_property("b", True); rgb.set_editor_property("a", False)
    a = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -150, 100)
    a.set_editor_property("r", False); a.set_editor_property("g", False); a.set_editor_property("b", False); a.set_editor_property("a", True)
    MEL.connect_material_expressions(cust, "", rgb, "")
    MEL.connect_material_expressions(cust, "", a, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(a, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(m)
    EAL.save_asset(path)
    unreal.log("[PF] looks material ok")

make_looks_material()
