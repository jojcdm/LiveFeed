# LIVE FEED - materials for the indoor shooting range, the paper target, bullet holes, gun smoke, the duty uniform,
# the laser-module dot, the duty pistol's materials (M_DutyPistol, M_LF9) and a test mask, plus DA_GunSmoke.
# Safe to re-run.
# Run: UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=Scripts/create_range_assets.py
import unreal

RANGE = "/Game/LiveFeed/Range"
WEAPON = "/Game/LiveFeed/Weapon"

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def folder(path):
    if not EAL.does_directory_exist(path):
        EAL.make_directory(path)


def new_material(path_dir, name):
    path = f"{path_dir}/{name}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, path_dir, unreal.Material, unreal.MaterialFactoryNew())
    return mat


def custom(mat, code, inputs, out_type, x=-300, y=0, desc=""):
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


def scalar(mat, name, default, x, y, group="Range"):
    p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    p.set_editor_property("parameter_name", name)
    p.set_editor_property("default_value", default)
    p.set_editor_property("group", group)
    return p


def vector(mat, name, rgb, x, y, group="Range"):
    p = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
    p.set_editor_property("parameter_name", name)
    p.set_editor_property("default_value", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    p.set_editor_property("group", group)
    return p


def finish(mat, path):
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    unreal.log(f"RANGEASSETS: built {path}")


# ---------------------------------------------------------------------------------------------------------------
# Surfaces: one master with world-space value noise (no textures needed) and optional block seams.

SURFACE_HLSL = r"""
float3 q = WP / max(Scale, 1.0);
float total = 0.0;
float amp = 0.5;
for (int o = 0; o < 4; o++)
{
    float3 i0 = floor(q);
    float3 f = frac(q);
    f = f * f * (3.0 - 2.0 * f);
    float3 k = float3(127.1, 311.7, 74.7);
    float h000 = frac(sin(dot(i0, k)) * 43758.5453);
    float h100 = frac(sin(dot(i0 + float3(1,0,0), k)) * 43758.5453);
    float h010 = frac(sin(dot(i0 + float3(0,1,0), k)) * 43758.5453);
    float h110 = frac(sin(dot(i0 + float3(1,1,0), k)) * 43758.5453);
    float h001 = frac(sin(dot(i0 + float3(0,0,1), k)) * 43758.5453);
    float h101 = frac(sin(dot(i0 + float3(1,0,1), k)) * 43758.5453);
    float h011 = frac(sin(dot(i0 + float3(0,1,1), k)) * 43758.5453);
    float h111 = frac(sin(dot(i0 + float3(1,1,1), k)) * 43758.5453);
    float a = lerp(lerp(h000, h100, f.x), lerp(h010, h110, f.x), f.y);
    float b = lerp(lerp(h001, h101, f.x), lerp(h011, h111, f.x), f.y);
    total += amp * lerp(a, b, f.z);
    q *= 2.07;
    amp *= 0.5;
}
float g = 1.0 + Amount * (total - 0.47) * 2.0;
float3 col = Color * g;
if (Blocks > 0.5)
{
    // Painted concrete block: 20 cm courses, 40 cm blocks, running bond.
    float row = WP.z / 20.0;
    float rowi = floor(row);
    float along = (WP.x + WP.y) / 40.0 + 0.5 * fmod(abs(rowi), 2.0);
    float seam = min(min(frac(row), 1.0 - frac(row)) * 20.0, min(frac(along), 1.0 - frac(along)) * 40.0);
    col *= lerp(0.72, 1.0, saturate(seam / 0.6));
}
return col;
"""


def build_surface_master():
    path = f"{RANGE}/M_RangeSurface"
    mat = new_material(RANGE, "M_RangeSurface")
    mat.set_editor_property("used_with_instanced_static_meshes", True)   # the targets' staples (MI_Range_Steel)
    c = custom(mat, SURFACE_HLSL, ["WP", "Color", "Scale", "Amount", "Blocks"], unreal.CustomMaterialOutputType.CMOT_FLOAT3, desc="RangeSurface")
    wp = MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -700, -200)
    MEL.connect_material_expressions(wp, "", c, "WP")
    MEL.connect_material_expressions(vector(mat, "Color", (0.5, 0.5, 0.5), -700, -100), "", c, "Color")
    MEL.connect_material_expressions(scalar(mat, "NoiseScale", 20.0, -700, 0), "", c, "Scale")
    MEL.connect_material_expressions(scalar(mat, "NoiseAmount", 0.15, -700, 80), "", c, "Amount")
    MEL.connect_material_expressions(scalar(mat, "Blocks", 0.0, -700, 160), "", c, "Blocks")
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.8, -300, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(scalar(mat, "Metallic", 0.0, -300, 280), "", unreal.MaterialProperty.MP_METALLIC)
    finish(mat, path)
    return mat


SURFACES = {
    # name: (colour, roughness, metallic, noise scale cm, noise amount, blocks)
    "MI_Range_Concrete": ((0.34, 0.33, 0.31), 0.85, 0.0, 18.0, 0.22, 0.0),   # sealed concrete floor
    "MI_Range_Wall":     ((0.55, 0.54, 0.50), 0.8, 0.0, 30.0, 0.06, 1.0),    # painted block walls
    "MI_Range_Baffle":   ((0.12, 0.12, 0.13), 0.9, 0.0, 12.0, 0.12, 0.0),    # rubber-faced lane baffles
    "MI_Range_Steel":    ((0.32, 0.32, 0.33), 0.45, 1.0, 40.0, 0.18, 0.0),   # steel deflector plate
    "MI_Range_Berm":     ((0.06, 0.06, 0.06), 0.95, 0.0, 4.0, 0.35, 0.0),    # rubber granulate trap
    "MI_Range_Ceiling":  ((0.62, 0.62, 0.60), 0.9, 0.0, 6.0, 0.08, 0.0),     # acoustic ceiling
    "MI_Range_Wood":     ((0.42, 0.30, 0.18), 0.75, 0.0, 6.0, 0.25, 0.0),    # target stands
    "MI_Range_Cardboard": ((0.48, 0.38, 0.26), 0.9, 0.0, 3.0, 0.12, 0.0),    # target backer
    "MI_Range_Bench":    ((0.20, 0.22, 0.24), 0.6, 0.0, 15.0, 0.1, 0.0),     # firing-line shelf
    "MI_Range_Paint":    ((0.75, 0.62, 0.10), 0.6, 0.0, 30.0, 0.05, 0.0),    # yellow floor lines
    "MI_Range_BoltRust": ((0.10, 0.06, 0.035), 0.86, 0.3, 0.4, 0.45, 0.0),       # rusted bolt heads and washers
}


# Shelf brackets (2026-12-09, Jack: "ultra real"): black powder-coated steel, chipped through to bright steel along the
# plate edges and the gusset's sloping edge, with a few knocks on the faces. The chips are worked out from the
# bracket's own frame (lf_bevel.bracket_mesh: legs 6 cm wide, 25 cm out, 20 cm down, gusset 13 cm), so every bracket
# wears at its edges whatever way it is turned; the chip pattern itself comes from world-space noise, so no two match.
BRACKET_HLSL = r"""
float3 p = LP;
float dLeg = min(3.0 - abs(p.x), min(25.0 - p.y, p.z + 20.0));   // legs: the sides and the two ends
float dGus = (13.3 - p.y + p.z) * 0.7071;                       // gusset: distance to its sloping edge
float d = (abs(p.x) < 0.2 && p.y > 0.25 && p.z < -0.25) ? dGus : dLeg;
float n = 0.0;
float amp = 0.5;
float3 q = WP * 1.7;
for (int o = 0; o < 3; o++)
{
    float3 i0 = floor(q); float3 f = frac(q); f = f * f * (3.0 - 2.0 * f);
    float3 k = float3(127.1, 311.7, 74.7);
    float a = lerp(lerp(frac(sin(dot(i0, k)) * 43758.5), frac(sin(dot(i0 + float3(1,0,0), k)) * 43758.5), f.x),
                   lerp(frac(sin(dot(i0 + float3(0,1,0), k)) * 43758.5), frac(sin(dot(i0 + float3(1,1,0), k)) * 43758.5), f.x), f.y);
    float b = lerp(lerp(frac(sin(dot(i0 + float3(0,0,1), k)) * 43758.5), frac(sin(dot(i0 + float3(1,0,1), k)) * 43758.5), f.x),
                   lerp(frac(sin(dot(i0 + float3(0,1,1), k)) * 43758.5), frac(sin(dot(i0 + float3(1,1,1), k)) * 43758.5), f.x), f.y);
    n += amp * lerp(a, b, f.z); q *= 2.3; amp *= 0.5;
}
n /= 0.875;
float edge = saturate(1.0 - d / Reach);
// Hard-edged chips: wide along the edges, the odd knock on the faces.
float chip = saturate((n - (1.0 - 0.75 * edge * edge) ) * 14.0);
chip = max(chip, saturate((n - 0.86) * 14.0) * Knocks);
return chip;
"""


def build_bracket_paint():
    path = f"{RANGE}/M_BracketPaint"
    mat = new_material(RANGE, "M_BracketPaint")
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    c = custom(mat, BRACKET_HLSL, ["LP", "WP", "Reach", "Knocks"], unreal.CustomMaterialOutputType.CMOT_FLOAT1, desc="BracketChips")
    wp = MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1100, -100)
    MEL.connect_material_expressions(wp, "", c, "WP")
    # The bracket's own frame: world position taken back into local space (LocalPosition read wrong here).
    tp = MEL.create_material_expression(mat, unreal.MaterialExpressionTransformPosition, -900, -200)
    tp.set_editor_property("transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    tp.set_editor_property("transform_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    MEL.connect_material_expressions(wp, "", tp, "")
    MEL.connect_material_expressions(tp, "", c, "LP")
    MEL.connect_material_expressions(scalar(mat, "ChipReachCm", 0.9, -900, 0), "", c, "Reach")
    MEL.connect_material_expressions(scalar(mat, "FaceKnocks", 1.0, -900, 80), "", c, "Knocks")

    def lerp3(a, b, x, y):
        l = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, x, y)
        MEL.connect_material_expressions(a, "", l, "A")
        MEL.connect_material_expressions(b, "", l, "B")
        MEL.connect_material_expressions(c, "", l, "Alpha")
        return l
    MEL.connect_material_property(lerp3(vector(mat, "PaintColor", (0.035, 0.037, 0.04), -500, -300),
                                        vector(mat, "SteelColor", (0.56, 0.56, 0.58), -500, -200), -200, -250),
                                  "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(lerp3(scalar(mat, "PaintRoughness", 0.55, -500, -50),
                                        scalar(mat, "SteelRoughness", 0.32, -500, 30), -200, 0),
                                  "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(lerp3(scalar(mat, "PaintMetallic", 0.0, -500, 120),
                                        scalar(mat, "SteelMetallic", 1.0, -500, 200), -200, 150),
                                  "", unreal.MaterialProperty.MP_METALLIC)
    finish(mat, path)
    mi_path = f"{RANGE}/MI_Range_BracketSteel"
    mi = EAL.load_asset(mi_path) if EAL.does_asset_exist(mi_path) else tools.create_asset(
        "MI_Range_BracketSteel", RANGE, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", mat)
    MEL.update_material_instance(mi)
    EAL.save_asset(mi_path, only_if_is_dirty=False)
    unreal.log(f"RANGEASSETS: built {mi_path} on {mi.get_editor_property('parent').get_name()}")


def build_surface_instances(master):
    for name, (col, rough, metal, scale, amount, blocks) in SURFACES.items():
        path = f"{RANGE}/{name}"
        if EAL.does_asset_exist(path):
            mi = EAL.load_asset(path)
        else:
            mi = tools.create_asset(name, RANGE, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        MEL.set_material_instance_parent(mi, master)
        MEL.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(col[0], col[1], col[2], 1.0))
        MEL.set_material_instance_scalar_parameter_value(mi, "Roughness", rough)
        MEL.set_material_instance_scalar_parameter_value(mi, "Metallic", metal)
        MEL.set_material_instance_scalar_parameter_value(mi, "NoiseScale", scale)
        MEL.set_material_instance_scalar_parameter_value(mi, "NoiseAmount", amount)
        MEL.set_material_instance_scalar_parameter_value(mi, "Blocks", blocks)
        EAL.save_loaded_asset(mi)
        unreal.log(f"RANGEASSETS: built {path}")


def build_fixture():
    # Overhead strip light diffuser. "Emissive" is driven by ALFRangeManager (0 in night mode).
    path = f"{RANGE}/M_RangeFixture"
    mat = new_material(RANGE, "M_RangeFixture")
    col = vector(mat, "Color", (1.0, 0.96, 0.9), -600, 0)
    em = scalar(mat, "Emissive", 40.0, -600, 120)
    mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, 60)
    MEL.connect_material_expressions(col, "", mul, "A")
    MEL.connect_material_expressions(em, "", mul, "B")
    MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.5, -300, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
    finish(mat, path)


# ---------------------------------------------------------------------------------------------------------------
# Paper target: generic silhouette with scoring zones, drawn from the cube's local position (no UV dependence).
# Same shapes as LFRangeTarget.cpp (cm from the paper centre, X right, Y up). Paper 58 x 88 cm.

TARGET_HLSL = r"""
float2 p = float2(L.y * 0.58, L.z * 0.88);
float3 paper = float3(0.80, 0.78, 0.72);
float3 ink = float3(0.09, 0.11, 0.15);
float3 lineCol = float3(0.62, 0.64, 0.66);
float2 hc = (p - float2(0.0, 27.0)) / float2(8.5, 11.0);
bool head = dot(hc, hc) <= 1.0;
bool neck = abs(p.x) < 5.0 && p.y > 13.0 && p.y < 18.0;
bool torso = false;
if (p.y >= -44.0 && p.y <= 15.0)
{
    float hw = lerp(19.0, 21.0, (p.y + 44.0) / 59.0);
    float ax = abs(p.x);
    if (ax <= hw)
    {
        float cx = hw - 8.0;
        torso = !(ax > cx && p.y > 7.0 && (ax - cx) * (ax - cx) + (p.y - 7.0) * (p.y - 7.0) > 64.0);
    }
}
bool sil = head || neck || torso;
float3 c = sil ? ink : paper;
float4 rings[3] = { float4(0.0, -2.0, 7.5, 11.0), float4(0.0, -4.0, 13.0, 20.0), float4(0.0, -6.0, 17.5, 30.0) };
for (int i = 0; i < 3; i++)
{
    float2 d = (p - rings[i].xy) / rings[i].zw;
    float e = length(d);
    float px = 0.28 / min(rings[i].z, rings[i].w);
    if (sil && abs(e - 1.0) < px) c = lineCol;
}
bool boxV = abs(abs(p.x) - 4.5) < 0.28 && p.y > 23.0 && p.y < 31.0;
bool boxH = (abs(p.y - 23.0) < 0.28 || abs(p.y - 31.0) < 0.28) && abs(p.x) < 4.5;
if (sil && (boxV || boxH)) c = lineCol;
// Thin printed border.
if ((abs(abs(p.x) - 27.0) < 0.15 && abs(p.y) < 42.0) || (abs(abs(p.y) - 42.0) < 0.15 && abs(p.x) < 27.0)) c = ink * 2.0;
// 2026-12-09, "make the targets better": real printed paper rather than flat colour.
// Value noise at two scales: fine paper grain (~3 mm) and the coarse unevenness of toner on a cheap print (~3 cm).
float nz[2];
float sc[2] = { 3.2, 0.33 };
for (int o = 0; o < 2; o++)
{
    float2 q = p * sc[o] + o * 17.3;
    float2 gi = floor(q);
    float2 gf = frac(q);
    gf = gf * gf * (3.0 - 2.0 * gf);
    float2 k = float2(127.1, 311.7);
    float a = frac(sin(dot(gi, k)) * 43758.5453);
    float b = frac(sin(dot(gi + float2(1, 0), k)) * 43758.5453);
    float d = frac(sin(dot(gi + float2(0, 1), k)) * 43758.5453);
    float e = frac(sin(dot(gi + float2(1, 1), k)) * 43758.5453);
    nz[o] = lerp(lerp(a, b, gf.x), lerp(d, e, gf.x), gf.y);
}
bool inked = sil && all(c == ink);
if (inked)
{
    // Toner: a little lighter and greyer where it went down thin, with the grain showing through.
    c = lerp(c, float3(0.16, 0.17, 0.20), 0.45 * nz[1] + 0.15 * nz[0]);
}
else
{
    c *= 0.955 + 0.06 * nz[0] + 0.04 * (nz[1] - 0.5);
}
// Folded for the box: a centre fold and two cross folds at the thirds. Each crease is a faint dark line with a
// lighter edge beside it (the ridge catching the light).
float folds[3] = { abs(p.x), abs(p.y - 14.67), abs(p.y + 14.67) };
for (int f = 0; f < 3; f++)
{
    float dd = folds[f];
    c *= 1.0 - 0.07 * exp(-dd * dd / 0.02) + 0.035 * exp(-(dd - 0.35) * (dd - 0.35) / 0.04);
}
// Handling: the edges a shade darker than the middle.
float edge = min(29.0 - abs(p.x), 44.0 - abs(p.y));
c *= lerp(0.93, 1.0, saturate(edge / 3.0));
return c;
"""


def build_target():
    path = f"{RANGE}/M_RangeTarget"
    mat = new_material(RANGE, "M_RangeTarget")
    c = custom(mat, TARGET_HLSL, ["L"], unreal.CustomMaterialOutputType.CMOT_FLOAT3, desc="RangeTarget")
    wp = MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -900, 0)
    tp = MEL.create_material_expression(mat, unreal.MaterialExpressionTransformPosition, -650, 0)
    tp.set_editor_property("transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    tp.set_editor_property("transform_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    MEL.connect_material_expressions(wp, "", tp, "")
    MEL.connect_material_expressions(tp, "", c, "L")
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.92, -300, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
    finish(mat, path)


def build_debris():
    # Impact debris (LFImpactDebris): an opaque lit piece per look (Color, Roughness, Metallic); sparks add Emissive
    # times their heat, which rides in per-instance custom data 0 (1 for every other piece).
    path = f"{WEAPON}/M_Debris"
    folder(WEAPON)
    mat = new_material(WEAPON, "M_Debris")
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    MEL.connect_material_property(vector(mat, "Color", (0.5, 0.5, 0.5), -500, -100, "Debris"), "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.85, -500, 0, "Debris"), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(scalar(mat, "Metallic", 0.0, -500, 80, "Debris"), "", unreal.MaterialProperty.MP_METALLIC)
    heat = MEL.create_material_expression(mat, unreal.MaterialExpressionPerInstanceCustomData, -500, 260)
    heat.set_editor_property("data_index", 0)
    heat.set_editor_property("const_default_value", 1.0)
    mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, 200)
    MEL.connect_material_expressions(vector(mat, "Emissive", (0.0, 0.0, 0.0), -500, 160, "Debris"), "", mul, "A")
    MEL.connect_material_expressions(heat, "", mul, "B")
    MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(mat, path)


HOLE_HLSL = r"""
// A torn hole (2026-12-09, Jack's list 2: no bright ring; a dark, jagged torn-paper mark). L: position in the mark's
// own space (the engine cylinder: radius 50 around Z), R: a per-instance random number so no two tears match.
float r = length(L.xy) / 50.0;
float a = atan2(L.y, L.x);
float tear = 0.72 + 0.12 * sin(a * 7.0 + R * 40.0) + 0.08 * sin(a * 13.0 + R * 91.0) + 0.06 * frac(sin(a * 31.0 + R * 17.0) * 4375.5);
return r < tear ? 1.0 : 0.0;
"""


def jagged_mark(mat):
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    c = custom(mat, HOLE_HLSL, ["L", "R"], unreal.CustomMaterialOutputType.CMOT_FLOAT1, desc="Tear")
    wp = MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -900, 200)
    tp = MEL.create_material_expression(mat, unreal.MaterialExpressionTransformPosition, -650, 200)
    tp.set_editor_property("transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    tp.set_editor_property("transform_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    MEL.connect_material_expressions(wp, "", tp, "")
    MEL.connect_material_expressions(tp, "", c, "L")
    MEL.connect_material_expressions(MEL.create_material_expression(mat, unreal.MaterialExpressionPerInstanceRandom, -650, 300), "", c, "R")
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_OPACITY_MASK)


def build_hole():
    # The hole: near-black (#0C0C0C), fully rough, with a torn, jagged edge.
    path = f"{RANGE}/M_BulletHole"
    mat = new_material(RANGE, "M_BulletHole")
    jagged_mark(mat)
    MEL.connect_material_property(vector(mat, "Color", (0.0037, 0.0037, 0.0037), -300, 0), "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.95, -300, 120), "", unreal.MaterialProperty.MP_ROUGHNESS)
    finish(mat, path)
    # The torn fibre round it. On the black silhouette it is now dark too (no pale halo); on the white paper the target
    # sets it to the bullet-wipe grey.
    path = f"{RANGE}/M_BulletHoleRing"
    mat = new_material(RANGE, "M_BulletHoleRing")
    jagged_mark(mat)
    MEL.connect_material_property(vector(mat, "Color", (0.02, 0.019, 0.017), -300, 0), "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.95, -300, 120), "", unreal.MaterialProperty.MP_ROUGHNESS)
    finish(mat, path)


# ---------------------------------------------------------------------------------------------------------------
# Gun smoke: lit translucent card. Each card's opacity rides in its instance Z scale (a flat card has no use for it):
# opacity = |instance Z axis| / 100. The noise drifts with the card's position. Soft fade against geometry.

SMOKE_HLSL = r"""
// Soft, fluid smoke card (2026-12-08 rework: "more fluid, less patterned, higher quality"). Smooth 3D value noise
// with quintic fade and rotated octaves (no grid-aligned blocks), domain-warped by itself so the density curls like
// stirred smoke, and evolving over time (T) so a puff's texture flows while it lives. Sampled in 3D at the card's
// world position (P), so every puff, and every moment of a puff, shows different smoke. Gaussian falloff pushed
// around by the warp: no card reads as a disc, and the card's square edge is never reached. Faded out where the
// card is very close to the lens (D), where a flat card would show.
struct FLFSmokeNoise
{
    float H(float3 p)
    {
        p = frac(p * 0.3183099 + 0.1);
        p *= 17.0;
        return frac(p.x * p.y * p.z * (p.x + p.y + p.z));
    }
    float N(float3 x)
    {
        float3 i = floor(x);
        float3 f = frac(x);
        f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
        return lerp(lerp(lerp(H(i), H(i + float3(1, 0, 0)), f.x), lerp(H(i + float3(0, 1, 0)), H(i + float3(1, 1, 0)), f.x), f.y),
                    lerp(lerp(H(i + float3(0, 0, 1)), H(i + float3(1, 0, 1)), f.x), lerp(H(i + float3(0, 1, 1)), H(i + float3(1, 1, 1)), f.x), f.y), f.z);
    }
    float Fbm(float3 x)
    {
        const float3x3 m = float3x3(0.00, 0.80, 0.60, -0.80, 0.36, -0.48, -0.60, -0.48, 0.64);
        float s = 0.0;
        float a = 0.5;
        for (int o = 0; o < 5; o++)
        {
            s += a * N(x);
            x = mul(m, x) * 2.03 + 1.7;
            a *= 0.5;
        }
        return s / 0.97;
    }
};
FLFSmokeNoise sn;
float2 c = UV - 0.5;
float t = T * 0.22;
float3 q = float3(c * 2.4, 0.0) + P * 0.045 + float3(0.0, 0.0, t);
float2 w = float2(sn.Fbm(q + float3(1.7, 9.2, 0.5 * t)), sn.Fbm(q + float3(8.3, 2.8, -0.4 * t))) - 0.5;
float d = sn.Fbm(q + float3(w * 1.8, 0.0));
float2 cw = c + w * 0.2;
float r2 = dot(cw, cw) * 4.0;                       // 0 at the centre, ~1 at the card's edge
float body = exp(-r2 * 3.0) * saturate(1.0 - r2);   // gaussian, reaching 0 before the edge
float dens = body * saturate(0.15 + 1.7 * (d - 0.32));
if (Torn > 0.5)
{
    // Impact powder: torn, with holes and hard-edged clumps, not a soft ball.
    float fine = sn.Fbm(q * 2.7 + float3(w * 3.0, 4.0));
    dens = saturate(body * 1.5) * smoothstep(0.40, 0.62, d * 0.62 + fine * 0.42);
}
// The weapon light (hot spot and spill): the renderer keeps it off translucent cards, because smoke touching the light's head
// burnt to a white ball; here it counts from 80 cm out at the closest.
Lit = 0.0;
if (BeamPos.w > 0.0)
{
    float3 bd = WP - BeamPos.xyz;
    float b2 = max(dot(bd, bd), 6400.0), bc = dot(normalize(bd), normalize(BeamDir.xyz));
    float hot = BeamPos.w * pow(smoothstep(BeamDir.w, 1.0, bc), 2.0) + BeamSpill.x * smoothstep(BeamSpill.y, 1.0, bc);
    Lit = hot * 1e4 / b2 / 3.14159 * BeamGain * lerp(0.75, 1.25, d);
}
float alpha = saturate(length(Z) / 100.0);
float nearFade = saturate((D - 12.0) / 25.0);
if (Thread > 0.5)
{
    // Barrel thread (2026-12-08): a card stretched along one segment of the strand (local X along, Y across, the plane
    // spans -50..50). Smooth gaussian profile across, soft ends so neighbouring cards blend into one continuous line,
    // and a slow density variation along it.
    float along = L.x / 50.0;
    float across = L.y / 50.0;
    float prof = exp(-across * across * 5.0) * saturate(1.0 - across * across);
    float ends = saturate((1.0 - abs(along)) * 2.5);
    // Texture along the strand from each pixel's own world position (WP), so it flows continuously from card to card
    // (2026-12-08: it was sampled at the card's centre, one flat value per card, which stepped along the line).
    float tex = 0.65 + 0.7 * sn.N(WP * 0.35 + float3(0.0, 0.0, t * 2.0));
    return alpha * prof * ends * tex * nearFade;
}
return alpha * dens * nearFade;
"""


def build_smoke():
    path = f"{WEAPON}/M_GunSmoke"
    mat = new_material(WEAPON, "M_GunSmoke")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    # Two-sided foliage: the smoke also glows when lit from behind (a lamp or the weapon light beyond it), the way
    # real smoke forward-scatters light; lit from the front it shades as before. Its colour comes from the lights.
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    # Responsive AA (2026-12-08): the cards move and fade every frame but write no velocity, so TSR used to blend them
    # with stale history (smeared, crawling edges); this makes it trust the current frame where the smoke is.
    mat.set_editor_property("enable_responsive_aa", True)
    c = custom(mat, SMOKE_HLSL, ["UV", "P", "Z", "T", "D", "Thread", "L", "WP", "Torn", "BeamGain", "BeamPos", "BeamDir", "BeamSpill"],
               unreal.CustomMaterialOutputType.CMOT_FLOAT1, desc="SmokeDensity")
    lit = unreal.CustomOutput()
    lit.set_editor_property("output_name", "Lit")
    lit.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    c.set_editor_property("additional_outputs", [lit])
    MEL.connect_material_expressions(scalar(mat, "Torn", 0.0, -1400, 0, "Smoke"), "", c, "Torn")
    MEL.connect_material_expressions(scalar(mat, "BeamGain", 0.0, -1400, 80, "Smoke"), "", c, "BeamGain")
    for k, n in enumerate(("BeamPos", "BeamDir", "BeamSpill")):
        v = vector(mat, n, (0, 0, 0, 0), -1700, 160 + k * 140, "Smoke")
        a = MEL.create_material_expression(mat, unreal.MaterialExpressionAppendVector, -1400, 160 + k * 140)
        MEL.connect_material_expressions(v, "", a, "A")
        MEL.connect_material_expressions(v, "A", a, "B")
        if not MEL.connect_material_expressions(a, "", c, n):
            raise RuntimeError("M_GunSmoke: no link for " + n)
    wp = MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1100, 560)
    MEL.connect_material_expressions(wp, "", c, "WP")
    MEL.connect_material_expressions(scalar(mat, "Thread", 0.0, -1100, 400, "Smoke"), "", c, "Thread")
    lp = MEL.create_material_expression(mat, unreal.MaterialExpressionLocalPosition, -1100, 480)
    MEL.connect_material_expressions(lp, "", c, "L")
    uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -800, -100)
    MEL.connect_material_expressions(uv, "", c, "UV")
    origin = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -1100, 0)
    origin.set_editor_property("constant", unreal.LinearColor(0.0, 0.0, 0.0, 0.0))
    pos = MEL.create_material_expression(mat, unreal.MaterialExpressionTransformPosition, -800, 0)
    pos.set_editor_property("transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_INSTANCE)
    pos.set_editor_property("transform_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    MEL.connect_material_expressions(origin, "", pos, "")
    MEL.connect_material_expressions(pos, "", c, "P")
    up = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -1100, 120)
    up.set_editor_property("constant", unreal.LinearColor(0.0, 0.0, 1.0, 0.0))
    zax = MEL.create_material_expression(mat, unreal.MaterialExpressionTransform, -800, 120)
    zax.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE)
    zax.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    MEL.connect_material_expressions(up, "", zax, "")
    MEL.connect_material_expressions(zax, "", c, "Z")
    tm = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -800, 240)
    MEL.connect_material_expressions(tm, "", c, "T")
    pd = MEL.create_material_expression(mat, unreal.MaterialExpressionPixelDepth, -800, 320)
    MEL.connect_material_expressions(pd, "", c, "D")
    fade = MEL.create_material_expression(mat, unreal.MaterialExpressionDepthFade, 50, 60)
    MEL.connect_material_expressions(c, "", fade, "Opacity")
    MEL.connect_material_expressions(scalar(mat, "SoftFade", 25.0, -150, 200, "Smoke"), "", fade, "FadeDistance")
    MEL.connect_material_property(fade, "", unreal.MaterialProperty.MP_OPACITY)
    col = vector(mat, "SmokeColor", (0.72, 0.72, 0.70), -150, -150, "Smoke")
    MEL.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    glow = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, 50, -340)
    MEL.connect_material_expressions(col, "", glow, "A")
    if not MEL.connect_material_expressions(c, "Lit", glow, "B"):
        raise RuntimeError("M_GunSmoke: no Lit output")
    MEL.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    sss = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, 50, -220)
    MEL.connect_material_expressions(col, "", sss, "A")
    MEL.connect_material_expressions(scalar(mat, "BackLight", 0.9, -150, -260, "Smoke"), "", sss, "B")
    MEL.connect_material_property(sss, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    zero = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -150, 300)
    zero.set_editor_property("r", 0.0)
    MEL.connect_material_property(zero, "", unreal.MaterialProperty.MP_SPECULAR)
    one = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -150, 360)
    one.set_editor_property("r", 1.0)
    MEL.connect_material_property(one, "", unreal.MaterialProperty.MP_ROUGHNESS)
    finish(mat, path)

UNIFORM_HLSL = r"""
// Bare hands below the cuffs. The cuff is a plane across the forearm (reference pose of the mannequin, both arms
// mirrored onto the right one): CuffX is the cuff's distance along the forearm from the wrist bone, in cm
// (negative = towards the elbow). The thumb root sits ~2 cm past the wrist, so it is always skin.
float3 Pm = float3(-abs(P.x), P.y, P.z);
float3 Dir = normalize(float3(-12.76, 17.61, -16.42));   // lowerarm_r -> hand_r
float s = dot(Pm - float3(-47.77, 15.70, 104.47), Dir);  // hand_r
return smoothstep(CuffX - 0.4, CuffX + 0.4, s);
"""


# Uniform fabric, from the pre-skinned position P (cm; sticks to the cloth as it moves): soft folds and creases
# (2-4 cm), heathered yarn colour (2-7 mm) and a fine weave in the normal. Out: xyz = tangent-space normal (the noise is
# isotropic, so its orientation in the tangent plane doesn't matter), w = colour multiplier.
FABRIC_HLSL = r"""
struct LFFab
{
    float h(float3 c) { return frac(sin(dot(c, float3(127.1, 311.7, 74.7))) * 43758.5453); }
    float vn(float3 p)
    {
        float3 i = floor(p);
        float3 f = frac(p);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(lerp(h(i), h(i + float3(1, 0, 0)), f.x), lerp(h(i + float3(0, 1, 0)), h(i + float3(1, 1, 0)), f.x), f.y),
                    lerp(lerp(h(i + float3(0, 0, 1)), h(i + float3(1, 0, 1)), f.x), lerp(h(i + float3(0, 1, 1)), h(i + float3(1, 1, 1)), f.x), f.y), f.z);
    }
    float folds(float3 p) { return vn(p * 0.2) * 0.6 + vn(p * 0.45 + 31.0) * 0.4; }
};
LFFab F;
const float e = 0.15;
float f0 = F.folds(P);
float3 g = (float3(F.folds(P + float3(e, 0, 0)), F.folds(P + float3(0, e, 0)), F.folds(P + float3(0, 0, e))) - f0) / e;
float3 n = float3(-g.x * Wrinkle, -g.y * Wrinkle, 1.0);
n.xy += (float2(F.vn(P * 9.0 + 5.0), F.vn(P * 9.0 + 41.0)) - 0.5) * Weave;
float heather = F.vn(P * 3.1) * 0.6 + F.vn(P * 7.3 + 11.0) * 0.4;
float col = 1.0 + (heather - 0.5) * Heather + (f0 - 0.5) * 0.10;
return float4(normalize(n), col);
"""


def fabric(mat, p_node, x, y, group="Uniform"):
    """The FABRIC_HLSL node, fed by p_node (an interpolated pre-skinned position). Returns (normal, colour multiplier)."""
    c = custom(mat, FABRIC_HLSL, ["P", "Wrinkle", "Weave", "Heather"], unreal.CustomMaterialOutputType.CMOT_FLOAT4, x, y, "Fabric")
    MEL.connect_material_expressions(p_node, "", c, "P")
    MEL.connect_material_expressions(scalar(mat, "Wrinkle", 0.95, x - 300, y + 60, group), "", c, "Wrinkle")
    MEL.connect_material_expressions(scalar(mat, "Weave", 0.22, x - 300, y + 120, group), "", c, "Weave")
    MEL.connect_material_expressions(scalar(mat, "Heather", 0.09, x - 300, y + 180, group), "", c, "Heather")
    nrm = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x + 250, y)
    for k, v in (("r", True), ("g", True), ("b", True), ("a", False)):
        nrm.set_editor_property(k, v)
    MEL.connect_material_expressions(c, "", nrm, "")
    mul = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x + 250, y + 100)
    for k, v in (("r", False), ("g", False), ("b", False), ("a", True)):
        mul.set_editor_property(k, v)
    MEL.connect_material_expressions(c, "", mul, "")
    return nrm, mul


def cloth(mat, amount_node, x, y, group="Uniform"):
    """Cloth shading: a soft sheen at grazing angles (the fuzz of the fabric), the fuzz colour scaled by amount_node
    (None = everywhere). The "Cloth" amount input isn't reachable from Python, so it stays at its default (full)."""
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLOTH)
    fuzz = vector(mat, "FuzzColor", (0.02, 0.023, 0.032), x, y, group)
    if amount_node is not None:
        m = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, x + 200, y)
        MEL.connect_material_expressions(fuzz, "", m, "A")
        MEL.connect_material_expressions(amount_node, "", m, "B")
        fuzz = m
    MEL.connect_material_property(fuzz, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)


def build_uniform():
    # Duty uniform for the officer's body (arms in shot): dark navy fabric (albedo ~0.1, so it still shows shading
    # under the range lights instead of reading pure black), with bare hands below the cuffs. Skeletal meshes only.
    folder("/Game/LiveFeed/Bodycam")
    path = "/Game/LiveFeed/Bodycam/M_Uniform"
    mat = new_material("/Game/LiveFeed/Bodycam", "M_Uniform")
    mat.set_editor_property("used_with_skeletal_mesh", True)
    mask = custom(mat, UNIFORM_HLSL, ["P", "CuffX"], unreal.CustomMaterialOutputType.CMOT_FLOAT1, -500, 300, "HandMask")
    pre = MEL.create_material_expression(mat, unreal.MaterialExpressionPreSkinnedPosition, -800, 300)
    MEL.connect_material_expressions(pre, "", mask, "P")
    pre_px = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexInterpolator, -650, 700)
    MEL.connect_material_expressions(pre, "", pre_px, "")
    fab_n, fab_c = fabric(mat, pre_px, -500, 700)
    MEL.connect_material_expressions(scalar(mat, "CuffX", -0.8, -800, 400, "Uniform"), "", mask, "CuffX")
    # Pre-skinned position exists only in the vertex shader: compute the mask there and interpolate it.
    vi = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexInterpolator, -350, 300)
    MEL.connect_material_expressions(mask, "", vi, "")
    mask = vi
    col = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -200, 0)
    navy = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, -100)
    MEL.connect_material_expressions(vector(mat, "Color", (0.022, 0.026, 0.038), -500, -100, "Uniform"), "", navy, "A")
    MEL.connect_material_expressions(fab_c, "", navy, "B")
    MEL.connect_material_expressions(navy, "", col, "A")
    MEL.connect_material_expressions(vector(mat, "SkinColor", (0.42, 0.27, 0.19), -500, 50, "Uniform"), "", col, "B")
    MEL.connect_material_expressions(mask, "", col, "Alpha")
    MEL.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -200, 200)
    MEL.connect_material_expressions(scalar(mat, "Roughness", 0.92, -500, 180, "Uniform"), "", rough, "A")
    MEL.connect_material_expressions(scalar(mat, "SkinRoughness", 0.6, -500, 240, "Uniform"), "", rough, "B")
    MEL.connect_material_expressions(mask, "", rough, "Alpha")
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    # Fabric normal on the uniform only (flat on the hands), and the cloth sheen.
    flat = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -200, 500)
    flat.set_editor_property("constant", unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
    nrm = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, 0, 600)
    MEL.connect_material_expressions(fab_n, "", nrm, "A")
    MEL.connect_material_expressions(flat, "", nrm, "B")
    MEL.connect_material_expressions(mask, "", nrm, "Alpha")
    MEL.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
    not_hand = MEL.create_material_expression(mat, unreal.MaterialExpressionOneMinus, -200, 900)
    MEL.connect_material_expressions(mask, "", not_hand, "")
    cloth(mat, not_hand, -500, 900)
    finish(mat, path)
    mi_path = "/Game/LiveFeed/Bodycam/MI_Uniform_Navy"
    if EAL.does_asset_exist(mi_path):
        mi = EAL.load_asset(mi_path)
    else:
        mi = tools.create_asset("MI_Uniform_Navy", "/Game/LiveFeed/Bodycam", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, mat)
    EAL.save_loaded_asset(mi)


def build_laser_dot():
    # Green duty-pistol laser module dot (520 nm): unlit and bright enough to bloom.
    path = f"{WEAPON}/M_LaserDot"
    mat = new_material(WEAPON, "M_LaserDot")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, 0)
    MEL.connect_material_expressions(vector(mat, "Color", (0.12, 1.0, 0.18), -600, 0, "Laser"), "", mul, "A")
    MEL.connect_material_expressions(scalar(mat, "Intensity", 60.0, -600, 120, "Laser"), "", mul, "B")
    MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(mat, path)


# ---------------------------------------------------------------------------------------------------------------
# Duty pistol: real materials on the template pistol mesh (its own normal, AO/roughness and mask textures).
# Masks.b marks the upper parts (slide, front) -> dark nitride steel; the rest is the black polymer frame.
# Edges (from the baked bevels in the normal map) and the muzzle crown wear to bare steel; the grip is stippled.
# P = pre-skinned position in the mesh's own cm (Y = barrel, Z = up; the mesh spans Y -5..19, Z -6..12.4).

PISTOL_COMMON = r"""
float slide = saturate(M.b * 1.5);
float text = M.r;
float edge = smoothstep(0.28, 0.6, length(Nm.xy));
float3 q = P * 0.9;
float n1 = frac(sin(dot(floor(q * 3.0), float3(12.9898, 78.233, 37.719))) * 43758.5453);
float n2 = frac(sin(dot(floor(q * 0.7), float3(39.346, 11.135, 83.155))) * 24634.6345);
float muzzle = smoothstep(18.3, 19.0, P.y) * smoothstep(0.15, 0.45, length(Nm.xy) + 0.2);
float wear = saturate(slide * edge * (0.55 + 0.6 * n1) * WearAmount + muzzle * WearAmount);
wear = smoothstep(0.35, 0.65, wear);
float sights = slide * step(SightZ, P.z);
float grip = (1.0 - slide) * smoothstep(5.0, 4.0, P.z) * smoothstep(3.5, 2.5, P.y);
float smudge = (A.g - 0.5) * 0.25 + (n2 - 0.5) * 0.12;
"""

PISTOL_BASE_HLSL = PISTOL_COMMON + r"""
float3 polymer = FrameColor.rgb;
float3 nitride = SlideColor.rgb;
float3 steel = float3(0.56, 0.57, 0.58);
float3 c = lerp(polymer, nitride, slide);
c = lerp(c, float3(0.22, 0.22, 0.23), text * slide);      // engraved markings read lighter
c = lerp(c, steel, wear);
c = lerp(c, float3(0.025, 0.025, 0.025), sights);
c *= lerp(1.0, A.r, 0.6);                                  // baked AO
float r = lerp(FrameRough, SlideRough, slide) + smudge;
r = lerp(r, 0.85, grip * 0.6);
r = lerp(r, 0.25, wear);
r = lerp(r, 0.7, sights);
return float4(c, saturate(r));
"""

PISTOL_METAL_HLSL = PISTOL_COMMON + r"""
return saturate(slide * (1.0 - sights) + wear);
"""

PISTOL_NORMAL_HLSL = PISTOL_COMMON + r"""
float3 g = P * 8.0;                                         // ~1.2 mm stipple cells
float3 cell = floor(g);
float hx = frac(sin(dot(cell, float3(127.1, 311.7, 74.7))) * 43758.5453) - 0.5;
float hy = frac(sin(dot(cell, float3(269.5, 183.3, 246.1))) * 43758.5453) - 0.5;
float3 n = Nm;
n.xy += float2(hx, hy) * Stipple * grip;
return normalize(n);
"""


def build_duty_pistol():
    path = f"{WEAPON}/M_DutyPistol"
    mat = new_material(WEAPON, "M_DutyPistol")
    mat.set_editor_property("used_with_skeletal_mesh", True)
    tex = "/Game/Weapons/Pistol/Textures/"

    def sample(name, x, y, normal=False):
        t = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, x, y)
        t.set_editor_property("texture", EAL.load_asset(tex + name))
        if normal:
            t.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        return t

    masks = sample("T_Pistol_Masks", -1200, -200)
    aorm = sample("T_Pistol_AORM", -1200, 50)
    nrm = sample("T_Pistol_N", -1200, 300, True)
    pre = MEL.create_material_expression(mat, unreal.MaterialExpressionPreSkinnedPosition, -1400, 550)
    vi = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexInterpolator, -1200, 550)
    MEL.connect_material_expressions(pre, "", vi, "")
    params = [("WearAmount", 1.0), ("SightZ", 12.0), ("FrameRough", 0.65), ("SlideRough", 0.45), ("Stipple", 0.35)]
    vparams = [("FrameColor", (0.022, 0.022, 0.024)), ("SlideColor", (0.09, 0.09, 0.1))]
    names = ["M", "A", "Nm", "P"] + [n for n, _ in params] + [n for n, _ in vparams]

    def node(code, out_type, y, desc):
        c = custom(mat, code, names, out_type, -600, y, desc)
        MEL.connect_material_expressions(masks, "RGB", c, "M")
        MEL.connect_material_expressions(aorm, "RGB", c, "A")
        MEL.connect_material_expressions(nrm, "RGB", c, "Nm")
        MEL.connect_material_expressions(vi, "", c, "P")
        for i, (n, v) in enumerate(params):
            MEL.connect_material_expressions(scalar(mat, n, v, -900, 800 + 60 * i, "Pistol"), "", c, n)
        for i, (n, v) in enumerate(vparams):
            MEL.connect_material_expressions(vector(mat, n, v, -900, 1150 + 120 * i, "Pistol"), "", c, n)
        return c

    base = node(PISTOL_BASE_HLSL, unreal.CustomMaterialOutputType.CMOT_FLOAT4, -200, "Pistol surface")
    metal = node(PISTOL_METAL_HLSL, unreal.CustomMaterialOutputType.CMOT_FLOAT1, 100, "Pistol metal")
    normal = node(PISTOL_NORMAL_HLSL, unreal.CustomMaterialOutputType.CMOT_FLOAT3, 350, "Pistol normal")
    rgb = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -300, -250)
    for k, v in (("r", True), ("g", True), ("b", True), ("a", False)):
        rgb.set_editor_property(k, v)
    MEL.connect_material_expressions(base, "", rgb, "")
    a = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -300, -100)
    for k, v in (("r", False), ("g", False), ("b", False), ("a", True)):
        a.set_editor_property(k, v)
    MEL.connect_material_expressions(base, "", a, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(a, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    MEL.connect_material_property(normal, "", unreal.MaterialProperty.MP_NORMAL)
    finish(mat, path)


def build_smoke_settings():
    path = f"{WEAPON}/DA_GunSmoke"
    if not EAL.does_asset_exist(path):
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.LFGunSmokeSettings)
        tools.create_asset("DA_GunSmoke", WEAPON, unreal.LFGunSmokeSettings, factory)
        unreal.log(f"RANGEASSETS: built {path}")
    EAL.save_asset(path)


# ---------------------------------------------------------------------------------------------------------------
# LF-9 pistol: one master, one instance per part (Part = 0 frame, 1 slide, 2 barrel, 3 trigger, 4 magazine; made by
# Scripts/import_lf9.py). P = pre-skinned position in the LF-9 frame, cm (X left, Y along the bore, Z up, origin at the
# grip web). Vertex colour (build_glb.py): R = edge wear, G = stippled grip. No textures: procedural noise in the gun's
# own space (so it does not swim as the gun moves) breaks up the finish.

LF9_COMMON = r"""
int part = (int)round(Part);
float3 q = P * 1.3;
float3 i0 = floor(q);
float3 f = frac(q);
f = f * f * (3.0 - 2.0 * f);
float3 k = float3(127.1, 311.7, 74.7);
float h000 = frac(sin(dot(i0, k)) * 43758.5453);
float h100 = frac(sin(dot(i0 + float3(1,0,0), k)) * 43758.5453);
float h010 = frac(sin(dot(i0 + float3(0,1,0), k)) * 43758.5453);
float h110 = frac(sin(dot(i0 + float3(1,1,0), k)) * 43758.5453);
float h001 = frac(sin(dot(i0 + float3(0,0,1), k)) * 43758.5453);
float h101 = frac(sin(dot(i0 + float3(1,0,1), k)) * 43758.5453);
float h011 = frac(sin(dot(i0 + float3(0,1,1), k)) * 43758.5453);
float h111 = frac(sin(dot(i0 + float3(1,1,1), k)) * 43758.5453);
float smudge = lerp(lerp(lerp(h000, h100, f.x), lerp(h010, h110, f.x), f.y), lerp(lerp(h001, h101, f.x), lerp(h011, h111, f.x), f.y), f.z);
// A second, finer smooth noise (no hard cells, which read as blocks through the bodycam's compression).
float3 r0 = floor(P * 4.1 + 17.0);
float3 rf = frac(P * 4.1 + 17.0);
rf = rf * rf * (3.0 - 2.0 * rf);
float g000 = frac(sin(dot(r0, k)) * 43758.5453);
float g100 = frac(sin(dot(r0 + float3(1,0,0), k)) * 43758.5453);
float g010 = frac(sin(dot(r0 + float3(0,1,0), k)) * 43758.5453);
float g110 = frac(sin(dot(r0 + float3(1,1,0), k)) * 43758.5453);
float g001 = frac(sin(dot(r0 + float3(0,0,1), k)) * 43758.5453);
float g101 = frac(sin(dot(r0 + float3(1,0,1), k)) * 43758.5453);
float g011 = frac(sin(dot(r0 + float3(0,1,1), k)) * 43758.5453);
float g111 = frac(sin(dot(r0 + float3(1,1,1), k)) * 43758.5453);
float grain = lerp(lerp(lerp(g000, g100, rf.x), lerp(g010, g110, rf.x), rf.y), lerp(lerp(g001, g101, rf.x), lerp(g011, g111, rf.x), rf.y), rf.z);
// Holster wear only on the sharpest edges, in patches.
float wear = smoothstep(0.55, 0.85, saturate(W * W * (0.3 + 0.9 * grain) * WearAmount));
float stip = saturate(St);
// Sights: matt black so the post stands out against light and dark, a tritium insert in a white ring on the front post,
// two small white dots on the ears of the rear sight (pistol in hand, they face the eye).
float ring = part == 1 ? step(16.95, P.y) * step(P.y, 17.25) * smoothstep(0.125, 0.105, length(P.xz - float2(0.0, 4.21))) : 0.0;
float sdot = part == 1 ? step(16.95, P.y) * step(P.y, 17.25) * smoothstep(0.075, 0.055, length(P.xz - float2(0.0, 4.21))) : 0.0;
float rdot = part == 1 ? step(P.y, 0.75) * smoothstep(0.085, 0.065, length(float2(abs(P.x) - 0.435, P.z - 4.17))) : 0.0;
float sight = part == 1 ? step(3.94, P.z) * saturate(step(P.y, 1.7) + step(16.9, P.y)) : 0.0;
bool polymerMag = part == 4 && P.z < -8.9;
float metal = (part == 1 || part == 2 || (part == 4 && !polymerMag)) ? 1.0 : 0.0;
"""

LF9_BASE_HLSL = LF9_COMMON + r"""
float3 c = FrameColor.rgb;
float r = FrameRough;
if (part == 1) { c = SlideColor.rgb; r = SlideRough; }
else if (part == 2) { c = BarrelColor.rgb; r = 0.33; }
else if (part == 3) { r = 0.5; }
else if (part == 4) { c = polymerMag ? FrameColor.rgb : float3(0.05, 0.05, 0.055); r = polymerMag ? FrameRough : 0.5; }
c *= 1.0 + (smudge - 0.5) * 0.18;
r += (smudge - 0.5) * 0.12 + (grain - 0.5) * 0.06;
// Jack's list 2 (2026-12-09): slide roughness held in 0.34-0.48, polymer frame in 0.58-0.72 (stipple at the top end).
if (part == 1) { r = clamp(r, 0.46, 0.58); }   // 0.34 sparkled along the serrations as the gun turned (S3-15)
else if (part == 0 || polymerMag) { r = clamp(r, 0.58, 0.70); }
if (metal > 0.5) { c = lerp(c, float3(0.56, 0.57, 0.58), wear); r = lerp(r, 0.38, wear); }
else { c = lerp(c, c * 2.2 + 0.012, wear * 0.6); r = lerp(r, 0.42, wear * 0.6); }
r = lerp(r, 0.72, stip * 0.75);
c = lerp(c, float3(0.012, 0.012, 0.012), sight); r = lerp(r, 0.85, sight);
c = lerp(c, float3(0.8, 0.82, 0.8), saturate(ring + rdot));
return float4(c, saturate(r));
"""

LF9_METAL_HLSL = LF9_COMMON + r"""
return metal * (part == 1 ? 0.9 : 1.0) * (1.0 - sight);
"""

LF9_NORMAL_HLSL = LF9_COMMON + r"""
float3 g = P * 8.0;                                         // ~1.2 mm stipple cells
float3 cell = floor(g);
float hx = frac(sin(dot(cell, float3(127.1, 311.7, 74.7))) * 43758.5453) - 0.5;
float hy = frac(sin(dot(cell, float3(269.5, 183.3, 246.1))) * 43758.5453) - 0.5;
float3 n = float3(0.0, 0.0, 1.0);
n.xy += float2(hx, hy) * Stipple * stip;
n.xy += part == 1 ? 0.0 : (float2(smudge, grain) - 0.5) * 0.02;
return normalize(n);
"""

LF9_EMISSIVE_HLSL = LF9_COMMON + r"""
return DotColor.rgb * DotGlow * sdot + float3(0.5, 0.55, 0.5) * DotGlow * 0.25 * saturate(ring - sdot + 0.5 * rdot);
"""


def build_lf9_material():
    path = f"{WEAPON}/M_LF9"
    mat = new_material(WEAPON, "M_LF9")
    mat.set_editor_property("used_with_skeletal_mesh", True)
    vc = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -1400, -300)
    pre = MEL.create_material_expression(mat, unreal.MaterialExpressionPreSkinnedPosition, -1400, 550)
    vi = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexInterpolator, -1200, 550)
    MEL.connect_material_expressions(pre, "", vi, "")
    params = [("Part", 0.0), ("WearAmount", 0.8), ("Stipple", 0.35), ("FrameRough", 0.65), ("SlideRough", 0.52), ("DotGlow", 1.0)]
    vparams = [("FrameColor", (0.028, 0.028, 0.029)), ("SlideColor", (0.12, 0.12, 0.128)),
               ("BarrelColor", (0.30, 0.26, 0.19)), ("DotColor", (0.25, 1.0, 0.35))]
    names = ["W", "St", "P"] + [n for n, _ in params] + [n for n, _ in vparams]
    pnodes = {n: scalar(mat, n, v, -900, 800 + 60 * i, "LF9") for i, (n, v) in enumerate(params)}
    vnodes = {n: vector(mat, n, v, -900, 1250 + 120 * i, "LF9") for i, (n, v) in enumerate(vparams)}

    def node(code, out_type, y, desc):
        c = custom(mat, code, names, out_type, -600, y, desc)
        MEL.connect_material_expressions(vc, "R", c, "W")
        MEL.connect_material_expressions(vc, "G", c, "St")
        MEL.connect_material_expressions(vi, "", c, "P")
        for n, e in pnodes.items():
            MEL.connect_material_expressions(e, "", c, n)
        for n, e in vnodes.items():
            MEL.connect_material_expressions(e, "", c, n)
        return c

    base = node(LF9_BASE_HLSL, unreal.CustomMaterialOutputType.CMOT_FLOAT4, -200, "LF-9 surface")
    metal = node(LF9_METAL_HLSL, unreal.CustomMaterialOutputType.CMOT_FLOAT1, 100, "LF-9 metal")
    normal = node(LF9_NORMAL_HLSL, unreal.CustomMaterialOutputType.CMOT_FLOAT3, 350, "LF-9 normal")
    emissive = node(LF9_EMISSIVE_HLSL, unreal.CustomMaterialOutputType.CMOT_FLOAT3, 600, "LF-9 sight dot")
    rgb = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -300, -250)
    for k, v in (("r", True), ("g", True), ("b", True), ("a", False)):
        rgb.set_editor_property(k, v)
    MEL.connect_material_expressions(base, "", rgb, "")
    a = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -300, -100)
    for k, v in (("r", False), ("g", False), ("b", False), ("a", True)):
        a.set_editor_property(k, v)
    MEL.connect_material_expressions(base, "", a, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(a, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    MEL.connect_material_property(normal, "", unreal.MaterialProperty.MP_NORMAL)
    MEL.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(mat, path)


def build_brass():
    # Fired 9 mm brass: bright polished metal (brass reflectance ~0.9/0.7/0.35), a little scuffed, so the casings flash
    # in the light as they tumble and catch the eye on the floor (reference videos, 2026-12-08).
    path = f"{WEAPON}/M_Brass"
    mat = new_material(WEAPON, "M_Brass")
    MEL.connect_material_property(vector(mat, "Color", (0.90, 0.68, 0.32), -300, 0, "Brass"), "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Metallic", 1.0, -300, 120, "Brass"), "", unreal.MaterialProperty.MP_METALLIC)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.3, -300, 200, "Brass"), "", unreal.MaterialProperty.MP_ROUGHNESS)
    finish(mat, path)

folder(RANGE)
folder(WEAPON)

# ---------------------------------------------------------------------------------------------------------------
# Bullet marks (LFBallistics): one deferred decal, set per material by C++ through a dynamic instance. Hole = the dark
# hole, Rim = the chipped / powdered / bare-metal ring around it, Jag = how ragged the edge is, Cracks = glass (radial
# and ring cracks), Metal = a bright metallic ring (sheet metal, lead splash on steel). Radii are fractions of the half
# size. The decal's Y axis lies along the bullet's path, so a stretched decal (ricochet) streaks the right way.

# 2026-12-11 (R0-36, R0-42): the torn or chipped surround is now a picture decal of its own (M_ImpactMark, placed by
# ULFImpactDebrisSubsystem). This one draws only the hole: near black, ragged, with a grey bullet wipe; no pale ring.
# Glass keeps its crushed rim and gets uneven cracks: random directions and lengths, broken rings.
DECAL_HLSL = r"""
struct FMarkN
{
    float h(float2 p) { p = frac(p * float2(0.1031, 0.1130)); p += dot(p, p.yx + 33.33); return frac((p.x + p.y) * p.x); }
    float v(float2 p)
    {
        float2 i = floor(p), f = frac(p);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(h(i), h(i + float2(1, 0)), f.x), lerp(h(i + float2(0, 1)), h(i + float2(1, 1)), f.x), f.y);
    }
};
FMarkN n;
float2 c = (UV - 0.5) * 2.0;
float r = length(c);
float a = atan2(c.y, c.x);
float2 s = float2(Seed * 3.17, Seed * 1.31) + 20.0;
float w = (n.v(c * 3.0 + s) - 0.5) + 0.6 * (n.v(c * 8.0 + s) - 0.5);
float jag = 1.0 + 1.3 * Jag * w;
float soft = 0.04;
float hole = 1.0 - smoothstep(Hole * jag - soft, Hole * jag + soft, r);
float4 res;
if (Cracks > 0.0)
{
    float rim = (1.0 - smoothstep(Rim * jag * 0.8, Rim * jag * 1.25, r)) * (1.0 - hole);
    float cr = 0.0;
    for (int i = 0; i < 11; i++)
    {
        float k1 = n.h(float2(i, Seed)), k2 = n.h(float2(i + 40.0, Seed));
        float dir = (i + 0.9 * (k1 - 0.5)) * 0.5712;
        float off = a - dir;
        off = abs(off - 6.2831853 * round(off / 6.2831853)) * r + 0.05 * (n.v(float2(r * 7.0, i * 9.0 + Seed)) - 0.5) * r * 3.0 - 0.0;
        float len = 0.30 + 0.68 * k2 * k2;
        cr = max(cr, (1.0 - smoothstep(0.004, 0.016, abs(off))) * (1.0 - smoothstep(len * 0.7, len, r)));
    }
    float rr = r + 0.09 * (n.v(c * 4.0 + s) - 0.5);
    float seg = step(0.45, n.v(float2(a * 2.2 + 30.0, floor(rr * 5.0) * 7.0 + Seed)));
    float ring = (1.0 - smoothstep(0.004, 0.014, abs(frac(rr * 5.0) - 0.5) / 5.0)) * seg * step(Rim, r) * (1.0 - smoothstep(0.45, 0.75, r));
    cr = saturate(cr + 0.7 * ring) * Cracks * (1.0 - hole);
    float op = max(max(hole, rim * RimOpacity * (0.6 + 0.5 * n.v(c * 22.0 + s))), cr * 0.75);
    res = float4(lerp(RimColor, HoleColor, hole), op);
}
else if (Hole > 0.0)
{
    float wipe = (1.0 - smoothstep(Hole * 1.0, Hole * 1.9 * jag, r)) * 0.55;
    res = float4(lerp(float3(0.05, 0.05, 0.05), min(HoleColor, 0.02), hole), max(hole, wipe));
}
else
{
    // A graze or a splash on steel: a thin grey smear with a dark heart, not a disc.
    float body = 1.0 - smoothstep(Rim * 0.35, Rim * (0.75 + 0.9 * w), r);
    res = float4(lerp(float3(0.05, 0.05, 0.052), RimColor * 0.35, smoothstep(0.0, Rim * 0.6, r)), body * RimOpacity * (0.35 + 0.6 * n.v(c * 14.0 + s)));
}
return float4(res.rgb, res.a * (1.0 - smoothstep(0.85, 1.0, r)));
"""


def build_impact_decal():
    path = f"{WEAPON}/M_ImpactDecal"
    mat = new_material(WEAPON, "M_ImpactDecal")
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    ins = ["UV", "Hole", "Rim", "HoleColor", "RimColor", "RimOpacity", "Jag", "Cracks", "Seed"]
    c = custom(mat, DECAL_HLSL, ins, unreal.CustomMaterialOutputType.CMOT_FLOAT4, desc="BulletMark")
    uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -800, -200)
    MEL.connect_material_expressions(uv, "", c, "UV")
    y = -100
    for name, default in (("Hole", 0.3), ("Rim", 0.7), ("RimOpacity", 0.8), ("Jag", 0.4), ("Cracks", 0.0), ("Seed", 0.0)):
        MEL.connect_material_expressions(scalar(mat, name, default, -800, y, "Decal"), "", c, name)
        y += 80
    MEL.connect_material_expressions(vector(mat, "HoleColor", (0.03, 0.03, 0.03), -800, y, "Decal"), "", c, "HoleColor")
    MEL.connect_material_expressions(vector(mat, "RimColor", (0.6, 0.6, 0.58), -800, y + 100, "Decal"), "", c, "RimColor")
    rgb = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, 100, -100)
    for ch, on in (("r", True), ("g", True), ("b", True), ("a", False)):
        rgb.set_editor_property(ch, on)
    MEL.connect_material_expressions(c, "", rgb, "")
    alpha = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, 100, 50)
    for ch, on in (("r", False), ("g", False), ("b", False), ("a", True)):
        alpha.set_editor_property(ch, on)
    MEL.connect_material_expressions(c, "", alpha, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY)
    metal = scalar(mat, "Metal", 0.0, 100, 200, "Decal")
    MEL.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    rough = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, 300, 260)
    c1 = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, 100, 280)
    c1.set_editor_property("r", 0.95)
    c2 = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, 100, 340)
    c2.set_editor_property("r", 0.35)
    MEL.connect_material_expressions(c1, "", rough, "A")
    MEL.connect_material_expressions(c2, "", rough, "B")
    MEL.connect_material_expressions(metal, "", rough, "Alpha")
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    finish(mat, path)

master = build_surface_master()
build_surface_instances(master)
build_bracket_paint()
build_fixture()
build_target()
build_hole()
build_smoke()
build_smoke_settings()
build_uniform()
build_laser_dot()
build_duty_pistol()
build_lf9_material()
build_brass()
build_impact_decal()
build_debris()
unreal.log("RANGEASSETS: done")
