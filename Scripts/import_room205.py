# LIVE FEED - brings room 205's textures and meshes into /Game/LiveFeed/Motel/Room205 and builds their materials.
# Needs Saved/Room205Build, made outside Unreal by:  python Scripts/lf_room205_textures.py ; python Scripts/lf_props_interior.py
# Run: Scripts/lf_tool.sh py Scripts/import_room205.py [R205_ONLY=mats|mesh|Toilet,Sink,...]
# Material names carry the ballistics word (Wood, Metal, Glass, Paper, ...) where there is one: LFBallistics::FromName.
import json
import os

import unreal

EAL, MEL = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
DST = "/Game/LiveFeed/Motel/Room205"
SRC = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "Room205Build")
ONLY = os.environ.get("R205_ONLY", "")
WHITE = "/Engine/EngineResources/WhiteSquareTexture"
FLAT = "/Engine/EngineMaterials/FlatNormal"


def task(src, folder, name):
    t = unreal.AssetImportTask()
    for k, v in (("filename", src), ("destination_path", folder), ("destination_name", name), ("replace_existing", True), ("automated", True), ("save", False)):
        t.set_editor_property(k, v)
    return t


def textures():
    files = sorted(os.listdir(f"{SRC}/tex"))
    tools.import_asset_tasks([task(f"{SRC}/tex/{f}", f"{DST}/Tex", f[:-4]) for f in files])
    for f in files:
        t = EAL.load_asset(f"{DST}/Tex/{f[:-4]}")
        if f.endswith("_N.png"):
            t.set_editor_property("srgb", False)
            t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        elif f.endswith("_M.png"):
            t.set_editor_property("srgb", False)
            t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        EAL.save_loaded_asset(t)


# ---------------------------------------------------------------------------------------------------------------
# One master for everything: tiled texture x tint, then (vertex colour) crevices, dirt and edge wear broken up by noise,
# and for the walls a mask sheet of peeled paper, damp and grease.
# ---------------------------------------------------------------------------------------------------------------
HEAD = r"""
float3 an = abs(normalize(VN));
float2 wuv = an.z > 0.7 ? WP.xy : (an.x > an.y ? float2(WP.y, WP.z) : float2(WP.x, WP.z));
float3 nA = Texture2DSample(Noise, NoiseSampler, wuv / 170.0).rgb;
float3 nB = Texture2DSample(Noise, NoiseSampler, wuv / 43.0 + 0.37).rgb;
float dirt = saturate(VC.g * DirtAmount * (0.25 + 1.5 * nB.r) + DirtBase * smoothstep(0.45, 0.75, nA.r * 0.6 + nB.r * 0.4));
float runs = Streaks * smoothstep(0.52, 0.78, nA.g) * step(an.z, 0.7);
dirt = saturate(dirt + runs);
float wear = saturate(WearAmount * smoothstep(0.5, 0.75, VC.b * 0.75 + nB.b * 0.45) * step(0.02, VC.b));
float3 mk = Texture2DSample(Marks, MarksSampler, UV / float2(22.8, 2.8)).rgb;
float3 mkUp = Texture2DSample(Marks, MarksSampler, (UV + float2(0.0, -0.012)) / float2(22.8, 2.8)).rgb;
float rag = (nB.b - 0.5) * 0.5;
float peel = MarksOn * smoothstep(0.42, 0.47, mk.r + rag * step(0.05, mk.r));
float peelUp = MarksOn * smoothstep(0.42, 0.47, mkUp.r + rag * step(0.05, mkUp.r));
"""
COLOR = HEAD + r"""
float3 c = Texture2DSample(Tex, TexSampler, UV * float2(TileU, TileV)).rgb;
c = lerp(dot(c, float3(0.3, 0.59, 0.11)).xxx, c, Saturation) * Tint;
c *= 1.0 + Variation * (nA.r + nB.r - 1.0);
// Under the paper: old plaster with brown paste, a shadow under the torn upper edge, a pale torn rim.
float3 pl = lerp(float3(0.36, 0.32, 0.25), float3(0.22, 0.16, 0.10), smoothstep(0.35, 0.7, nB.r)) * (0.8 + 0.4 * nB.b);
c = lerp(c, pl, peel);
c *= 1.0 - 0.6 * saturate(peel - peelUp);
c = lerp(c, float3(0.6, 0.56, 0.46), saturate(peelUp - peel) * 0.5);
c *= lerp(float3(1, 1, 1), float3(0.52, 0.40, 0.24), MarksOn * mk.g * 0.85);
c *= lerp(float3(1, 1, 1), float3(0.66, 0.6, 0.48), MarksOn * mk.b);
c = lerp(c, c * 0.35 + DirtColor * 0.65, dirt);
c = lerp(c, WearColor, wear);
c *= 1.0 - 0.75 * VC.r;
return max(c, 0.0);
"""
ROUGH = HEAD + r"""
float r = Roughness * (1.0 + 0.5 * (nB.r - 0.5));
r = lerp(r, max(r, 0.65), dirt);
r = lerp(r, WearRoughness, wear);
r = lerp(r, 0.9, peel);
r = lerp(r, r * 0.75, MarksOn * mk.b * 0.6);
return saturate(r);
"""
NORMAL = r"""
float2 n = Texture2DSample(Nrm, NrmSampler, UV * float2(TileU, TileV)).xy * 2.0 - 1.0;
float2 d = Texture2DSample(Nrm2, Nrm2Sampler, UV * Tile2).xy * 2.0 - 1.0;
n = n * NormalStrength + d * Normal2Strength;
return normalize(float3(n, 1.0));
"""


def node(mat, cls, x, y, **props):
    e = MEL.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def custom(mat, code, ins, out, y):
    c = node(mat, unreal.MaterialExpressionCustom, -400, y, code=code, output_type=out)
    arr = []
    for n in ins:
        i = unreal.CustomInput()
        i.set_editor_property("input_name", n)
        arr.append(i)
    c.set_editor_property("inputs", arr)
    return c


def fresh(name):
    p = f"{DST}/{name}"
    if EAL.does_asset_exist(p):
        m = EAL.load_asset(p)
        MEL.delete_all_material_expressions(m)
        return m
    return tools.create_asset(name, DST, unreal.Material, unreal.MaterialFactoryNew())


SCALARS = dict(TileU=1.0, TileV=1.0, Tile2=1.0, Saturation=1.0, Variation=0.25, DirtAmount=1.0, DirtBase=0.0, Streaks=0.0, WearAmount=0.0, WearRoughness=0.6, MarksOn=0.0,
               Roughness=0.6, NormalStrength=1.0, Normal2Strength=0.0, Metallic=0.0, Specular=0.5, Emissive=0.0, Opacity=1.0)
VECTORS = dict(Tint=(1, 1, 1), DirtColor=(0.075, 0.058, 0.036), WearColor=(0.35, 0.3, 0.22))


def master(name, translucent=False):
    mat = fresh(name)
    if translucent:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    P = {}
    for i, (k, v) in enumerate(SCALARS.items()):
        P[k] = node(mat, unreal.MaterialExpressionScalarParameter, -1300, 60 * i, parameter_name=k, default_value=v)
    for i, (k, v) in enumerate(VECTORS.items()):
        P[k] = node(mat, unreal.MaterialExpressionVectorParameter, -1300, -200 - 120 * i, parameter_name=k, default_value=unreal.LinearColor(*v, 1.0))
    ST = unreal.MaterialSamplerType
    for i, (k, t, s) in enumerate((("Tex", WHITE, ST.SAMPLERTYPE_COLOR), ("Nrm", FLAT, ST.SAMPLERTYPE_NORMAL), ("Nrm2", FLAT, ST.SAMPLERTYPE_NORMAL),
                                   ("Noise", f"{DST}/Tex/T_R205_Noise_M", ST.SAMPLERTYPE_MASKS), ("Marks", f"{DST}/Tex/T_R205_WallMarks_M", ST.SAMPLERTYPE_MASKS))):
        P[k] = node(mat, unreal.MaterialExpressionTextureObjectParameter, -1600, 160 * i, parameter_name=k, texture=unreal.load_object(None, f"{t}.{t.rsplit('/', 1)[1]}"), sampler_type=s)
    P["UV"] = node(mat, unreal.MaterialExpressionTextureCoordinate, -1600, -100)
    P["WP"] = node(mat, unreal.MaterialExpressionWorldPosition, -1600, -180)
    P["VN"] = node(mat, unreal.MaterialExpressionVertexNormalWS, -1600, -260)
    P["VC"] = node(mat, unreal.MaterialExpressionVertexColor, -1600, -340)
    head = ["UV", "WP", "VN", "VC", "Noise", "Marks", "MarksOn", "DirtAmount", "DirtBase", "Streaks", "WearAmount"]
    T = unreal.CustomMaterialOutputType
    MP = unreal.MaterialProperty
    outs = {}
    for key, code, ins, ty, y in (("c", COLOR, head + ["Tex", "TileU", "TileV", "Saturation", "Tint", "Variation", "DirtColor", "WearColor"], T.CMOT_FLOAT3, -300),
                                  ("r", ROUGH, head + ["Roughness", "WearRoughness"], T.CMOT_FLOAT1, 100),
                                  ("n", NORMAL, ["UV", "Nrm", "Nrm2", "TileU", "TileV", "Tile2", "NormalStrength", "Normal2Strength"], T.CMOT_FLOAT3, 400)):
        outs[key] = custom(mat, code, ins, ty, y)
        for i in ins:
            MEL.connect_material_expressions(P[i], "", outs[key], i)
    MEL.connect_material_property(outs["c"], "", MP.MP_BASE_COLOR)
    MEL.connect_material_property(outs["r"], "", MP.MP_ROUGHNESS)
    MEL.connect_material_property(outs["n"], "", MP.MP_NORMAL)
    MEL.connect_material_property(P["Metallic"], "", MP.MP_METALLIC)
    MEL.connect_material_property(P["Specular"], "", MP.MP_SPECULAR)
    g = node(mat, unreal.MaterialExpressionMultiply, -100, -500)
    MEL.connect_material_expressions(outs["c"], "", g, "A")
    MEL.connect_material_expressions(P["Emissive"], "", g, "B")
    MEL.connect_material_property(g, "", MP.MP_EMISSIVE_COLOR)
    if translucent:
        MEL.connect_material_property(P["Opacity"], "", MP.MP_OPACITY)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    return mat


SHADE = r"""
// Cloth lit from inside: hottest level with the bulb, falling off to the rims, darker in the pleats' seams and stained.
float b = exp(-pow((UV.y - 0.55) / 0.36, 2.0));
float pleat = 0.86 + 0.14 * abs(sin(UV.x * 3.14159 * 110.0));
float3 n = Texture2DSample(Noise, NoiseSampler, float2(UV.x * 2.0, UV.y * 0.5)).rgb;
float3 col = lerp(float3(1.0, 0.36, 0.10), float3(1.0, 0.66, 0.34), b);
return col * (0.25 + 0.9 * b) * pleat * (0.75 + 0.5 * n.r) * Emissive;
"""


def shade():
    mat = fresh("M_R205_Shade")
    P = {"UV": node(mat, unreal.MaterialExpressionTextureCoordinate, -900, 0),
         "Noise": node(mat, unreal.MaterialExpressionTextureObjectParameter, -900, 100, parameter_name="Noise", texture=EAL.load_asset(f"{DST}/Tex/T_R205_Noise_M"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS),
         "Emissive": node(mat, unreal.MaterialExpressionScalarParameter, -900, 250, parameter_name="Emissive", default_value=6.0)}
    c = custom(mat, SHADE, list(P), unreal.CustomMaterialOutputType.CMOT_FLOAT3, 0)
    for k, e in P.items():
        MEL.connect_material_expressions(e, "", c, k)
    MP = unreal.MaterialProperty
    MEL.connect_material_property(c, "", MP.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(node(mat, unreal.MaterialExpressionConstant3Vector, -400, 300, constant=unreal.LinearColor(0.5, 0.42, 0.3, 1)), "", MP.MP_BASE_COLOR)
    MEL.connect_material_property(node(mat, unreal.MaterialExpressionConstant, -400, 400, r=0.9), "", MP.MP_ROUGHNESS)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    return mat


def T_(n):
    return f"{DST}/Tex/T_R205_{n}"


def PH_(n, part):
    """A CC0 cloth scan (Saved/R2Reviews/fixA/scripts/fix_round2_env1.py brings them in from Incoming/Textures)."""
    return f"/Game/Textures4K/PH_{n}/{n}_{part}_4k"


def fabric(tint, cloth="rough_linen", tile=3.2, **kw):
    """Scanned weave (its colour only as light and dark: Saturation 0) under the creases. lum = the scan's own mean albedo, taken out of the tint."""
    lum = {"rough_linen": 0.40, "terry_cloth": 0.066, "denim_fabric": 0.155, "cotton_jersey": 0.44, "waffle_pique_cotton": 0.41}[cloth]
    d = dict(Tint=tuple(c / lum for c in tint), Tex=PH_(cloth, "diffuse"), Nrm=PH_(cloth, "nor_dx"), Nrm2=T_("Creases_N"), TileU=tile, TileV=tile, Tile2=1.4, Saturation=0.0,
             NormalStrength=0.8, Normal2Strength=0.8, Roughness=0.95, Specular=0.2, Variation=0.2)
    d.update(kw)
    return d


def flat(tint, rough, **kw):
    return dict(dict(Tint=tint, Roughness=rough, NormalStrength=0.0), **kw)


# slot -> (asset name, parameters). Sizes: UVs are in metres, so TileU = 1 / the texture's width in metres.
MATS = {
    "Wallpaper": ("Drywall_Wallpaper", dict(Tex=T_("Wallpaper_D"), Nrm=T_("Wallpaper_N"), TileU=0.943, TileV=0.943, Tint=(0.78, 0.74, 0.62), Roughness=0.75, MarksOn=1.0, DirtBase=0.15, DirtAmount=0.7, NormalStrength=0.8)),
    "Panel": ("WoodPanel", dict(Tex=T_("Panel_D"), Nrm=T_("Panel_N"), TileU=0.83, TileV=0.83, Tint=(0.85, 0.78, 0.68), Roughness=0.5, DirtBase=0.25)),
    "Trim": ("WoodTrim", dict(Tex=T_("Wood_D"), Nrm=T_("Wood_N"), TileU=0.6, TileV=0.6, Tint=(0.75, 0.75, 0.75), Roughness=0.45, WearAmount=0.5, WearColor=(0.30, 0.20, 0.11))),
    "Wood": ("WoodVeneer", dict(Tex=T_("Wood_D"), Nrm=T_("Wood_N"), TileU=0.9, TileV=0.9, Roughness=0.42, WearAmount=0.75, WearColor=(0.36, 0.25, 0.14), DirtBase=0.2)),
    "Plywood": ("WoodPale", flat((0.42, 0.31, 0.18), 0.75)),
    "TrimPaint": ("WoodTrimPaint", flat((0.50, 0.48, 0.40), 0.45, WearAmount=0.8, WearColor=(0.20, 0.13, 0.07), DirtBase=0.25, DirtAmount=0.8)),
    "DoorPaint": ("WoodDoorPaint", flat((0.46, 0.45, 0.385), 0.42, WearAmount=0.9, WearColor=(0.22, 0.15, 0.09), DirtBase=0.22, Streaks=0.15)),
    "BathTile": ("BathTile", dict(Tex=T_("BathTile_D"), Nrm=T_("BathTile_N"), TileU=0.5787, TileV=0.5787, Tint=(0.85, 0.86, 0.82), Roughness=0.16, DirtBase=0.18, Streaks=0.22, DirtAmount=0.9, DirtColor=(0.11, 0.095, 0.05))),
    "BathPaint": ("DrywallBathPaint", flat((0.44, 0.47, 0.39), 0.55, DirtBase=0.35, Streaks=0.5, DirtColor=(0.10, 0.095, 0.06))),
    "BathFloor": ("BathFloor", dict(Tex=T_("BathFloor_D"), Nrm=T_("BathFloor_N"), TileU=1.11, TileV=1.11, Tint=(0.8, 0.78, 0.72), Roughness=0.38, DirtBase=0.45)),
    "Porcelain": ("Porcelain", flat((0.72, 0.715, 0.67), 0.07, Variation=0.05, DirtAmount=0.7, DirtBase=0.06, DirtColor=(0.30, 0.20, 0.09))),
    "SeatPlastic": ("SeatPlastic", flat((0.68, 0.665, 0.60), 0.22, Variation=0.06)),
    "Water": ("ToiletWater", flat((0.10, 0.095, 0.05), 0.02)),
    "Chrome": ("MetalChrome", flat((0.62, 0.62, 0.61), 0.14, Metallic=1.0, DirtBase=0.1)),
    "ChromeOld": ("MetalChromeOld", flat((0.50, 0.48, 0.43), 0.33, Metallic=1.0, DirtBase=0.5, DirtColor=(0.15, 0.10, 0.05))),
    "Aluminium": ("MetalAluminium", flat((0.42, 0.41, 0.38), 0.42, Metallic=1.0, DirtBase=0.3)),
    "Alu": ("MetalCan", flat((0.60, 0.60, 0.60), 0.28, Metallic=1.0)),
    "Brass": ("MetalBrass", flat((0.42, 0.28, 0.12), 0.3, Metallic=1.0, DirtBase=0.35)),
    "DarkSteel": ("SteelDark", flat((0.05, 0.048, 0.045), 0.5)),
    "Enamel": ("SheetMetalEnamel", flat((0.52, 0.50, 0.43), 0.35, WearAmount=0.5, WearColor=(0.16, 0.09, 0.05), DirtBase=0.2)),
    "MirrorGlass": ("MirrorGlass", flat((0.62, 0.64, 0.62), 0.05, Metallic=1.0, DirtBase=0.3, DirtColor=(0.1, 0.1, 0.09), Variation=0.05)),
    "CeilingTile": ("CeilingTile", dict(Tex=T_("CeilingTile_D"), Nrm=T_("CeilingTile_N"), Tint=(0.8, 0.78, 0.72), Roughness=0.95, DirtBase=0.1)),
    "TileGrid": ("MetalCeilingGrid", flat((0.50, 0.48, 0.42), 0.5, DirtBase=0.4, DirtColor=(0.16, 0.08, 0.035))),
    "Carpet": ("PaperCarpet", dict(Tex=T_("Carpet_D"), Nrm=T_("Carpet_N"), TileU=0.833, TileV=0.833, Roughness=1.0, Specular=0.1, DirtBase=0.35, DirtColor=(0.035, 0.028, 0.02), Tint=(0.95, 0.92, 0.88))),
    "PaperBack": ("PaperBack", flat((0.48, 0.42, 0.31), 0.85, DirtBase=0.4)),
    "Curtain": ("PaperCurtain", fabric((0.36, 0.325, 0.235), tile=2.6, Normal2Strength=0.35, DirtBase=0.12, Roughness=0.9)),
    "ShowerVinyl": ("PaperShowerVinyl", flat((0.60, 0.595, 0.53), 0.30, Nrm=T_("Creases_N"), NormalStrength=0.45, TileU=0.9, TileV=0.9, Variation=0.06, DirtColor=(0.13, 0.11, 0.055), DirtBase=0.05)),
    "Bedspread": ("PaperBedspread", dict(Tex=T_("Bedspread_D"), Nrm=T_("Bedspread_N"), Nrm2=PH_("rough_linen", "nor_dx"), Tile2=4.0, Normal2Strength=0.35, NormalStrength=0.8, TileU=1.1, TileV=1.1, Roughness=0.92, Specular=0.25, DirtBase=0.12, Tint=(1.25, 1.2, 1.1))),
    "Sheet": ("PaperSheet", fabric((0.56, 0.535, 0.46), Normal2Strength=0.18, DirtColor=(0.30, 0.23, 0.13), DirtBase=0.12, DirtAmount=0.6)),
    "Pillow": ("PaperPillow", fabric((0.60, 0.575, 0.50), Normal2Strength=0.18, DirtColor=(0.33, 0.25, 0.14), DirtBase=0.10, DirtAmount=0.7)),
    "Ticking": ("PaperTicking", fabric((0.38, 0.36, 0.30), DirtBase=0.4, DirtColor=(0.15, 0.10, 0.05))),
    "ClothDark": ("PaperClothDark", fabric((0.045, 0.055, 0.08), "cotton_jersey", 5.0)),
    "Denim": ("PaperDenim", fabric((0.065, 0.10, 0.17), "denim_fabric", 1.7, Variation=0.4)),
    "Towel": ("PaperTowel", fabric((0.50, 0.485, 0.43), "terry_cloth", 4.0, NormalStrength=1.2, Normal2Strength=0.4)),
    "Canvas": ("PaperCanvas", fabric((0.035, 0.037, 0.033), "rough_linen", 2.2, NormalStrength=1.1, Roughness=0.85)),
    "Vinyl": ("RubberVinyl", dict(Nrm=T_("Creases_N"), TileU=2.0, TileV=2.0, Tint=(0.17, 0.115, 0.075), Roughness=0.4, NormalStrength=0.6, WearAmount=0.6, WearColor=(0.38, 0.31, 0.21))),
    "BinBag": ("PaperBinBag", dict(Nrm=T_("Creases_N"), TileU=2.0, TileV=2.0, Tint=(0.012, 0.012, 0.013), Roughness=0.24, NormalStrength=1.0)),
    "Laminate": ("WoodLaminate", dict(Tex=T_("Wood_D"), Nrm=T_("Wood_N"), TileU=0.8, TileV=0.8, Tint=(1.25, 1.2, 1.1), Roughness=0.3, WearAmount=0.6, DirtBase=0.3)),
    "Beige": ("PlasticBeige", flat((0.46, 0.415, 0.30), 0.45, DirtBase=0.35, DirtAmount=1.0, WearAmount=0.3, WearColor=(0.3, 0.26, 0.18))),
    "Ivory": ("PlasticIvory", flat((0.56, 0.52, 0.41), 0.4, DirtBase=0.3)),
    "TvPlastic": ("PlasticTv", flat((0.026, 0.025, 0.024), 0.42, DirtBase=0.35, DirtColor=(0.10, 0.09, 0.075))),
    "Dark": ("PlasticDark", flat((0.02, 0.02, 0.021), 0.4)),
    "Rubber": ("RubberBlack", flat((0.018, 0.018, 0.018), 0.75)),
    "BrownCord": ("RubberBrown", flat((0.07, 0.04, 0.022), 0.55)),
    "RedRubber": ("RubberRed", flat((0.22, 0.045, 0.03), 0.55)),
    "PlasticWhite": ("PlasticWhite", flat((0.58, 0.57, 0.52), 0.38, DirtBase=0.25)),
    "PaperWhite": ("PaperWhite", flat((0.50, 0.48, 0.42), 0.9, DirtBase=0.45, DirtColor=(0.28, 0.2, 0.11))),
    "Foam": ("PaperFoam", flat((0.50, 0.48, 0.42), 0.7, DirtBase=0.42, DirtAmount=1.2, DirtColor=(0.28, 0.17, 0.07))),
    "Food": ("PaperFood", flat((0.24, 0.12, 0.045), 0.45, Variation=1.2)),
    "Cardboard": ("CardboardBox", flat((0.36, 0.265, 0.165), 0.88, DirtBase=0.3)),
    "Kraft": ("PaperKraft", flat((0.31, 0.215, 0.125), 0.88, DirtBase=0.45)),
    "Filter": ("PaperFilter", flat((0.50, 0.27, 0.10), 0.85)),
    "Ash": ("PaperAsh", flat((0.13, 0.125, 0.12), 1.0, Variation=0.9)),
    "BlueCap": ("PlasticBlue", flat((0.05, 0.13, 0.33), 0.4)),
    "StrawRed": ("PlasticRed", flat((0.42, 0.04, 0.03), 0.4)),
    "Soap": ("PaperSoap", flat((0.52, 0.50, 0.33), 0.3)),
    "ShadeTrim": ("PaperShadeTrim", flat((0.30, 0.22, 0.13), 0.9, Emissive=0.25)),
    "LedRed": ("LedRed", flat((1.0, 0.03, 0.01), 0.3, Emissive=6.0)),
    "BrownGlass": ("GlassBrown", flat((0.045, 0.018, 0.006), 0.05)),
    "AmberGlass": ("GlassAmber", flat((0.10, 0.045, 0.012), 0.06)),
    "Labels": ("PaperLabels", dict(Tex=T_("Labels_D"), Roughness=0.4, NormalStrength=0.0, Tint=(0.85, 0.85, 0.85))),
    "Posters": ("PaperPosters", dict(Tex="/Game/LiveFeed/Motel/Tex/T_Motel_Posters", Roughness=0.6, NormalStrength=0.0, Tint=(0.8, 0.8, 0.78))),
    "Painting": ("PaperPainting", dict(Tex=T_("Painting_D"), Roughness=0.25, NormalStrength=0.0, DirtBase=0.1)),
    "ClockFace": ("ClockFace", dict(Tex=T_("Clock_D"), Roughness=0.15, NormalStrength=0.0, Variation=0.0, Emissive=5.0)),
    "Bulb": ("GlassBulb", flat((1.0, 0.72, 0.42), 0.3, Emissive=45.0, Variation=0.0)),
    "Tube": ("GlassTube", None), "CrtScreen": ("GlassCrt", None), "LampShade": ("PaperLampShade", None), "LampShadeIn": ("PaperLampShadeIn", None), "ClearPlastic": ("PlasticClear", None),
}


def instance(name, parent, params):
    p = f"{DST}/Mat/MI_R205_{name}"
    m = EAL.load_asset(p) if EAL.does_asset_exist(p) else tools.create_asset(f"MI_R205_{name}", f"{DST}/Mat", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.clear_all_material_instance_parameters(m)
    m.set_editor_property("parent", parent)
    for k, v in params.items():
        if isinstance(v, str):
            MEL.set_material_instance_texture_parameter_value(m, k, EAL.load_asset(v))
        elif isinstance(v, tuple):
            MEL.set_material_instance_vector_parameter_value(m, k, unreal.LinearColor(*v, 1.0))
        else:
            MEL.set_material_instance_scalar_parameter_value(m, k, float(v))
    EAL.save_loaded_asset(m)
    return m


def materials():
    surf, clear, sh = master("M_R205_Surface"), master("M_R205_Clear", True), shade()
    glow, crt = EAL.load_asset("/Game/LiveFeed/Motel/M_MotelGlow"), EAL.load_asset("/Game/LiveFeed/Motel/M_MotelCRT")
    special = {"Tube": (glow, dict(Emissive=25.0, Color=(0.70, 1.0, 0.58))), "CrtScreen": (crt, {}), "LampShade": (sh, dict(Emissive=170.0)), "LampShadeIn": (sh, dict(Emissive=420.0)),
               "ClearPlastic": (clear, flat((0.5, 0.52, 0.52), 0.08, Opacity=0.22))}
    for slot, (name, params) in MATS.items():
        if params is None:
            instance(name, *special[slot])
        else:
            instance(name, surf, params)


def meshes():
    info = json.load(open(f"{SRC}/mesh/meshes.json"))
    want = [w for w in ONLY.split(",") if w] if ONLY not in ("", "mesh") else None
    lib = unreal.EditorStaticMeshLibrary
    n = 0
    for name, d in info.items():
        if want and name[8:] not in want:
            continue
        tmp = f"{DST}/ImportTmp"
        t = task(f"{SRC}/mesh/{name}.glb", tmp, name)
        tools.import_asset_tasks([t])
        got = [EAL.load_asset(a) for a in EAL.list_assets(tmp, recursive=True)]
        sm = next((a for a in got if isinstance(a, unreal.StaticMesh)), None)
        if not sm:
            unreal.log_error(f"LIVE FEED R205: import failed {name}")
            continue
        for i, s in enumerate(sm.get_editor_property("static_materials")):
            slot = str(s.material_slot_name)
            key = slot if slot in MATS else next((k for k in sorted(MATS, key=len, reverse=True) if k in slot), None)
            if not key:
                unreal.log_error(f"LIVE FEED R205: {name} slot {slot}?")
                continue
            sm.set_material(i, EAL.load_asset(f"{DST}/Mat/MI_R205_{MATS[key][0]}"))
        ns = sm.get_editor_property("nanite_settings")
        ns.enabled = False
        sm.set_editor_property("nanite_settings", ns)
        lib.remove_collisions(sm)
        if d["collision"] == "box":
            lib.add_simple_collisions(sm, unreal.ScriptingCollisionShapeType.BOX if hasattr(unreal, "ScriptingCollisionShapeType") else unreal.ScriptCollisionShapeType.BOX)
        elif d["collision"] == "complex":
            sm.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        dst = f"{DST}/Mesh/{name}"
        if EAL.does_asset_exist(dst):
            EAL.delete_asset(dst)
        EAL.rename_loaded_asset(sm, dst)
        EAL.save_asset(dst, only_if_is_dirty=False)
        EAL.delete_directory(tmp)
        n += 1
        if name in ("SM_R205_Toilet", "SM_R205_Tub", "SM_R205_BathDoor"):
            b = sm.get_bounding_box()
            unreal.log(f"LIVE FEED R205: {name} bounds {b.min.x:.1f} {b.min.y:.1f} {b.min.z:.1f} .. {b.max.x:.1f} {b.max.y:.1f} {b.max.z:.1f}")
    unreal.log(f"LIVE FEED R205: {n} meshes")


if ONLY in ("", "mats", "tex"):
    textures()
if ONLY in ("", "mats", "tex", "matsonly"):
    materials()
if ONLY not in ("mats", "tex", "matsonly"):
    meshes()
unreal.log("LIVE FEED R205: import done")
