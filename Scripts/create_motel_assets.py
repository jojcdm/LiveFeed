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
    if not EAL.save_loaded_asset(mat, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {path}")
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
// Work in the same plane as the two scans. The old 0.13/cm Z term
// compressed a whole blend cell into 7.7 cm on vertical faces.
// Preserve the existing pattern phase on floors and puddles.
float2 patchUV = a.z >= max(a.x, a.y) ? WP.xy * 0.4 / max(Tile, 1.0) + WP.z * 0.13
                                      : uvA * 1.65;
float nz = M.fbm(patchUV);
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
// Rain on the puddles: three layers of cells of different size and turn. Every drop lands at a new spot with its own
// size and clock; two rings run out from it and die, so they overlap and never line up.
if (puddle > 0.0 && Rain > 0.0)
{
    float2 add = 0.0;
    for (int L = 0; L < 3; L++)
    {
        float cell = L == 0 ? 15.0 : (L == 1 ? 23.0 : 37.0);
        float an = 0.6 + L * 1.1;
        float2x2 rot = float2x2(cos(an), -sin(an), sin(an), cos(an));
        float2 g = mul(rot, WP.xy) / cell + L * 11.3;
        float2 id = floor(g);
        float tt = Time * lerp(0.7, 1.5, M.h2(id + 5.2)) + M.h2(id) * 17.0;
        float k = floor(tt), ph = tt - k;
        float2 o = float2(M.h2(id + k * 1.37 + 3.1), M.h2(id + k * 2.11 + 7.7)) * 0.5 - 0.25;
        float sz = lerp(0.2, 0.75, M.h2(id + k * 0.71 + 9.4));
        float2 f = frac(g) - 0.5 - o;
        float d = length(f) * cell;
        float r = ph * cell * 0.5 * sz + 0.3;
        float w = lerp(0.35, 0.9, ph);
        float ring = (exp(-pow((d - r) / w, 2.0)) - 0.6 * exp(-pow((d - r * 0.62) / w, 2.0))) * pow(1.0 - ph, 1.6);
        ring *= smoothstep(0.5, 0.36, max(abs(frac(g).x - 0.5), abs(frac(g).y - 0.5))) * step(0.3, M.h2(id + k * 3.3));
        add += mul(f / max(length(f), 1e-3), rot) * ring;
    }
    n.xy += float2(add.x, -add.y) * puddle * Rain * 0.55;   // world XY -> this projection's T (x) and B (-y)
}
n.z = sqrt(saturate(1.0 - dot(n.xy, n.xy)));
return normalize(T * n.x + B * n.y + Nw * max(n.z, 0.05));
"""

WHITE = "/Engine/EngineResources/WhiteSquareTexture"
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
// A whole-number hash: the sine one ran out of digits and drew rings. Scan lines fade before they get finer than a pixel (moire).
uint3 h = uint3(uint2(p), uint(Time * 30.0) % 65536u) * uint3(1597334677u, 3812015801u, 2798796415u);
uint q = (h.x ^ h.y ^ h.z) * 1597334677u;
q = (q ^ (q >> 15)) * 2246822519u;
float n = float(q >> 8) / 16777215.0;
n = n * n * 1.3;
float scan = 0.75 + 0.25 * sin(UV.y * 240.0 * 3.14159) * saturate(1.3 - 2.0 * fwidth(UV.y * 240.0));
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


GLASS_HLSL = r"""
// A motel window from outside at night: the glass reflects the lot (the surface stays smooth and dark), and behind it, by
// parallax, curtains with folds and a gap, or a bent blind, and a dim room past them. Everything is worked out from the
// pane's centre, so each window differs. Returns the colour seen through the glass; a lit room also glows.
struct W { float h(float2 c) { return frac(sin(dot(c, float2(127.1, 311.7))) * 43758.5453); }
 float n(float2 p) { float2 i = floor(p), f = frac(p); f = f*f*(3-2*f);
  return lerp(lerp(h(i), h(i+float2(1,0)), f.x), lerp(h(i+float2(0,1)), h(i+float2(1,1)), f.x), f.y); } };
W w;
float3 N3 = normalize(float3(VN.xy, 0.0));
float3 R = cross(float3(0, 0, 1), N3);
float3 V = normalize(WP - Cam);
float3 rel = WP - Obj;
float seed = w.h(floor(Obj.xy * 0.05) + floor(Obj.z * 0.01) * 7.0);
float into = max(-dot(V, N3), 0.08);
float2 p = float2(dot(rel, R), rel.z);
float2 dir = float2(dot(V, R), V.z) / into;
float2 c = p + dir * 9.0;                                   // the curtain hangs 9 cm behind the pane
float gapAt = lerp(-45.0, 45.0, w.h(float2(seed, 3.0)));
float gapW = lerp(1.5, 15.0, pow(w.h(float2(seed, 5.0)), 2.0)) * lerp(0.6, 1.5, saturate(0.5 - c.y / 120.0));
bool blind = seed > 0.62;
float3 cloth = lerp(float3(0.30, 0.24, 0.17), float3(0.20, 0.23, 0.20), w.h(float2(seed, 9.0)));
float cover, shade;
if (blind)
{
    float tilt = 2.0 * (w.h(float2(floor((c.y + 60.0) / 4.0), seed)) - 0.5);
    float missing = step(0.93, w.h(float2(floor((c.y + 60.0) / 4.0), seed + 2.0)));
    float y = frac((c.y + c.x * 0.006 * tilt + 60.0) / 4.0);
    cover = smoothstep(0.02, 0.10, y) * smoothstep(0.80, 0.70, y) * (1.0 - missing);
    shade = 0.45 + 0.75 * y;
    cloth = float3(0.34, 0.32, 0.27);
}
else
{
    float f = c.x * 0.42 + 2.2 * w.n(float2(c.x * 0.07, c.y * 0.012) + seed * 9.0);
    shade = 0.42 + 0.58 * pow(0.5 + 0.5 * sin(f), 0.8) * (0.8 + 0.4 * w.n(float2(c.x * 0.5, c.y * 0.02)));
    cover = smoothstep(gapW, gapW + 1.5, abs(c.x - gapAt));
}
// The room: a box 360 wide, 250 high, 420 deep; its back wall, floor and one bright thing on the far side.
float tx = ((dir.x > 0 ? 180.0 : -180.0) - p.x) / (abs(dir.x) < 1e-3 ? 1e-3 : dir.x);
float tz = ((dir.y > 0 ? 95.0 : -150.0) - p.y) / (abs(dir.y) < 1e-3 ? 1e-3 : dir.y);
float t = min(min(tx, tz), 420.0);
float2 q = p + dir * t;
float lamp = exp(-dot(q - float2(95, -40), q - float2(95, -40)) / 9000.0) * (t / 420.0);
float3 room = float3(0.10, 0.085, 0.065) * lerp(1.0, 0.35, t / 420.0);
float3 glowRoom = float3(1.0, 0.60, 0.28) * (0.10 + 1.6 * lamp) + float3(1.0, 0.75, 0.45) * 5.0 * step(length((q - float2(95, -30)) / float2(16, 12)), 1.0) * step(419.0, t);
float through = lerp(0.35, 1.15, shade) * (0.55 + 0.6 * exp(-dot(c - float2(60, -25), c - float2(60, -25)) / 5000.0));
float dirt = w.n(p * 0.05 + seed * 30.0) * 0.5 + w.n(float2(p.x * 0.3, p.y * 0.02)) * 0.5;
Glow3 = lerp(glowRoom, CurtainColor * through * (blind ? 0.55 : 0.8), cover) * CurtainGlow;
Rough = lerp(0.04, 0.22, smoothstep(0.45, 0.8, dirt));
return lerp(room, cloth * shade, cover) * lerp(0.55, 0.7, dirt) + 0.012 * dirt;
"""


def build_glass():
    path = f"{MOTEL}/M_MotelGlass"
    mat = new_material(MOTEL, "M_MotelGlass")
    c = custom(mat, GLASS_HLSL, ["WP", "VN", "Cam", "Obj", "CurtainColor", "CurtainGlow"], -500, 0, "WindowBehindGlass")
    outs = []
    for n, t in (("Glow3", unreal.CustomMaterialOutputType.CMOT_FLOAT3), ("Rough", unreal.CustomMaterialOutputType.CMOT_FLOAT1)):
        o = unreal.CustomOutput()
        o.set_editor_property("output_name", n)
        o.set_editor_property("output_type", t)
        outs.append(o)
    c.set_editor_property("additional_outputs", outs)
    for n, e in (("WP", MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -900, -300)),
                 ("VN", MEL.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -900, -240)),
                 ("Cam", MEL.create_material_expression(mat, unreal.MaterialExpressionCameraPositionWS, -900, -180)),
                 ("Obj", MEL.create_material_expression(mat, unreal.MaterialExpressionObjectPositionWS, -900, -120)),
                 ("CurtainColor", vector(mat, "CurtainColor", (1.0, 0.62, 0.32, 1), -900, 0)),
                 ("CurtainGlow", scalar(mat, "CurtainGlow", 0.0, -900, 80))):
        if not MEL.connect_material_expressions(e, "", c, n):
            raise RuntimeError("MOTEL: M_MotelGlass: no link for " + n)
    if not (MEL.connect_material_property(c, "return", unreal.MaterialProperty.MP_BASE_COLOR) or MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)):
        raise RuntimeError("MOTEL: M_MotelGlass: no colour output")
    for n, p in (("Glow3", unreal.MaterialProperty.MP_EMISSIVE_COLOR), ("Rough", unreal.MaterialProperty.MP_ROUGHNESS)):
        if not MEL.connect_material_property(c, n, p):
            raise RuntimeError("MOTEL: M_MotelGlass: no output " + n)
    MEL.connect_material_property(scalar(mat, "Specular", 0.6, -500, 260), "", unreal.MaterialProperty.MP_SPECULAR)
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


# Rain (2026-12-11): each instance is a 1 cm square somewhere in a box; the vertex shader wraps it round the camera, lets
# it fall and stretches it into a streak that faces the lens, never thinner than a pixel and a bit (thinner ones are drawn
# wider and fainter). Drawn after motion blur, so temporal anti-aliasing can't average the streaks away.
RAIN_WPO = r"""
float3 V = float3(Wind.x, Wind.y, -1.0);
float sp = Speed * lerp(0.8, 1.2, frac(Rnd * 17.31));
V.xy += 0.02 * float2(sin(Rnd * 91.0), cos(Rnd * 57.0));
float3 P = CenterWS + V * sp * frac(Time / 512.0) * 512.0;
P = Cam + (frac((P - Cam) / Box + 0.5) - 0.5) * Box;
float3 F = normalize(V);
float3 R = normalize(cross(F, P - Cam) + float3(1e-4, 0, 0));
float d = length(P - Cam);
float w = max(Width, d * 0.00165);
return P + R * (UV.x - 0.5) * w * 2.0 + F * (UV.y - 0.5) * Len * lerp(0.7, 1.25, frac(Rnd * 7.7)) - WP;
"""

# Light on a drop: what reaches it, times a strong forward lobe (a drop between you and a lamp flares, one lit from your
# side barely shows). Shared by the streaks and the splashes.
RAIN_LIGHT = r"""
float4 LP[8] = { LP0, LP1, LP2, LP3, LP4, LP5, LP6, LP7 };
float4 LD[8] = { LD0, LD1, LD2, LD3, LD4, LD5, LD6, LD7 };
float3 LC[8] = { LC0.rgb, LC1.rgb, LC2.rgb, LC3.rgb, LC4.rgb, LC5.rgb, LC6.rgb, LC7.rgb };
float3 ToCam = normalize(Cam - WP);
float3 E = Ambient.rgb;
for (int i = 0; i < 8; i++)
{
    if (LP[i].w <= 0.0) continue;
    float3 d = WP - LP[i].xyz;
    float r2 = max(dot(d, d), 900.0);
    float3 n = d / sqrt(r2);
    float cone = LD[i].w > 0.5 ? smoothstep(0.08, 0.45, dot(n, LD[i].xyz)) : 1.0;
    float f = saturate(dot(n, ToCam));
    E += LC[i] * (LP[i].w * 1e4 / r2) * cone * (0.10 + 0.30 * f * f + 2.2 * pow(f, 14.0)) * saturate(1.0 - r2 / 1.2e7);
}
if (BP.w > 0.0)
{
    float3 d = WP - BP.xyz;
    float r2 = max(dot(d, d), 2500.0);
    float c = dot(d / sqrt(r2), BD.xyz);
    E += float3(0.95, 0.98, 1.0) * (BP.w * 1e4 / r2) * smoothstep(BD.w, lerp(BD.w, 1.0, 0.75), c) * BeamGain;
}
"""

SHELTER = r"""
float3 Lo[8] = { L0, L1, L2, L3, L4, L5, L6, L7 };
float3 Hi[8] = { H0, H1, H2, H3, H4, H5, H6, H7 };
for (int k = 0; k < 8; k++)
{
    if (WP.x > Lo[k].x && WP.x < Hi[k].x && WP.y > Lo[k].y && WP.y < Hi[k].y && WP.z < Lo[k].z) a = 0.0;
}
// Behind a wall: after motion blur the hardware depth test does not hold, and the rain outside showed through room 205's walls (E2-03).
if (PD > SD + 3.0) a = 0.0;
"""

RAIN_COLOR = r"""
float x = abs(UV.x * 2.0 - 1.0);
float a = exp(-x * x * 5.0) * smoothstep(0.0, 0.25, UV.y) * smoothstep(1.0, 0.6, UV.y);
float d = length(WP - Cam);
a *= Width / max(Width, d * 0.00165);                                   // wider than the drop: fainter
// Crossfade around 70–100% of the inner radius. The old far layer
// reached full weight at 534 cm, after the near layer vanished at 450.
a *= smoothstep(NearFade, NearFade + max(45.0, NearFade * (3.0 / 7.0)), d)
   * (1.0 - smoothstep(FarFade * 0.70, FarFade, d));
a *= lerp(0.35, 1.0, frac(Rnd * 5.3));
""" + SHELTER + r"""
if (a < 0.002) return 0.0;
""" + RAIN_LIGHT + r"""
return E * a * Gain;
"""

# A drop landing: for ~0.16 s a low crown of beads and a flash of wet, 3-7 cm, then it starts again somewhere else.
SPLASH_WPO = r"""
float t = Time * 1.9 + Rnd * 61.0;
float n = floor(t);
float2 h = frac(sin(float2(n * 12.9898 + Rnd * 311.7, n * 78.233 + Rnd * 173.3)) * 43758.5453);
float3 P = float3(CenterWS.xy + h * Box.xy, GroundZ);
P.xy = Cam.xy + (frac((P.xy - Cam.xy) / Box.xy + 0.5) - 0.5) * Box.xy;
float3 R = normalize(cross(float3(0, 0, 1), P - Cam) + float3(1e-4, 0, 0));
float s = lerp(2.2, 5.5, frac(Rnd * 7.7 + n * 0.37));
return P + R * (UV.x - 0.5) * 2.0 * s + float3(0, 0, 1) * (1.0 - UV.y) * 1.5 * s - WP;
"""

SPLASH_COLOR = r"""
float t = frac(Time * 1.9 + Rnd * 61.0) / 0.32;
if (t > 1.0) return 0.0;
float2 q = float2(UV.x * 2.0 - 1.0, (1.0 - UV.y) * 1.5);
float a = exp(-(q.x * q.x * 5.0 + q.y * q.y * 90.0)) * (1.0 - t) * 0.8;
for (int j = 0; j < 6; j++)
{
    float g = frac(Rnd * (13.7 + j * 5.1) + j * 0.29);
    float vx = (j - 2.5) * 0.36 + (g - 0.5) * 0.3, vy = 2.0 + 1.6 * g;
    float2 b = float2(vx * t, max(vy * t - 3.4 * t * t, 0.0));
    float2 e = (q - b) / float2(0.055, 0.11);
    a += exp(-dot(e, e)) * (1.0 - t * 0.6);
}
float d = length(WP - Cam);
a *= smoothstep(40.0, 110.0, d) * smoothstep(0.5 * Box.x, 0.25 * Box.x, d);
""" + SHELTER + r"""
if (a < 0.004) return 0.0;
""" + RAIN_LIGHT + r"""
return E * a * Gain;
"""


def rain_material(name, wpo_code, color_code, scalars, gain):
    path = f"{MOTEL}/{name}"
    # Preserve existing Round 1 additive materials and their references.
    if EAL.does_asset_exist(path) and EAL.load_asset(path).get_editor_property("blend_mode") != unreal.BlendMode.BLEND_ADDITIVE:
        raise RuntimeError(f"Legacy non-additive material at {path}. Migrate separately.")
    mat = new_material(MOTEL, name)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    for v in ("MTP_AFTER_MOTION_BLUR", "MTP_AFTER_DOF"):
        if hasattr(unreal.MaterialTranslucencyPass, v):
            mat.set_editor_property("translucency_pass", getattr(unreal.MaterialTranslucencyPass, v))
            break
    node = lambda cls, y: MEL.create_material_expression(mat, cls, -900, y)
    base = {"UV": node(unreal.MaterialExpressionTextureCoordinate, -300), "Time": node(unreal.MaterialExpressionTime, -240),
            "Cam": node(unreal.MaterialExpressionCameraPositionWS, -180), "Rnd": node(unreal.MaterialExpressionPerInstanceRandom, -120)}
    # Wrap a single pivot. Using each corner as its own pivot leaks the
    # source plane into the apparent width and splits quads at box seams.
    zero = node(unreal.MaterialExpressionConstant3Vector, -570)
    zero.set_editor_property("constant", unreal.LinearColor(0, 0, 0, 0))
    center = node(unreal.MaterialExpressionTransformPosition, -440)
    space = unreal.MaterialPositionTransformSource
    center.set_editor_property("transform_source_type", space.TRANSFORMPOSSOURCE_INSTANCE)
    center.set_editor_property("transform_type", space.TRANSFORMPOSSOURCE_WORLD)
    if not MEL.connect_material_expressions(zero, "", center, ""):
        raise RuntimeError("Rain instance pivot unavailable")
    wp_vs = node(unreal.MaterialExpressionWorldPosition, -60)
    wp_vs.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    wp_ps = node(unreal.MaterialExpressionWorldPosition, 0)
    depth = {"SD": node(unreal.MaterialExpressionSceneDepth, 60), "PD": node(unreal.MaterialExpressionPixelDepth, 120)}
    par = {"Box": vector(mat, "Box", (900, 900, 700, 0), -1100, 60), "Wind": vector(mat, "Wind", (0.10, -0.05, 0, 0), -1100, 120)}
    for i, (k, n, v) in enumerate(scalars + [("Gain", "Gain", gain), ("BeamGain", "BeamGain", 0.30)]):
        par[k] = scalar(mat, n, v, -1100, 180 + 60 * i)
    lit = {"Ambient": vector(mat, "Ambient", (0.5, 0.42, 0.36, 0), -1300, 0), "BP": rgba(mat, vector(mat, "BeamPos", (0, 0, 0, 0), -1300, 60), -1150, 60),
           "BD": rgba(mat, vector(mat, "BeamDir", (1, 0, 0, 1), -1300, 120), -1150, 120)}
    for i in range(8):
        lit[f"LP{i}"] = rgba(mat, vector(mat, f"LampPos{i}", (0, 0, 0, 0), -1500, 60 * i), -1350, 60 * i)
        lit[f"LD{i}"] = rgba(mat, vector(mat, f"LampDir{i}", (0, 0, -1, 0), -1700, 60 * i), -1550, 60 * i)
        lit[f"LC{i}"] = vector(mat, f"LampColor{i}", (1, 1, 1, 1), -1900, 60 * i)
        lit[f"L{i}"] = vector(mat, f"ShelterLo{i}", (0, 0, -100000, 0), -2100, 60 * i)
        lit[f"H{i}"] = vector(mat, f"ShelterHi{i}", (0, 0, 0, 0), -2300, 60 * i)

    def wire(code, src, desc, y):
        import re
        names = [n for n in src if re.search(r"\b%s\b" % n, code)]
        c = custom(mat, code, names, -400, y, desc)
        for n in names:
            if not MEL.connect_material_expressions(src[n], "", c, n):
                raise RuntimeError(f"MOTEL: {name}: no link for {n}")
        return c
    MEL.connect_material_property(wire(wpo_code, dict(base, WP=wp_vs, CenterWS=center, **par), "Move", 400), "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    MEL.connect_material_property(wire(color_code, dict(base, WP=wp_ps, **par, **lit, **depth), "Light", 0), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(mat, path)
    return mat


def build_rain():
    rain_material("M_MotelSplash", SPLASH_WPO, SPLASH_COLOR, [("GroundZ", "GroundZ", 0.5)], 0.06)
    return rain_material("M_MotelRain", RAIN_WPO, RAIN_COLOR, [("Width", "WidthCm", 0.22), ("Len", "LengthCm", 20.0), ("Speed", "Speed", 820.0),
                         ("NearFade", "NearFade", 25.0), ("FarFade", "FarFade", 450.0)], 0.09)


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
