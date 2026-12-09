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
    t.set_editor_property("texture", EAL.load_asset(default))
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
    white = "/Engine/EngineMaterials/DefaultDiffuse"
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


master = build_master()
scuffed = scan_textures(f"{MS}/Scuffed_Concrete_Floor_tjciagvn/High/tjciagvn_tier_1/Materials/MI_tjciagvn")
industrial = scan_textures(f"{MS}/Industrial_Concrete_Floor_sl2qedtp/High/sl2qedtp_tier_1/Materials/MI_sl2qedtp")
wall = scan_textures(f"{MS}/Painted_Concrete_Wall_ugkkedvlw/High/ugkkedvlw_tier_1/Materials/MI_ugkkedvlw")
metal = scan_textures(f"{MS}/Metal_Sheet_uhwnbcqew/High/uhwnbcqew_tier_1/Materials/MI_uhwnbcqew")
gravel = scan_textures(f"{MS}/Gravel_omfrI0/High/omfrI0_tier_1/Materials/MI_omfrI0")
ceiling = scan_textures("/Game/Ceiling_Voronoi_Tiles_2/Material/MI_Ceiling_Voronoi_Tiles_2")
painted_metal = scan_textures(f"{MS}/Scratched_Painted_Metal_tduwejdc/High/tduwejdc_tier_1/Materials/MI_tduwejdc")

# Real sizes: Megascans surfaces are scanned 2 x 2 m; the ceiling tile sheet is taken as 1.2 m.
make_instance(master, "MI_Scan_Floor", scuffed or industrial, industrial or scuffed, TileCm=200, Tile2Cm=200, Mix=1.0,
              Variation=0.12, Wear=1.0, Saturation=0.3, Tint=(1.05, 1.05, 1.05))
# 2026-12-09 (Jack's notes: visible repeats on the block walls): more large-scale variation on the walls and floor.
make_instance(master, "MI_Scan_Wall", wall, None, TileCm=200, Tile2Cm=250, Mix=0.6, Variation=0.12, Blocks=1.0,
              NormalStrength=0.6, Saturation=0.6)
make_instance(master, "MI_Scan_Ceiling", ceiling, None, TileCm=120, Tile2Cm=150, Mix=0.5, Variation=0.03, Saturation=0.5)
make_instance(master, "MI_Scan_Steel", metal, None, TileCm=200, Tile2Cm=230, Mix=0.7, Variation=0.05)
# The booth shelves: worn, grey-painted steel (they looked like white plastic). The painted-metal download is partial on the
# laptop (no colour or normal map), so the metal sheet stands in.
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
unreal.log("SCANNED: done")
