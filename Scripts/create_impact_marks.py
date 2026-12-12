# LIVE FEED - bullet marks (realism round 1: R0-36, R0-42). Two decals:
#   /Game/LiveFeed/Range/M_ImpactMark   the torn paper, chipped paint, splinters, lead splash... around a hit, from an atlas of
#                                      4 variants x 8 kinds (Scripts/make_range_art.py -> Import/Range/T_Impact_Marks_*.png).
#                                      Placed by ULFImpactDebrisSubsystem.
#   /Game/LiveFeed/Weapon/M_ImpactDecal the hole itself, and glass cracks (Scripts/create_range_assets.py; rebuilt here alone, because the
#                                      rest of that file belongs to other systems).
# Run: Scripts/lf_tool.sh py Scripts/create_impact_marks.py
import os

import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
RANGE, TEX = "/Game/LiveFeed/Range", "/Game/LiveFeed/Range/Tex"
HERE = os.path.dirname(os.path.abspath(__file__))


def texture(name, normal=False):
    if not EAL.does_directory_exist(TEX):
        EAL.make_directory(TEX)
    t = unreal.AssetImportTask()
    for k, v in (("filename", os.path.abspath(os.path.join(HERE, "..", "Import", "Range", name + ".png")).replace("\\", "/")),
                 ("destination_path", TEX), ("destination_name", name), ("automated", True), ("replace_existing", True), ("save", False)):
        t.set_editor_property(k, v)
    tools.import_asset_tasks([t])
    tx = EAL.load_asset(f"{TEX}/{name}")
    tx.set_editor_property("srgb", not normal)
    if normal:
        tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tx.set_editor_property("flip_green_channel", False)
    EAL.save_loaded_asset(tx)
    return tx


def build_picture_decal(name, color, normal, grid):
    path = f"{RANGE}/{name}"
    if EAL.does_asset_exist(path):
        m = EAL.load_asset(path)
        MEL.delete_all_material_expressions(m)
    else:
        m = tools.create_asset(name, RANGE, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    new = lambda cls, x, y: MEL.create_material_expression(m, cls, x, y)

    def scalar(n, v, y):
        e = new(unreal.MaterialExpressionScalarParameter, -1300, y)
        e.set_editor_property("parameter_name", n)
        e.set_editor_property("default_value", v)
        return e
    # The engine hands a decal U = its local Z and V = its local Y: turned so a picture stands upright when the decal's Z is up.
    c = new(unreal.MaterialExpressionCustom, -950, 0)
    c.set_editor_property("code", "return (float2(1.0 - UV.y, 1.0 - UV.x) + float2(CellU, CellV)) / float2(GridU, GridV);")
    c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    c.set_editor_property("description", "UprightUV")
    inputs = {"UV": new(unreal.MaterialExpressionTextureCoordinate, -1300, -100), "CellU": scalar("CellU", 0, 0), "CellV": scalar("CellV", 0, 80),
              "GridU": scalar("GridU", grid[0], 160), "GridV": scalar("GridV", grid[1], 240)}
    ins = []
    for k in inputs:
        i = unreal.CustomInput()
        i.set_editor_property("input_name", k)
        ins.append(i)
    c.set_editor_property("inputs", ins)
    for k, e in inputs.items():
        MEL.connect_material_expressions(e, "", c, k)

    def sample(n, tx, y, kind):
        s = new(unreal.MaterialExpressionTextureSampleParameter2D, -650, y)
        s.set_editor_property("parameter_name", n)
        s.set_editor_property("texture", tx)
        s.set_editor_property("sampler_type", kind)
        MEL.connect_material_expressions(c, "", s, "UVs")
        return s

    def mul(a, out, b, y):
        e = new(unreal.MaterialExpressionMultiply, -250, y)
        MEL.connect_material_expressions(a, out, e, "A")
        MEL.connect_material_expressions(b, "", e, "B")
        return e
    MP = unreal.MaterialProperty
    s = sample("D", color, -200, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    tint = new(unreal.MaterialExpressionVectorParameter, -650, -450)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    MEL.connect_material_property(mul(s, "RGB", tint, -200), "", MP.MP_BASE_COLOR)
    MEL.connect_material_property(mul(s, "A", scalar("Opacity", 1.0, 400), 0), "", MP.MP_OPACITY)
    MEL.connect_material_property(scalar("Rough", 0.9, 480), "", MP.MP_ROUGHNESS)
    if normal:
        MEL.connect_material_property(sample("N", normal, 200, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL), "", MP.MP_NORMAL)
        MEL.connect_material_property(scalar("Metal", 0.0, 560), "", MP.MP_METALLIC)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)
    unreal.log(f"LIVE FEED: built {path}")
    return m


def build_impact_decal():
    src = open(os.path.join(HERE, "create_range_assets.py"), encoding="utf-8").read()
    g = {"__name__": "range_assets_defs"}
    exec(compile(src.split("\nmaster = build_surface_master()")[0], "create_range_assets.py", "exec"), g)
    g["build_impact_decal"]()


if __name__ == "__main__":
    build_picture_decal("M_ImpactMark", texture("T_Impact_Marks_D"), texture("T_Impact_Marks_N", True), (4, 8))
    build_impact_decal()
    unreal.log("LIVE FEED: impact marks done")
