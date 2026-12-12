# LIVE FEED - the test suspects' clothes: one fabric material (M_SuspectCloth) and an instance per garment and outfit, on the
# sample MetaHuman's hoodie, cargo trousers and running shoes. The meshes come from Scripts/suspect_wardrobe.py (run it
# first; they are Epic sample content and stay out of git). ALFTestSuspect picks an outfit per man.
# The material also draws the wounds: W0..W7 = a point on the garment in its reference pose (xyz, cm) and how far the
# stain has spread (w, cm); 0 = none. D0..D7 = the bullets' directions there.
# Run: Scripts/lf_tool.sh py Scripts/create_suspect_assets.py
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
DIR = "/Game/LiveFeed/Suspect"
TEX = "/Game/MetaHumans/Kellan/Body/Textures/"
MP = unreal.MaterialProperty

WOUND_HLSL = r"""
float4 W[8] = { W0, W1, W2, W3, W4, W5, W6, W7 };
float3 D[8] = { D0, D1, D2, D3, D4, D5, D6, D7 };
float3 q = P * 0.55;
float n = sin(q.x * 1.7 + sin(q.z * 2.3)) * sin(q.y * 1.9 + sin(q.x * 1.3)) * sin(q.z * 1.5 + sin(q.y * 2.1));
float f = sin(P.x * 5.1 + sin(P.z * 4.3)) * sin(P.z * 5.7 + sin(P.y * 3.9));
float stain = 0, hole = 0;
for (int i = 0; i < 8; ++i)
{
    if (W[i].w <= 0.01) continue;
    float3 d = P - W[i].xyz;
    float along = dot(d, D[i]);                // measured across the bullet's path: the cloth stands off the body
    if (abs(along) > 10.0) continue;
    d -= D[i] * along * 0.8;
    hole = max(hole, smoothstep(0.60, 0.35, length(d - D[i] * along * 0.2) + f * 0.08));
    d.z *= d.z < 0 ? 0.62 : 1.15;              // it runs down more than up
    float r = length(d) / W[i].w + n * 0.30 + f * 0.07;
    stain = max(stain, smoothstep(1.0, 0.72, r));
}
return float2(stain, hole);
"""

# C: baked garment colour, T: tint (linear), K: 1 = keep the texture's own colours, S: wound mask. Out: base colour.
COLOR_HLSL = r"""
float l = dot(C, float3(0.3, 0.59, 0.11));
float3 c = lerp(T * clamp(l / LumaRef, 0.45, 2.2), C * T, K);
c = lerp(c, c * float3(0.34, 0.07, 0.06) + float3(0.011, 0.0011, 0.0009), S.x * 0.92);
return lerp(c, float3(0.004, 0.002, 0.002), S.y);
"""


def node(mat, cls, x, y):
    return MEL.create_material_expression(mat, cls, x, y)


def custom(mat, code, inputs, out, x, y, name):
    c = node(mat, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code)
    c.set_editor_property("output_type", out)
    c.set_editor_property("description", name)
    ins = []
    for k in inputs:
        i = unreal.CustomInput()
        i.set_editor_property("input_name", k)
        ins.append(i)
    c.set_editor_property("inputs", ins)
    for k, src in inputs.items():
        MEL.connect_material_expressions(src[0], src[1], c, k)
    return c


def param(mat, cls, name, value, x, y):
    p = node(mat, cls, x, y)
    p.set_editor_property("parameter_name", name)
    p.set_editor_property("default_value", value)
    return p


def texture(mat, name, path, normal, x, y):
    t = node(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    t.set_editor_property("parameter_name", name)
    tex = EAL.load_asset(path)
    t.set_editor_property("texture", tex)
    if normal:
        t.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    elif not tex.get_editor_property("srgb"):
        t.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    return t


def cloth():
    path = f"{DIR}/M_SuspectCloth"
    if EAL.does_asset_exist(path):
        m = EAL.load_asset(path)
        MEL.delete_all_material_expressions(m)
    else:
        m = tools.create_asset("M_SuspectCloth", DIR, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("two_sided", True)
    S, V = unreal.MaterialExpressionScalarParameter, unreal.MaterialExpressionVectorParameter
    F1, F2, F3 = (unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT2, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    pre = node(m, unreal.MaterialExpressionPreSkinnedPosition, -1500, 600)
    pos = node(m, unreal.MaterialExpressionVertexInterpolator, -1300, 600)
    MEL.connect_material_expressions(pre, "", pos, "")
    wounds = {"P": (pos, "")}
    for i in range(8):
        # RGBA of a vector parameter: the first output is RGB only, so the fourth number comes from its own pin.
        v = param(m, V, f"W{i}", unreal.LinearColor(0, 0, 0, 0), -1500, 750 + i * 120)
        a = node(m, unreal.MaterialExpressionAppendVector, -1250, 750 + i * 120)
        MEL.connect_material_expressions(v, "", a, "A")
        MEL.connect_material_expressions(v, "A", a, "B")
        wounds[f"W{i}"] = (a, "")
        wounds[f"D{i}"] = (param(m, V, f"D{i}", unreal.LinearColor(0, 1, 0, 0), -1700, 750 + i * 120), "")
    stain = custom(m, WOUND_HLSL, wounds, F2, -900, 700, "Wounds")
    base = texture(m, "BaseTex", TEX + "T_Torso_BaseColor", False, -1200, -300)
    tint = param(m, V, "Tint", unreal.LinearColor(0.03, 0.03, 0.033, 1), -1200, -100)
    keep = param(m, S, "KeepColor", 0.0, -1200, 60)
    luma = param(m, S, "LumaRef", 0.25, -1200, 130)
    col = custom(m, COLOR_HLSL, {"C": (base, "RGB"), "T": (tint, ""), "K": (keep, ""), "LumaRef": (luma, ""), "S": (stain, "")}, F3, -500, -200, "Colour")
    nrm = texture(m, "NormalTex", TEX + "T_Torso_Normal", True, -1200, 250)
    ns = param(m, S, "NormalStrength", 1.0, -1200, 480)
    # A knit or weave you only see close up.
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -1500, 400)
    weave = param(m, S, "Weave", 260.0, -1500, 480)
    n = custom(m, r"""
float3 n = float3(N.xy * A, max(N.z, 0.2));
float2 w = UV * Weave * 6.28318;
float fade = saturate(1.0 - max(length(ddx(w)), length(ddy(w))) * 0.35);
n.xy += float2(cos(w.x) * step(0, sin(w.y)), cos(w.y) * step(sin(w.y), 0)) * 0.16 * fade;
return normalize(n);
""", {"N": (nrm, "RGB"), "A": (ns, ""), "UV": (uv, ""), "Weave": (weave, "")}, F3, -500, 250, "Weave")
    rough = param(m, S, "Rough", 0.88, -900, 480)
    r = custom(m, "return lerp(Rough, 0.38, saturate(S.x) * 0.8);", {"Rough": (rough, ""), "S": (stain, "")}, F1, -500, 480, "Roughness")
    spec = param(m, S, "Spec", 0.3, -500, 600)
    MEL.connect_material_property(col, "", MP.MP_BASE_COLOR)
    MEL.connect_material_property(n, "", MP.MP_NORMAL)
    MEL.connect_material_property(r, "", MP.MP_ROUGHNESS)
    MEL.connect_material_property(spec, "", MP.MP_SPECULAR)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)
    return m


def pool():
    """A small dark wet patch for the floor under him: a deferred decal, uneven at the edge, thinner there."""
    path = f"{DIR}/M_SuspectPool"
    if EAL.does_asset_exist(path):
        m = EAL.load_asset(path)
        MEL.delete_all_material_expressions(m)
    else:
        m = tools.create_asset("M_SuspectPool", DIR, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    o = custom(m, r"""
float2 p = UV * 2 - 1;
float a = atan2(p.y, p.x);
float edge = 0.72 + 0.10 * sin(a * 2 + 0.7) + 0.06 * sin(a * 3 + 2.1) + 0.035 * sin(a * 7 + 1.3) + 0.02 * sin(a * 13);
return smoothstep(edge, edge - 0.10, length(p));
""", {"UV": (uv, "")}, unreal.CustomMaterialOutputType.CMOT_FLOAT1, -600, 0, "Patch")
    c = node(m, unreal.MaterialExpressionConstant3Vector, -600, -200)
    c.set_editor_property("constant", unreal.LinearColor(0.017, 0.0016, 0.0013, 1))
    r = node(m, unreal.MaterialExpressionConstant, -600, 200)
    r.set_editor_property("r", 0.16)
    MEL.connect_material_property(c, "", MP.MP_BASE_COLOR)
    MEL.connect_material_property(r, "", MP.MP_ROUGHNESS)
    MEL.connect_material_property(o, "", MP.MP_OPACITY)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)


def instance(parent, name, part, tint, **scalars):
    path = f"{DIR}/{name}"
    mi = EAL.load_asset(path) if EAL.does_asset_exist(path) else tools.create_asset(name, DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, parent)
    MEL.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(tint[0], tint[1], tint[2], 1))
    for p, s in (("BaseTex", "BaseColor"), ("NormalTex", "Normal")):
        MEL.set_material_instance_texture_parameter_value(mi, p, EAL.load_asset(f"{TEX}T_{part}_{s}"))
    for k, v in scalars.items():
        MEL.set_material_instance_scalar_parameter_value(mi, k, v)
    MEL.update_material_instance(mi)
    EAL.save_loaded_asset(mi)


if not EAL.does_asset_exist(TEX + "T_Torso_BaseColor"):
    unreal.log_error("LIVE FEED: no wardrobe: run python Scripts/suspect_wardrobe.py first")
else:
    if not EAL.does_directory_exist(DIR):
        EAL.make_directory(DIR)
    M = cloth()
    pool()
    # Outfit A: charcoal hoodie, dark slate trousers, black shoes. B: faded olive, black. C: grey, navy.
    for k, top, legs, feet in (("A", (0.030, 0.031, 0.035), (0.026, 0.031, 0.042), 0.022), ("B", (0.068, 0.060, 0.040), (0.016, 0.016, 0.017), 0.075),
                               ("C", (0.115, 0.115, 0.120), (0.018, 0.023, 0.040), 0.035)):
        instance(M, f"MI_Suspect_Top_{k}", "Torso", top, LumaRef=0.70)
        instance(M, f"MI_Suspect_Legs_{k}", "Legs", legs, LumaRef=0.27, Rough=0.82, NormalStrength=1.2)
        instance(M, f"MI_Suspect_Feet_{k}", "Feet", (feet, feet, feet), LumaRef=0.35, Rough=0.6, Weave=0.0)
    unreal.log("LIVE FEED suspect clothes built")
