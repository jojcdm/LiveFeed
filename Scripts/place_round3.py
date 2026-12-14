# LIVE FEED - imports Scripts/lf_props_round3.py's meshes and art into /Game/LiveFeed/Round3 and puts them in the maps (round 3, environment).
# Can be run again: every actor it makes is labelled R3_... and is replaced; what it stands in for is taken out of the map. Run it again after
# create_motel_map.py or create_range_map.py have rebuilt a map.   Scripts/lf_tool.sh py Scripts/place_round3.py R3_ONLY=shops,stair
import math
import os
import sys

import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
sys.path.insert(0, ROOT + "Scripts")
import lf_collision  # noqa: E402

EAL, MEL = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
DST, SRC = "/Game/LiveFeed/Round3", ROOT + "Saved/Round3/src"
ONLY = [k for k in os.environ.get("R3_ONLY", "").split(",") if k]
say = lambda s: unreal.log("LIVE FEED: " + s)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
acts = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
MP, CMOT = unreal.MaterialProperty, unreal.CustomMaterialOutputType
T4 = lambda n, p: f"/Game/Textures4K/{n}/T_{n}_4K_{p}"
PH = lambda n, p: f"/Game/Textures4K/PH_{n}/{n}_{p}_4k"
WHITE, FLAT = "/Engine/EngineResources/WhiteSquareTexture", "/Engine/EngineMaterials/DefaultNormal"


# ------------------------------------------------------------------------------------------------------------ importing
def import_file(src, folder, name):
    t = unreal.AssetImportTask()
    for k, v in (("filename", src), ("destination_path", folder), ("destination_name", name), ("replace_existing", True), ("automated", True), ("save", False)):
        t.set_editor_property(k, v)
    tools.import_asset_tasks([t])
    got = None
    for p in t.get_editor_property("imported_object_paths"):
        o = EAL.load_asset(p)
        if isinstance(o, (unreal.StaticMesh, unreal.Texture2D)):
            got = o
        elif o is not None:
            EAL.delete_asset(p)
    if got is None:
        raise RuntimeError("ROUND3: import failed for " + src)
    return got


def stale(path, src):
    ua = ROOT + "Content" + path[len("/Game"):] + ".uasset"
    return not EAL.does_asset_exist(path) or (os.path.exists(src) and os.path.getmtime(src) > os.path.getmtime(ua))


def mesh(name, collide="none"):
    path, src = f"{DST}/Mesh/{name}", f"{SRC}/{name}.obj"
    if stale(path, src):
        sm = import_file(src, f"{DST}/Mesh", name)
        ses = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.EditorStaticMeshLibrary
        ses.remove_collisions(sm)
        if collide == "box":
            ses.add_simple_collisions(sm, unreal.ScriptCollisionShapeType.BOX)
        elif collide == "complex":
            sm.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        if "_Cloth_" in name:                                                         # Nanite's coarser clusters showed as facets on smooth folds
            ns = sm.get_editor_property("nanite_settings")
            ns.set_editor_property("enabled", False)
            sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
            sub.set_nanite_settings(sm, ns, True) if sub else sm.set_editor_property("nanite_settings", ns)
            bs = ses.get_lod_build_settings(sm, 0)
            bs.set_editor_property("recompute_normals", True)
            bs.set_editor_property("use_full_precision_u_vs", True)
            ses.set_lod_build_settings(sm, 0, bs)
            say(f"{name}: nanite {sm.get_editor_property('nanite_settings').get_editor_property('enabled')}, {sm.get_num_triangles(0)} triangles, sections {sm.get_num_sections(0)}")
        EAL.save_loaded_asset(sm, only_if_is_dirty=False)
    return EAL.load_asset(path)


def texture(name, kind="color", size=0, clamp=False):
    if name.startswith("/"):
        return EAL.load_asset(name)
    path, src = f"{DST}/Tex/{name}", f"{SRC}/{name}.png"
    if stale(path, src):
        tx = import_file(src, f"{DST}/Tex", name)
        if kind == "normal":
            tx.set_editor_property("srgb", False)
            tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        elif kind == "masks":
            tx.set_editor_property("srgb", False)
            tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        tx.set_editor_property("never_stream", True)                                  # streamed by the OBJ's UV density they stayed at a coarse mip
        if size:
            tx.set_editor_property("max_texture_size", size)
        if clamp:
            for a in ("address_x", "address_y"):
                tx.set_editor_property(a, unreal.TextureAddress.TA_CLAMP)
        EAL.save_loaded_asset(tx, only_if_is_dirty=False)
    return EAL.load_asset(path)


# ------------------------------------------------------------------------------------------------------------ materials
SURF = r"""
struct S { float h(float3 p) { p = frac(p * float3(0.1031, 0.1130, 0.0973)); p += dot(p, p.yzx + 33.33); return frac((p.x + p.y) * p.z); }
 float n(float3 p) { float3 i = floor(p), f = frac(p); f = f * f * (3.0 - 2.0 * f);
  return lerp(lerp(lerp(h(i), h(i + float3(1,0,0)), f.x), lerp(h(i + float3(0,1,0)), h(i + float3(1,1,0)), f.x), f.y),
              lerp(lerp(h(i + float3(0,0,1)), h(i + float3(1,0,1)), f.x), lerp(h(i + float3(0,1,1)), h(i + float3(1,1,1)), f.x), f.y), f.z); }
 float fb(float3 p) { return n(p) * 0.55 + n(p * 2.13 + 7.7) * 0.28 + n(p * 4.37 + 3.1) * 0.17; } };
S s;
float2 st = UV * Tile;
float3 t = Texture2DSample(Tex, TexSampler, st).rgb;
float lo = s.fb(WP * 0.021), hi = s.fb(WP * 0.31);
float3 c = t * Tint.rgb * (1.0 + Vary * (lo - 0.5) * 2.0);
// Grime: gathers low down, in patches, and runs down upright faces.
float up = saturate(VN.z);
float run = smoothstep(0.50, 0.80, s.fb(float3(WP.x * 0.13, WP.y * 0.13, WP.z * 0.007)));
float g = Grime * saturate(0.75 * exp(-max(WP.z - FootZ, 0.0) / 34.0) + 0.5 * smoothstep(0.42, 0.75, lo) * hi * 1.6 + 0.55 * run * (1.0 - up));
c = lerp(c, GrimeColor.rgb * (0.6 + 0.8 * hi), saturate(g));
float r = saturate(Rough + 0.25 * g + 0.10 * (hi - 0.5));
// Rain: darker, glossier, more so on upward faces.
c *= lerp(1.0, 0.66, Wet);
r = lerp(r, 0.09 + 0.25 * r, Wet * (0.45 + 0.55 * up));
Emis = t * Tint.rgb * Glow;
Metal = Metallic * (1.0 - 0.8 * saturate(g));
return float4(c, r);
"""


def node(m, cls, **kw):
    e = MEL.create_material_expression(m, cls, 0, 0)
    for k, v in kw.items():
        e.set_editor_property(k, v)
    return e


def sca(m, n, v):
    return node(m, unreal.MaterialExpressionScalarParameter, parameter_name=n, default_value=float(v))


def vec(m, n, v):
    return node(m, unreal.MaterialExpressionVectorParameter, parameter_name=n, default_value=unreal.LinearColor(*v, 1.0))


def new_master(name, **kw):
    path = f"{DST}/Mat/{name}"
    if EAL.does_asset_exist(path):
        m = EAL.load_asset(path)
        MEL.delete_all_material_expressions(m)
    else:
        m = tools.create_asset(name, f"{DST}/Mat", unreal.Material, unreal.MaterialFactoryNew())
    for k, v in kw.items():
        m.set_editor_property(k, v)
    return m


def custom(m, code, ins, out, extra=()):
    c = node(m, unreal.MaterialExpressionCustom, code=code, output_type=out)
    ci = []
    for n in ins:
        i = unreal.CustomInput()
        i.set_editor_property("input_name", n)
        ci.append(i)
    c.set_editor_property("inputs", ci)
    outs = []
    for n, t in extra:
        o = unreal.CustomOutput()
        o.set_editor_property("output_name", n)
        o.set_editor_property("output_type", t)
        outs.append(o)
    c.set_editor_property("additional_outputs", outs)
    for n, e in ins.items():
        if not MEL.connect_material_expressions(e, "", c, n):
            raise RuntimeError(f"ROUND3: {m.get_name()}: no link for {n}")
    return c


def mask(m, c, ch):
    e = node(m, unreal.MaterialExpressionComponentMask, **{k: k in ch for k in "rgba"})
    MEL.connect_material_expressions(c, "return", e, "") or MEL.connect_material_expressions(c, "", e, "")
    return e


def flat_normal():
    t = unreal.load_object(None, FLAT + "." + FLAT.rsplit("/", 1)[1])                 # the asset library does not find engine content in a headless run
    if not t:
        raise RuntimeError("ROUND3: no flat normal map")
    return t


def surface_master():
    m = new_master("M_R3_Surface")
    tex = node(m, unreal.MaterialExpressionTextureObjectParameter, parameter_name="Tex", texture=EAL.load_asset(WHITE))
    uv = node(m, unreal.MaterialExpressionTextureCoordinate)
    tile = sca(m, "Tile", 1)
    ins = {"UV": uv, "Tex": tex, "WP": node(m, unreal.MaterialExpressionWorldPosition), "VN": node(m, unreal.MaterialExpressionVertexNormalWS),
           "Tile": tile, "Tint": vec(m, "Tint", (1, 1, 1)), "Vary": sca(m, "Vary", .1), "Grime": sca(m, "Grime", 0), "GrimeColor": vec(m, "GrimeColor", (.05, .042, .032)),
           "FootZ": sca(m, "FootZ", 0), "Rough": sca(m, "Rough", .6), "Wet": sca(m, "Wet", 0), "Glow": sca(m, "Emissive", 0), "Metallic": sca(m, "Metallic", 0)}
    c = custom(m, SURF, ins, CMOT.CMOT_FLOAT4, (("Emis", CMOT.CMOT_FLOAT3), ("Metal", CMOT.CMOT_FLOAT1)))
    put = MEL.connect_material_property
    put(mask(m, c, "rgb"), "", MP.MP_BASE_COLOR)
    put(mask(m, c, "a"), "", MP.MP_ROUGHNESS)
    put(c, "Emis", MP.MP_EMISSIVE_COLOR)
    put(c, "Metal", MP.MP_METALLIC)
    put(sca(m, "Specular", .5), "", MP.MP_SPECULAR)
    uvt = node(m, unreal.MaterialExpressionMultiply)
    MEL.connect_material_expressions(uv, "", uvt, "A")
    MEL.connect_material_expressions(tile, "", uvt, "B")
    nt = node(m, unreal.MaterialExpressionTextureSampleParameter2D, parameter_name="Nrm", texture=flat_normal(), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    MEL.connect_material_expressions(uvt, "", nt, "UVs") or MEL.connect_material_expressions(uvt, "", nt, "Coordinates")
    fl = custom(m, "return normalize(float3(N.xy * K, N.z));", {"N": nt, "K": sca(m, "NormalStrength", 0)}, CMOT.CMOT_FLOAT3)
    put(fl, "", MP.MP_NORMAL)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m, only_if_is_dirty=False)

    g = new_master("M_R3_Glass", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, two_sided=True)
    tlm = unreal.TranslucencyLightingMode
    g.set_editor_property("translucency_lighting_mode", next(getattr(tlm, n) for n in ("TLM_SURFACE_FORWARD_SHADING", "TLM_SURFACE_PER_PIXEL_LIGHTING", "TLM_SURFACE") if hasattr(tlm, n)))
    put(vec(g, "Base", (.012, .014, .014)), "", MP.MP_BASE_COLOR)
    code = r"""
float2 p = float2(WP.x + WP.y, WP.z);
float2 i = floor(p * 0.06), f = frac(p * 0.06); f = f * f * (3.0 - 2.0 * f);
#define H(q) frac(sin(dot(q, float2(127.1, 311.7))) * 43758.5453)
float n = lerp(lerp(H(i), H(i + float2(1, 0)), f.x), lerp(H(i + float2(0, 1)), H(i + float2(1, 1)), f.x), f.y);
#undef H
float fr = pow(1.0 - abs(dot(normalize(VN), normalize(Cam - WP))), 4.0);
Rg = 0.05 + 0.12 * n;
return saturate(Op + 0.06 * n + 0.45 * fr);"""
    c = custom(g, code, {"WP": node(g, unreal.MaterialExpressionWorldPosition), "VN": node(g, unreal.MaterialExpressionVertexNormalWS),
                         "Cam": node(g, unreal.MaterialExpressionCameraPositionWS), "Op": sca(g, "Opacity", .10)}, CMOT.CMOT_FLOAT1, (("Rg", CMOT.CMOT_FLOAT1),))
    put(c, "return", MP.MP_OPACITY) or put(c, "", MP.MP_OPACITY)
    put(c, "Rg", MP.MP_ROUGHNESS)
    put(sca(g, "Specular", .5), "", MP.MP_SPECULAR)
    MEL.recompile_material(g)
    EAL.save_loaded_asset(g, only_if_is_dirty=False)


def mi(name, parent="M_R3_Surface", **kw):
    """An instance in /Game/LiveFeed/Round3/Mat; strings are textures, tuples colours. The name carries the ballistics word."""
    p = f"{DST}/Mat/{name}"
    m = EAL.load_asset(p) if EAL.does_asset_exist(p) else tools.create_asset(name, f"{DST}/Mat", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.clear_all_material_instance_parameters(m)
    m.set_editor_property("parent", EAL.load_asset(parent if parent.startswith("/") else f"{DST}/Mat/{parent}"))
    if "Glow" in kw:                                                                # LFMotelAmbience and LFBreakables drive a parameter of this name
        kw["Emissive"] = kw.pop("Glow")
    for k, v in kw.items():
        if isinstance(v, str):
            ok = MEL.set_material_instance_texture_parameter_value(m, k, texture(v, "normal" if k.startswith(("Nrm", "Normal")) else "color"))
        elif isinstance(v, tuple):
            ok = MEL.set_material_instance_vector_parameter_value(m, k, unreal.LinearColor(*v, 1.0) if len(v) == 3 else unreal.LinearColor(*v))
        else:
            ok = MEL.set_material_instance_scalar_parameter_value(m, k, float(v))
        if ok is None:                                                              # (the setters always answer False here)
            unreal.log_warning(f"LIVE FEED: {name} has no {k}")
    EAL.save_loaded_asset(m, only_if_is_dirty=False)
    return m


# ------------------------------------------------------------------------------------------------------------ placing
rot = lambda yaw=0.0, pitch=0.0, roll=0.0: unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)
_all = []


def open_map(name):
    les.load_level(f"/Game/LiveFeed/Maps/{name}")
    _all[:] = list(acts.get_all_level_actors())


def close_map():
    lf_collision.hold(acts)
    les.save_current_level()


def remove(*prefixes, exact=()):
    n = 0
    for a in list(_all):
        l = a.get_actor_label()
        if l.startswith(tuple(prefixes) or ("\0",)) or l in exact:
            acts.destroy_actor(a)
            _all.remove(a)
            n += 1
    say(f"removed {n}: {prefixes} {exact}")


def find(label):
    return next((a for a in _all if a.get_actor_label() == label), None)


def place(label, sm, mat, loc=(0, 0, 0), yaw=0.0, scale=1.0, pitch=0.0, roll=0.0, shadow=True, solid=False, far=0.0, light=False, tags=()):
    a = acts.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), rot(yaw, pitch, roll))
    a.set_actor_label("R3_" + label)
    s = scale if isinstance(scale, tuple) else (scale,) * 3
    a.set_actor_scale3d(unreal.Vector(*s))
    c = a.static_mesh_component
    c.set_static_mesh(sm)
    for i, m in enumerate(mat if isinstance(mat, (list, tuple)) else [mat]):
        c.set_material(i, m)
    c.set_cast_shadow(shadow)
    if not solid:
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        c.set_collision_profile_name("NoCollision")                                    # the engine cube's own collision came back on load otherwise
    if far:
        c.set_editor_property("ld_max_draw_distance", far)
    if light:                                                                       # a lamp's own face: the light actor does the lighting
        c.set_editor_property("affect_dynamic_indirect_lighting", False)
        c.set_editor_property("visible_in_ray_tracing", False)
    a.tags = [unreal.Name(t) for t in tags]
    return a


def lamp(cls, label, loc, r=None, lumens=1000.0, color=(1, 1, 1), radius=800.0, shadows=True, tags=(), **kw):
    a = acts.spawn_actor_from_class(cls, unreal.Vector(*loc), r or rot())
    a.set_actor_label("R3_" + label)
    c = a.get_component_by_class(unreal.LocalLightComponent) or a.get_component_by_class(unreal.LightComponent)
    c.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    c.set_editor_property("intensity_units", unreal.LightUnits.LUMENS)
    c.set_intensity(lumens)
    c.set_light_color(unreal.LinearColor(*color, 1.0))
    c.set_editor_property("attenuation_radius", radius)
    c.set_editor_property("cast_shadows", shadows)
    for k, v in kw.items():
        c.set_editor_property(k, v)
    a.tags = [unreal.Name(t) for t in tags]
    return a


# ------------------------------------------------------------------------------------------------------------ E3-01: across the road
def shop_mats():
    common = dict(Wet=0.35, FootZ=-7)
    M = {
        "Chrome": mi("MI_R3_SheetMetalChrome", Tint=(.50, .51, .52), Rough=.22, Metallic=1, Grime=.35, Vary=.15),
        "Frame": mi("MI_R3_SheetMetalAlu", Tint=(.30, .30, .29), Rough=.38, Metallic=.8, Grime=.45, Vary=.15),
        "Dark": mi("MI_R3_RubberDark", Tint=(.022, .022, .024), Rough=.55, Vary=.2),
        "Vinyl": mi("MI_R3_RubberVinylRed", Tint=(.20, .012, .012), Rough=.32, Vary=.2),
        "Glass": mi("MI_R3_GlassShop", "M_R3_Glass", Opacity=.09),
        "Lamp": mi("MI_R3_GlowBulb", Tint=(1, .72, .40), Glow=60),
        "Apron": mi("MI_R3_ConcreteApron", Tex=T4("ConcretePavement02", "D"), Nrm=T4("ConcretePavement02", "N"), Tile=.5, NormalStrength=.8, Tint=(.55, .55, .54), Rough=.75, Grime=.5, **common),
        "Art": mi("MI_R3_PaperShopArt", Tex="T_R3_Shops", Rough=.45, Vary=.05),
        "Lit": mi("MI_R3_PlasticShopLit", Tex="T_R3_Shops", Rough=.3, Glow=14, Vary=0),
    }
    M["Diner"] = {
        "Shell": mi("MI_R3_StuccoDiner", Tex=T4("WhiteStucco", "D"), Nrm=T4("WhiteStucco", "N"), Tile=.5, NormalStrength=.8, Tint=(.50, .44, .35), Rough=.8, Grime=.7, Vary=.2, **common),
        "Inner": mi("MI_R3_DrywallDiner", Tint=(.62, .52, .36), Rough=.7, Grime=.15),
        "Top": mi("MI_R3_WoodLaminate", Tint=(.62, .60, .54), Rough=.28, Vary=.06),
        "Neon": mi("MI_R3_GlowNeonRed", Tint=(1, .05, .03), Glow=110),
    }
    M["Gas"] = {
        "Shell": mi("MI_R3_BlockGas", Tex=T4("PaintedPlasterWall", "D"), Nrm=T4("PaintedPlasterWall", "N"), Tile=.5, NormalStrength=.7, Tint=(.50, .50, .48), Rough=.7, Grime=.75, Vary=.2, **common),
        "Inner": mi("MI_R3_DrywallGas", Tint=(.62, .64, .62), Rough=.7, Grime=.15),
        "Top": mi("MI_R3_SheetMetalWhite", Tint=(.56, .56, .53), Rough=.38, Grime=.55, Vary=.12, **common),
        "Neon": mi("MI_R3_SheetMetalYellow", Tint=(.50, .32, .02), Rough=.45, Grime=.5, Vary=.15, **common),
    }
    return M


def shops():
    M = shop_mats()
    unlit = {"Lit", "Lamp"}
    remove("R3_Shop_", exact=("Far_0", "Far_0_Dark", "Far_0_Lit", "Far_1", "Far_1_Dark", "Far_1_Lit", "Gas_Canopy"))
    for n, (x, y), yaw in (("Gas", (-1500, -4700), 0), ("Diner", (2500, -4800), 4)):
        for part in ("Shell", "Inner", "Glass", "Frame", "Art", "Lit", "Vinyl", "Chrome", "Dark", "Top", "Apron", "Lamp", "Neon"):
            src = f"{SRC}/SM_R3_{n}_{part}.obj"
            if not os.path.exists(src):
                continue
            solid = part in ("Shell", "Glass", "Frame", "Apron", "Top", "Chrome", "Art", "Dark")
            glow_ = part in unlit or (part == "Neon" and n == "Diner")
            place(f"Shop_{n}_{part}", mesh(f"SM_R3_{n}_{part}", "complex" if solid else "none"), M[n].get(part) or M[part], (x, y, -7), yaw,
                  shadow=part not in ("Glass", "Art", "Lit", "Lamp") and not glow_, solid=solid, light=glow_)
        a = __import__("math").radians(yaw)
        at = lambda u, v, z: (x + u * __import__("math").cos(a) - v * __import__("math").sin(a), y + u * __import__("math").sin(a) + v * __import__("math").cos(a), z - 7)
        warm, cool = (1.0, .80, .55), (.88, .97, 1.0)
        if n == "Diner":
            for k, u in enumerate((-460, 0, 460)):
                lamp(unreal.RectLight, f"Shop_Diner_Room{k}", at(u, -250, 296), rot(yaw=yaw, pitch=-90), 5200.0, warm, 1300.0, source_width=240.0, source_height=120.0, volumetric_scattering_intensity=0.2)
            lamp(unreal.PointLight, "Shop_Diner_Neon", at(0, 90, 400), None, 1500.0, (1, .10, .06), 900.0, False, source_length=900.0)
        else:
            for k, u in enumerate((-300, 120)):
                lamp(unreal.RectLight, f"Shop_Gas_Room{k}", at(u, -230, 278), rot(yaw=yaw, pitch=-90), 7000.0, cool, 1200.0, source_width=240.0, source_height=120.0, volumetric_scattering_intensity=0.2)
            for k, u in enumerate((-330, 330)):
                lamp(unreal.RectLight, f"Shop_Gas_Canopy{k}", at(u, 445, 460), rot(yaw=yaw, pitch=-90), 13000.0, cool, 2600.0, source_width=120.0, source_height=240.0,
                     barn_door_angle=88.0, barn_door_length=1.0, volumetric_scattering_intensity=0.5)


# ------------------------------------------------------------------------------------------------------------ E3-04, 05, 08, 09, 10
def stair():
    con = mi("MI_R3_ConcreteTread", Tex=T4("BrushedConcrete2", "D"), Nrm=T4("BrushedConcrete2", "N"), Tile=.8, NormalStrength=.9, Tint=(.40, .385, .35), Rough=.72, Grime=.55, Vary=.3, Wet=.45, FootZ=-100)
    chip = mi("MI_R3_ConcreteChip", Tex=T4("ConcretePittedRough", "D"), Nrm=T4("ConcretePittedRough", "N"), Tile=3.5, NormalStrength=1.4, Tint=(.46, .43, .38), Rough=.9, Wet=.35, Vary=.3)
    grit = mi("MI_R3_RubberGrit", Tint=(.02, .02, .021), Rough=.85, Vary=.3)
    steel = mi("MI_R3_SheetMetalStair", Tint=(.035, .042, .040), Rough=.5, Grime=.9, GrimeColor=(.085, .038, .016), Vary=.35, Wet=.4, FootZ=16)
    remove("R3_Stair_", "Step_", "StepBody_", "StepDirt_")
    at = (-400, -90, 0)
    for part, m in (("Tread", con), ("Chip", chip), ("Grit", grit), ("Steel", steel)):
        place(f"Stair_{part}", mesh(f"SM_R3_Stair_{part}", "complex" if part == "Steel" else "none"), m, at, solid=part == "Steel")
    a = place("Stair_Col", mesh("SM_R3_Stair_Col", "complex"), con, at, solid=True, shadow=False)
    a.static_mesh_component.set_visibility(False)


def scan_source():
    """create_scanned_surfaces.py's shader text and builders, without running the script."""
    src = open(ROOT + "Scripts/create_scanned_surfaces.py", encoding="utf8").read()
    g = {"__name__": "scan"}
    exec(compile(src[:src.index("\nmaster = build_master()")], "scan", "exec"), g)
    return g


BLOCK_COLOR = r"""
float2 id;
float d = n.joint(uv, id);
float j = 1.0 - smoothstep(0.1, 0.9, d);
float pb = n.h(id + 11.3);
float3 tex = Texture2DSample(BC, BCSampler, uv / 190.0).rgb;
float lum = dot(tex, 0.333) / max(dot(Texture2DSampleLevel(BC, BCSampler, uv / 190.0, 11).rgb, 0.333), 0.02);
float lo = n.fb(uv * 0.006 + 3.0), mid = n.fb(uv * 0.035 + 11.0), hi = n.fb(uv * 0.30 + 5.0);
// Top coat, an older paler coat, bare block. Sun and water take it off from the parapet down, and at the foot.
float top = saturate((uv.y - 430.0) / 170.0), foot = exp(-max(uv.y, 0.0) / 45.0);
float loss = 0.85 * n.fb(uv * 0.0125 + 20.0) + 0.45 * mid + 0.30 * hi + 0.20 * top + 0.16 * foot + 0.06 * j - 0.02 * n.coarse(pb);
float peel = smoothstep(1.02, 1.035 + 0.02 * px, loss), bare = smoothstep(1.11, 1.13 + 0.02 * px, loss);
float lip = smoothstep(0.985, 1.02, loss) * (1.0 - peel);
float3 c = Paint * (0.88 + 0.24 * lo) * (0.955 + 0.09 * n.h(id + 1.7)) * lerp(1.0, lum, 0.35);
c = lerp(c, dot(c, 0.4).xxx * float3(1.0, 1.04, 1.02) * 1.5, 0.30 * n.fb(uv * 0.009 + 60.0));       // chalked
c = lerp(c, c * 1.25 + 0.015, lip);
c = lerp(c, Old * (0.8 + 0.4 * hi) * lerp(1.0, lum, 0.5), peel);
c = lerp(c, Bare * (0.65 + 0.7 * hi) * lerp(1.0, lum, 0.9), bare);
// Water runs, each from its own point on the roof edge, wide ones and thin ones, all different lengths.
float run = 0.0;
[unroll] for (int L = 0; L < 3; L++)
{
    float cs = L == 0 ? 173.0 : (L == 1 ? 67.0 : 29.0);
    float k = floor(uv.x / cs + L * 0.37), a = n.h(float2(k, 5.0 + L));
    if (a > 0.45)
    {
        float w = cs * lerp(0.05, 0.20, n.h(float2(k, 9.0 + L)));
        float x0 = (k - L * 0.37 + 0.3 + 0.4 * n.h(float2(k, 2.0 + L))) * cs + 9.0 * (n.v(float2(uv.y * 0.012, k)) - 0.5);
        float len = lerp(90.0, 560.0, n.h(float2(k, 13.0 + L)));
        float t = (600.0 - uv.y) / len;
        run += exp(-pow((uv.x - x0) / w, 2.0)) * (1.0 - smoothstep(0.4, 1.0, t)) * (0.35 + 0.9 * n.fb(float2(uv.x * 0.35, uv.y * 0.02) + L * 7.0));
    }
}
c *= lerp(float3(1, 1, 1), float3(0.36, 0.35, 0.31), saturate(run * 0.8));
float dirt = 0.22 * j + 0.40 * smoothstep(0.015, 0.10, n.pins(uv, pb)) * Fine + 0.6 * foot * (0.4 + mid) + 0.20 * smoothstep(0.5, 0.8, mid);
c = lerp(c, float3(0.045, 0.040, 0.032), saturate(dirt));
// Green at the foot where it never dries.
c = lerp(c, float3(0.030, 0.040, 0.018), 0.55 * smoothstep(0.50, 0.75, n.fb(uv * 0.05 + 33.0)) * exp(-max(uv.y, 0.0) / 70.0));
float wet = saturate(0.35 + run);
c *= lerp(1.0, 0.72, wet);
float r = lerp(0.48, 0.85, saturate(peel + bare)) + 0.15 * j;
return float4(max(c, 0.0), saturate(lerp(r, r * 0.55, wet)));
"""


def sidewall():
    """E3-05: the west end wall. Painted block worked out from the wall's own place, so nothing repeats; the old seam becomes a bond beam."""
    g = scan_source()
    g["RANGE"] = f"{DST}/Mat"
    grey = WHITE
    master = g["build_world_master"]("M_R3_BlockPaint", g["WALL_H"] + BLOCK_COLOR, g["WALL_NORMAL"], {"BC": (grey, False)}, {"NormalStrength": 1.0},
                                     {"Paint": (0.085, 0.215, 0.205), "Old": (0.33, 0.30, 0.22), "Bare": (0.20, 0.19, 0.175)})
    m = mi("MI_R3_BlockPaint", f"{DST}/Mat/M_R3_BlockPaint", BC=T4("PaintedPlasterWall", "D"))
    remove("R3_Side_")
    a = find("A_EndWest")
    a.static_mesh_component.set_material(0, m)
    cube = EAL.load_asset("/Engine/BasicShapes/Cube.Cube")
    beam = mi("MI_R3_ConcreteBeam", Tex=T4("ConcretePittedRough", "D"), Tile=4.0, Tint=(.36, .35, .32), Rough=.8, Grime=.9, Vary=.25, Wet=.4, FootZ=-100)
    place("Side_Beam", cube, beam, (-21.5, 407, 297), scale=(.07, 8.1, .20), solid=True)
    pipe = mi("MI_R3_SheetMetalPipe", Tint=(.24, .25, .24), Rough=.5, Grime=.9, GrimeColor=(.085, .038, .016), Vary=.25, Wet=.4, FootZ=-7)
    cyl = EAL.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    place("Side_Pipe", cyl, pipe, (-28, 560, 300), scale=(.10, .10, 5.9))
    for k, z in enumerate((60, 210, 360, 510)):
        place(f"Side_Strap{k}", cube, pipe, (-26, 560, z), scale=(.12, .18, .03))
    place("Side_Shoe", cyl, pipe, (-36, 560, 8), scale=(.10, .10, .24), pitch=62)


def lotlamp():
    pole = mi("MI_R3_SheetMetalPole", Tint=(.055, .053, .048), Rough=.82, Specular=.25, Grime=.6, GrimeColor=(.10, .055, .03), Vary=.25)
    lens = mi("MI_R3_GlowSodium", Tint=(1.0, .62, .28), Glow=26000)
    refl = mi("MI_R3_GlowReflector", Tint=(1.0, .60, .27), Glow=260)
    remove("R3_Lamp_", "Lamp_Pole_", "Lamp_Head_")
    for i, (x, y) in enumerate(((-150, -1350), (1150, -1700), (2700, -600))):
        tags = ("Flicker", f"G{700 + i}") if i == 1 else ()
        place(f"Lamp_Pole{i}", mesh("SM_R3_LotLamp_Pole", "complex"), pole, (x, y, 0), solid=True)
        place(f"Lamp_Lens{i}", mesh("SM_R3_LotLamp_Lens"), lens, (x, y, 0), shadow=False, light=True, tags=tags)
        place(f"Lamp_Refl{i}", mesh("SM_R3_LotLamp_Reflector"), refl, (x, y, 0), shadow=False, light=True, tags=tags)
        lamp(unreal.PointLight, f"Lamp_Spill{i}", (x, y + 118, 776), None, 240.0, (1.0, .62, .28), 330.0, False, tags, source_radius=14.0, volumetric_scattering_intensity=0.0)
        s = find(f"Sodium_{i}")
        s.set_actor_location(unreal.Vector(x, y + 133, 804), False, False)
        s.get_component_by_class(unreal.SpotLightComponent).set_editor_property("volumetric_scattering_intensity", 0.7)


def soda():
    body = mi("MI_R3_SheetMetalSoda", Tint=(.30, .012, .016), Rough=.34, Grime=.5, Vary=.1, Wet=.1, FootZ=16)
    lit = mi("MI_R3_PlasticSodaLit", Tex="T_R3_Soda", Rough=.16, Glow=5.0, Vary=0, Tint=(.8, .8, .8))
    M = {"Body": body, "Lit": lit, "Btn": mi("MI_R3_PlasticSodaBtn", Tex="T_R3_Soda", Rough=.25, Glow=2.6, Vary=0, Tint=(.8, .8, .8)), "Dark": mi("MI_R3_RubberDark", Tint=(.022, .022, .024), Rough=.55, Vary=.2),
         "Chrome": mi("MI_R3_SheetMetalChrome", Tint=(.50, .51, .52), Rough=.22, Metallic=1, Grime=.35, Vary=.15)}
    remove("R3_Soda_", "Front_soda")
    for k, m in M.items():
        place(f"Soda_{k}", mesh(f"SM_R3_Soda_{k}", "complex" if k in ("Body", "Lit") else "none"), m, (1440, -215, 16), 90, solid=k in ("Body", "Lit"))
    find("SodaMachine").static_mesh_component.set_material(0, body)


def dumpster():
    green = mi("MI_R3_SheetMetalDumpster", Tex="T_R3_Dumpster", Nrm="T_R3_Dumpster_N", NormalStrength=1, Tint=(.82, .82, .80), Rough=.62, Grime=.25, Wet=.18, Vary=.12)
    remove("R3_Dump_", "DumpRust_", exact=("Dumpster_Body", "Dumpster_Wheels", "Dumpster_Card"))
    at = (2250, -1265, 0)
    place("Dump_Body", mesh("SM_R3_Dumpster_Body", "complex"), green, at, solid=True)
    place("Dump_Inner", mesh("SM_R3_Dumpster_Inner", "complex"), mi("MI_R3_SheetMetalDumpIn", Tint=(.035, .034, .028), Rough=.75, Grime=.9, Vary=.4), at, solid=True)
    place("Dump_Wheel", mesh("SM_R3_Dumpster_Wheel"), mi("MI_R3_RubberDark", Tint=(.022, .022, .024), Rough=.55, Vary=.2), at)
    card = mi("MI_R3_CardboardWet", Tint=(.21, .135, .072), Rough=.85, Grime=.9, GrimeColor=(.055, .034, .018), Vary=.35, Wet=.55)
    for k, (x, y, yaw, s) in enumerate(((2392, -1318, 24, 1.0), (2428, -1262, 71, .8), (2302, -1318, 8, .72))):
        place(f"Dump_Card{k}", mesh("SM_R3_WetBox_Card", "none"), card, (x, y, 0) if k < 2 else (2310, -1300, 96), yaw, s, roll=0 if k < 2 else 24)


DRIP = r"""
// Water running off an edge: columns of single drops that let go at the top and fall under gravity, some a steady dribble.
float u = dot(WP.xy, abs(VN.y) > 0.5 ? float2(1, 0) : float2(0, 1)), d = length(WP - Cam), e = 0.0;
[unroll] for (int L = 0; L < 2; L++)
{
    float cs = L == 0 ? 8.5 : 23.0, k = floor(u / cs), h = frac(sin(k * 12.9898 + L * 4.1) * 43758.5453), h2 = frac(sin(k * 78.233 + L * 9.7) * 24634.6345);
    if (h < 0.45) continue;
    float T = lerp(0.35, 2.6, h2 * h2) , t = frac(Time / T + h * 7.0) * T, fall = 490.0 * t * t, z = TopZ - WP.z;
    float len = max(981.0 * t * 0.022, 0.8), w = max(0.16, d * 0.0011), x = (frac(u / cs) - 0.2 - 0.6 * h2) * cs;
    float y = (z - fall) / len;
    e += exp(-x * x / (w * w)) * smoothstep(-0.1, 0.1, y) * smoothstep(1.0, 0.5, y) * 0.16 / w;
    // the drop swelling on the edge
    float2 b = float2(x, z - 0.5) / float2(max(0.3, w), max(0.45, w));
    e += 0.6 * exp(-dot(b, b)) * smoothstep(0.2, 1.0, frac(Time / T + h * 7.0));
}
return Color.rgb * e * Bright * smoothstep(30.0, 80.0, d) * smoothstep(3200.0, 1200.0, d);
"""


def drips():
    """E3-14: drip lines off the roof and deck edges (a sheet with falling drops drawn on it, no collision)."""
    m = new_master("M_R3_Drip", blend_mode=unreal.BlendMode.BLEND_ADDITIVE, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
    c = custom(m, DRIP, {"WP": node(m, unreal.MaterialExpressionWorldPosition), "VN": node(m, unreal.MaterialExpressionVertexNormalWS), "Cam": node(m, unreal.MaterialExpressionCameraPositionWS),
                         "Time": node(m, unreal.MaterialExpressionTime), "TopZ": sca(m, "TopZ", 568), "Color": vec(m, "Color", (.80, 1.0, .78)), "Bright": sca(m, "Bright", 1.2)}, CMOT.CMOT_FLOAT3)
    MEL.connect_material_property(c, "", MP.MP_EMISSIVE_COLOR)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m, only_if_is_dirty=False)
    remove("R3_Drip_")
    cube = EAL.load_asset("/Engine/BasicShapes/Cube.Cube")
    for k, (top, x, y, sx, sy, h) in enumerate(((566, 713, -190, 14.2, .002, 566), (566, 1418, -495, .002, 6.1, 566), (284, 713, -187, 14.2, .002, 284))):
        d = mi(f"MI_R3_Drip{k}", "M_R3_Drip", TopZ=top, Bright=1.2 if k < 2 else .6)
        drop = place(f"Drip_{k}", cube, d, (x, y, top - h / 2), scale=(sx, sy, h / 100), shadow=False, light=True)
        drop.set_actor_enable_collision(False)                                             # the gun tucked away and bullets stopped at them


def cloth():
    """E3-13, E3-32, E3-37: simulated cloth (Scripts/lf_cloth.py) in the old pieces' own colours."""
    terry = mi("MI_R3_FabricTowel", Tex=PH("terry_cloth", "diffuse") if EAL.does_asset_exist(PH("terry_cloth", "diffuse")) else WHITE, Tile=3, Tint=(.46, .45, .41), Rough=.92, Vary=.12, Grime=.5,
               GrimeColor=(.20, .17, .11), FootZ=300, Wet=.12, Specular=.2)
    drape = mi("MI_R3_FabricDrape", Tint=(.23, .20, .13), Rough=.9, Vary=.16, Grime=.6, GrimeColor=(.10, .08, .05), FootZ=362, Specular=.2)
    vinyl = mi("MI_R3_FabricVinyl", Tint=(.50, .52, .46), Rough=.34, Vary=.08, Grime=.95, GrimeColor=(.075, .07, .035), FootZ=312)
    remove("R3_Cloth_", "R205_FloorTowel", "R205_Room_Curtains", "R205_ShowerCurtain")
    for a in _all:                                                                        # E3-02, E3-12: cloth lets the bulb's light into the room
        if a.get_actor_label().startswith("R205_LampShade"):
            a.static_mesh_component.set_cast_shadow(False)
        elif a.get_actor_label() == "R205_Lamp":
            a.get_component_by_class(unreal.PointLightComponent).set_intensity(300.0)
    place("Cloth_Towel", mesh("SM_R3_Cloth_Towel"), terry, (2258, -262, 300.6), 24)
    for k, (y, sx) in enumerate(((-335, -.96), (-222, .94))):
        place(f"Cloth_Curtain{k}", mesh("SM_R3_Cloth_Curtain"), drape, (1638, y, 535), 90, (sx, .75, .96))
    place("Cloth_Shower", mesh("SM_R3_Cloth_Shower"), vinyl, (2292, -325, 500), 90, (1.28, .75, 1.0))             # outside the tub


GROUND = r"""
// Marks on the lot and the road, all worked out from the place, so no two are alike. Kind 0 patch, 1 oil, 2 sealed crack, 3 gravel and mud washed over an edge.
struct S { float h(float2 p) { float3 q = frac(float3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return frac((q.x + q.y) * q.z); }
 float n(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3.0 - 2.0 * f); return lerp(lerp(h(i), h(i + float2(1, 0)), f.x), lerp(h(i + float2(0, 1)), h(i + float2(1, 1)), f.x), f.y); }
 float fb(float2 p) { return n(p) * 0.5 + n(p * 2.1 + 7.7) * 0.28 + n(p * 4.3 + 3.1) * 0.15 + n(p * 9.1 + 1.7) * 0.07; } };
S s;
float2 w = WP.xy, q = UV - 0.5, cm = q * Size.xy;
float2 ed = 0.5 * Size.xy - abs(cm);
float lo = s.fb(w * 0.012), mid = s.fb(w * 0.07), hi = s.fb(w * 0.9);
float a = 0.0, r = 0.6; float3 c = 0.03;
if (Kind < 0.5)
{   // a cut-and-filled patch: straight saw cuts, a tar line round it, finer darker mix, crumbled at one corner
    float e = min(ed.x, ed.y) + 3.0 * (s.n(w * 0.11) - 0.5) - 26.0 * saturate(s.fb(w * 0.05 + 9.0) * 1.6 - 0.95);
    a = smoothstep(0.0, 1.2, e) * 0.90;
    float tar = smoothstep(0.0, 1.0, e) * (1.0 - smoothstep(3.5, 5.5, e + 2.0 * mid));
    c = lerp(float3(0.030, 0.030, 0.031), float3(0.052, 0.050, 0.047), mid) * (0.65 + 0.7 * hi);
    c = lerp(c, float3(0.008, 0.008, 0.009), tar);
    r = lerp(0.62 - 0.25 * lo, 0.20, tar);
}
else if (Kind < 1.5)
{   // oil: a soaked heart with drips round it
    float d = length(q * 2.0) + 0.75 * (s.fb(w * 0.045) - 0.5) + 0.25 * (mid - 0.5);
    a = (1.0 - smoothstep(0.25, 0.85, d)) * 0.80;
    float2 g = floor(w / 11.0); float2 o = (float2(s.h(g), s.h(g + 7.0)) - 0.5) * 6.0;
    a = max(a, 0.7 * step(0.80, s.h(g + 3.0)) * (1.0 - smoothstep(0.8, 1.8, length(frac(w / 11.0) * 11.0 - 5.5 - o))) * (1.0 - smoothstep(0.6, 1.0, length(q * 2.0))));
    c = float3(0.010, 0.009, 0.008); r = 0.22 + 0.3 * mid;
}
else if (Kind < 2.5)
{   // crack sealant: a hand-drawn rubber band wandering along the length
    float y = cm.y - 0.36 * Size.y * (s.fb(float2(cm.x * 0.011 + Size.z, 3.0)) - 0.5) * 2.0 - 5.0 * (s.n(float2(cm.x * 0.07, Size.z)) - 0.5);
    float b = 2.6 + 2.2 * s.n(float2(cm.x * 0.045, Size.z + 4.0));
    a = (1.0 - smoothstep(b - 0.7, b, abs(y))) * smoothstep(0.0, 20.0, ed.x) * smoothstep(0.10, 0.22, s.n(float2(cm.x * 0.02, Size.z + 9.0)));
    c = float3(0.009, 0.009, 0.010); r = 0.24 + 0.25 * hi;
}
else
{   // a broken edge: mud and loose gravel over the asphalt, thinning away from it
    float e = 1.0 - UV.y + 0.75 * (s.fb(w * 0.022) - 0.5) + 0.30 * (mid - 0.5);
    float2 g = floor(w / 2.6); float st = step(1.0 - 0.75 * saturate(e * 1.1 - 0.15), s.h(g)) * (1.0 - smoothstep(0.7, 1.15, length(frac(w / 2.6) * 2.6 - 1.3 - 0.5 * (s.h(g + 5.0) - 0.5))));
    a = max(smoothstep(0.50, 0.86, e) * 0.92, st * 0.95) * smoothstep(0.0, 30.0, ed.x) * smoothstep(0.0, 5.0, ed.y);
    c = lerp(float3(0.060, 0.044, 0.030), float3(0.10, 0.076, 0.054), hi) * (0.7 + 0.5 * lo);
    c = lerp(c, float3(0.16, 0.14, 0.115) * (0.4 + 0.9 * s.h(g + 2.0)), st);
    r = lerp(0.42, 0.75, hi);
}
Rg = r;
return float4(c, saturate(a * Amount));
"""


def ground():
    """E3-19: patches, sealant, oil and washed-over edges on the lot and road."""
    m = new_master("M_R3_GroundDecal", material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
    size = vec(m, "Size", (200, 200, 0))
    c = custom(m, GROUND, {"UV": node(m, unreal.MaterialExpressionTextureCoordinate), "WP": node(m, unreal.MaterialExpressionWorldPosition), "Size": size, "Kind": sca(m, "Kind", 0),
                           "Amount": sca(m, "Amount", 1)}, CMOT.CMOT_FLOAT4, (("Rg", CMOT.CMOT_FLOAT1),))
    MEL.connect_material_property(mask(m, c, "rgb"), "", MP.MP_BASE_COLOR)
    MEL.connect_material_property(mask(m, c, "a"), "", MP.MP_OPACITY)
    MEL.connect_material_property(c, "Rg", MP.MP_ROUGHNESS)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m, only_if_is_dirty=False)
    remove("R3_Ground_")
    P, O, C, E = 0, 1, 2, 3
    for k, (kind, x, y, along, across, yaw, amt) in enumerate((
            (P, 330, -1390, 260, 190, 2, 1), (P, 960, -2050, 420, 150, 0, 1), (P, -420, -2350, 190, 170, 4, .9), (P, 1500, -1180, 170, 240, 1, .9), (P, 700, -3250, 520, 140, 0, 1), (P, 2050, -3640, 330, 150, 0, 1), (P, 2900, -1500, 260, 200, 3, 1),
            (O, 250, -640, 130, 110, 20, 1), (O, 850, -820, 150, 120, 70, 1), (O, 1150, -640, 110, 100, 130, .8), (O, 1750, -800, 120, 130, 10, 1), (O, 560, -760, 120, 150, 40, .9), (O, 1440, -720, 110, 120, 15, .7), (O, 2000, -780, 130, 110, 80, .8),
            (C, 500, -1650, 900, 90, 12, 1), (C, 1500, -2150, 1100, 110, -8, 1), (C, 150, -2050, 700, 80, 75, 1), (C, 1100, -3400, 1400, 110, 3, 1), (C, 2300, -3150, 1200, 100, -4, 1), (C, 2300, -1900, 800, 90, 60, 1), (C, -200, -3500, 900, 90, 5, 1),
            (E, 3110, -750, 1100, 210, 90, 1), (E, 3115, -1850, 1200, 190, 90, 1), (E, -1710, -1500, 1400, 200, -90, 1), (E, 500, -2715, 1500, 180, 0, 1), (E, 2100, -2720, 1400, 170, 0, 1))):
        i = mi(f"MI_R3_Ground{k}", "M_R3_GroundDecal", Kind=kind, Size=(along, across, k * 3.7), Amount=amt)
        a = acts.spawn_actor_from_class(unreal.DecalActor, unreal.Vector(x, y, 0), rot(0))
        a.set_actor_label(f"R3_Ground_{k}")
        a.set_actor_rotation(unreal.MathLibrary.make_rot_from_xy(unreal.Vector(0, 0, -1), unreal.Vector(-math.sin(math.radians(yaw)), math.cos(math.radians(yaw)), 0)), False)
        d = a.get_component_by_class(unreal.DecalComponent)
        d.set_editor_property("decal_size", unreal.Vector(16, across / 2, along / 2))
        d.set_decal_material(i)
        d.set_editor_property("sort_order", 1)


def farcars():
    """The plain stand-ins before the diner and at the pumps were toys from the kerb: whole parked cars instead."""
    cars = {n: [a for a in _all if a.get_actor_label().startswith(f"Car{n}_SM_")] for n in range(4)}
    remove("R3_Far_")
    for k, (n, flip) in enumerate(((3, 0), (0, 180), (2, 90))):
        t = find(f"FarParked_{k}_Body")
        if not t:
            continue
        src = next(a for a in cars[n] if a.get_actor_label().endswith("_SM_Frame"))
        o, yaw = src.get_actor_location(), {0: 95, 1: 86, 2: 5}[k] - src.get_actor_rotation().yaw + (180 if flip == 180 else 0)
        c, s, at = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), t.get_actor_location()
        for a in cars[n]:
            d, r, m = a.get_actor_location() - o, a.get_actor_rotation(), a.static_mesh_component
            p = place(f"Far_{k}_{a.get_actor_label()[5:]}", m.static_mesh, list(m.get_materials()), (at.x + d.x * c - d.y * s, at.y + d.x * s + d.y * c, at.z + d.z), r.yaw + yaw, pitch=r.pitch, roll=r.roll)
            p.set_actor_scale3d(a.get_actor_scale3d())
        for part in ("Body", "Glass", "Wheels"):
            find(f"FarParked_{k}_{part}").set_actor_hidden_in_game(True)


def plates():
    """The number plates burnt out to a blank white in the beam: old, dusty enamel instead of pure white."""
    m = new_master("M_R3_PlateSheetMetal")
    tex = node(m, unreal.MaterialExpressionTextureObjectParameter, parameter_name="Atlas", texture=unreal.load_asset("/Game/LiveFeed/Motel/Exterior/Tex/T_Ext_Plates") or next(
        unreal.load_asset(str(a.package_name)) for a in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path("/Game/LiveFeed", True) if str(a.asset_name) == "T_Ext_Plates"))
    v = vec(m, "Cell", (0, 0, .5))
    c = custom(m, """float3 t = Texture2DSampleLevel(Tex, TexSampler, lerp(Cell, Cell + 0.496, frac(UV)), 0).rgb;
float g = Texture2DSample(Dirt, DirtSampler, UV * 1.7).r;
return pow(t, 1.35) * lerp(0.20, 0.34, g);""", {"UV": node(m, unreal.MaterialExpressionTextureCoordinate), "Tex": tex, "Cell": mask2(m, v),
                  "Dirt": node(m, unreal.MaterialExpressionTextureObjectParameter, parameter_name="Dirt", texture=EAL.load_asset(T4("ConcretePittedRough", "D")))}, CMOT.CMOT_FLOAT3)
    MEL.connect_material_property(c, "", MP.MP_BASE_COLOR)
    MEL.connect_material_property(sca(m, "Roughness", .5), "", MP.MP_ROUGHNESS)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m, only_if_is_dirty=False)
    for a in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path("/Game/LiveFeed", True):
        if str(a.asset_name).startswith("MI_ExtPlate_"):
            i = a.get_asset()
            cell = MEL.get_material_instance_vector_parameter_value(i, "Cell")
            i.set_editor_property("parent", m)
            MEL.set_material_instance_vector_parameter_value(i, "Cell", cell)
            EAL.save_loaded_asset(i, only_if_is_dirty=False)


def mask2(m, e):
    k = node(m, unreal.MaterialExpressionComponentMask, r=True, g=True, b=False, a=False)
    MEL.connect_material_expressions(e, "", k, "")
    return k


# ------------------------------------------------------------------------------------------------------------ the range
def surfaces():
    """E3-06, E3-23: rebuilds the block wall's and the ceiling's masters from create_scanned_surfaces.py; the instances stay."""
    g = scan_source()
    b, grey = g["build_world_master"], WHITE
    b("M_RangeBlockWall", g["WALL_COLOR"], g["WALL_NORMAL"], {"BC": (grey, False)}, {"BandH": 122.0, "Contrast": 0.35, "NormalStrength": 1.0},
      {"Upper": (0.56, 0.55, 0.505), "Lower": (0.165, 0.185, 0.20)})
    b("M_RangeCeilingTile", g["CEIL_COLOR"], g["CEIL_NORMAL"], {}, {"NormalStrength": 1.0}, {"Color": (0.66, 0.66, 0.635)})
    remove("R3_Corner_")
    cube, wall = EAL.load_asset("/Engine/BasicShapes/Cube.Cube"), EAL.load_asset("/Game/LiveFeed/Range/MI_Range_Wall")
    for s in (-1, 1):                                                               # E3-29: the gap between the rounded wall ends
        place(f"Corner_{s}", cube, wall, (-599.5, s * 449.5, 155), yaw=45, scale=(.030, .030, 3.3), shadow=False)


def trap():
    """E3-07, E3-24."""
    ply = mi("MI_R3_WoodBaffle", Tex="T_R3_Ply", Nrm="T_R3_Ply_N", NormalStrength=1, Tint=(1.25, 1.50, 1.85), Rough=.82, Vary=.12)
    iron = mi("MI_R3_SheetMetalIron", Tint=(.055, .057, .06), Rough=.55, Grime=.6, GrimeColor=(.07, .04, .025), Vary=.25, FootZ=-500)
    zinc = mi("MI_R3_SheetMetalZinc", Tint=(.36, .36, .35), Rough=.42, Metallic=.9, Grime=.4, Vary=.2, FootZ=-500)
    plate = mi("MI_R3_SteelTrap", Tex="T_R3_Trap", Nrm="T_R3_Trap_N", NormalStrength=1, Tint=(.95, .95, .95), Rough=.50, Metallic=.35, Vary=.12)
    rub = mi("MI_R3_RubberCrumb", Tex=PH("rocks_ground_02", "diffuse"), Nrm=PH("rocks_ground_02", "nor_dx"), Tile=2.5, NormalStrength=1.6, Tint=(.16, .16, .165), Rough=.9, Vary=.35)
    remove("R3_Baffle_", "R3_Trap_", "OverheadBaffle_")
    for k, x in enumerate(range(500, 2600, 400)):
        yaw = 0 if k % 2 == 0 else 0
        for part, m in (("Ply", ply), ("Steel", iron), ("Bolt", zinc)):
            place(f"Baffle_{part}{k}", mesh(f"SM_R3_Baffle_{part}", "complex" if part != "Bolt" else "none"), m, (x, 0, 265), yaw, (1, -1 if k % 2 else 1, 1), pitch=-35, solid=part != "Bolt")
        place(f"Baffle_Hang{k}", mesh("SM_R3_Baffle_Hang"), zinc, (x, 0, 265))
    at = (2780, 0, 160)
    place("Trap_Plate", mesh("SM_R3_Trap_Plate", "complex"), plate, at, pitch=42, solid=True)
    place("Trap_Seam", mesh("SM_R3_Trap_Seam", "complex"), iron, at, pitch=42, solid=True)
    place("Trap_Berm", mesh("SM_R3_Trap_Berm", "complex"), rub, (2592, 0, 0), solid=True)
    place("Trap_Crumb", mesh("SM_R3_Trap_Crumb"), mi("MI_R3_RubberBits", Tint=(.018, .018, .019), Rough=.85, Vary=.4), (2592, 0, 0), shadow=False)
    f = {k: next(a.static_mesh_component for a in _all if a.get_actor_label() == f"{k}_26") for k in ("FixtureLens", "FixtureBody")}
    for k, y in enumerate((-300, -100, 100, 300)):
        for n, c in f.items():
            place(f"Trap_{n}{k}", c.static_mesh, [c.get_material(0)], (2566, y, 320), 90, shadow=False, tags=("RangeFixture",) if n == "FixtureLens" else ())
        lamp(unreal.RectLight, f"Trap_Light{k}", (2572, y, 306), rot(pitch=-38), 11000.0, (1, .97, .92), 900.0, False, ("RangeLight",), source_width=120.0, source_height=12.0)


STEPS = {"shops": ("Lvl_Motel_Slice", shops), "stair": ("Lvl_Motel_Slice", stair), "sidewall": ("Lvl_Motel_Slice", sidewall), "lotlamp": ("Lvl_Motel_Slice", lotlamp),
         "soda": ("Lvl_Motel_Slice", soda), "dumpster": ("Lvl_Motel_Slice", dumpster), "ground": ("Lvl_Motel_Slice", ground), "farcars": ("Lvl_Motel_Slice", farcars), "plates": ("Lvl_Motel_Slice", plates), "drips": ("Lvl_Motel_Slice", drips), "cloth": ("Lvl_Motel_Slice", cloth),
         "surfaces": ("Lvl_Range", surfaces), "trap": ("Lvl_Range", trap)}


def main():
    for d in ("", "/Mat", "/Mesh", "/Tex"):
        if not EAL.does_directory_exist(DST + d):
            EAL.make_directory(DST + d)
    if not EAL.does_asset_exist(f"{DST}/Mat/M_R3_Surface") or "mats" in ONLY:
        surface_master()
    steps = [k for k in STEPS if not ONLY or k in ONLY]
    for lv in ("Lvl_Motel_Slice", "Lvl_Range"):
        mine = [k for k in steps if STEPS[k][0] == lv]
        if mine:
            open_map(lv)
            for k in mine:
                STEPS[k][1]()
            close_map()
            say(f"round 3: {mine} in {lv}")


if __name__ == "__main__":
    main()
