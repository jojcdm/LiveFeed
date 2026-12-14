# LIVE FEED - the test suspects' clothes: one fabric material (M_SuspectCloth) and an instance per garment and outfit, on the
# sample MetaHuman's hoodie, cargo trousers and running shoes. The meshes come from Scripts/suspect_wardrobe.py (run it
# first; they are Epic sample content and stay out of git). ALFTestSuspect picks an outfit per man.
# The material also draws the wounds, up to 10, in the garment's reference pose (cm): W = the place and how far the stain has
# soaked (0 = none); O = outward there and the size of the hole; R = down when he was hit and how far it has run; F = down
# since he fell and how far it has run that way. Set by Source/LiveFeed/Suspect/LFSuspectWounds.cpp. The pool on the floor and
# the blood in the air are Scripts/create_blood_assets.py.
# Run: Scripts/lf_tool.sh py Scripts/create_suspect_assets.py
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
DIR = "/Game/LiveFeed/Suspect"
TEX = "/Game/MetaHumans/Kellan/Body/Textures/"
MP = unreal.MaterialProperty

SLOTS = 10
WOUND_HLSL = r"""
float4 W[10] = { W0, W1, W2, W3, W4, W5, W6, W7, W8, W9 };
float4 O[10] = { O0, O1, O2, O3, O4, O5, O6, O7, O8, O9 };
float4 R[10] = { R0, R1, R2, R3, R4, R5, R6, R7, R8, R9 };
float4 F[10] = { F0, F1, F2, F3, F4, F5, F6, F7, F8, F9 };
float3 q = P * 0.55;
float n = sin(q.x * 1.7 + sin(q.z * 2.3)) * sin(q.y * 1.9 + sin(q.x * 1.3)) * sin(q.z * 1.5 + sin(q.y * 2.1));
float f = sin(P.x * 5.1 + sin(P.z * 4.3)) * sin(P.z * 5.7 + sin(P.y * 3.9));
float3 Nr = normalize(N);
float stain = 0, hole = 0, torn = 0, thick = 0;
for (int i = 0; i < 10; ++i)
{
    if (W[i].w <= 0.01) continue;
    float3 d = P - W[i].xyz;
    // Only the side of the garment the bullet went in or came out of, however far the cloth stands off the body.
    float off = dot(d, O[i].xyz);
    if (abs(off) > 17.0) continue;
    float side = smoothstep(-0.05, 0.25, dot(Nr, O[i].xyz));
    if (side <= 0.0) continue;
    d -= O[i].xyz * off;
    float r = length(d);
    // The hole: O.w = its size in cm. Past 0.8 cm it is an exit: torn into a star.
    float3 u = normalize(cross(O[i].xyz, R[i].xyz + float3(0.001, 0.002, 0)));
    float3 v = cross(O[i].xyz, u);
    float a = atan2(dot(d, v), dot(d, u)) + W[i].x;
    float big = saturate((O[i].w - 0.6) * 1.6);
    float edge = O[i].w * (1 + lerp(0.10, 0.42, big) * sin(a * 3 + W[i].z) + lerp(0.06, 0.22, big) * sin(a * 5 + W[i].x * 3) + 0.10 * f);
    hole = max(hole, side * smoothstep(edge * 1.15, edge * 0.85, r));
    torn = max(torn, side * smoothstep(edge * 1.55 + 0.12, edge * 1.02, r));
    // The soak: W.w = how far it has got. It reaches further down (R = down when he stood) than up.
    float down = dot(d, R[i].xyz);
    float3 e = d - R[i].xyz * down * (down > 0 ? 0.34 : -0.16);
    float s = length(e) / W[i].w + n * 0.26 + f * 0.05;
    stain = max(stain, side * smoothstep(1.0, 0.80, s));
    thick = max(thick, side * smoothstep(0.75, 0.2, s));
    // Runs: R.w cm long while he stood, F.w along F since he fell.
    for (int j = 0; j < 2; ++j)
    {
        float4 G = j == 0 ? R[i] : F[i];
        if (G.w < 0.3) continue;
        float y = dot(d, G.xyz), x = dot(d, cross(O[i].xyz, G.xyz));
        if (y < 0) continue;
        for (int k = 0; k < 4; ++k)
        {
            float h = frac(sin(k * 12.99 + W[i].x * 3.7 + W[i].z + j * 5.1) * 437.58);
            float len = G.w * (0.35 + 0.65 * h) * (k == 0 ? 1.0 / (0.35 + 0.65 * h) : 1.0);
            float lane = (k == 0 ? 0 : (k - 2) * 0.42 * W[i].w) + 0.55 * sin(y * 0.33 + k * 2.1 + W[i].z);
            float w = (k == 0 ? 0.95 : 0.55) * (1.1 - 0.5 * y / max(len, 0.1)) + 0.16 * f + 0.15 * n;
            float run = smoothstep(w, w * 0.55, abs(x - lane)) * smoothstep(len, len - 1.6, y);
            stain = max(stain, side * run * 0.95);
            thick = max(thick, side * run * 0.6);
        }
    }
}
return float4(stain, hole, torn, thick);
"""

# C: baked garment colour, T: tint (linear), K: 1 = keep the texture's own colours, S: wound mask, Dry 0..1. Out: base colour.
# Wet blood in cloth: the weave goes dark and deep red; where it lies thick nearly black.
COLOR_HLSL = r"""
float l = max(C.r, max(C.g, C.b));   // the sample's trunk is orange, its sleeves white: as brightness one cloth, as grey two (P3-14)
float3 c = lerp(T * clamp(l / LumaRef, 0.45, 2.2), C * T, K);
float3 b = lerp(float3(0.082, 0.0056, 0.0042), float3(0.030, 0.0017, 0.0013), S.w) * clamp(l / LumaRef, 0.7, 1.3);
b = lerp(b, float3(0.021, 0.0050, 0.0034), Dry * 0.8);
c = lerp(c, c * 1.5 + 0.01, S.z * (1 - S.y) * 0.5);      // frayed threads round the hole
c = lerp(c, b, S.x * 0.94);
return lerp(c, float3(0.006, 0.0012, 0.0010), S.y);
"""

# The cloth jumps at the hit: J = the place and by how much (cm, along the normal), dying away (LFSuspectWounds.cpp).
JOLT_HLSL = r"""
float3 d = P - J.xyz;
float r2 = dot(d, d);
return Nw * J.w * exp(-r2 / 70.0) * cos(sqrt(r2) * 0.55);
"""


KNIT, TWILL = "/Game/LiveFeed/Bodycam/T_LF10_Knit", "/Game/LiveFeed/Bodycam/T_LF10_Twill"
# Two channels of slope, one of roughness, one of tone; the slopes fade before the threads get finer than the picture.
FABRIC_HLSL = r"""
float jersey = smoothstep(0.43, 0.61, Luma);
float strength = saturate(Weave * 0.04);
float4 d = lerp(Texture2DSample(Twill, TwillSampler, UV * Weave / 130.0), Texture2DSample(Knit, KnitSampler, UV * Weave / 112.0), jersey);
float seen = max(length(ddx(UV)), length(ddy(UV))) * Weave;
float micro = (1.0 - smoothstep(0.23, 0.79, seen)) * strength;
return float4((d.xy * 2.0 - 1.0) * micro * 0.55, (d.b - lerp(0.738, 0.843, jersey)) * 0.78 * strength, 1.0 + strength * (d.a - 0.5) * 0.82);
"""


def picture(mat, path, x, y):
    t = node(mat, unreal.MaterialExpressionTextureObject, x, y)
    tex = EAL.load_asset(path)
    t.set_editor_property("texture", tex)
    masks = tex.get_editor_property("compression_settings") == unreal.TextureCompressionSettings.TC_MASKS
    t.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS if masks else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    return t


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
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)   # only for the hood strings below
    S, V = unreal.MaterialExpressionScalarParameter, unreal.MaterialExpressionVectorParameter
    F1, F2, F3 = (unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT2, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    pre = node(m, unreal.MaterialExpressionPreSkinnedPosition, -1500, 600)
    pos = node(m, unreal.MaterialExpressionVertexInterpolator, -1300, 600)
    MEL.connect_material_expressions(pre, "", pos, "")
    pren = node(m, unreal.MaterialExpressionPreSkinnedNormal, -1500, 680)
    posn = node(m, unreal.MaterialExpressionVertexInterpolator, -1300, 680)
    MEL.connect_material_expressions(pren, "", posn, "")

    def four(name, x, y, value=(0, 0, 0, 0)):
        # RGBA of a vector parameter: the first output is RGB only, so the fourth number comes from its own pin.
        v = param(m, V, name, unreal.LinearColor(*value), x, y)
        a = node(m, unreal.MaterialExpressionAppendVector, x + 250, y)
        MEL.connect_material_expressions(v, "", a, "A")
        MEL.connect_material_expressions(v, "A", a, "B")
        return (a, "")

    wounds = {"P": (pos, ""), "N": (posn, "")}
    for k, letter in enumerate("WORF"):
        for i in range(SLOTS):
            wounds[f"{letter}{i}"] = four(f"{letter}{i}", -1700 - 500 * k, 750 + i * 120, (0, 1, 0, 0) if letter == "O" else (0, 0, -1, 0) if letter in "RF" else (0, 0, 0, 0))
    stain = custom(m, WOUND_HLSL, wounds, unreal.CustomMaterialOutputType.CMOT_FLOAT4, -900, 700, "Wounds")
    dry = param(m, S, "Dry", 0.0, -900, 560)
    nw = node(m, unreal.MaterialExpressionVertexNormalWS, -900, 1000)
    jolt = custom(m, JOLT_HLSL, {"P": (pre, ""), "J": four("Jolt", -1300, 1100), "Nw": (nw, "")}, F3, -500, 1000, "Jolt")
    MEL.connect_material_property(jolt, "", MP.MP_WORLD_POSITION_OFFSET)
    base = texture(m, "BaseTex", TEX + "T_Torso_BaseColor", False, -1200, -300)
    tint = param(m, V, "Tint", unreal.LinearColor(0.03, 0.03, 0.033, 1), -1200, -100)
    keep = param(m, S, "KeepColor", 0.0, -1200, 60)
    luma = param(m, S, "LumaRef", 0.25, -1200, 130)
    col = custom(m, COLOR_HLSL, {"C": (base, "RGB"), "T": (tint, ""), "K": (keep, ""), "LumaRef": (luma, ""), "S": (stain, ""), "Dry": (dry, "")}, F3, -500, -200, "Colour")
    nrm = texture(m, "NormalTex", TEX + "T_Torso_Normal", True, -1200, 250)
    ns = param(m, S, "NormalStrength", 1.0, -1200, 480)
    # A knit (the top) or a twill (the rest) you only see close up: signed normal XY, roughness and tone in one picture each.
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -1500, 400)
    weave = param(m, S, "Weave", 260.0, -1500, 480)
    fine = custom(m, FABRIC_HLSL, {"UV": (uv, ""), "Weave": (weave, ""), "Luma": (luma, ""), "Knit": (picture(m, KNIT, -1500, 150), ""), "Twill": (picture(m, TWILL, -1500, 260), "")},
                  unreal.CustomMaterialOutputType.CMOT_FLOAT4, -900, 300, "Fabric")
    n = custom(m, """
float3 b = normalize(float3(N.xy * A, max(N.z, 0.2)));
float3 d = normalize(float3(Fine.xy, 1.0));
float3 t = b + float3(0, 0, 1), u = d * float3(-1, -1, 1);
return normalize(t * (dot(t, u) / max(t.z, 0.001)) - u);
""", {"N": (nrm, "RGB"), "A": (ns, ""), "Fine": (fine, "")}, F3, -500, 250, "Weave")
    rough = param(m, S, "Rough", 0.88, -900, 480)
    r = custom(m, "return lerp(saturate(Rough + Fine.z), lerp(lerp(0.72, 0.36, saturate(S.w * 1.6 - 0.75)), 0.8, Dry), saturate(S.x) * 0.9);", {"Rough": (rough, ""), "S": (stain, ""), "Dry": (dry, ""), "Fine": (fine, "")}, F1, -500, 480, "Roughness")
    spec = param(m, S, "Spec", 0.3, -500, 600)
    col = custom(m, "return C * Fine.w;", {"C": (col, ""), "Fine": (fine, "")}, F3, -250, -200, "Tone")
    MEL.connect_material_property(col, "", MP.MP_BASE_COLOR)
    MEL.connect_material_property(n, "", MP.MP_NORMAL)
    MEL.connect_material_property(r, "", MP.MP_ROUGHNESS)
    MEL.connect_material_property(spec, "", MP.MP_SPECULAR)
    # The hood's strings are modelled standing straight out (they were meant for cloth physics): cut away, by their place in the picture (P3-07).
    cut = custom(m, "float2 a = UV; bool s = (a.x > 0.962 && a.y > 0.04 && a.y < 0.25) || (a.x > 0.188 && a.x < 0.232 && a.y > 0.12 && a.y < 0.305); return s ? 1 - Strings : 1;",
                 {"UV": (uv, ""), "Strings": (param(m, S, "CutStrings", 0.0, -900, 1250), "")}, F1, -500, 1250, "CutStrings")
    MEL.connect_material_property(cut, "", MP.MP_OPACITY_MASK)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)
    return m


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
    # Outfit A: charcoal hoodie, dark slate trousers, black shoes. B: faded olive, black. C: grey, navy.
    for k, top, legs, feet in (("A", (0.030, 0.031, 0.035), (0.026, 0.031, 0.042), 0.022), ("B", (0.068, 0.060, 0.040), (0.016, 0.016, 0.017), 0.075),
                               ("C", (0.115, 0.115, 0.120), (0.018, 0.023, 0.040), 0.035)):
        instance(M, f"MI_Suspect_Top_{k}", "Torso", top, LumaRef=0.70, CutStrings=1.0)
        instance(M, f"MI_Suspect_Legs_{k}", "Legs", legs, LumaRef=0.27, Rough=0.82, NormalStrength=1.2)
        instance(M, f"MI_Suspect_Feet_{k}", "Feet", (feet, feet, feet), LumaRef=0.35, Rough=0.6, Weave=0.0)
    unreal.log("LIVE FEED suspect clothes built")
