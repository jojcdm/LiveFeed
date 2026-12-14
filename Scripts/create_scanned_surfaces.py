# LIVE FEED - scanned (Megascans / Fab) surfaces for the indoor range.
#
# Builds M_RangeScanned (committed): a world-aligned material for the range's scaled-cube walls, floor and ceiling,
# which have no useful UVs. It samples a scan's colour / normal / ORM textures in world space at their real size,
# blends a second, rotated and offset sample (optionally a second scan) by low-frequency noise so no tile repeats,
# varies the tint a little, and (Wear > 0) darkens, polishes and scuffs the floor where shooters stand at the firing
# line. Walls get concrete-block coursing drawn over the scan (Blocks).
#
# Then, only where the downloaded assets exist, the instances in /Game/LiveFeed/Range/Scanned (kept out of git, as the
# Fab downloads are): MI_Scan_Floor, MI_Scan_Wall, MI_Scan_Ceiling, MI_Scan_Steel, MI_Scan_Berm. ALFRangeManager swaps
# them onto the range at BeginPlay when they load; without them the range keeps its procedural materials.
# Safe to re-run.
# Run: UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=Scripts/create_scanned_surfaces.py
import os

import unreal

RANGE = "/Game/LiveFeed/Range"
SCANNED = f"{RANGE}/Scanned"
MS = "/Game/Fab/Megascans/Surfaces"

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def new_material(path_dir, name):
    path = f"{path_dir}/{name}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, path_dir, unreal.Material, unreal.MaterialFactoryNew())
    return mat


# World-aligned projection, shared by the three outputs (each Custom node returns one of them).
PROJECT = r"""
float3 Nw = normalize(VN);
float3 a = abs(Nw);
float2 uv;
float3 T, B;
if (a.z >= a.x && a.z >= a.y) { uv = WP.xy; T = float3(1, 0, 0); B = float3(0, -1, 0); }
else if (a.x >= a.y)          { uv = float2(WP.y * sign(Nw.x), -WP.z); T = float3(0, sign(Nw.x), 0); B = float3(0, 0, 1); }
else                          { uv = float2(-WP.x * sign(Nw.y), -WP.z); T = float3(-sign(Nw.y), 0, 0); B = float3(0, 0, 1); }
float2 uvA = uv / max(Tile, 1.0);
// The second sample: rotated ~40 deg, a different scale and offset, so its features never line up with the first.
float2 uvB = float2(uv.x * 0.766 - uv.y * 0.643, uv.x * 0.643 + uv.y * 0.766) / max(Tile2, 1.0) + float2(0.37, 0.71);
// Value noise for the blend mask and the tint (two octaves over ~3 tiles).
float2 q = WP.xy * 0.4 / max(Tile, 1.0) + WP.z * 0.13;
float nz = 0.0, amp = 0.6;
for (int o = 0; o < 2; o++)
{
    float2 gi = floor(q), gf = frac(q);
    gf = gf * gf * (3.0 - 2.0 * gf);
    float2 k = float2(127.1, 311.7);
    float h00 = frac(sin(dot(gi, k)) * 43758.5453);
    float h10 = frac(sin(dot(gi + float2(1, 0), k)) * 43758.5453);
    float h01 = frac(sin(dot(gi + float2(0, 1), k)) * 43758.5453);
    float h11 = frac(sin(dot(gi + float2(1, 1), k)) * 43758.5453);
    nz += amp * lerp(lerp(h00, h10, gf.x), lerp(h01, h11, gf.x), gf.y);
    q = q * 2.3 + 5.1;
    amp *= 0.4;
}
nz /= 0.84;
float mixB = smoothstep(0.35, 0.65, nz) * Mix;
// Wear where shooters stand: the floor from the booths' back (-2 m) to just past the firing line (+0.5 m).
float wx = (WP.x + 70.0) / 110.0;
float wear = Wear * exp(-wx * wx) * step(0.7, a.z) * step(0.0, Nw.z);
// Block walls (Blocks > 0): 16 x 8 in (40.6 x 20.3 cm) concrete block in running bond, struck mortar joints.
float joint = 0.0;
if (Blocks > 0.0 && a.z < 0.7)
{
    float row = floor(uv.y / 20.3);
    float bx = frac((uv.x + fmod(abs(row), 2.0) * 20.3) / 40.6) * 40.6;
    float by = frac(uv.y / 20.3) * 20.3;
    float d = min(min(bx, 40.6 - bx), min(by, 20.3 - by));
    joint = Blocks * (1.0 - smoothstep(0.35, 0.75, d));
}
float scuff = frac(sin(dot(floor(float2(WP.x * 0.05, WP.y * 0.6)), float2(12.9898, 78.233))) * 43758.5453);
"""

COLOR = PROJECT + r"""
float3 cA = Texture2DSample(BCA, BCASampler, uvA).rgb;
float3 cB = Texture2DSample(BCB, BCBSampler, uvB).rgb;
float3 c = lerp(cA, cB, mixB) * Tint;
c *= 1.0 + Variation * (nz - 0.5) * 2.0;
c = lerp(dot(c, float3(0.3, 0.59, 0.11)).xxx, c, Saturation);
c *= 1.0 - 0.28 * joint;
c *= lerp(1.0, 0.8 + 0.12 * scuff, saturate(wear));
return max(c, 0.0);
"""

RMA = PROJECT + r"""
float3 mA = Texture2DSample(ORMA, ORMASampler, uvA).rgb;
float3 mB = Texture2DSample(ORMB, ORMBSampler, uvB).rgb;
float3 m = lerp(mA, mB, mixB);   // R occlusion, G roughness, B metallic
float rough = saturate(m.g * RoughMul * lerp(1.0, 0.72, saturate(wear)));   // boots polish the standing area
return float3(saturate(rough + 0.15 * joint), m.b * MetalMul, lerp(1.0, m.r, AOAmount) * (1.0 - 0.4 * joint));
"""

NORMAL = PROJECT + r"""
// Normal maps are two-channel (BC5): rebuild z.
float2 nA = Texture2DSample(NA, NASampler, uvA).xy * 2.0 - 1.0;
float2 nB = Texture2DSample(NB, NBSampler, uvB).xy * 2.0 - 1.0;
float3 n = float3(lerp(nA, nB, mixB), 0.0);
n.xy *= NormalStrength;
n.z = sqrt(saturate(1.0 - dot(n.xy, n.xy)));
// Tangent-space detail onto the projection's own axes, in world space.
return normalize(T * n.x + B * n.y + Nw * max(n.z, 0.05));
"""


def tex_param(mat, name, default, x, y, normal=False, masks=False):
    t = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureObjectParameter, x, y)
    t.set_editor_property("parameter_name", name)
    t.set_editor_property("group", "Scan")
    t.set_editor_property("texture", unreal.load_object(None, default if "." in default else default + "." + default.rsplit("/", 1)[1]))
    t.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal else
                          unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR if masks else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    return t


def scalar(mat, name, default, x, y):
    p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    p.set_editor_property("parameter_name", name)
    p.set_editor_property("default_value", default)
    p.set_editor_property("group", "Scan")
    return p


def custom(mat, code, inputs, x, y, desc):
    c = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code)
    c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    c.set_editor_property("description", desc)
    ins = []
    for n in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        ins.append(ci)
    c.set_editor_property("inputs", ins)
    return c


def build_master():
    path = f"{RANGE}/M_RangeScanned"
    mat = new_material(RANGE, "M_RangeScanned")
    mat.set_editor_property("tangent_space_normal", False)
    white = "/Engine/EngineResources/WhiteSquareTexture"
    masks = "/Engine/EngineMaterials/T_Default_Material_Grid_M"
    flat = "/Engine/EngineMaterials/T_Default_Material_Grid_N"
    texs = {
        "BCA": tex_param(mat, "BaseColorA", white, -1400, -600), "BCB": tex_param(mat, "BaseColorB", white, -1400, -450),
        "ORMA": tex_param(mat, "ORMA", masks, -1400, -300, masks=True), "ORMB": tex_param(mat, "ORMB", masks, -1400, -150, masks=True),
        "NA": tex_param(mat, "NormalA", flat, -1400, 0, True), "NB": tex_param(mat, "NormalB", flat, -1400, 150, True),
    }
    wp = MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1400, 300)
    vn = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -1400, 380)
    sc = {
        "Tile": scalar(mat, "TileCm", 200.0, -1150, 300), "Tile2": scalar(mat, "Tile2Cm", 260.0, -1150, 370),
        "Mix": scalar(mat, "Mix", 1.0, -1150, 440), "Variation": scalar(mat, "Variation", 0.06, -1150, 510),
        "Wear": scalar(mat, "Wear", 0.0, -1150, 580), "RoughMul": scalar(mat, "RoughnessMul", 1.0, -1150, 650),
        "MetalMul": scalar(mat, "MetallicMul", 1.0, -1150, 720), "AOAmount": scalar(mat, "AOAmount", 1.0, -1150, 790),
        "NormalStrength": scalar(mat, "NormalStrength", 1.0, -1150, 860),
        "Saturation": scalar(mat, "Saturation", 1.0, -1150, 1000), "Blocks": scalar(mat, "Blocks", 0.0, -1150, 1070),
    }
    tint = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -1150, 930)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    tint.set_editor_property("group", "Scan")
    common = ["WP", "VN", "Tile", "Tile2", "Mix", "Variation", "Wear", "Tint", "Blocks"]
    outs = [
        (COLOR, ["BCA", "BCB", "Saturation"], "RangeScanColor", -500),
        (RMA, ["ORMA", "ORMB", "RoughMul", "MetalMul", "AOAmount"], "RangeScanRMA", 0),
        (NORMAL, ["NA", "NB", "NormalStrength"], "RangeScanNormal", 500),
    ]
    nodes = []
    for code, extra, desc, y in outs:
        names = common + extra
        c = custom(mat, code, names, -600, y, desc)
        for n in names:
            src = {"WP": wp, "VN": vn, "Tint": tint}.get(n) or texs.get(n) or sc.get(n)
            MEL.connect_material_expressions(src, "", c, n)
        nodes.append(c)
    MEL.connect_material_property(nodes[0], "", unreal.MaterialProperty.MP_BASE_COLOR)
    mask = lambda ch, y: _mask(mat, nodes[1], ch, y)
    MEL.connect_material_property(mask("r", 0), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(mask("g", 80), "", unreal.MaterialProperty.MP_METALLIC)
    MEL.connect_material_property(mask("b", 160), "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    MEL.connect_material_property(nodes[2], "", unreal.MaterialProperty.MP_NORMAL)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    unreal.log(f"SCANNED: built {path}")
    return mat


def _mask(mat, src, ch, y):
    m = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -250, y)
    for c in "rgba":
        m.set_editor_property(c, c == ch)
    MEL.connect_material_expressions(src, "", m, "")
    return m


def scan_textures(mi_path):
    """(base colour, normal, ORM) of a downloaded Megascans/Fab instance, or None if it is not in the project."""
    if not EAL.does_asset_exist(mi_path):
        return None
    mi = EAL.load_asset(mi_path)
    got = {}
    for v in mi.get_editor_property("texture_parameter_values"):
        got[str(v.parameter_info.name)] = v.parameter_value
    keys = (("BaseColorTexture", "Albedo"), ("NormalTexture", "Normal"), ("MetallicRoughnessTexture", "ORMH"))
    out = []
    for names in keys:
        t = next((got[n] for n in names if got.get(n)), None)
        if t is None:
            return None
        out.append(t)
    return tuple(out)


def make_instance(master, name, a, b=None, **params):
    if a is None:
        unreal.log_warning(f"SCANNED: skipped {name} (its scan is not in the project)")
        return
    if not EAL.does_directory_exist(SCANNED):
        EAL.make_directory(SCANNED)
    path = f"{SCANNED}/{name}"
    mi = EAL.load_asset(path) if EAL.does_asset_exist(path) else tools.create_asset(
        name, SCANNED, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", master)
    b = b or a
    for pname, tex in (("BaseColorA", a[0]), ("NormalA", a[1]), ("ORMA", a[2]), ("BaseColorB", b[0]), ("NormalB", b[1]), ("ORMB", b[2])):
        MEL.set_material_instance_texture_parameter_value(mi, pname, tex)
    for k, v in params.items():
        if k == "Tint":
            MEL.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(v[0], v[1], v[2], 1.0))
        else:
            MEL.set_material_instance_scalar_parameter_value(mi, k, float(v))
    EAL.save_loaded_asset(mi)
    unreal.log(f"SCANNED: built {path}")


# ---------------------------------------------------------------------------------------------------------------
# 2026-12-11, realism round 1 (R0-21, R0-43, R0-44): the floor, block walls and ceiling get their own masters. The joints,
# paint, scuffs and tiles are worked out in world space from a height function (so the joints have real depth and round
# edges and nothing repeats); a scan gives the fine grain, with its contrast cut down around its own average.
# These stay on M_RangeScanned: steel, berm, bench.
NOISE = r"""
struct FRangeN
{
    float h(float2 p) { p = frac(p * float2(0.1031, 0.1130)); p += dot(p, p.yx + 33.33); return frac((p.x + p.y) * p.x); }
    float v(float2 p)
    {
        float2 i = floor(p), f = frac(p);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(h(i), h(i + float2(1, 0)), f.x), lerp(h(i + float2(0, 1)), h(i + float2(1, 1)), f.x), f.y);
    }
    float fb(float2 p) { return v(p) * 0.55 + v(p * 2.13 + 7.7) * 0.28 + v(p * 4.37 + 3.1) * 0.17; }
"""

# ---- Painted concrete block: 16 x 8 in running bond, tooled mortar joints under several coats of paint.
WALL_H = NOISE + r"""
    // Distance to the nearest joint centre (cm); id = which block.
    float joint(float2 p, out float2 id)
    {
        float row = floor(p.y / 20.32);
        float q = p.x / 40.64 + 0.5 * fmod(abs(row), 2.0);
        id = float2(floor(q), row);
        float bx = frac(q) * 40.64, by = frac(p.y / 20.32) * 20.32;
        float d = min(min(bx, 40.64 - bx), min(by, 20.32 - by));
        return d + 0.22 * (v(p * 0.55) - 0.5) + 0.10 * (v(p * 1.9) - 0.5);
    }
    // A run of thick paint: p in, 0-1 out.
    float drip(float2 p)
    {
        float2 c = floor(p / float2(11.0, 43.0));
        float a = h(c + 3.7);
        if (a > 0.11) return 0.0;
        float x0 = (c.x + 0.25 + 4.5 * a) * 11.0, top = (c.y + 0.92) * 43.0, len = 5.0 + 160.0 * a;
        float t = (top - p.y) / len;
        if (t < 0.0 || t > 1.0) return 0.0;
        float dx = (p.x - x0 + 0.25 * (v(float2(p.y * 0.3, a * 90.0)) - 0.5)) / (0.20 + 0.16 * t * t);
        return exp(-dx * dx) * smoothstep(0.0, 0.2, t) * (1.0 - smoothstep(0.94, 1.0, t));
    }
    // How open a block's face is: a third nearly smooth, most ordinary, a few coarse (E3-06).
    float coarse(float b) { return b < 0.34 ? 0.10 : (b < 0.86 ? 0.32 + 0.4 * h(float2(b * 91.0, 3.0)) : 1.0); }
    // Round pinholes half filled with paint: one at most per cell, three sizes, in loose clusters. Depth in cm.
    float pin(float2 p, float cs, float chance, float seed)
    {
        float2 c = floor(p / cs);
        if (h(c + seed) > chance) return 0.0;
        float k = h(c + seed + 4.7);
        float r = cs * lerp(0.07, 0.21, k * k);
        float2 q = p - (c + 0.27 + 0.46 * float2(h(c + seed + 1.3), h(c + seed + 2.9))) * cs;
        q.x *= lerp(0.75, 1.3, h(c + seed + 8.8));
        return r * 0.42 * (1.0 - smoothstep(0.35, 1.0, length(q) / r + 0.35 * (v(p * 7.0 + seed) - 0.5)));
    }
    float pins(float2 p, float b)
    {
        float g = coarse(b) * (0.35 + 1.3 * smoothstep(0.35, 0.75, v(p * 0.16 + b * 40.0)));
        p += b * 317.0;
        return max(pin(p, 0.95, 0.42 * g, 1.0), max(pin(p + 3.3, 1.7, 0.34 * g, 17.0), pin(p * float2(0.94, 1.04) + 7.1, 3.1, 0.20 * g, 31.0)));
    }
    // Surface height, cm. Fine = how much of the small relief the pixel can still show.
    float H(float2 p, float Fine)
    {
        float2 id;
        float d = joint(p, id);
        float j = 1.0 - smoothstep(0.15, 1.05, d);
        float b = h(id + 11.3);
        float z = -0.42 * j + (b - 0.5) * 0.12 * (1.0 - j);
        z += 0.0035 * dot(p - (id + float2(0.5, 0.5)) * float2(40.64, 20.32), float2(h(id + 2.1) - 0.5, h(id + 5.9) - 0.5)) * (1.0 - j);
        // The roller's stipple, the block's own soft sand grain under the paint, the pinholes.
        z += Fine * (0.016 * v(p * 5.2) + (0.012 + 0.022 * coarse(b)) * fb(p * 1.5 + b * 60.0) - 1.15 * pins(p, b) * (1.0 - 0.7 * j));
        z += 0.13 * drip(p);
        return z;
    }
};
FRangeN n;
float3 Nw = normalize(VN);
float2 uv; float3 T;
if (abs(Nw.x) >= abs(Nw.y)) { uv = float2(WP.y * sign(Nw.x), WP.z); T = float3(0, sign(Nw.x), 0); }
else                        { uv = float2(-WP.x * sign(Nw.y), WP.z); T = float3(-sign(Nw.y), 0, 0); }
float px = max(length(ddx(uv)), length(ddy(uv)));
float Fine = 1.0 - smoothstep(0.25, 0.9, px);
"""

WALL_COLOR = WALL_H + r"""
float2 id;
float d = n.joint(uv, id);
float j = 1.0 - smoothstep(0.1, 0.9, d);
float3 tex = Texture2DSample(BC, BCSampler, uv / 170.0).rgb;
float3 mean = Texture2DSampleLevel(BC, BCSampler, uv / 170.0, 11).rgb;
// Two coats: a darker wainscot up to BandH, rolled on by hand, over an off-white wall.
float edge = BandH + 0.5 * (n.v(float2(uv.x * 0.35, 4.0)) - 0.5);
float band = 1.0 - smoothstep(-0.12 - px, 0.12 + px, uv.y - edge);
float3 c = lerp(Upper, Lower, band);
c *= lerp(1.0, dot(tex, 0.333) / max(dot(mean, 0.333), 0.02), Contrast);
c *= 0.955 + 0.09 * n.h(id + 1.7);
// Roller lanes: 23 cm wide, each lap a little denser at its edge; a few blocks touched up later in a near match.
float lap = frac((uv.x + 3.0 * n.v(float2(uv.x * 0.02, uv.y * 0.01))) / 23.0);
c *= 1.0 - 0.030 * exp(-pow((lap - 0.5) / 0.07, 2.0)) + 0.022 * (n.v(float2(uv.x * 0.9, uv.y * 0.05)) - 0.5);
c *= lerp(1.0, 1.05, step(0.955, n.h(id + 44.0)) * smoothstep(0.30, 0.45, n.fb(uv * 0.11)));
float lo = n.fb(uv * 0.012 + 3.0);
c *= 0.90 + 0.20 * lo;
// Dirt: in the joints and pores, rising from the floor, soot settling on the walls downrange.
float pb = n.h(id + 11.3);
float dirt = 0.22 * j + lerp(0.035 * n.coarse(pb), 0.55 * smoothstep(0.015, 0.10, n.pins(uv, pb)), Fine);
dirt += 0.45 * exp(-max(uv.y - 10.0, 0.0) / (9.0 + 14.0 * n.v(float2(uv.x * 0.04, 1.0))));
dirt += 0.16 * smoothstep(0.55, 0.85, n.fb(float2(uv.x * 0.06, uv.y * 0.011) + 9.0));   // old run marks
c *= 1.0 - saturate(dirt);
c *= lerp(1.0, 0.80, saturate((WP.x - 200.0) / 2000.0));
// Black rubs from boots, trolleys and target frames, below waist height.
float2 sc = floor(uv / float2(46.0, 30.0));
float sh = n.h(sc + 21.0);
if (sh < 0.30 && uv.y < 125.0)
{
    float2 q = uv - (sc + float2(0.5, 0.5)) * float2(46.0, 30.0);
    float an = (n.h(sc + 5.0) - 0.5) * 0.9;
    q = float2(q.x * cos(an) + q.y * sin(an), -q.x * sin(an) + q.y * cos(an));
    float len = 3.0 + 45.0 * sh;
    float w = 0.25 + 0.5 * n.h(sc + 8.0);
    float m = exp(-pow(q.y / w, 2.0)) * (1.0 - smoothstep(len * 0.5, len, abs(q.x))) * smoothstep(0.35, 0.6, n.v(uv * float2(0.9, 3.0)));
    c = lerp(c, float3(0.035, 0.034, 0.033), 0.6 * m);
}
// Chips in the paint at the block edges, down to older coats.
float chip = smoothstep(0.80, 0.84, n.fb(uv * 0.42 + 31.0)) * smoothstep(0.50, 0.62, n.fb(uv * 0.02 + 70.0));
c = lerp(c, float3(0.33, 0.32, 0.30), chip * 0.75);
float r = lerp(0.42, 0.56, lo) + 0.10 * n.coarse(pb) + 0.20 * j + 0.25 * chip + 0.10 * saturate(dirt) - 0.05 * band;
return float4(max(c, 0.0), saturate(r));
"""

WALL_NORMAL = WALL_H + r"""
float e = max(0.10, px * 0.75);
float h0 = n.H(uv, Fine);
float2 g = float2(n.H(uv + float2(e, 0), Fine) - h0, n.H(uv + float2(0, e), Fine) - h0) / e;
g *= NormalStrength / (1.0 + px * 0.6);
return normalize(Nw - T * g.x - float3(0, 0, 1) * g.y);
"""

# ---- Sealed grey concrete: power-trowelled slabs with saw-cut joints.
FLOOR_H = NOISE + r"""
    float joint(float2 p)
    {
        float jx = abs(frac((p.x - 150.0) / 400.0 + 0.5) - 0.5) * 400.0;
        float jy = abs(frac((p.y - 225.0) / 450.0 + 0.5) - 0.5) * 450.0;
        return min(jx, jy) - 0.30 * smoothstep(0.45, 0.9, v(p * 0.45)) - 0.6 * smoothstep(0.86, 0.95, v(p * 0.21 + 8.0));
    }
    // One rubber heel mark per cell at most; a short curved drag.
    float scuff(float2 p, float cs, float chance, float seed)
    {
        float2 c = floor(p / cs);
        float a = h(c + seed);
        if (a > chance) return 0.0;
        float2 q = p - (c + 0.35 + 0.3 * float2(h(c + seed + 1.3), h(c + seed + 2.9))) * cs;
        float an = h(c + seed + 4.1) * 6.2832;
        q = float2(q.x * cos(an) + q.y * sin(an), -q.x * sin(an) + q.y * cos(an));
        float len = cs * (0.05 + 0.20 * h(c + seed + 6.7));
        q.y += q.x * q.x * (h(c + seed + 8.3) - 0.5) * 0.05;
        float w = 0.35 + 1.1 * h(c + seed + 9.9) * (1.0 - 0.7 * saturate(abs(q.x) / len));
        return exp(-pow(q.y / w, 2.0)) * (1.0 - smoothstep(len * 0.55, len, abs(q.x))) * smoothstep(0.25, 0.65, v(p * 1.3));
    }
};
FRangeN n;
float2 p = WP.xy;
float px = max(length(ddx(p)), length(ddy(p)));
float jd = n.joint(p);
"""

FLOOR_COLOR = FLOOR_H + r"""
float2 p2 = float2(p.x * 0.766 - p.y * 0.643, p.x * 0.643 + p.y * 0.766);
float mixB = smoothstep(0.35, 0.65, n.fb(p * 0.006));
float3 tA = Texture2DSample(BC, BCSampler, p / 230.0).rgb, tB = Texture2DSample(BC, BCSampler, p2 / 290.0).rgb;
float3 mean = Texture2DSampleLevel(BC, BCSampler, p / 230.0, 11).rgb;
float g = dot(lerp(tA, tB, mixB), 0.333) / max(dot(mean, 0.333), 0.02);
float g2 = dot(Texture2DSample(BC2, BC2Sampler, p2 / 310.0).rgb, 0.333) / max(dot(Texture2DSampleLevel(BC2, BC2Sampler, p / 310.0, 11).rgb, 0.333), 0.02);
float3 c = Color * lerp(1.0, g, Contrast) * lerp(1.0, g2, Contrast * 0.55);
// Slab to slab and cloudy trowel variation: a few per cent.
float2 slab = floor(float2((p.x - 150.0) / 400.0, (p.y - 225.0) / 450.0));
c *= 0.97 + 0.06 * n.h(slab + 4.0);
float cloud = n.fb(p * 0.018 + 2.0);
c *= 0.93 + 0.14 * cloud;
// Wear path: the walkway behind the booths, and one strip down each lane, walked dull and a touch paler.
float lane = abs(frac(p.y / 150.0) - 0.5) * 150.0;
float path = exp(-pow((p.x + 290.0) / 95.0, 2.0)) + 0.7 * exp(-pow(lane / 30.0, 2.0)) * step(0.0, p.x) * (1.0 - smoothstep(600.0, 1700.0, p.x));
path = saturate(path) * (0.55 + 0.7 * n.fb(p * 0.03 + 40.0));
c *= 1.0 + 0.13 * path;
// Grime: along the walls, unburnt powder and lead dust in front of the firing line.
float wallD = min(450.0 - abs(p.y), p.x + 600.0);
float grime = 0.42 * exp(-max(wallD - 2.0, 0.0) / 14.0) * (0.5 + n.v(p * 0.05));
grime += 0.20 * exp(-pow((p.x - 70.0) / 110.0, 2.0)) * (0.4 + n.fb(p * 0.05));
grime += 0.16 * smoothstep(1500.0, 2600.0, p.x);
c = lerp(c, float3(0.055, 0.052, 0.048), saturate(grime));
// Old oil and rubber stains: soft, brown, a little shiny (never black).
float2 sc = floor(p / 330.0);
float2 sq = p - (sc + 0.3 + 0.4 * float2(n.h(sc + 1.0), n.h(sc + 2.0))) * 330.0;
float sr = length(sq * float2(1.0, 0.75 + 0.5 * n.h(sc + 3.0))) / (14.0 + 26.0 * n.h(sc + 4.0)) + 0.9 * (n.fb(p * 0.07) - 0.5);
float stain = (1.0 - smoothstep(0.45, 1.05, sr)) * step(n.h(sc + 5.0), 0.55);
c = lerp(c, c * float3(0.60, 0.55, 0.48), 0.65 * stain);
// Heel marks: thick where people turn at the line, sparse downrange.
float busy = exp(-pow((p.x + 170.0) / 190.0, 2.0)) + 0.35;
float sm = max(n.scuff(p, 55.0, 0.45 * busy, 0.0), max(n.scuff(p + 23.0, 34.0, 0.30 * busy, 17.0), n.scuff(p + 71.0, 120.0, 0.35, 31.0)));
c = lerp(c, float3(0.045, 0.044, 0.043), 0.50 * sm);
// The saw cut: dark, packed with dirt.
float cut = 1.0 - smoothstep(0.10, 0.45 + px * 0.5, jd);
c = lerp(c, float3(0.045, 0.042, 0.038), 0.85 * cut / (1.0 + px * 0.5));
c *= 1.0 - 0.12 * exp(-max(jd, 0.0) / 1.8);
float r = 0.50 + 0.14 * path + 0.10 * (cloud - 0.5) + 0.15 * saturate(grime) - 0.13 * stain + 0.3 * cut + 0.05 * (g - 1.0);
return float4(max(c, 0.0), saturate(r));
"""

FLOOR_NORMAL = FLOOR_H + r"""
float2 t = Texture2DSample(NT, NTSampler, p / 230.0).xy * 2.0 - 1.0;
float2 g = float2(t.x, -t.y) * -NormalStrength;
float e = max(0.15, px * 0.75);
float k = 0.35 / (1.0 + px);
#define CUT(x) (-k * (1.0 - smoothstep(0.05, 0.7, n.joint(x))))
float h0 = CUT(p);
g += float2(CUT(p + float2(e, 0)) - h0, CUT(p + float2(0, e)) - h0) / e;
#undef CUT
// Trowelled, not flat: long low waves that bend the tubes' reflections.
float w0 = n.v(p * 0.02);
g += 0.10 * float2(n.v((p + float2(6, 0)) * 0.02) - w0, n.v((p + float2(0, 6)) * 0.02) - w0);
return normalize(float3(-g, 1.0) * sign(VN.z + 0.001));
"""

# ---- Lay-in acoustic ceiling: 60 cm mineral-fibre tiles in a white T-bar grid.
CEIL_H = NOISE + r"""
    float edge(float2 p, out float2 id)
    {
        float2 q = p / 60.0 + float2(0.0, 0.5);
        id = floor(q);
        float2 f = frac(q) * 60.0;
        return min(min(f.x, 60.0 - f.x), min(f.y, 60.0 - f.y));
    }
    // Each tile is laid in one of four turns from its own part of the pattern. Fine pinholes, hairline fissures; the
    // odd newer tile has pinholes only (E3-23).
    float pits(float2 p, float2 id)
    {
        float t = floor(h(id + 9.0) * 4.0);
        float2 q = t < 1.0 ? p : (t < 2.0 ? p.yx : (t < 3.0 ? -p : float2(-p.y, p.x)));
        q += h(id) * 300.0;
        float old = step(0.05, h(id + 7.0));
        float2 w = q + 0.9 * float2(v(q * 0.9), v(q * 0.9 + 40.0));
        float worm = smoothstep(0.74, 0.86, v(float2(w.x * 1.5, w.y * 5.2))) * smoothstep(0.30, 0.62, v(q * 0.35 + 5.0));
        float2 c = floor(q / 0.8);
        float pin = (1.0 - smoothstep(0.35, 1.0, length(frac(q / 0.8) - 0.3 - 0.4 * float2(h(c), h(c + 3.1))) / lerp(0.06, 0.17, h(c + 6.1)))) * step(h(c + 8.4), 0.6);
        return max(worm * old, 0.8 * pin);
    }
    float H(float2 p, float Fine)
    {
        float2 id;
        float d = edge(p, id);
        float tile = smoothstep(1.2, 1.5, d);
        // Seen from below: the grid stands proud, the tile sits back behind it, some a little crooked.
        float z = -0.7 * tile * (1.0 - 0.4 * smoothstep(1.5, 2.6, d));
        z += tile * (h(id + 15.0) > 0.93 ? 0.030 : 0.009) * dot(frac(p / 60.0 + float2(0.0, 0.5)) - 0.5, float2(h(id + 2.0) - 0.5, h(id + 3.0) - 0.5)) * 60.0;
        return z - tile * Fine * 0.055 * pits(p, id);
    }
};
FRangeN n;
float2 p = WP.xy;
float px = max(length(ddx(p)), length(ddy(p)));
float Fine = 1.0 - smoothstep(0.20, 0.9, px);
"""

CEIL_COLOR = CEIL_H + r"""
float2 id;
float d = n.edge(p, id);
float tile = smoothstep(1.2 - 0.3 * px, 1.35 + 0.3 * px, d);
float3 c = Color * (0.95 + 0.07 * n.h(id + 4.0)) * (0.97 + 0.06 * n.fb(p * 0.05));
// The pits average out to a slightly darker tile with distance instead of shimmering.
c *= 1.0 - lerp(0.045, 0.50 * n.pits(p, id), Fine);
float a = n.h(id + 7.0);
if (a > 0.945)      // an old leak, never the same twice: from an edge, a corner or the middle, one to three tide lines, dark at the rim
{
    float k = n.h(id + 23.0), k2 = n.h(id + 29.0);
    float2 f = frac(p / 60.0 + float2(0.0, 0.5));
    float2 at = k < 0.35 ? float2(k2, k < 0.18 ? 0.02 : 0.98) : (k < 0.65 ? float2(k < 0.5 ? 0.03 : 0.97, step(0.5, k2)) : 0.3 + 0.4 * float2(k2, n.h(id + 31.0)));
    float2 q = (f - at) * 60.0 * float2(lerp(0.6, 1.5, k2), lerp(1.4, 0.7, n.h(id + 37.0)));
    float r = length(q) / lerp(11.0, 34.0, n.h(id + 41.0)) + 1.1 * (n.fb(p * 0.07 + id * 3.0) - 0.5) + 0.22 * (n.v(p * 0.45) - 0.5);
    float rim = exp(-pow((r - 0.93) / 0.045, 2.0)) + 0.6 * exp(-pow((r - 0.66) / 0.05, 2.0)) * step(0.3, k2) + 0.4 * exp(-pow((r - 0.42) / 0.06, 2.0)) * step(0.6, k2);
    rim *= 0.45 + 0.8 * n.v(p * 0.11 + 9.0);
    c *= lerp(1.0, float3(0.80, 0.69, 0.50), saturate(0.30 * (1.0 - smoothstep(0.80, 0.97, r)) * (0.5 + n.fb(p * 0.12)) + 0.75 * rim));
    c *= 1.0 - 0.35 * smoothstep(0.62, 0.85, n.v(p * 0.9)) * (1.0 - smoothstep(0.2, 0.6, r)) * step(0.7, k);   // mould in the wettest part
}
else if (a < 0.05) { c *= 1.12; }   // replaced later: whiter than its neighbours
c = lerp(Color * 1.04, c, tile);
// The reveal: a thin shadow where the tile drops on to the bar.
c *= 1.0 - 0.45 * exp(-pow((d - 1.55) / (0.28 + 0.4 * px), 2.0)) / (1.0 + 0.5 * px);
// Powder smoke settles on the ceiling past the line.
c *= lerp(1.0, 0.80, smoothstep(-100.0, 500.0, p.x) * (0.7 + 0.6 * n.fb(p * 0.008)));
return float4(max(c, 0.0), lerp(0.45, 0.95, tile));
"""

CEIL_NORMAL = CEIL_H + r"""
float e = max(0.12, px * 0.75);
float h0 = n.H(p, Fine);
float2 g = float2(n.H(p + float2(e, 0), Fine) - h0, n.H(p + float2(0, e), Fine) - h0) / e;
g *= NormalStrength / (1.0 + px * 0.8);
float s = VN.z < 0.0 ? -1.0 : 1.0;
return normalize(float3(-g, s));
"""


def custom4(mat, code, inputs, x, y, desc):
    c = custom(mat, code, inputs, x, y, desc)
    c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    return c


def build_world_master(name, color, normal, textures, scalars, vectors):
    """A world-space master: color returns rgb + roughness, normal a world normal."""
    mat = new_material(RANGE, name)
    mat.set_editor_property("tangent_space_normal", False)
    src = {"WP": MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1400, 300),
           "VN": MEL.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -1400, 380)}
    y = -600
    for k, (path, is_normal) in textures.items():
        src[k] = tex_param(mat, k, path, -1400, y, normal=is_normal)
        y += 150
    y = 450
    for k, v in scalars.items():
        src[k] = scalar(mat, k, v, -1150, y)
        y += 70
    for k, v in vectors.items():
        e = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -1150, y)
        e.set_editor_property("parameter_name", k)
        e.set_editor_property("default_value", unreal.LinearColor(v[0], v[1], v[2], 1.0))
        e.set_editor_property("group", "Scan")
        src[k] = e
        y += 120
    import re
    used = lambda code: [k for k in src if re.search(r"\b%s\b" % k, code)]
    ci = used(color)
    c = custom4(mat, color, ci, -600, -200, name + "Color")
    for k in ci:
        MEL.connect_material_expressions(src[k], "", c, k)
    ni = used(normal)
    nn = custom(mat, normal, ni, -600, 300, name + "Normal")
    for k in ni:
        MEL.connect_material_expressions(src[k], "", nn, k)
    rgb = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -250, -200)
    for ch in "rgba":
        rgb.set_editor_property(ch, ch != "a")
    MEL.connect_material_expressions(c, "", rgb, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(_mask(mat, c, "a", -50), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(nn, "", unreal.MaterialProperty.MP_NORMAL)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    unreal.log(f"SCANNED: built {RANGE}/{name}")
    return mat


def world_instance(master, name, textures=None, **params):
    path = f"{SCANNED}/{name}"
    if not EAL.does_directory_exist(SCANNED):
        EAL.make_directory(SCANNED)
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)   # the old one carries the scan master's parameters
    mi = tools.create_asset(name, SCANNED, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", master)
    for k, v in (textures or {}).items():
        if EAL.does_asset_exist(v):
            MEL.set_material_instance_texture_parameter_value(mi, k, EAL.load_asset(v))
        else:
            unreal.log_warning(f"SCANNED: {name}: {v} is not in the project, kept the plain default")
    for k, v in params.items():
        MEL.set_material_instance_scalar_parameter_value(mi, k, float(v))
    EAL.save_loaded_asset(mi)
    unreal.log(f"SCANNED: built {path}")


def ensure_texture(folder, name, src, normal=False):
    """Imports src as folder/name unless it is there already (Poly Haven CC0, from Jack's packs in Incoming)."""
    path = f"{folder}/{name}"
    if EAL.does_asset_exist(path) or not os.path.exists(src):
        return
    t = unreal.AssetImportTask()
    for k, v in (("filename", src), ("destination_path", folder), ("destination_name", name), ("automated", True), ("save", False)):
        t.set_editor_property(k, v)
    tools.import_asset_tasks([t])
    tx = EAL.load_asset(path)
    if tx and normal:
        tx.set_editor_property("srgb", False)
        tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tx.set_editor_property("flip_green_channel", False)
    if tx:
        EAL.save_loaded_asset(tx)


def build_round1():
    grey = "/Engine/EngineResources/WhiteSquareTexture"
    flat = "/Engine/EngineMaterials/FlatNormal"
    tx = "/Game/Textures4K"
    wall_m = build_world_master("M_RangeBlockWall", WALL_COLOR, WALL_NORMAL, {"BC": (grey, False)},
                                {"BandH": 122.0, "Contrast": 0.35, "NormalStrength": 1.0},
                                {"Upper": (0.56, 0.55, 0.505), "Lower": (0.165, 0.185, 0.20)})
    world_instance(wall_m, "MI_Scan_Wall", {"BC": f"{tx}/PaintedPlasterWall/T_PaintedPlasterWall_4K_D"})
    floor_m = build_world_master("M_RangeFloor", FLOOR_COLOR, FLOOR_NORMAL, {"BC": (grey, False), "BC2": (grey, False), "NT": (flat, True)},
                                 {"Contrast": 0.5, "NormalStrength": 0.5}, {"Color": (0.235, 0.237, 0.235)})
    sealed = f"{tx}/PH_concrete_floor_worn_001/concrete_floor_worn_001"
    src = "C:/Dev/LiveFeed/Incoming/Textures/02_Concrete_Plaster/concrete_floor_worn_001/concrete_floor_worn_001"
    ensure_texture(f"{tx}/PH_concrete_floor_worn_001", "concrete_floor_worn_001_diffuse_4k", src + "_diffuse_4k.jpg")
    ensure_texture(f"{tx}/PH_concrete_floor_worn_001", "concrete_floor_worn_001_nor_dx_4k", src + "_nor_dx_4k.png", normal=True)
    world_instance(floor_m, "MI_Scan_Floor", {"BC": f"{sealed}_diffuse_4k", "NT": f"{sealed}_nor_dx_4k",
                                              "BC2": f"{tx}/BrushedConcrete2/T_BrushedConcrete2_4K_D"})
    ceil_m = build_world_master("M_RangeCeilingTile", CEIL_COLOR, CEIL_NORMAL, {}, {"NormalStrength": 1.0}, {"Color": (0.66, 0.66, 0.635)})
    world_instance(ceil_m, "MI_Scan_Ceiling")


master = build_master()
metal = scan_textures(f"{MS}/Metal_Sheet_uhwnbcqew/High/uhwnbcqew_tier_1/Materials/MI_uhwnbcqew")
gravel = scan_textures(f"{MS}/Gravel_omfrI0/High/omfrI0_tier_1/Materials/MI_omfrI0")
painted_metal = scan_textures(f"{MS}/Scratched_Painted_Metal_tduwejdc/High/tduwejdc_tier_1/Materials/MI_tduwejdc")

# Real sizes: Megascans surfaces are scanned 2 x 2 m; the ceiling tile sheet is taken as 1.2 m.
# The floor, block walls and ceiling: their own masters since 2026-12-11.
build_round1()
make_instance(master, "MI_Scan_Steel", metal, None, TileCm=200, Tile2Cm=230, Mix=0.7, Variation=0.05)
# The booth shelves: worn, grey-painted steel (they looked like white plastic). The painted-metal download is partial on the
# laptop (no colour or normal map), so the metal sheet stands in.
# Only if there is none: create_textures4k.py's ribbed rubber mat won over it and is kept under the same name.
if not EAL.does_asset_exist(f"{SCANNED}/MI_Scan_BenchMetal"):
    make_instance(master, "MI_Scan_BenchMetal", painted_metal or metal, None, TileCm=120, Tile2Cm=150, Mix=0.6, Variation=0.1, Saturation=0.4,
              MetallicMul=0.0, RoughnessMul=1.1, Tint=(1.6, 1.65, 1.7))   # painted over: not bare metal
make_instance(master, "MI_Scan_Berm", gravel, None, TileCm=150, Tile2Cm=190, Mix=0.7, Variation=0.05, Tint=(0.22, 0.22, 0.22))
# The range places the scanned props (ALFRangeManager::DressRange) as instanced meshes; their downloaded base materials
# must allow that, or the game draws them with the default checker material.
PROPS = [
    "/Game/Fab/Megascans/3D/Industrial_Abandoned_Factory_Doormat_Rubber_M_xeskajr/High/SM_xeskajr_tier_1/Materials/MI_xeskajr",
    "/Game/Fab/Megascans/3D/Industrial_New_Wood_Sheet_Plywood_S_xmijbhd/High/SM_xmijbhd_tier_1/Materials/MI_xmijbhd",
    "/Game/Fab/Megascans/3D/Corrugated_Metal_Sheet_vb1kfhv/High/vb1kfhv_tier_1/Materials/MI_vb1kfhv",
    "/Game/Fab/Megascans/3D/Concrete_Debris_vlsscck/High/vlsscck_tier_1/Materials/MI_vlsscck",
    "/Game/FloorMat/Materials/MI_FloorMat",
]
for p in PROPS:
    if not EAL.does_asset_exist(p):
        continue
    base = EAL.load_asset(p).get_base_material()
    if not base.get_editor_property("used_with_instanced_static_meshes"):
        base.set_editor_property("used_with_instanced_static_meshes", True)
        MEL.recompile_material(base)
        EAL.save_loaded_asset(base)
        unreal.log(f"SCANNED: {base.get_path_name()} now allows instanced meshes")
unreal.log("LIVE FEED: range surfaces done")
