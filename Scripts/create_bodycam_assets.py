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
return saturate(col);
"""

PARAMS = {
    "K1": 0.25, "K2": 0.06, "Chroma": 0.75, "Vignette": 0.4, "EdgeSoft": 0.35,
    "Noise": 0.5, "Sharpen": 0.4, "Compression": 0.25, "HighlightClip": 0.6,
}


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


def _write_png16_rgb(filename, size, pixel_fn):
    """Writes a 16-bit RGB PNG with only the standard library (UE's Python has no PIL)."""
    import struct
    import zlib
    rows = bytearray()
    for y in range(size):
        rows.append(0)  # filter: none
        for x in range(size):
            v = max(0, min(65535, int(pixel_fn(x, y) * 65535.0 + 0.5)))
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
    """Dirty-lens bloom kernel: hot core, ~45 degree oil-smear streaks, faint milky veil that lifts blacks."""
    import math
    import os
    c = (KERNEL_SIZE - 1) / 2.0
    inv_sqrt2 = 1.0 / math.sqrt(2.0)

    def streak(along, across, length, width, amp):
        return amp * math.exp(-abs(along) / length) * math.exp(-(across * across) / (2.0 * width * width))

    def px(x, y):
        dx, dy = x - c, y - c
        r2 = dx * dx + dy * dy
        core = math.exp(-r2 / (2.0 * 1.2 * 1.2))
        # Main smear on one diagonal, weaker one on the other (real lens grime is uneven).
        d1_along, d1_across = (dx + dy) * inv_sqrt2, (dx - dy) * inv_sqrt2
        s = streak(d1_along, d1_across, 70.0, 1.6, 0.060) + streak(d1_along, d1_across, 22.0, 4.0, 0.030)
        s += streak(d1_across, d1_along, 40.0, 1.4, 0.022)
        veil = 0.0022 * math.exp(-r2 / (2.0 * 120.0 * 120.0)) + 0.010 * math.exp(-r2 / (2.0 * 14.0 * 14.0))
        return min(1.0, core + s + veil)

    out_dir = os.path.join(unreal.Paths.project_saved_dir(), "LiveFeed")
    os.makedirs(out_dir, exist_ok=True)
    png = os.path.join(out_dir, KERNEL_NAME + ".png")
    _write_png16_rgb(png, KERNEL_SIZE, px)

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", png)
    task.set_editor_property("destination_path", FOLDER)
    task.set_editor_property("destination_name", KERNEL_NAME)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    tools.import_asset_tasks([task])

    tex = EAL.load_asset(f"{FOLDER}/{KERNEL_NAME}")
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
build_settings(build_material())
