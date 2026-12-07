# LIVE FEED - creates the bodycam lens material and the DA_Bodycam tuning asset. Safe to re-run.
import unreal

FOLDER = "/Game/LiveFeed/Bodycam"
MAT_NAME = "M_BodycamLens"
DA_NAME = "DA_Bodycam"

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

LENS_HLSL = r"""
float2 inv = View.ViewSizeAndInvSize.zw;
float aspect = View.ViewSizeAndInvSize.x * inv.y;
float2 c = UV - 0.5;
float2 p = float2(c.x * aspect, c.y);
float r2 = dot(p, p);
float rc2 = 0.25 * aspect * aspect + 0.25;
float f  = 1.0 + K1 * r2  + K2 * r2  * r2;
float fc = 1.0 + K1 * rc2 + K2 * rc2 * rc2;
float2 d = c * (f / fc);
float rn = saturate(r2 / rc2);
float ca = Chroma * 0.004 * rn;
float2 uvR = d * (1.0 + ca) + 0.5;
float2 uvG = d + 0.5;
float2 uvB = d * (1.0 - ca) + 0.5;
float3 col;
col.r = SceneTextureLookup(ViewportUVToBufferUV(uvR), 14, false).r;
col.g = SceneTextureLookup(ViewportUVToBufferUV(uvG), 14, false).g;
col.b = SceneTextureLookup(ViewportUVToBufferUV(uvB), 14, false).b;
float2 px = inv * (1.0 + EdgeSoft * 3.0 * rn);
float3 n0 = SceneTextureLookup(ViewportUVToBufferUV(uvG + float2(px.x, 0)), 14, false).rgb;
float3 n1 = SceneTextureLookup(ViewportUVToBufferUV(uvG - float2(px.x, 0)), 14, false).rgb;
float3 n2 = SceneTextureLookup(ViewportUVToBufferUV(uvG + float2(0, px.y)), 14, false).rgb;
float3 n3 = SceneTextureLookup(ViewportUVToBufferUV(uvG - float2(0, px.y)), 14, false).rgb;
float3 blur = (n0 + n1 + n2 + n3) * 0.25;
float sharpAmt = Sharpen * (1.0 - rn) - EdgeSoft * rn * 1.5;
col = max(col + (col - blur) * sharpAmt, 0.0);
float luma = dot(col, float3(0.2126, 0.7152, 0.0722));
float knee = 1.0 - HighlightClip * 0.35;
col = lerp(col, float3(1,1,1), saturate((luma - knee) / max(1.0 - knee, 0.01)) * HighlightClip);
float2 blockUV = (floor(UV * View.ViewSizeAndInvSize.xy / 8.0) * 8.0 + 4.0) * inv;
float2 bd = (blockUV - 0.5) * (f / fc) + 0.5;
float3 blockCol = SceneTextureLookup(ViewportUVToBufferUV(bd), 14, false).rgb;
float flat = saturate(1.0 - length(col - blur) * 12.0);
float darkness = saturate(1.0 - luma * 3.0);
col = lerp(col, lerp(col, blockCol, 0.5), Compression * flat * darkness);
float2 pix = floor(UV * View.ViewSizeAndInvSize.xy);
float t = frac(FrameTime * 0.37) * 1000.0;
float nL = frac(sin(dot(pix + t, float2(12.9898, 78.233))) * 43758.5453) - 0.5;
float nC = frac(sin(dot(pix + t * 1.7, float2(39.3468, 11.135))) * 24634.6345) - 0.5;
float noiseAmt = Noise * 0.09 * lerp(1.0, 0.35, saturate(luma * 1.5));
col += nL * noiseAmt + float3(nC, -nC * 0.5, nC * 0.3) * noiseAmt * 0.4;
col *= 1.0 - Vignette * pow(rn, 1.6) * 0.85;
// Muzzle flash caught by the rolling shutter: only rows exposing during the ~2 ms flash saw it.
// The flash light is lit for the whole rendered frame, so rows outside the band are pulled back down.
float edge = 0.025;
float band = smoothstep(FlashTop - edge, FlashTop + edge, UV.y) * (1.0 - smoothstep(FlashBottom - edge, FlashBottom + edge, UV.y));
float fb = saturate(FlashBand);
col *= lerp(1.0 - 0.45 * fb, 1.0 + 0.35 * fb, band);
col += float3(0.10, 0.06, 0.02) * fb * band * (1.0 - saturate(luma));
return saturate(col);
"""

PARAMS = {
    "K1": 0.25, "K2": 0.06, "Chroma": 0.5, "Vignette": 0.4, "EdgeSoft": 0.12,
    "Noise": 0.3, "Sharpen": 0.3, "Compression": 0.08, "HighlightClip": 0.6,
    "FlashBand": 0.0, "FlashTop": 0.0, "FlashBottom": 1.0,
}

WEAPON_FOLDER = "/Game/LiveFeed/Weapon"
FLAME_NAME = "M_MuzzleFlame"


def build_flame_material():
    # Additive, unlit flame core for the muzzle flash mesh: hot centre, soft fading edge.
    if not EAL.does_directory_exist(WEAPON_FOLDER):
        EAL.make_directory(WEAPON_FOLDER)
    path = f"{WEAPON_FOLDER}/{FLAME_NAME}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(FLAME_NAME, WEAPON_FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)

    custom = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, -300, 0)
    custom.set_editor_property("code", r"""
float facing = saturate(abs(dot(normalize(N), normalize(V))));
float core = pow(facing, 2.5);
float3 hot = float3(1.0, 0.82, 0.55);
float3 outer = float3(1.0, 0.42, 0.10);
return lerp(outer, hot, core) * core * Brightness * FlashIntensity;
""")
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ins = []
    for n in ["N", "V", "Brightness", "FlashIntensity"]:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        ins.append(ci)
    custom.set_editor_property("inputs", ins)
    normal = MEL.create_material_expression(mat, unreal.MaterialExpressionPixelNormalWS, -700, -100)
    MEL.connect_material_expressions(normal, "", custom, "N")
    cam = MEL.create_material_expression(mat, unreal.MaterialExpressionCameraVectorWS, -700, 0)
    MEL.connect_material_expressions(cam, "", custom, "V")
    for i, (name, default) in enumerate([("Brightness", 30.0), ("FlashIntensity", 1.0)]):
        p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 100 + 80 * i)
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", default)
        MEL.connect_material_expressions(p, "", custom, name)
    MEL.connect_material_property(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    unreal.log(f"LIVE FEED: built {path}")


def ensure_folder():
    if not EAL.does_directory_exist(FOLDER):
        EAL.make_directory(FOLDER)


def build_material():
    path = f"{FOLDER}/{MAT_NAME}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(MAT_NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())

    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)

    custom = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, -300, 0)
    custom.set_editor_property("code", LENS_HLSL)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property("description", "BodycamLens")

    names = ["UV", "FrameTime", "SceneDummy"] + list(PARAMS.keys())
    inputs = []
    for n in names:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        inputs.append(ci)
    custom.set_editor_property("inputs", inputs)

    screen = MEL.create_material_expression(mat, unreal.MaterialExpressionScreenPosition, -700, -200)
    MEL.connect_material_expressions(screen, "ViewportUV", custom, "UV")

    time = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -700, -100)
    MEL.connect_material_expressions(time, "", custom, "FrameTime")

    # A SceneTexture node must exist in the graph for SceneTextureLookup to compile.
    scene = MEL.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -700, 0)
    scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    mask = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -550, 0)
    mask.set_editor_property("r", True)
    MEL.connect_material_expressions(scene, "Color", mask, "")
    MEL.connect_material_expressions(mask, "", custom, "SceneDummy")

    y = 100
    for name, default in PARAMS.items():
        p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, y)
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", default)
        p.set_editor_property("group", "Bodycam")
        MEL.connect_material_expressions(p, "", custom, name)
        y += 80

    MEL.connect_material_property(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    unreal.log(f"LIVE FEED: built {path}")
    return mat


def find_asset(class_names, name_contains):
    # Keywords are in priority order: the first keyword with any match wins.
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    candidates = [d for d in reg.get_assets_by_path("/Game", recursive=True)
                  if str(d.asset_class_path.asset_name) in class_names]
    for k in name_contains:
        for data in candidates:
            if k.lower() in str(data.asset_name).lower():
                return data.get_asset()
    return None


def build_settings(mat):
    path = f"{FOLDER}/{DA_NAME}"
    if EAL.does_asset_exist(path):
        da = EAL.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.LFBodycamSettings)
        da = tools.create_asset(DA_NAME, FOLDER, unreal.LFBodycamSettings, factory)

    da.set_editor_property("lens_material", mat)

    if not da.get_editor_property("body_mesh"):
        body = find_asset(["SkeletalMesh"], ["SKM_Manny_Simple", "SKM_Manny", "SKM_Quinn"])
        if body:
            da.set_editor_property("body_mesh", body)
            unreal.log(f"LIVE FEED: body mesh = {body.get_path_name()}")
    if not da.get_editor_property("body_anim_class"):
        abp = find_asset(["AnimBlueprint"], ["ABP_Unarmed", "ABP_Manny", "ABP_Quinn"])
        if abp:
            da.set_editor_property("body_anim_class", abp.generated_class())
            unreal.log(f"LIVE FEED: anim = {abp.get_path_name()}")
    current_rifle = da.get_editor_property("rifle_mesh")
    if not current_rifle or "Pistol" in current_rifle.get_name():
        rifle = find_asset(["SkeletalMesh"], ["Rifle", "SKM_AR", "Pistol"])
        if rifle:
            da.set_editor_property("rifle_mesh", rifle)
            unreal.log(f"LIVE FEED: rifle = {rifle.get_path_name()}")

    kernel = build_streak_kernel()
    if kernel:
        da.set_editor_property("bloom_kernel", kernel)

    EAL.save_loaded_asset(da)
    unreal.log(f"LIVE FEED: saved {path}")


KERNEL_NAME = "T_BodycamStreakKernel"
KERNEL_SIZE = 512


# How the kernel is stored: the centre pixel is the sharp image (value 1.0) and the streaks/glare
# around it add up to SCATTER_SUM. UE scales that scatter by BloomConvolutionScatterDispersion
# (DA_Bodycam "Streak Scatter"), so the texture can hold the streaks at good 16-bit precision.
KERNEL_SCATTER_SUM = 1.0


def _write_png16_rgb(filename, size, values):
    """Writes a 16-bit RGB PNG with only the standard library (UE's Python has no PIL); values is row-major."""
    import struct
    import zlib
    rows = bytearray()
    for y in range(size):
        rows.append(0)  # filter: none
        for x in range(size):
            v = max(0, min(65535, int(values[y * size + x] * 65535.0 + 0.5)))
            rows += struct.pack(">HHH", v, v, v)

    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    with open(filename, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 16, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(bytes(rows), 6)))
        f.write(chunk(b"IEND", b""))


def build_streak_kernel():
    """Dirty-lens bloom kernel: sharp centre, ~45 degree oil-smear streaks, a little milky glare."""
    import math
    import os
    n = KERNEL_SIZE
    c = n // 2
    inv_sqrt2 = 1.0 / math.sqrt(2.0)

    def streak(along, across, length, width):
        return math.exp(-abs(along) / length) * math.exp(-(across * across) / (2.0 * width * width))

    # Each part is normalised to sum 1, then weighted by its share of the scatter energy.
    parts = [
        (0.42, lambda dx, dy: streak((dx + dy) * inv_sqrt2, (dx - dy) * inv_sqrt2, 90.0, 1.3)),   # main smear
        (0.14, lambda dx, dy: streak((dx + dy) * inv_sqrt2, (dx - dy) * inv_sqrt2, 30.0, 4.0)),   # its soft body
        (0.12, lambda dx, dy: streak((dx - dy) * inv_sqrt2, (dx + dy) * inv_sqrt2, 45.0, 1.2)),   # weaker cross smear
        (0.22, lambda dx, dy: math.exp(-(dx * dx + dy * dy) / (2.0 * 8.0 * 8.0))),                 # glow round lights
        (0.10, lambda dx, dy: math.exp(-(dx * dx + dy * dy) / (2.0 * 30.0 * 30.0))),               # milky veil
    ]
    values = [0.0] * (n * n)
    for share, fn in parts:
        g = [fn(x - c, y - c) for y in range(n) for x in range(n)]
        g[c * n + c] = 0.0
        k = share * KERNEL_SCATTER_SUM / sum(g)
        for i, v in enumerate(g):
            values[i] += v * k
    values[c * n + c] = 1.0

    out_dir = os.path.join(unreal.Paths.project_saved_dir(), "LiveFeed")
    os.makedirs(out_dir, exist_ok=True)
    png = os.path.join(out_dir, KERNEL_NAME + ".png")
    _write_png16_rgb(png, n, values)

    kernel_path = f"{FOLDER}/{KERNEL_NAME}"

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", png)
    task.set_editor_property("destination_path", FOLDER)
    task.set_editor_property("destination_name", KERNEL_NAME)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    tools.import_asset_tasks([task])

    imported = list(task.get_editor_property("imported_object_paths") or [])
    tex = EAL.load_asset(kernel_path) if imported else None
    if not tex:
        unreal.log_error("LIVE FEED: streak kernel import failed")
        return None
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_HDR)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property("never_stream", True)
    EAL.save_loaded_asset(tex)
    unreal.log(f"LIVE FEED: built {FOLDER}/{KERNEL_NAME}")
    return tex


ensure_folder()
build_flame_material()
build_settings(build_material())
