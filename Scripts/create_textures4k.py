# LIVE FEED - Jack's 4K texture packs (Poly Haven CC0 + a custom range pack), for side-by-side trials.
#
# Source: the zips from Downloads, extracted to C:/Dev/LiveFeed_Art/Textures (outside the repo). Imported to
# /Game/Textures4K/<Name>/ (Content/Textures4K is kept out of git, like the Fab downloads) with the packs' own settings:
#   _D    base colour, sRGB on (decal _D.png keeps its alpha: opacity)
#   _N    DirectX normal map, normal-map compression, sRGB off
#   _ARM  masks, sRGB off: R ambient occlusion, G roughness, B metallic
# Then:
#   M_Prop4K       UV-mapped PBR surface for the downloaded prop meshes (booth mats, divider facing, baffle sheet).
#   M_Decal4K      deferred decal: _D rgb + alpha, _N, _ARM roughness; TileU / TileV repeat it along the decal.
#   /Game/Textures4K/Range/A and /B   candidate sets for the range. ALFRangeManager loads one with -RangeSet=A (or B)
#                  instead of /Game/LiveFeed/Range/Scanned; a slot a set leaves out keeps the current surface.
#   /Game/Textures4K/Motel            candidate instances of M_MotelSurface for the motel slice.
# Safe to re-run; textures already imported are kept (pass -Reimport to the commandlet to import them again).
# Run: UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=Scripts/create_textures4k.py
import os
import unreal

SRC = "C:/Dev/LiveFeed_Art/Textures"
DST = "/Game/Textures4K"
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
REIMPORT = "-reimport" in unreal.SystemLibrary.get_command_line().lower()


def folder(p):
    if not EAL.does_directory_exist(p):
        EAL.make_directory(p)


def find_sets():
    """{Name: {"D": path, "N": path, "ARM": path}} for every T_<Name>_(4K|2K)_<kind> file under SRC."""
    out = {}
    for root, _, files in os.walk(SRC):
        for f in files:
            if not f.startswith("T_"):
                continue
            stem, ext = os.path.splitext(f)
            parts = stem.split("_")
            if len(parts) < 4 or parts[-2] not in ("4K", "2K") or parts[-1] not in ("D", "N", "ARM"):
                continue
            name = "_".join(parts[1:-2])
            out.setdefault(name, {})[parts[-1]] = os.path.join(root, f).replace("\\", "/")
    return out


def import_set(name, files):
    path = f"{DST}/{name}"
    folder(path)
    tasks = []
    for kind, src in files.items():
        stem = os.path.splitext(os.path.basename(src))[0]
        if EAL.does_asset_exist(f"{path}/{stem}") and not REIMPORT:
            continue
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", src)
        t.set_editor_property("destination_path", path)
        t.set_editor_property("destination_name", stem)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("automated", True)
        t.set_editor_property("save", False)
        tasks.append(t)
    if tasks:
        tools.import_asset_tasks(tasks)
    got = {}
    for kind, src in files.items():
        stem = os.path.splitext(os.path.basename(src))[0]
        tx = EAL.load_asset(f"{path}/{stem}")
        if not tx:
            unreal.log_warning(f"TEX4K: failed to import {src}")
            continue
        if kind == "N":
            tx.set_editor_property("srgb", False)
            tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tx.set_editor_property("flip_green_channel", False)
        elif kind == "ARM":
            tx.set_editor_property("srgb", False)
            tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        else:
            tx.set_editor_property("srgb", True)
        EAL.save_loaded_asset(tx)
        got[kind] = tx
    unreal.log(f"TEX4K: {name}: {sorted(got)}")
    return got


def new_material(path_dir, name):
    folder(path_dir)
    path = f"{path_dir}/{name}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, path_dir, unreal.Material, unreal.MaterialFactoryNew())
    return mat


def scalar(mat, name, default, x, y):
    p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    p.set_editor_property("parameter_name", name)
    p.set_editor_property("default_value", default)
    return p


def sample(mat, name, tex, kind, uv, x, y):
    s = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    s.set_editor_property("parameter_name", name)
    s.set_editor_property("texture", tex)
    s.set_editor_property("sampler_type", {"D": unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
                                           "N": unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
                                           "ARM": unreal.MaterialSamplerType.SAMPLERTYPE_MASKS}[kind])
    MEL.connect_material_expressions(uv, "", s, "UVs")
    return s


def tiled_uv(mat, x, y):
    tc = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, x - 400, y)
    tile = MEL.create_material_expression(mat, unreal.MaterialExpressionAppendVector, x - 250, y + 80)
    MEL.connect_material_expressions(scalar(mat, "TileU", 1.0, x - 550, y + 60), "", tile, "A")
    MEL.connect_material_expressions(scalar(mat, "TileV", 1.0, x - 550, y + 130), "", tile, "B")
    uv = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, x - 100, y)
    MEL.connect_material_expressions(tc, "", uv, "A")
    MEL.connect_material_expressions(tile, "", uv, "B")
    return uv


def channel(mat, src, ch, x, y):
    m = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x, y)
    for c in "rgba":
        m.set_editor_property(c, c == ch)
    MEL.connect_material_expressions(src, "", m, "")
    return m


def mul(mat, a, b, x, y):
    m = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, x, y)
    MEL.connect_material_expressions(a, "", m, "A")
    MEL.connect_material_expressions(b, "", m, "B")
    return m


def build_prop(sample_set):
    path = f"{DST}/M_Prop4K"
    mat = new_material(DST, "M_Prop4K")
    mat.set_editor_property("used_with_instanced_static_meshes", True)   # the range's props are instanced
    uv = tiled_uv(mat, -900, 0)
    # Each instance (one per bay) slides the texture by its own random offset, so no two baffles or mats repeat the
    # same marks (2026-12-09, Jack's list 2). UVOffsetJitter 0 = all alike.
    rnd = MEL.create_material_expression(mat, unreal.MaterialExpressionPerInstanceRandom, -1300, 200)
    jit = mul(mat, rnd, scalar(mat, "UVOffsetJitter", 1.0, -1300, 260), -1150, 200)
    off = MEL.create_material_expression(mat, unreal.MaterialExpressionAppendVector, -1000, 200)
    MEL.connect_material_expressions(jit, "", off, "A")
    fr = MEL.create_material_expression(mat, unreal.MaterialExpressionFrac, -1150, 320)
    MEL.connect_material_expressions(mul(mat, rnd, scalar(mat, "UVOffsetMix", 7.31, -1300, 340), -1250, 320), "", fr, "")
    MEL.connect_material_expressions(mul(mat, fr, scalar(mat, "UVOffsetJitterV", 1.0, -1300, 400), -1050, 320), "", off, "B")
    shifted = MEL.create_material_expression(mat, unreal.MaterialExpressionAdd, -850, 100)
    MEL.connect_material_expressions(uv, "", shifted, "A")
    MEL.connect_material_expressions(off, "", shifted, "B")
    uv = shifted
    d = sample(mat, "D", sample_set["D"], "D", uv, -700, -300)
    n = sample(mat, "N", sample_set["N"], "N", uv, -700, 0)
    arm = sample(mat, "ARM", sample_set["ARM"], "ARM", uv, -700, 300)
    tint = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -500, -400)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    MEL.connect_material_property(mul(mat, d, tint, -250, -300), "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(n, "", unreal.MaterialProperty.MP_NORMAL)
    MEL.connect_material_property(mul(mat, channel(mat, arm, "g", -450, 250), scalar(mat, "RoughnessMul", 1.0, -450, 330), -250, 250), "",
                                  unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(mul(mat, channel(mat, arm, "b", -450, 400), scalar(mat, "MetallicMul", 1.0, -450, 480), -250, 400), "",
                                  unreal.MaterialProperty.MP_METALLIC)
    MEL.connect_material_property(channel(mat, arm, "r", -250, 550), "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    return mat


def build_decal(sample_set):
    path = f"{DST}/M_Decal4K"
    mat = new_material(DST, "M_Decal4K")
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    uv = tiled_uv(mat, -900, 0)
    d = sample(mat, "D", sample_set["D"], "D", uv, -700, -300)
    n = sample(mat, "N", sample_set["N"], "N", uv, -700, 0)
    arm = sample(mat, "ARM", sample_set["ARM"], "ARM", uv, -700, 300)
    MEL.connect_material_property(d, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    op = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, -200)
    MEL.connect_material_expressions(d, "A", op, "A")
    MEL.connect_material_expressions(scalar(mat, "Opacity", 1.0, -450, -120), "", op, "B")
    MEL.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.connect_material_property(n, "", unreal.MaterialProperty.MP_NORMAL)
    MEL.connect_material_property(channel(mat, arm, "g", -250, 300), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    return mat


def make_mi(parent, path_dir, name, textures=None, scalars=None, vectors=None):
    folder(path_dir)
    path = f"{path_dir}/{name}"
    mi = EAL.load_asset(path) if EAL.does_asset_exist(path) else tools.create_asset(
        name, path_dir, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", parent)
    for k, v in (textures or {}).items():
        MEL.set_material_instance_texture_parameter_value(mi, k, v)
    for k, v in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(mi, k, float(v))
    for k, v in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(v[0], v[1], v[2], 1.0))
    EAL.save_loaded_asset(mi)
    unreal.log(f"TEX4K: built {path}")
    return mi


SETS = find_sets()
# 2026-12-10: Jack's three Poly Haven 4K packs (Incoming/Textures, 83 sets, local only). Only the candidates picked for
# a side-by-side are imported (8 GB in all): set PH_<name>, Poly Haven naming (_diffuse/_diff/_col_1, _nor_dx, _arm).
PH_SRC = "C:/Dev/LiveFeed/Incoming/Textures"
PH_PICK = ("asphalt_01", "concrete_pavement", "plaster_brick_pattern", "floor_tiles_02", "green_metal_rust",
           "concrete_floor_02", "metal_plate")


def find_polyhaven():
    out = {}
    for root, dirs, files in os.walk(PH_SRC):
        name = os.path.basename(root)
        if name not in PH_PICK:
            continue
        got = {}
        for f in files:
            p = os.path.join(root, f).replace("\\", "/")
            if any(k in f for k in ("_diffuse_4k", "_diff_4k", "_col_1_4k")):
                got["D"] = p
            elif "_nor_dx_4k" in f:
                got["N"] = p
            elif "_arm_4k" in f:
                got["ARM"] = p
        if len(got) == 3:
            out["PH_" + name] = got
    return out


SETS.update(find_polyhaven())
T = {name: import_set(name, files) for name, files in sorted(SETS.items())}
missing = [n for n, t in T.items() if len(t) < 3]
if missing:
    unreal.log_warning(f"TEX4K: incomplete sets {missing}")

PROP = build_prop(T["RubberBenchMat"])
DECAL = build_decal(T["Decal_MuzzleSoot"])
SCANMASTER = EAL.load_asset("/Game/LiveFeed/Range/M_RangeScanned")
MOTELMASTER = EAL.load_asset("/Game/LiveFeed/Motel/M_MotelSurface")


def world(parent, path_dir, name, a, b=None, tint=None, **sc):
    """An instance of a world-aligned master (M_RangeScanned / M_MotelSurface) on 4K sets a (and b)."""
    b = b or a
    tx = {"BaseColorA": T[a]["D"], "NormalA": T[a]["N"], "ORMA": T[a]["ARM"],
          "BaseColorB": T[b]["D"], "NormalB": T[b]["N"], "ORMB": T[b]["ARM"]}
    return make_mi(parent, path_dir, name, tx, sc, {"Tint": tint} if tint else None)


def prop(path_dir, name, a, tint=None, **sc):
    return make_mi(PROP, path_dir, name, {"D": T[a]["D"], "N": T[a]["N"], "ARM": T[a]["ARM"]}, sc, {"Tint": tint} if tint else None)


def decal(path_dir, name, a, **sc):
    return make_mi(DECAL, path_dir, name, {"D": T[a]["D"], "N": T[a]["N"], "ARM": T[a]["ARM"]}, sc)


# ---- Range set A ----
A = f"{DST}/Range/A"
# Block walls: real 16 x 8 in block, so ~8 courses per tile; tinted up to light painted block (the scans are raw grey).
world(SCANMASTER, A, "MI_Scan_Wall", "ConcreteBlockWall", tint=(1.3, 1.28, 1.22), TileCm=165, Tile2Cm=165, Mix=0.0,
      Variation=0.08, Saturation=0.35)
# Floor: garage concrete, cracked concrete blended in by noise.
world(SCANMASTER, A, "MI_Scan_Floor", "GarageFloor", "CrackedConcrete", tint=(1.15, 1.15, 1.15), TileCm=250, Tile2Cm=300,
      Mix=0.35, Variation=0.1, Wear=1.0, Saturation=0.35)
world(SCANMASTER, A, "MI_Scan_Steel", "MetalPlate02", TileCm=200, Tile2Cm=240, Mix=0.6, Variation=0.06)
# (MetalPlate02 on the counter read as stone in the A/B: the counter keeps its current painted metal.)
if EAL.does_asset_exist(f"{A}/MI_Scan_BenchMetal"):
    EAL.delete_asset(f"{A}/MI_Scan_BenchMetal")
prop(A, "MI_Scan_BaffleSheet", "CorrugatedIron", tint=(0.24, 0.25, 0.28), TileU=1.8, TileV=1.8, RoughnessMul=1.25)
# 2026-12-11 (R0-52): 0.2 -> 0.36, a third of the frame was plain black.
# Tinted to dark charcoal (playtest round 4): untinted the panel scan is beige, which every muzzle flash revealed.
prop(A, "MI_Scan_DividerFace", "AcousticBoothPanel", tint=(0.36, 0.36, 0.37), TileU=3.6, TileV=3.6, RoughnessMul=1.35)
prop(A, "MI_Scan_BoothMat", "RubberBenchMat", TileU=1.0, TileV=1.0)
decal(A, "MI_Decal_MuzzleSoot", "Decal_MuzzleSoot", Opacity=0.6)
decal(A, "MI_Decal_BulletSpall", "Decal_BulletSpall", Opacity=1.0)
decal(A, "MI_Decal_FiringLineTape", "Decal_FiringLineTape", Opacity=1.0)

# ---- Range set B: the alternates (slots left out keep the current surface) ----
B = f"{DST}/Range/B"
world(SCANMASTER, B, "MI_Scan_Wall", "ConcreteBlockWall03", tint=(1.3, 1.28, 1.22), TileCm=165, Tile2Cm=165, Mix=0.0,
      Variation=0.08, Saturation=0.35)
world(SCANMASTER, B, "MI_Scan_Floor", "BrushedConcrete2", "CrackedConcrete", tint=(1.1, 1.1, 1.1), TileCm=250, Tile2Cm=300,
      Mix=0.35, Variation=0.1, Wear=1.0, Saturation=0.35)
prop(B, "MI_Scan_BaffleSheet", "WornCorrugatedIron", TileU=1.0, TileV=1.0)
prop(B, "MI_Scan_DividerFace", "WoodCabinetWornLong", TileU=1.0, TileV=1.0)

# ---- Range set C (2026-12-09, Jack: the packs' textures not tried yet): pitted concrete floor world-aligned at 280 cm
# (only kept if that hides the repeat), painted plaster ceiling, the rubber bench mat on the shelf tops, worn wood on
# the target stands. ----
C = f"{DST}/Range/C"
world(SCANMASTER, C, "MI_Scan_Floor", "ConcretePittedRough", tint=(1.1, 1.1, 1.1), TileCm=280, Tile2Cm=330, Mix=0.0,
      Variation=0.12, Wear=1.0, Saturation=0.35)
world(SCANMASTER, C, "MI_Scan_Ceiling", "PaintedPlasterWall", tint=(1.1, 1.1, 1.08), TileCm=250, Tile2Cm=320, Mix=0.0,
      Variation=0.06, Saturation=0.3)
world(SCANMASTER, C, "MI_Scan_BenchMetal", "RubberBenchMat", TileCm=90, Tile2Cm=110, Mix=0.0, Variation=0.05)
world(SCANMASTER, C, "MI_Scan_Wood", "WoodCabinetWornLong", TileCm=120, Tile2Cm=150, Mix=0.0, Variation=0.08,
      Saturation=0.7)

# ---- Motel candidates (M_MotelSurface) ----
M = f"{DST}/Motel"
world(MOTELMASTER, M, "MI_Motel4K_WallExt_Blue", "BluePlasterWeathered", TileCm=250, Tile2Cm=320, Mix=0.6, Variation=0.12,
      Saturation=0.8, Grime=1.0, Streaks=0.9, Wet=0.15)
world(MOTELMASTER, M, "MI_Motel4K_WallExt_Stucco", "WhiteStucco", "WornPlasterWall", tint=(0.58, 0.55, 0.44), TileCm=220,
      Tile2Cm=300, Mix=0.35, Variation=0.12, Saturation=0.6, Grime=1.0, Streaks=0.9, Wet=0.15)
world(MOTELMASTER, M, "MI_Motel4K_WallInt_Peeling", "PeelingPaintedWall", tint=(0.7, 0.72, 0.62), TileCm=220, Tile2Cm=280,
      Mix=0.5, Variation=0.1, Saturation=0.45, Grime=0.6, Streaks=0.6)
world(MOTELMASTER, M, "MI_Motel4K_WallInt_Wallpaper", "DecrepitWallpaper", TileCm=200, Tile2Cm=260, Mix=0.5, Variation=0.1,
      Saturation=0.8, Grime=0.6, Streaks=0.6)
world(MOTELMASTER, M, "MI_Motel4K_WoodPanels", "WoodenPanels", TileCm=150, Tile2Cm=150, Mix=0.0, Variation=0.08, Grime=0.4)
# 2026-12-10 asset pack: Poly Haven fabric_pattern_07 (CC0) for the room 205 bedspread. 60 cm repeat (the pattern's
# motif reads about the size of a real quilted spread's), a little desaturated and dulled to sit in the night grade.
if "Bedspread" in T:
    world(MOTELMASTER, M, "MI_Motel4K_Bedspread", "Bedspread", tint=(0.62, 0.58, 0.55), TileCm=60, Tile2Cm=60, Mix=0.0,
          Variation=0.06, Saturation=0.6, Grime=0.35, RoughnessMul=1.0)
world(MOTELMASTER, M, "MI_Motel4K_Carpet", "DirtyCarpet", TileCm=150, Tile2Cm=200, Mix=0.5, Variation=0.12, Grime=0.5)
world(MOTELMASTER, M, "MI_Motel4K_BathTiles", "BlueFloorTiles01", TileCm=150, Tile2Cm=150, Mix=0.0, Variation=0.08, Grime=0.3)
world(MOTELMASTER, M, "MI_Motel4K_Asphalt", "Asphalt02", TileCm=300, Tile2Cm=380, Mix=0.6, Variation=0.15, Saturation=0.5,
      Wet=1.0, Puddle=0.38, PuddleScaleCm=420)
# 2026-12-09 look pass: the walkway read near white under the tubes; darker, grimier, mixed with brushed concrete.
world(MOTELMASTER, M, "MI_Motel4K_Walkway", "ConcretePavement02", "BrushedConcrete2", tint=(0.33, 0.32, 0.29), TileCm=200, Tile2Cm=260, Mix=0.35,
      Grime=1.0, Streaks=0.4, Variation=0.15,
      Saturation=0.5, Wet=0.55, Puddle=0.28, PuddleScaleCm=160)
# Painted steel doors (turquoise, per the art pack), dry stair concrete, the walkway's stucco underside.
world(MOTELMASTER, M, "MI_Motel4K_Door", "PeelingPaintedWall", tint=(0.42, 1.25, 1.15), TileCm=180, Tile2Cm=220, Mix=0.4,
      Variation=0.08, Saturation=1.0, Grime=0.5, Streaks=0.4)
world(MOTELMASTER, M, "MI_Motel4K_Stairs", "ConcretePavement02", "BrushedConcrete2", TileCm=160, Tile2Cm=220, Mix=0.4,
      Variation=0.12, Saturation=0.5, Grime=0.8, Wet=0.35)
world(MOTELMASTER, M, "MI_Motel4K_Overhang", "WhiteStucco", tint=(0.5, 0.49, 0.42), TileCm=220, Tile2Cm=280, Mix=0.5,
      Variation=0.12, Saturation=0.5, Grime=0.6, Streaks=0.5)

# ---- Poly Haven candidates (2026-12-10), side by side with the current surfaces ----
# Motel: *_PH instances, used by create_motel_map.py when LF_MOTEL_TEX=PH (the A/B) or once kept.
if "PH_asphalt_01" in T:   # darker, finer parking-lot asphalt (the night photos' lot reads darker than ours)
    world(MOTELMASTER, M, "MI_Motel4K_Asphalt_PH", "PH_asphalt_01", TileCm=300, Tile2Cm=380, Mix=0.0, Variation=0.15,
          Saturation=0.5, Wet=1.0, Puddle=0.38, PuddleScaleCm=420)
if "PH_concrete_pavement" in T:   # broom-finished slabs with control joints, as motel walkways are poured
    world(MOTELMASTER, M, "MI_Motel4K_Walkway_PH", "PH_concrete_pavement", tint=(0.55, 0.53, 0.5), TileCm=240, Tile2Cm=240,
          Mix=0.0, Grime=1.0, Streaks=0.4, Variation=0.15, Saturation=0.5, Wet=0.55, Puddle=0.28, PuddleScaleCm=160)
if "PH_plaster_brick_pattern" in T:   # painted concrete block: the classic motel wall
    world(MOTELMASTER, M, "MI_Motel4K_WallExt_Stucco_PH", "PH_plaster_brick_pattern", tint=(0.8, 0.77, 0.68), TileCm=200,
          Tile2Cm=200, Mix=0.0, Variation=0.12, Saturation=0.6, Grime=1.0, Streaks=0.9, Wet=0.15)
if "PH_floor_tiles_02" in T:
    world(MOTELMASTER, M, "MI_Motel4K_BathTiles_PH", "PH_floor_tiles_02", TileCm=120, Tile2Cm=120, Mix=0.0, Variation=0.08,
          Grime=0.4)
if "PH_green_metal_rust" in T:   # a new surface: the dumpster was plain paint
    world(MOTELMASTER, M, "MI_Motel4K_Dumpster_PH", "PH_green_metal_rust", TileCm=150, Tile2Cm=150, Mix=0.0, Variation=0.1,
          Grime=0.6, Streaks=0.5, Wet=0.3)
# Range set D (-RangeSet=D): sealed concrete floor, painted steel deflector.
D = f"{DST}/Range/D"
if "PH_concrete_floor_02" in T:
    world(SCANMASTER, D, "MI_Scan_Floor", "PH_concrete_floor_02", tint=(1.1, 1.1, 1.1), TileCm=250, Tile2Cm=300, Mix=0.0,
          Variation=0.1)
if "PH_metal_plate" in T:
    world(SCANMASTER, D, "MI_Scan_Steel", "PH_metal_plate", TileCm=200, Tile2Cm=240, Mix=0.0, Variation=0.06)
unreal.log("TEX4K: done")

# ---- Kept after the side-by-sides (Saved/TextureAB, 2026-12-09): copied into the range's usual scanned folder, so the
# range uses them without -RangeSet. The rest of the 4K candidates (walls, floor, counter, baffles) lost to the
# current surfaces. ----
KEEP = [(A, "MI_Scan_DividerFace"), (A, "MI_Scan_BaffleSheet"), (A, "MI_Decal_MuzzleSoot"), (A, "MI_Decal_FiringLineTape"),
        # Set C (2026-12-09): the ribbed rubber bench mat on the shelf tops won over the plain painted top. The pitted
        # floor showed its repeat at 280 cm, the dark worn wood read worse on the stands than the pale lumber, and the
        # plaster ceiling made no visible difference behind the baffles: those keep the current surfaces.
        (C, "MI_Scan_BenchMetal")]
# (2026-12-11, realism round 1: the floor is no longer copied from set D, whose brown and cream mottle read as camouflage.
# MI_Scan_Floor, _Wall and _Ceiling come from create_scanned_surfaces.py. The bullet-spall decal is out of use: its
# pale rings were the "flower clusters" on the trap.)
folder("/Game/LiveFeed/Range/Scanned")
for src, k in KEEP:
    dst = f"/Game/LiveFeed/Range/Scanned/{k}"
    if EAL.does_asset_exist(dst):
        # The scan-based instance it replaces is kept beside it as _Prev (the first time only).
        prev = dst + "_Prev"
        if not EAL.does_asset_exist(prev) and not k.startswith("MI_Decal") and k != "MI_Scan_DividerFace":
            EAL.duplicate_asset(dst, prev)
            EAL.save_asset(prev)
        EAL.delete_asset(dst)
    EAL.duplicate_asset(f"{src}/{k}", dst)
    EAL.save_asset(dst)   # duplicate_asset alone leaves the copy unsaved
    unreal.log(f"TEX4K: kept {k}")
