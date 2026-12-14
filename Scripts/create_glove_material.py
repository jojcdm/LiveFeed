# LIVE FEED - black tactical gloves.
#   M_GloveHands / MI_GloveHands: only the hands of a mesh (the rest masked out). The mannequin's hands, which the pose
#   and the gun grip are made for, are drawn as the gloved hands over the MetaHuman (whose own hands are hidden).
#   M_UniformGloved / MI_UniformGloved_MH: the MetaHuman body's duty uniform with gloves (used when its own hands show).
# The glove is everything past a plane across each forearm near the wrist (reference pose, pre-skinned position);
# ULFMetaHumanPoseComponent sets the wrist positions and forearm directions from the mesh's own reference skeleton.
# The glove takes the MetaHuman body's normal map (knuckles, creases), the sleeves stay plain navy fabric.
# Needs the MetaHuman (Content/MetaHumans/MH_Officer). Safe to re-run.
# Run: UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=Scripts/create_glove_material.py
import os
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
DIR = "/Game/LiveFeed/Bodycam"
BODY_NORMAL = "/Game/MetaHumans/MH_Officer/Body/Baked/T_Body_N_VT"


def range_defs():
    """The definitions of create_range_assets.py (fabric(), cloth()), without running its builds."""
    p = os.path.join(unreal.Paths.project_dir(), "Scripts", "create_range_assets.py")
    with open(p, encoding="utf-8") as f:
        src = f.read()
    ns = {"__name__": "create_range_assets_defs"}
    exec(compile(src[:src.index("\nfolder(RANGE)")], p, "exec"), ns)
    return ns


RANGE_DEFS = range_defs()


def new_material(path_dir, name):
    path = f"{path_dir}/{name}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, path_dir, unreal.Material, unreal.MaterialFactoryNew())
    return mat


def custom(mat, code, inputs, out_type, x, y, desc):
    c = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code)
    c.set_editor_property("output_type", out_type)
    c.set_editor_property("description", desc)
    ins = []
    for n in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        ins.append(ci)
    c.set_editor_property("inputs", ins)
    return c


def scalar(mat, name, default, x, y, group="Glove"):
    p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    p.set_editor_property("parameter_name", name)
    p.set_editor_property("default_value", default)
    p.set_editor_property("group", group)
    return p


def vector(mat, name, rgb, x, y, group="Glove"):
    p = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
    p.set_editor_property("parameter_name", name)
    p.set_editor_property("default_value", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    p.set_editor_property("group", group)
    return p


def lerp(mat, a, b, alpha, x, y):
    n = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, x, y)
    MEL.connect_material_expressions(a, "", n, "A")
    MEL.connect_material_expressions(b, "", n, "B")
    MEL.connect_material_expressions(alpha, "", n, "Alpha")
    return n


# 1 on the glove, 0 on the sleeve. Each hand: past the cuff plane (CuffX cm along the forearm from the wrist; negative =
# towards the elbow) and within 30 cm of the wrist, so nothing else on the body is caught.
MASK_HLSL = r"""
float sL = dot(P - WristL.xyz, normalize(DirL.xyz));
float sR = dot(P - WristR.xyz, normalize(DirR.xyz));
float mL = smoothstep(CuffX - 0.3, CuffX + 0.3, sL) * (1.0 - step(30.0, length(P - WristL.xyz)));
float mR = smoothstep(CuffX - 0.3, CuffX + 0.3, sR) * (1.0 - step(30.0, length(P - WristR.xyz)));
return max(mL, mR);
"""

# The glove's cuff: a 2.5 cm band past the cuff edge (elastic knit, a little lighter and rougher).
CUFF_HLSL = r"""
float sL = dot(P - WristL.xyz, normalize(DirL.xyz));
float sR = dot(P - WristR.xyz, normalize(DirR.xyz));
float bL = step(CuffX, sL) * (1.0 - step(CuffX + 2.5, sL)) * (1.0 - step(30.0, length(P - WristL.xyz)));
float bR = step(CuffX, sR) * (1.0 - step(CuffX + 2.5, sR)) * (1.0 - step(30.0, length(P - WristR.xyz)));
return max(bL, bR);
"""


def mask_nodes(mat, x0=-1300, cuff_x=-4.0):
    # Pre-skinned position exists only in the vertex shader: interpolate it and cut per pixel (cutting per vertex
    # smears the edge along long triangles, like the mannequin's forearms).
    pre_v = MEL.create_material_expression(mat, unreal.MaterialExpressionPreSkinnedPosition, x0 - 300, 300)
    pre = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexInterpolator, x0 - 150, 300)
    MEL.connect_material_expressions(pre_v, "", pre, "")
    params = {
        "WristL": vector(mat, "WristL", (17.0, 0.0, 90.0), x0, 400),
        "DirL": vector(mat, "DirL", (1.0, 0.0, -1.0), x0, 500),
        "WristR": vector(mat, "WristR", (-17.0, 0.0, 90.0), x0, 600),
        "DirR": vector(mat, "DirR", (-1.0, 0.0, -1.0), x0, 700),
        "CuffX": scalar(mat, "CuffX", cuff_x, x0, 800),
    }
    outs = []
    for code, desc, y in ((MASK_HLSL, "GloveMask", 300), (CUFF_HLSL, "GloveCuff", 650)):
        c = custom(mat, code, ["P", "WristL", "DirL", "WristR", "DirR", "CuffX"], unreal.CustomMaterialOutputType.CMOT_FLOAT1, x0 + 350, y, desc)
        MEL.connect_material_expressions(pre, "", c, "P")
        for k, v in params.items():
            MEL.connect_material_expressions(v, "", c, k)
        outs.append(c)
    return outs[0], outs[1], pre


# Jack's list 2 (2026-12-09): a ripstop grid in the sleeves' normal (reinforcement threads every ~5 mm) and stitched
# seams in the glove's, each with its roughness spread over the asked range. N: the normal so far, V: the fabric tone
# (~0.8-1.2), P: pre-skinned position (cm). Out: xyz normal, w roughness.
RIPSTOP_HLSL = r"""
float2 q = float2(P.x + P.z * 0.5, P.y - P.z * 0.5) / 0.5;
float2 d = abs(frac(q) - 0.5);
float2 ridge = smoothstep(0.42, 0.5, d);
float3 n = N;
n.xy += float2(ridge.x * sign(frac(q.x) - 0.5), ridge.y * sign(frac(q.y) - 0.5)) * 0.18;
float r = lerp(0.80, 0.92, saturate((V - 0.8) / 0.4) * 0.7 + max(ridge.x, ridge.y) * 0.3);
return float4(normalize(n), r);
"""

STITCH_HLSL = r"""
// Knit and suede, not rubber (S3-14): a fine knit, sharp creases that run across the fingers and the back of the hand, and
// seams along the hand (every ~1.9 cm across it), stitched in 3 mm dashes; the thread pulls the fabric into a groove.
struct K { float h(float3 c) { return frac(sin(dot(c, float3(127.1, 311.7, 74.7))) * 43758.5453); }
    float v(float3 p) { float3 i = floor(p), f = frac(p); f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(lerp(h(i), h(i + float3(1,0,0)), f.x), lerp(h(i + float3(0,1,0)), h(i + float3(1,1,0)), f.x), f.y),
                    lerp(lerp(h(i + float3(0,0,1)), h(i + float3(1,0,1)), f.x), lerp(h(i + float3(0,1,1)), h(i + float3(1,1,1)), f.x), f.y), f.z); }
    float ridge(float3 p) { return abs(v(p) - 0.5) + 0.5 * abs(v(p * 2.1 + 9.0) - 0.5); } };
K k;
float3 n = N;
float3 q = float3(P.x * 1.5, P.y * 0.7, P.z * 1.7);
float e = 0.06, r0 = k.ridge(q);
n.xy += float2(k.ridge(q + float3(e, 0, 0)) - r0, k.ridge(q + float3(0, 0, e)) - r0) / e * 0.55;
n.xy += float2(sin(P.x * 46.0 + P.y * 20.0), sin(P.z * 46.0 - P.y * 20.0)) * 0.16;
float a = P.y / 1.9 + P.z * 0.08;
float seam = smoothstep(0.09, 0.02, abs(frac(a) - 0.5));
float dash = step(0.4, frac(P.x / 0.3));
n.x += seam * sign(frac(a) - 0.5) * 0.7;
n.y += seam * dash * 0.4;
float r = lerp(0.74, 0.92, saturate((V - 0.8) / 0.4) * 0.8 + seam * dash * 0.2);
return float4(normalize(n), r);
"""


def detail(mat, code, pre, n_in, v_in, x, y, desc):
    c = custom(mat, code, ["P", "N", "V"], unreal.CustomMaterialOutputType.CMOT_FLOAT4, x, y, desc)
    MEL.connect_material_expressions(pre, "", c, "P")
    MEL.connect_material_expressions(n_in, "", c, "N")
    MEL.connect_material_expressions(v_in, "", c, "V")
    outs = []
    for mask in (("r", "g", "b"), ("a",)):
        m = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x + 250, y + 100 * len(outs))
        for k in ("r", "g", "b", "a"):
            m.set_editor_property(k, k in mask)
        MEL.connect_material_expressions(c, "", m, "")
        outs.append(m)
    return outs[0], outs[1]


def build_hands():
    # The hands only: opacity-masked to the glove region. Fabric-and-leather black: a darker, smoother palm-side
    # leather would need UVs; the whole glove is one synthetic finish, the knit cuff a little lighter and rougher.
    path = f"{DIR}/M_GloveHands"
    mat = new_material(DIR, "M_GloveHands")
    mat.set_editor_property("used_with_skeletal_mesh", True)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    # The cuff starts 1 cm further up the forearm than the MetaHuman's sleeve ends, so it runs on just inside the
    # sleeve (any further and the mannequin's forearm pokes out of the MetaHuman's sleeve close to the lens).
    mask, cuff, pre = mask_nodes(mat, cuff_x=-3.0)
    MEL.connect_material_property(mask, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    # 2026-12-09 (Jack's notes: the gloves read as flat black shapes): creases and a knit grain in the normal, a tone
    # that varies across the glove, and a lift from near-black (0.022) so the light can show any of it.
    fab_n, fab_c = RANGE_DEFS["fabric"](mat, pre, -900, 600, "Glove")
    col = lerp(mat, vector(mat, "GloveColor", (0.04, 0.04, 0.042), -500, -300),
               vector(mat, "CuffColor", (0.055, 0.055, 0.058), -500, -200), cuff, -300, -250)
    tone = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -150, -250)
    MEL.connect_material_expressions(col, "", tone, "A")
    MEL.connect_material_expressions(fab_c, "", tone, "B")
    MEL.connect_material_property(tone, "", unreal.MaterialProperty.MP_BASE_COLOR)
    st_n, st_r = detail(mat, STITCH_HLSL, pre, fab_n, fab_c, -600, 900, "GloveStitch")
    MEL.connect_material_property(st_n, "", unreal.MaterialProperty.MP_NORMAL)
    # The glove 0.45-0.68 (worn shine where the fabric is creased flat), the knit cuff rougher.
    rough = lerp(mat, st_r, scalar(mat, "CuffRoughness", 0.95, -500, 160), cuff, -300, 120)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(scalar(mat, "GloveSpecular", 0.22, -500, 280), "", unreal.MaterialProperty.MP_SPECULAR)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    mi_path = f"{DIR}/MI_GloveHands"
    if EAL.does_asset_exist(mi_path):
        mi = EAL.load_asset(mi_path)
    else:
        mi = tools.create_asset("MI_GloveHands", DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, mat)
    for k, v in (("Wrinkle", 1.4), ("Weave", 0.22), ("Heather", 0.35)):
        MEL.set_material_instance_scalar_parameter_value(mi, k, v)
    EAL.save_loaded_asset(mi)
    unreal.log(f"GLOVE: built {path} and {mi_path}")


def build():
    if not EAL.does_asset_exist(BODY_NORMAL):
        unreal.log_warning("GLOVE: MetaHuman body normal map not found; nothing built")
        return
    path = f"{DIR}/M_UniformGloved"
    mat = new_material(DIR, "M_UniformGloved")
    mat.set_editor_property("used_with_skeletal_mesh", True)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mask, cuff, pre = mask_nodes(mat, cuff_x=-2.0)
    fab_n, fab_c = RANGE_DEFS["fabric"](mat, pre, -900, 1400)
    # HideHands = 1: the hands are cut away (the mannequin's gloved hands are drawn in their place).
    hide = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -400, 500)
    MEL.connect_material_expressions(mask, "", hide, "A")
    MEL.connect_material_expressions(scalar(mat, "HideHands", 0.0, -700, 550), "", hide, "B")
    keep = MEL.create_material_expression(mat, unreal.MaterialExpressionOneMinus, -200, 500)
    MEL.connect_material_expressions(hide, "", keep, "")
    # UniformOn = 1 (create_uniform_mesh.py sets it on MI_UniformGloved_MH): the body's own forearms, shins and feet are
    # cut away too, so the bare foot and the skin-tight sleeve can't show through the duty uniform worn over them.
    worn = custom(mat, """
float sL = dot(P - WristL.xyz, normalize(DirL.xyz));
float sR = dot(P - WristR.xyz, normalize(DirR.xyz));
float arm = (sL > -22.0 && length(P - WristL.xyz) < 26.0) || (sR > -22.0 && length(P - WristR.xyz) < 26.0) ? 1.0 : 0.0;
return Keep * (1.0 - UniformOn * max(arm, step(P.z, 60.0)));
""", ["P", "WristL", "DirL", "WristR", "DirR", "Keep", "UniformOn"], unreal.CustomMaterialOutputType.CMOT_FLOAT1, 0, 500, "UnderUniform")
    for pin, src in (("P", pre), ("WristL", vector(mat, "WristL", (17.0, 0.0, 90.0), -300, 650)), ("DirL", vector(mat, "DirL", (1.0, 0.0, -1.0), -300, 720)),
                     ("WristR", vector(mat, "WristR", (-17.0, 0.0, 90.0), -300, 790)), ("DirR", vector(mat, "DirR", (-1.0, 0.0, -1.0), -300, 860)),
                     ("Keep", keep), ("UniformOn", scalar(mat, "UniformOn", 0.0, -300, 930))):
        MEL.connect_material_expressions(src, "", worn, pin)
    MEL.connect_material_property(worn, "", unreal.MaterialProperty.MP_OPACITY_MASK)

    glove_col = lerp(mat, vector(mat, "GloveColor", (0.022, 0.022, 0.024), -500, -300),
                     vector(mat, "CuffColor", (0.035, 0.035, 0.038), -500, -200), cuff, -300, -250)
    navy = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, -100)
    MEL.connect_material_expressions(vector(mat, "Color", (0.07, 0.085, 0.13), -500, -100, "Uniform"), "", navy, "A")
    MEL.connect_material_expressions(fab_c, "", navy, "B")
    col = lerp(mat, navy, glove_col, mask, -100, -150)
    MEL.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)

    rip_n, rip_r = detail(mat, RIPSTOP_HLSL, pre, fab_n, fab_c, -600, 1250, "Ripstop")
    glove_rough = lerp(mat, scalar(mat, "GloveRoughness", 0.82, -500, 100), scalar(mat, "CuffRoughness", 0.95, -500, 160), cuff, -300, 120)
    rough = lerp(mat, rip_r, glove_rough, mask, -100, 80)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = lerp(mat, scalar(mat, "Specular", 0.35, -500, 220, "Uniform"), scalar(mat, "GloveSpecular", 0.22, -500, 280), mask, -100, 240)
    MEL.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

    # The glove takes the body's normal map (knuckles, creases, the hand's shape), a touch stronger; flat on the sleeve.
    tex = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -800, 1000)
    tex.set_editor_property("parameter_name", "GloveNormal")
    tex.set_editor_property("texture", EAL.load_asset(BODY_NORMAL))
    tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_VIRTUAL_NORMAL)
    # The sleeves take the fabric normal (folds, weave), the glove the body's normal map.
    flat = rip_n
    strength = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, 1050)
    MEL.connect_material_expressions(mask, "", strength, "A")
    MEL.connect_material_expressions(scalar(mat, "GloveNormalStrength", 1.0, -800, 1150), "", strength, "B")
    nrm = lerp(mat, flat, tex, strength, -300, 950)
    MEL.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
    sleeve = MEL.create_material_expression(mat, unreal.MaterialExpressionOneMinus, -700, 1700)
    MEL.connect_material_expressions(mask, "", sleeve, "")
    RANGE_DEFS["cloth"](mat, sleeve, -900, 1700)

    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    mi_path = f"{DIR}/MI_UniformGloved_MH"
    if EAL.does_asset_exist(mi_path):
        mi = EAL.load_asset(mi_path)
    else:
        mi = tools.create_asset("MI_UniformGloved_MH", DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, mat)
    # Deeper sleeve folds (2026-12-09, Jack's notes: the sleeves looked smooth).
    MEL.set_material_instance_scalar_parameter_value(mi, "Wrinkle", 4.2)
    # The shirt in the trousers' navy: at 0.07-0.13 the belly came out paler than the asphalt under a lot lamp (2026-12-12).
    MEL.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(0.022, 0.026, 0.038, 1.0))
    MEL.set_material_instance_vector_parameter_value(mi, "FuzzColor", unreal.LinearColor(0.02, 0.023, 0.032, 1.0))
    EAL.save_loaded_asset(mi)
    unreal.log(f"GLOVE: built {path} and {mi_path}")


build_hands()
build()
