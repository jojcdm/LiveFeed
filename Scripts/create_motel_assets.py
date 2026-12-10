# LIVE FEED - materials for the Bluebird Motor Inn slice (Scripts/create_motel_map.py builds the level).
#
#   /Game/LiveFeed/Motel/Tex       Jack's own art-pack textures (ArtRef/textures_and_ui), imported: carpet, wood
#                                  panelling, ceiling tiles, linoleum, turquoise block, room plates, grime/graffiti
#                                  decal sheet, sign face. Committed (the art pack is in git).
#   M_MotelSurface                 world-aligned surface for the level's scaled cubes (no useful UVs), like
#                                  M_RangeScanned, plus the night-rain look: wet darkening and gloss, puddles on
#                                  up-facing surfaces with rain ripples, grime along the foot of walls, water streaks.
#   M_MotelPanel                   a cell of an atlas on a cube's faces (room plates, the sign face), optional glow.
#   M_MotelDecal                   a cell of the decal sheet (drawn on white) as a deferred decal.
#   M_MotelGlow, M_MotelGlass,     plain emissive (neon, tubes, machine fronts), dark wet window glass, a CRT showing
#   M_MotelCRT                     static.
#   M_MotelRain                    falling rain streaks for ALFMotelAmbience (motion in the vertex shader, hidden under
#                                  the roofs it is given).
#   MI_Motel_* (Tex-based)         committed.
#   /Game/LiveFeed/Motel/Scanned/MI_MotelScan_*   built only where the Fab/Megascans downloads exist; kept out of git
#                                  like the range's scans. Without them the level falls back to the art-pack and plain
#                                  instances (MI_Motel_*), so it still loads and lights.
# Safe to re-run.
# Run: UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=Scripts/create_motel_assets.py
import os
import unreal

MOTEL = "/Game/LiveFeed/Motel"
TEX = f"{MOTEL}/Tex"
SCANNED = f"{MOTEL}/Scanned"
MS = "/Game/Fab/Megascans/Surfaces"
ART = os.path.join(unreal.Paths.project_dir(), "ArtRef", "textures_and_ui")

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def folder(p):
    if not EAL.does_directory_exist(p):
        EAL.make_directory(p)


def new_material(path_dir, name):
    folder(path_dir)
    path = f"{path_dir}/{name}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, path_dir, unreal.Material, unreal.MaterialFactoryNew())
    return mat


def scalar(mat, name, default, x, y, group="Motel"):
    p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    p.set_editor_property("parameter_name", name)
    p.set_editor_property("default_value", default)
    p.set_editor_property("group", group)
    return p


def vector(mat, name, rgba, x, y, group="Motel"):
    p = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
    p.set_editor_property("parameter_name", name)
    p.set_editor_property("default_value", unreal.LinearColor(*rgba))
    p.set_editor_property("group", group)
    return p


def tex_param(mat, name, default, x, y, kind="color"):
    t = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureObjectParameter, x, y)
    t.set_editor_property("parameter_name", name)
    t.set_editor_property("group", "Textures")
    t.set_editor_property("texture", EAL.load_asset(default))
    t.set_editor_property("sampler_type", {"color": unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
                                           "normal": unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
                                           "masks": unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR}[kind])
    return t


def custom(mat, code, inputs, x, y, desc, out=unreal.CustomMaterialOutputType.CMOT_FLOAT3):
    c = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code)
    c.set_editor_property("output_type", out)
    c.set_editor_property("description", desc)
    ins = []
    for n in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        ins.append(ci)
    c.set_editor_property("inputs", ins)
    return c


def mask(mat, src, chans, x, y):
    m = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x, y)
    for c in "rgba":
        m.set_editor_property(c, c in chans)
    MEL.connect_material_expressions(src, "", m, "")
    return m


def finish(mat, path):
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    unreal.log(f"MOTEL: built {path}")


# ---------------------------------------------------------------------------------------------------------------
# Textures
# ---------------------------------------------------------------------------------------------------------------
TEXTURES = {
    "T_Motel_Carpet": "tex_tile_carpet_1980s.jpg",
    "T_Motel_WoodPanel": "tex_tile_wood_paneling.jpg",
    "T_Motel_CeilingTiles": "tex_tile_ceiling_tiles.jpg",
    "T_Motel_Linoleum": "tex_tile_scuffed_linoleum.jpg",
    "T_Motel_TurquoiseBlock": "tex_tile_turquoise_cinderblock.jpg",
    "T_Motel_RoomPlates": "tex_room_numbers_v2.jpg",
    "T_Motel_GrimeDecals": "tex_grime_decals_grid.jpg",
    "T_Motel_SignFace": "tex_motel_sign_face.jpg",
    "T_Motel_Posters": "tex_wall_posters_grid.jpg",
}


def write_tga(path, rgb, size=4):
    """A tiny uncompressed 24-bit TGA of one colour (no imaging library in the editor's Python)."""
    hdr = bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, size, 0, size, 0, 24, 0])
    px = bytes([rgb[2], rgb[1], rgb[0]]) * (size * size)
    with open(path, "wb") as f:
        f.write(hdr + px)


def import_textures():
    folder(TEX)
    tasks = []
    # Linear "ORM" default for the art-pack instances: occlusion 1, roughness 1 (scaled by RoughnessMul), metal 0.
    orm_src = os.path.join(unreal.Paths.project_saved_dir(), "T_Motel_ORMDefault.tga")
    write_tga(orm_src, (255, 255, 0))
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", orm_src)
    t.set_editor_property("destination_path", TEX)
    t.set_editor_property("destination_name", "T_Motel_ORMDefault")
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", True)
    tasks.append(t)
    for name, f in TEXTURES.items():
        src = os.path.join(ART, f)
        if not os.path.exists(src):
            unreal.log_warning(f"MOTEL: missing {src}")
            continue
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", src)
        t.set_editor_property("destination_path", TEX)
        t.set_editor_property("destination_name", name)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("automated", True)
        t.set_editor_property("save", True)
        tasks.append(t)
    tools.import_asset_tasks(tasks)
    orm = EAL.load_asset(f"{TEX}/T_Motel_ORMDefault")
    if orm:
        orm.set_editor_property("srgb", False)
        orm.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        EAL.save_loaded_asset(orm)
    for name in TEXTURES:
        p = f"{TEX}/{name}"
        if EAL.does_asset_exist(p):
            tx = EAL.load_asset(p)
            # The sheets and plates must not tile into their neighbours at the cell edges.
            if name in ("T_Motel_RoomPlates", "T_Motel_GrimeDecals", "T_Motel_SignFace", "T_Motel_Posters"):
                tx.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
                tx.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
            EAL.save_loaded_asset(tx)


# ---------------------------------------------------------------------------------------------------------------
# M_MotelSurface
# ---------------------------------------------------------------------------------------------------------------
# Shared by the three outputs. World-aligned projection (as M_RangeScanned), then the weather and age masks.
PROJECT = r"""
struct LFMotel
{
    float h2(float2 c) { return frac(sin(dot(c, float2(127.1, 311.7))) * 43758.5453); }
    float vn(float2 p)
    {
        float2 i = floor(p), f = frac(p);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(h2(i), h2(i + float2(1, 0)), f.x), lerp(h2(i + float2(0, 1)), h2(i + float2(1, 1)), f.x), f.y);
    }
    float fbm(float2 p) { return vn(p) * 0.55 + vn(p * 2.31 + 7.3) * 0.3 + vn(p * 5.17 + 1.9) * 0.15; }
};
LFMotel M;
float3 Nw = normalize(VN);
float3 a = abs(Nw);
float2 uv;
float3 T, B;
if (a.z >= a.x && a.z >= a.y) { uv = WP.xy; T = float3(1, 0, 0); B = float3(0, -1, 0); }
else if (a.x >= a.y)          { uv = float2(WP.y * sign(Nw.x), -WP.z); T = float3(0, sign(Nw.x), 0); B = float3(0, 0, 1); }
else                          { uv = float2(-WP.x * sign(Nw.y), -WP.z); T = float3(-sign(Nw.y), 0, 0); B = float3(0, 0, 1); }
float2 uvA = uv / max(Tile, 1.0);
float2 uvB = float2(uv.x * 0.766 - uv.y * 0.643, uv.x * 0.643 + uv.y * 0.766) / max(Tile2, 1.0) + float2(0.37, 0.71);
float nz = M.fbm(WP.xy * 0.4 / max(Tile, 1.0) + WP.z * 0.13);
float mixB = smoothstep(0.35, 0.65, nz) * Mix;
float up = step(0.7, Nw.z);
float side = 1.0 - step(0.7, a.z);
// Height above the floor level below (floors every FloorEvery cm from FloorZ0): grime and splash-back at the foot of
// every wall, fading over ~30 cm, with a faint wider band.
float zr = fmod(WP.z - FloorZ0 + 100.0 * FloorEvery, FloorEvery);
float grimeN = M.fbm(float2(WP.x + WP.y, WP.z) * 0.02);
float grime = Grime * side * saturate((exp(-zr / 28.0) * 0.85 + exp(-zr / 110.0) * 0.25) * (0.6 + 0.8 * grimeN));
// Water streaks running down from the top of each storey (vertical noise, stretched 25x).
float hcoord = a.x >= a.y ? WP.y : WP.x;
float sN = M.fbm(float2(hcoord * 0.045, WP.z * 0.0018 + hcoord * 0.0007));
float streak = Streaks * side * smoothstep(0.52, 0.8, sN) * saturate(0.35 + zr / FloorEvery);
// Puddles on up-facing surfaces: low-frequency noise over PuddleScale cm, a thin damp rim around each.
float pn = M.fbm(WP.xy / max(PuddleScale, 1.0));
float pth = 1.0 - Puddle;
float puddle = Puddle > 0.0 ? up * smoothstep(pth, pth + 0.05, pn) : 0.0;
float damp = Puddle > 0.0 ? up * smoothstep(pth - 0.12, pth, pn) : 0.0;
float wet = saturate(Wet * lerp(0.6, 1.0, up) + streak * 0.6 + damp * 0.5);
"""

COLOR = PROJECT + r"""
float3 cA = Texture2DSample(BCA, BCASampler, uvA).rgb;
float3 cB = Texture2DSample(BCB, BCBSampler, uvB).rgb;
float3 c = lerp(cA, cB, mixB) * Tint.rgb;
c *= 1.0 + Variation * (nz - 0.5) * 2.0;
c = lerp(dot(c, float3(0.3, 0.59, 0.11)).xxx, c, Saturation);
c *= 1.0 - 0.55 * grime;
c *= lerp(float3(1, 1, 1), float3(0.78, 0.74, 0.66), saturate(streak));   // rust / dirt in the runs
c *= lerp(1.0, 0.6, wet);     // wet porous surfaces darken
c *= lerp(1.0, 0.8, puddle);  // standing water over them
return max(c, 0.0);
"""

RMA = PROJECT + r"""
float3 mA = Texture2DSample(ORMA, ORMASampler, uvA).rgb;
float3 mB = Texture2DSample(ORMB, ORMBSampler, uvB).rgb;
float3 m = lerp(mA, mB, mixB);   // R occlusion, G roughness, B metallic
float rough = saturate(m.g * RoughMul);
rough = saturate(rough + 0.12 * grime);
rough = lerp(rough, rough * 0.35 + 0.06, wet);
rough = lerp(rough, 0.03, puddle);
return float3(rough, m.b * MetalMul, lerp(1.0, m.r, AOAmount));
"""

NORMAL = PROJECT + r"""
float2 nA = Texture2DSample(NA, NASampler, uvA).xy * 2.0 - 1.0;
float2 nB = Texture2DSample(NB, NBSampler, uvB).xy * 2.0 - 1.0;
float3 n = float3(lerp(nA, nB, mixB) * NormalStrength * (1.0 - puddle), 0.0);
// Rain on the puddles: one ring per 24 cm cell, each on its own clock.
if (puddle > 0.0 && Rain > 0.0)
{
    const float cell = 24.0;
    float2 g = WP.xy / cell;
    float2 id = floor(g);
    float2 f = frac(g) - 0.5 + (float2(M.h2(id + 3.1), M.h2(id + 7.7)) - 0.5) * 0.5;
    float ph = frac(Time * 0.85 + M.h2(id));
    float d = length(f) * cell;
    float r = ph * cell * 0.42;
    float ring = exp(-pow((d - r) / 1.1, 2.0)) * (1.0 - ph) * puddle * Rain;
    float2 dir = f / max(length(f), 1e-3);
    n.xy += float2(dir.x, -dir.y) * ring * 0.9;   // world XY -> this projection's T (x) and B (-y)
}
n.z = sqrt(saturate(1.0 - dot(n.xy, n.xy)));
return normalize(T * n.x + B * n.y + Nw * max(n.z, 0.05));
"""

WHITE = "/Engine/EngineMaterials/DefaultDiffuse"
ORM_DEFAULT = f"{TEX}/T_Motel_ORMDefault"
FLAT_NORMAL = "/Engine/EngineMaterials/T_Default_Material_Grid_N"   # a placeholder: unscanned instances use NormalStrength 0


def build_surface():
    path = f"{MOTEL}/M_MotelSurface"
    mat = new_material(MOTEL, "M_MotelSurface")
    mat.set_editor_property("tangent_space_normal", False)
    texs = {
        "BCA": tex_param(mat, "BaseColorA", WHITE, -1500, -600), "BCB": tex_param(mat, "BaseColorB", WHITE, -1500, -450),
        "ORMA": tex_param(mat, "ORMA", ORM_DEFAULT, -1500, -300, "masks"), "ORMB": tex_param(mat, "ORMB", ORM_DEFAULT, -1500, -150, "masks"),
        "NA": tex_param(mat, "NormalA", FLAT_NORMAL, -1500, 0, "normal"), "NB": tex_param(mat, "NormalB", FLAT_NORMAL, -1500, 150, "normal"),
    }
    wp = MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1500, 300)
    vn = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -1500, 380)
    tm = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -1500, 460)
    defaults = [("Tile", "TileCm", 200.0), ("Tile2", "Tile2Cm", 260.0), ("Mix", "Mix", 1.0), ("Variation", "Variation", 0.08),
                ("RoughMul", "RoughnessMul", 1.0), ("MetalMul", "MetallicMul", 1.0), ("AOAmount", "AOAmount", 1.0),
                ("NormalStrength", "NormalStrength", 1.0), ("Saturation", "Saturation", 1.0), ("Grime", "Grime", 0.0),
                ("Streaks", "Streaks", 0.0), ("Wet", "Wet", 0.0), ("Puddle", "Puddle", 0.0), ("PuddleScale", "PuddleScaleCm", 250.0),
                ("FloorEvery", "FloorEveryCm", 300.0), ("FloorZ0", "FloorZ0", 0.0), ("Rain", "Rain", 1.0)]
    sc = {}
    for i, (k, n, v) in enumerate(defaults):
        sc[k] = scalar(mat, n, v, -1200, 300 + 70 * i)
    tint = vector(mat, "Tint", (1, 1, 1, 1), -1200, 220)
    common = ["WP", "VN", "Tile", "Tile2", "Mix", "Variation", "Tint", "Grime", "Streaks", "Wet", "Puddle", "PuddleScale",
              "FloorEvery", "FloorZ0"]
    outs = [
        (COLOR, ["BCA", "BCB", "Saturation"], "MotelColor", -500),
        (RMA, ["ORMA", "ORMB", "RoughMul", "MetalMul", "AOAmount"], "MotelRMA", 0),
        (NORMAL, ["NA", "NB", "NormalStrength", "Time", "Rain"], "MotelNormal", 500),
    ]
    nodes = []
    for code, extra, desc, y in outs:
        names = common + extra
        c = custom(mat, code, names, -600, y, desc)
        for n in names:
            src = {"WP": wp, "VN": vn, "Tint": tint, "Time": tm}.get(n) or texs.get(n) or sc.get(n)
            MEL.connect_material_expressions(src, "", c, n)
        nodes.append(c)
    MEL.connect_material_property(nodes[0], "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(mask(mat, nodes[1], "r", -250, 0), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(mask(mat, nodes[1], "g", -250, 80), "", unreal.MaterialProperty.MP_METALLIC)
    MEL.connect_material_property(mask(mat, nodes[1], "b", -250, 160), "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    MEL.connect_material_property(nodes[2], "", unreal.MaterialProperty.MP_NORMAL)
    finish(mat, path)
    return mat


# ---------------------------------------------------------------------------------------------------------------
# Panels (an atlas cell on a cube's faces), decals, glow, glass, CRT
# ---------------------------------------------------------------------------------------------------------------
PANEL_HLSL = r"""
float2 st = lerp(Cell.xy, Cell.zw, saturate(UV));
float4 t = Texture2DSample(Tex, TexSampler, st);
// Cut-out on a black background (the room plates): opaque where the cell isn't near-black.
float lum = max(t.r, max(t.g, t.b));
float op = CutBlack > 0.0 ? smoothstep(0.06, 0.14, lum) : 1.0;
return float4(t.rgb, op);
"""

DECAL_HLSL = r"""
float2 st = lerp(Cell.xy, Cell.zw, saturate(UV));
float3 t = Texture2DSample(Tex, TexSampler, st).rgb;
// Drawn on white: the decal is how far each pixel is from paper white; soft edge to the cell's border.
float ink = saturate((1.0 - min(t.r, min(t.g, t.b))) * 1.6 - 0.08);
float2 e = min(saturate(UV), 1.0 - saturate(UV));
float edge = smoothstep(0.0, 0.08, min(e.x, e.y));
return float4(t * Tint.rgb, ink * edge * Opacity);
"""

CRT_HLSL = r"""
// A dead channel: rolling static, scan lines, a slow bright band, a faint vignette inside the tube.
float2 p = UV * float2(320.0, 240.0);
float t = floor(Time * 30.0);
float n = frac(sin(dot(floor(p) + t * float2(17.0, 59.0), float2(12.9898, 78.233))) * 43758.5453);
float scan = 0.75 + 0.25 * sin(UV.y * 240.0 * 3.14159);
float band = 0.85 + 0.3 * exp(-pow(frac(UV.y - Time * 0.11) - 0.5, 2.0) * 60.0);
float2 c = UV - 0.5;
float vig = saturate(1.0 - dot(c, c) * 2.2);
float v = n * scan * band * vig;
return float3(v * 0.82, v * 0.9, v) * Brightness;
"""


def rgba(mat, v, x, y):
    """A vector parameter as a float4 (its default pin is RGB only): append its A."""
    ap = MEL.create_material_expression(mat, unreal.MaterialExpressionAppendVector, x, y)
    MEL.connect_material_expressions(v, "", ap, "A")
    MEL.connect_material_expressions(v, "A", ap, "B")
    return ap


def build_panel():
    path = f"{MOTEL}/M_MotelPanel"
    mat = new_material(MOTEL, "M_MotelPanel")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    c = custom(mat, PANEL_HLSL, ["UV", "Tex", "Cell", "CutBlack"], -500, 0, "Panel", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    MEL.connect_material_expressions(MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, -100), "", c, "UV")
    MEL.connect_material_expressions(tex_param(mat, "Atlas", WHITE, -900, 0), "", c, "Tex")
    MEL.connect_material_expressions(rgba(mat, vector(mat, "Cell", (0, 0, 1, 1), -1100, 150), -900, 150), "", c, "Cell")
    MEL.connect_material_expressions(scalar(mat, "CutBlack", 0.0, -900, 250), "", c, "CutBlack")
    rgb = mask(mat, c, "rgb", -200, -100)
    tinted = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -50, -150)
    MEL.connect_material_expressions(rgb, "", tinted, "A")
    MEL.connect_material_expressions(vector(mat, "Tint", (1, 1, 1, 1), -200, -250), "", tinted, "B")
    MEL.connect_material_property(tinted, "", unreal.MaterialProperty.MP_BASE_COLOR)
    glow = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -50, 50)
    MEL.connect_material_expressions(rgb, "", glow, "A")
    MEL.connect_material_expressions(scalar(mat, "Glow", 0.0, -200, 100), "", glow, "B")
    MEL.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(mask(mat, c, "a", -200, 200), "", unreal.MaterialProperty.MP_OPACITY_MASK)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.6, -200, 300), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(scalar(mat, "Metallic", 0.0, -200, 380), "", unreal.MaterialProperty.MP_METALLIC)
    finish(mat, path)
    return mat


def build_decal():
    path = f"{MOTEL}/M_MotelDecal"
    mat = new_material(MOTEL, "M_MotelDecal")
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    c = custom(mat, DECAL_HLSL, ["UV", "Tex", "Cell", "Tint", "Opacity"], -500, 0, "Decal", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    MEL.connect_material_expressions(MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, -100), "", c, "UV")
    MEL.connect_material_expressions(tex_param(mat, "Atlas", WHITE, -900, 0), "", c, "Tex")
    MEL.connect_material_expressions(rgba(mat, vector(mat, "Cell", (0, 0, 1, 1), -1100, 150), -900, 150), "", c, "Cell")
    MEL.connect_material_expressions(vector(mat, "Tint", (1, 1, 1, 1), -900, 250), "", c, "Tint")
    MEL.connect_material_expressions(scalar(mat, "Opacity", 0.85, -900, 350), "", c, "Opacity")
    MEL.connect_material_property(mask(mat, c, "rgb", -200, -50), "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(mask(mat, c, "a", -200, 50), "", unreal.MaterialProperty.MP_OPACITY)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.8, -200, 150), "", unreal.MaterialProperty.MP_ROUGHNESS)
    finish(mat, path)
    return mat


def build_glow():
    path = f"{MOTEL}/M_MotelGlow"
    mat = new_material(MOTEL, "M_MotelGlow")
    col = vector(mat, "Color", (1, 1, 1, 1), -500, -100)
    m = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, 0)
    MEL.connect_material_expressions(col, "", m, "A")
    MEL.connect_material_expressions(scalar(mat, "Emissive", 20.0, -500, 50), "", m, "B")
    MEL.connect_material_property(m, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(vector(mat, "Base", (0.05, 0.05, 0.05, 1), -500, 150), "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.4, -500, 250), "", unreal.MaterialProperty.MP_ROUGHNESS)
    finish(mat, path)
    return mat


def build_glass():
    # Window glass at night: dark, glossy (Lumen reflects the lot), a curtain glow behind it (CurtainGlow).
    path = f"{MOTEL}/M_MotelGlass"
    mat = new_material(MOTEL, "M_MotelGlass")
    MEL.connect_material_property(vector(mat, "Base", (0.02, 0.022, 0.025, 1), -500, -100), "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.06, -500, 0), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(scalar(mat, "Specular", 0.6, -500, 60), "", unreal.MaterialProperty.MP_SPECULAR)
    g = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, 150)
    MEL.connect_material_expressions(vector(mat, "CurtainColor", (1.0, 0.62, 0.32, 1), -500, 120), "", g, "A")
    MEL.connect_material_expressions(scalar(mat, "CurtainGlow", 0.0, -500, 220), "", g, "B")
    MEL.connect_material_property(g, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(mat, path)
    return mat


CAR_WINDOW_HLSL = r"""
// Tempered side and rear panes crumble out whole when shot (Realism #75). Up to four shattered panes per car part:
// a pixel within Radius of a hole's centre whose surface faces the same way as the hit pane is cut away; the
// normal test keeps the neighbouring panes (side vs rear) of the same mesh section intact.
float3 C[4] = { C0.xyz, C1.xyz, C2.xyz, C3.xyz };
float3 H[4] = { N0.xyz, N1.xyz, N2.xyz, N3.xyz };
float cut = 0.0;
for (int i = 0; i < 4; i++)
{
    if (dot(H[i], H[i]) > 0.5 && distance(WP, C[i]) < Radius && abs(dot(normalize(N), H[i])) > 0.8)
    {
        cut = 1.0;
    }
}
clip(0.5 - cut);
return Op;
"""


def build_car_window():
    # Replaces City Sample's M_veh_window on the parked cars: dark tinted, glossy, see-through, with shot-out holes.
    path = f"{MOTEL}/M_CarWindow"
    mat = new_material(MOTEL, "M_CarWindow")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    tlm = unreal.TranslucencyLightingMode
    mat.set_editor_property("translucency_lighting_mode", next(getattr(tlm, n) for n in ("TLM_SURFACE_FORWARD_SHADING", "TLM_SURFACE_PER_PIXEL_LIGHTING", "TLM_SURFACE") if hasattr(tlm, n)))
    mat.set_editor_property("two_sided", True)
    MEL.connect_material_property(vector(mat, "Base", (0.01, 0.012, 0.012, 1), -500, -200), "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.04, -500, -100), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(scalar(mat, "Specular", 0.5, -500, -40), "", unreal.MaterialProperty.MP_SPECULAR)
    names = ["WP", "N", "C0", "C1", "C2", "C3", "N0", "N1", "N2", "N3", "Radius", "Op"]
    c = custom(mat, CAR_WINDOW_HLSL, names, -300, 200, "CarWindowHoles", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    MEL.connect_material_expressions(MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -900, 0), "", c, "WP")
    MEL.connect_material_expressions(MEL.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -900, 60), "", c, "N")
    for i in range(4):
        MEL.connect_material_expressions(vector(mat, f"HoleC{i}", (0, 0, 0, 0), -900, 120 + i * 60, "Holes"), "", c, f"C{i}")
        MEL.connect_material_expressions(vector(mat, f"HoleN{i}", (0, 0, 0, 0), -700, 120 + i * 60, "Holes"), "", c, f"N{i}")
    MEL.connect_material_expressions(scalar(mat, "HoleRadius", 60.0, -900, 400, "Holes"), "", c, "Radius")
    MEL.connect_material_expressions(scalar(mat, "Opacity", 0.7, -900, 460), "", c, "Op")
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_OPACITY)
    finish(mat, path)
    return mat


def build_crt():
    path = f"{MOTEL}/M_MotelCRT"
    mat = new_material(MOTEL, "M_MotelCRT")
    c = custom(mat, CRT_HLSL, ["UV", "Time", "Brightness"], -500, 0, "CRT")
    MEL.connect_material_expressions(MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, -100), "", c, "UV")
    MEL.connect_material_expressions(MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -900, 0), "", c, "Time")
    MEL.connect_material_expressions(scalar(mat, "Brightness", 6.0, -900, 100), "", c, "Brightness")
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(vector(mat, "Base", (0.01, 0.01, 0.012, 1), -500, 150), "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.15, -500, 250), "", unreal.MaterialProperty.MP_ROUGHNESS)
    finish(mat, path)
    return mat


RAIN_WPO = r"""
// Each streak starts at the box floor and is lifted to its place in a falling loop: no CPU work per frame.
float f = frac(Rnd * 7.13 - Time * Speed / max(H, 1.0));
return float3(Slant * f * H, 0.0, f * H);
"""

RAIN_OPACITY = r"""
// A thin streak: soft across, a fading tail; hidden under the roofs (Rect = xmin, ymin, xmax, ymax, Z = its underside
// top), faded near the lens and far off.
// The engine plane's U runs along the streak (its X, stood upright), V across.
float across = saturate(1.0 - abs(UV.y * 2.0 - 1.0));
float along = saturate(UV.x) * saturate((1.0 - UV.x) * 6.0);
float a = across * across * along;
// Shelter roofs: Lo = (xmin, ymin, top z), Hi = (xmax, ymax, unused).
float3 Lo[4] = { L0, L1, L2, L3 };
float3 Hi[4] = { H0, H1, H2, H3 };
for (int i = 0; i < 4; i++)
{
    if (WP.x > Lo[i].x && WP.x < Hi[i].x && WP.y > Lo[i].y && WP.y < Hi[i].y && WP.z < Lo[i].z) a = 0.0;
}
float d = length(WP - Cam);
a *= saturate((d - 40.0) / 120.0) * saturate((2200.0 - d) / 800.0);
return a * Opacity;
"""


def build_rain():
    path = f"{MOTEL}/M_MotelRain"
    mat = new_material(MOTEL, "M_MotelRain")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    tm = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -900, 400)
    rnd = MEL.create_material_expression(mat, unreal.MaterialExpressionPerInstanceRandom, -900, 470)
    wpo = custom(mat, RAIN_WPO, ["Time", "Rnd", "H", "Speed", "Slant"], -500, 450, "RainFall")
    MEL.connect_material_expressions(tm, "", wpo, "Time")
    MEL.connect_material_expressions(rnd, "", wpo, "Rnd")
    MEL.connect_material_expressions(scalar(mat, "BoxHeight", 1200.0, -900, 540), "", wpo, "H")
    MEL.connect_material_expressions(scalar(mat, "Speed", 900.0, -900, 610), "", wpo, "Speed")
    MEL.connect_material_expressions(scalar(mat, "Slant", 0.08, -900, 680), "", wpo, "Slant")
    MEL.connect_material_property(wpo, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    ins = ["UV", "WP", "Cam", "Opacity", "L0", "L1", "L2", "L3", "H0", "H1", "H2", "H3"]
    op = custom(mat, RAIN_OPACITY, ins, -500, 0, "RainShape", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    MEL.connect_material_expressions(MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, -200), "", op, "UV")
    MEL.connect_material_expressions(MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -900, -130), "", op, "WP")
    MEL.connect_material_expressions(MEL.create_material_expression(mat, unreal.MaterialExpressionCameraPositionWS, -900, -60), "", op, "Cam")
    MEL.connect_material_expressions(scalar(mat, "Opacity", 0.22, -900, 0), "", op, "Opacity")
    for i in range(4):
        MEL.connect_material_expressions(vector(mat, f"ShelterLo{i}", (0, 0, -100000, 0), -1100, 60 + 70 * i), "", op, f"L{i}")
        MEL.connect_material_expressions(vector(mat, f"ShelterHi{i}", (0, 0, 0, 0), -900, 60 + 70 * i), "", op, f"H{i}")
    MEL.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.connect_material_property(vector(mat, "Color", (0.55, 0.6, 0.66, 1), -500, -200), "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.2, -500, -120), "", unreal.MaterialProperty.MP_ROUGHNESS)
    finish(mat, path)
    return mat


# ---------------------------------------------------------------------------------------------------------------
# Instances
# ---------------------------------------------------------------------------------------------------------------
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


def make_mi(parent, folder_path, name, textures=None, scalars=None, vectors=None):
    folder(folder_path)
    path = f"{folder_path}/{name}"
    mi = EAL.load_asset(path) if EAL.does_asset_exist(path) else tools.create_asset(
        name, folder_path, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", parent)
    for k, v in (textures or {}).items():
        MEL.set_material_instance_texture_parameter_value(mi, k, v if not isinstance(v, str) else EAL.load_asset(v))
    for k, v in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(mi, k, float(v))
    for k, v in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(v[0], v[1], v[2], v[3] if len(v) > 3 else 1.0))
    EAL.save_loaded_asset(mi)
    unreal.log(f"MOTEL: built {path}")
    return mi


def art(name, a=None, b=None, **scalars):
    """An instance of M_MotelSurface on one of the art-pack textures (no normal or ORM maps: flat, plain roughness)."""
    t = f"{TEX}/{a}"
    tx = {"BaseColorA": t, "BaseColorB": f"{TEX}/{b}" if b else t}
    vec = {}
    if "Tint" in scalars:
        vec["Tint"] = scalars.pop("Tint")
    sc = {"NormalStrength": 0.0}
    sc.update(scalars)
    return make_mi(SURFACE, MOTEL + "/Materials", name, tx, sc, vec)


def plain(name, rgb, rough, **scalars):
    """An untextured instance (white texture times Tint): porcelain, painted metal, rubber."""
    sc = {"NormalStrength": 0.0, "RoughnessMul": rough, "Variation": 0.03}
    sc.update(scalars)
    return make_mi(SURFACE, MOTEL + "/Materials", name, {}, sc, {"Tint": rgb})


def scan(name, a, b=None, **scalars):
    """An instance on downloaded scans (kept out of git); skipped if the download isn't in the project."""
    if a is None:
        unreal.log_warning(f"MOTEL: skipped {name} (its scan is not in the project)")
        return None
    b = b or a
    tx = {"BaseColorA": a[0], "NormalA": a[1], "ORMA": a[2], "BaseColorB": b[0], "NormalB": b[1], "ORMB": b[2]}
    vec = {}
    if "Tint" in scalars:
        vec["Tint"] = scalars.pop("Tint")
    return make_mi(SURFACE, SCANNED, name, tx, scalars, vec)


import_textures()
SURFACE = build_surface()
PANEL, DECAL, GLOW, GLASS, CRT = build_panel(), build_decal(), build_glow(), build_glass(), build_crt()
build_car_window()
RAIN = build_rain()

# Art-pack surfaces (committed).
art("MI_Motel_Carpet", "T_Motel_Carpet", TileCm=140, Tile2Cm=140, Mix=0.0, RoughnessMul=0.95, Grime=0.5, Saturation=0.8,
    Tint=(0.8, 0.78, 0.75))
art("MI_Motel_WoodPanel", "T_Motel_WoodPanel", TileCm=120, Tile2Cm=120, Mix=0.0, RoughnessMul=0.55, Grime=0.4, Streaks=0.3)
art("MI_Motel_Ceiling", "T_Motel_CeilingTiles", TileCm=120, Tile2Cm=120, Mix=0.0, RoughnessMul=0.95, Saturation=0.85)
art("MI_Motel_Linoleum", "T_Motel_Linoleum", TileCm=90, Tile2Cm=90, Mix=0.0, RoughnessMul=0.5, Grime=0.3)
art("MI_Motel_BlockTurquoise", "T_Motel_TurquoiseBlock", TileCm=120, Tile2Cm=150, Mix=0.4, RoughnessMul=0.85, Grime=0.8,
    Streaks=0.5, Wet=0.25, Saturation=0.85)
plain("MI_Motel_Porcelain", (0.72, 0.7, 0.64), 0.25, Grime=0.6, Streaks=0.4)
plain("MI_Motel_Rubber", (0.03, 0.03, 0.03), 0.8)
plain("MI_Motel_DarkMetal", (0.05, 0.05, 0.055), 0.4, Wet=0.4)   # painted / dirty: no bare-metal sheen
plain("MI_Motel_Fabric", (0.42, 0.38, 0.34), 0.95, Variation=0.12, Grime=0.3)
plain("MI_Motel_Mattress", (0.55, 0.5, 0.42), 0.9, Variation=0.15, Streaks=0.4)

# Scanned surfaces (local only).
paint_wall = scan_textures(f"{MS}/Painted_Concrete_Wall_ugkkedvlw/High/ugkkedvlw_tier_1/Materials/MI_ugkkedvlw")
scuffed = scan_textures(f"{MS}/Scuffed_Concrete_Floor_tjciagvn/High/tjciagvn_tier_1/Materials/MI_tjciagvn")
industrial = scan_textures(f"{MS}/Industrial_Concrete_Floor_sl2qedtp/High/sl2qedtp_tier_1/Materials/MI_sl2qedtp")
metal = scan_textures(f"{MS}/Metal_Sheet_uhwnbcqew/High/uhwnbcqew_tier_1/Materials/MI_uhwnbcqew")
gravel = scan_textures(f"{MS}/Gravel_omfrI0/High/omfrI0_tier_1/Materials/MI_omfrI0")

# Old cream stucco / painted block, wet low down and streaked from the overhangs.
scan("MI_MotelScan_WallExt", paint_wall, TileCm=220, Tile2Cm=280, Mix=0.6, Variation=0.12, Saturation=0.55,
     Tint=(1.05, 0.98, 0.82), Grime=1.0, Streaks=0.9, Wet=0.15)
scan("MI_MotelScan_WallInt", paint_wall, TileCm=220, Tile2Cm=280, Mix=0.6, Variation=0.1, Saturation=0.5,
     Tint=(1.0, 0.95, 0.82), Grime=0.6, Streaks=0.6, NormalStrength=0.6)
scan("MI_MotelScan_Overhang", paint_wall, TileCm=200, Tile2Cm=260, Mix=0.6, Variation=0.15, Saturation=0.5,
     Tint=(0.95, 0.92, 0.8), Streaks=1.0, Grime=0.0)
# Concrete walkways: the upper one wet at the open edge with shallow puddles, the ground one damp.
scan("MI_MotelScan_Walkway", scuffed or industrial, industrial or scuffed, TileCm=200, Tile2Cm=220, Mix=0.8, Variation=0.15,
     Saturation=0.4, Tint=(0.95, 0.93, 0.88), Wet=0.55, Puddle=0.28, PuddleScaleCm=160)
scan("MI_MotelScan_Stairs", scuffed or industrial, None, TileCm=150, Tile2Cm=190, Mix=0.7, Variation=0.2, Saturation=0.4,
     Tint=(0.9, 0.88, 0.84), Wet=0.8, Puddle=0.15, PuddleScaleCm=90, Grime=0.6, Streaks=0.4, FloorEveryCm=17)
# Old asphalt: the gravel scan small and dark, cracked concrete blended in, soaked, wide puddles.
scan("MI_MotelScan_Asphalt", gravel, industrial, TileCm=70, Tile2Cm=260, Mix=0.45, Variation=0.2, Saturation=0.3,
     Tint=(0.24, 0.24, 0.25), Wet=1.0, Puddle=0.38, PuddleScaleCm=420)
# Turquoise painted steel doors, chipped; rusty railings; dull roof flashing.
scan("MI_MotelScan_Door", metal, TileCm=120, Tile2Cm=150, Mix=0.5, Variation=0.15, Saturation=1.0, MetallicMul=0.0,
     RoughnessMul=0.8, Tint=(0.32, 0.95, 0.92), Grime=0.5, Streaks=0.5, NormalStrength=0.5)
scan("MI_MotelScan_Rail", metal, TileCm=60, Tile2Cm=80, Mix=0.7, Variation=0.3, Saturation=1.0, MetallicMul=0.2,
     RoughnessMul=1.2, Tint=(0.55, 0.32, 0.2), Wet=0.5, Streaks=0.8)
scan("MI_MotelScan_Metal", metal, TileCm=150, Tile2Cm=190, Mix=0.6, Variation=0.15, Wet=0.5, Streaks=0.5)
unreal.log("MOTEL: assets done")
