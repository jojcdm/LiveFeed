# LIVE FEED - second half of round 3's environment findings: imports what lf_props_round4*.py (and lf_room205_textures.py) made into
# /Game/LiveFeed/Round4 and puts it into the two levels. One step per finding; every step takes its own earlier work (labels "R4_...") out
# first, so each can be run again after create_motel_map.py or create_range_map.py have rebuilt a map.
#   Scripts/lf_tool.sh py Scripts/place_round4.py R4_ONLY=car,trees
import json
import math
import os
import sys

import unreal

ROOT = "C:/Dev/LiveFeed/"
sys.path.insert(0, ROOT + "Scripts")
import place_round3 as r3  # noqa: E402
from place_round3 import CMOT, EAL, FLAT, MEL, MP, PH, WHITE, acts, custom, find, mask, node, remove, rot, say, sca, tools, vec  # noqa: E402, F401

r3.DST, r3.SRC = "/Game/LiveFeed/Round4", ROOT + "Saved/Round4/src"
DST, SRC = r3.DST, r3.SRC
ONLY = [k for k in os.environ.get("R4_ONLY", "").split(",") if k]
R205, RTEX = "/Game/LiveFeed/Motel/Room205", ROOT + "Saved/Room205Build/tex"
MOT = "/Game/LiveFeed/Motel"


# ------------------------------------------------------------------------------------------------------------ materials
# One master for nearly everything here: sheet x vertex colour x tint, a little noise, optional rain. The vertex colours carry the shades
# (tree bark, brush, mats, straps), so a plant with eight browns is one draw.
SURF = r"""
struct S { float h(float3 p) { p = frac(p * float3(0.1031, 0.1130, 0.0973)); p += dot(p, p.yzx + 33.33); return frac((p.x + p.y) * p.z); }
 float n(float3 p) { float3 i = floor(p), f = frac(p); f = f * f * (3.0 - 2.0 * f);
  return lerp(lerp(lerp(h(i), h(i + float3(1,0,0)), f.x), lerp(h(i + float3(0,1,0)), h(i + float3(1,1,0)), f.x), f.y),
              lerp(lerp(h(i + float3(0,0,1)), h(i + float3(1,0,1)), f.x), lerp(h(i + float3(0,1,1)), h(i + float3(1,1,1)), f.x), f.y), f.z); } };
S s;
float3 t = Texture2DSample(Tex, TexSampler, Cell.xy + UV * Tile * Cell.zw).rgb;                 // Cell: which part of a sheet (0 0 1 1 = all)
float lo = s.n(WP * 0.023), hi = s.n(WP * 0.29);
float3 c = t * pow(max(VC.rgb, 0.0), Gam) * Tint.rgb * (1.0 + Vary * (lo + hi - 1.0));
float r = saturate(Rough + 0.12 * (hi - 0.5));
c *= lerp(1.0, 0.72, Wet);
r = lerp(r, 0.12 + 0.35 * r, Wet * (0.4 + 0.6 * saturate(VN.z)));
Rg = r;
return c;
"""


def masters():
    put = MEL.connect_material_property
    m = r3.new_master("M_R4_Surface", two_sided=True)
    tex = node(m, unreal.MaterialExpressionTextureObjectParameter, parameter_name="Tex", texture=EAL.load_asset(WHITE))
    uv, vn = node(m, unreal.MaterialExpressionTextureCoordinate), node(m, unreal.MaterialExpressionVertexNormalWS)
    cell, tile = vec(m, "Cell", (0, 0, 1)), sca(m, "Tile", 1)
    cell.set_editor_property("default_value", unreal.LinearColor(0, 0, 1, 1))
    c4 = node(m, unreal.MaterialExpressionAppendVector)
    MEL.connect_material_expressions(cell, "", c4, "A")
    MEL.connect_material_expressions(cell, "A", c4, "B")
    c = custom(m, SURF, {"UV": uv, "Tex": tex, "VC": node(m, unreal.MaterialExpressionVertexColor), "WP": node(m, unreal.MaterialExpressionWorldPosition), "VN": vn, "Cell": c4,
                         "Tile": tile, "Tint": vec(m, "Tint", (1, 1, 1)), "Gam": sca(m, "Gamma", 1), "Vary": sca(m, "Vary", .15), "Rough": sca(m, "Rough", .75), "Wet": sca(m, "Wet", 0)},
               CMOT.CMOT_FLOAT3, (("Rg", CMOT.CMOT_FLOAT1),))
    put(c, "return", MP.MP_BASE_COLOR) or put(c, "", MP.MP_BASE_COLOR)
    put(c, "Rg", MP.MP_ROUGHNESS)
    put(sca(m, "Specular", .35), "", MP.MP_SPECULAR)
    put(sca(m, "Metallic", 0), "", MP.MP_METALLIC)
    nuv = custom(m, "return Cell.xy + UV * Tile * Cell.zw;", {"UV": uv, "Cell": c4, "Tile": tile}, CMOT.CMOT_FLOAT2)
    nt = node(m, unreal.MaterialExpressionTextureSampleParameter2D, parameter_name="Nrm", texture=r3.flat_normal(), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    MEL.connect_material_expressions(nuv, "", nt, "UVs") or MEL.connect_material_expressions(nuv, "", nt, "Coordinates")
    fl = custom(m, "return normalize(float3(N.xy * K, N.z));", {"N": nt, "K": sca(m, "NormalStrength", 0)}, CMOT.CMOT_FLOAT3)
    put(fl, "", MP.MP_NORMAL)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m, only_if_is_dirty=False)

    # Stains and scuffs as decals: colour and cover from one picture.
    d = r3.new_master("M_R4_Stain", material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
    t = node(d, unreal.MaterialExpressionTextureSampleParameter2D, parameter_name="Tex", texture=r3.texture("T_R4_DripStain"))
    put(t, "RGB", MP.MP_BASE_COLOR)
    a = node(d, unreal.MaterialExpressionMultiply)
    MEL.connect_material_expressions(t, "A", a, "A")
    MEL.connect_material_expressions(sca(d, "Amount", 1), "", a, "B")
    put(a, "", MP.MP_OPACITY)
    put(sca(d, "Rough", .8), "", MP.MP_ROUGHNESS)
    MEL.recompile_material(d)
    EAL.save_loaded_asset(d, only_if_is_dirty=False)


def V(name, **kw):
    return r3.mi("MI_R4_" + name, "M_R4_Surface", **{"Gamma": GAMMA, **kw})


def put_label(label, sm, mats, loc=(0, 0, 0), yaw=0.0, scale=1.0, **kw):
    a = r3.place("x", sm, mats, loc, yaw, scale, **kw)
    a.set_actor_label("R4_" + label)
    r3._all.append(a)
    return a


# ------------------------------------------------------------------------------------------------------------ importing
GAMMA = 1.0


def glb(name, nanite=False):
    """Saved/Round4/src/<name>.glb -> /Game/LiveFeed/Round4/Mesh/<name>, its slots kept in the order of slots(sm)."""
    path, src = f"{DST}/Mesh/{name}", f"{SRC}/{name}.glb"
    if r3.stale(path, src):
        tmp = f"{DST}/ImportTmp"
        t = unreal.AssetImportTask()
        for k, v in (("filename", src), ("destination_path", tmp), ("destination_name", name), ("replace_existing", True), ("automated", True), ("save", False)):
            t.set_editor_property(k, v)
        tools.import_asset_tasks([t])
        sm = next((o for o in (EAL.load_asset(a) for a in EAL.list_assets(tmp, recursive=True)) if isinstance(o, unreal.StaticMesh)), None)
        if sm is None:
            raise RuntimeError("ROUND4: import failed for " + src)
        sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        ns = sm.get_editor_property("nanite_settings")
        ns.set_editor_property("enabled", nanite)
        for k, v in (("shape_preservation", getattr(unreal.NaniteShapePreservation, "PRESERVE_AREA", None) if hasattr(unreal, "NaniteShapePreservation") else None), ("preserve_area", True)):
            try:
                if nanite and v is not None:
                    ns.set_editor_property(k, v)
            except Exception:
                pass
        sub.set_nanite_settings(sm, ns, True)
        unreal.EditorStaticMeshLibrary.remove_collisions(sm)
        for i, s in enumerate(sm.get_editor_property("static_materials")):
            sm.set_material(i, EAL.load_asset(f"{DST}/Mat/M_R4_Surface"))
        if EAL.does_asset_exist(path):
            EAL.delete_asset(path)
        EAL.rename_loaded_asset(sm, path)
        EAL.save_asset(path, only_if_is_dirty=False)
        EAL.delete_directory(tmp)
        say(f"round 4 mesh {name}: {slots(EAL.load_asset(path))}")
    return EAL.load_asset(path)


def slots(sm):
    return [str(s.material_slot_name) for s in sm.get_editor_property("static_materials")]


def by(sm, table):
    """The table's materials in the mesh's slot order (the importer may decorate the names)."""
    out = []
    for s in slots(sm):
        k = s if s in table else next((q for q in sorted(table, key=len, reverse=True) if q in s), None)
        if k is None:
            raise RuntimeError(f"ROUND4: {sm.get_name()} has no material for slot {s}")
        out.append(table[k])
    return out


def own(sm, mats):
    """Materials on the mesh itself (for what code places)."""
    for i, m in enumerate(mats):
        sm.set_material(i, m)
    EAL.save_loaded_asset(sm, only_if_is_dirty=False)


def swap(actor, sm, mats, loc=None, r=None, scale=None):
    c = actor.static_mesh_component
    c.set_static_mesh(sm)
    for i in range(max(c.get_num_materials(), len(mats))):
        c.set_material(i, mats[i] if i < len(mats) else None)
    if loc:
        actor.set_actor_location(unreal.Vector(*loc), False, False)
    if r is not None:
        actor.set_actor_rotation(r, False)
    if scale is not None:
        actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))


def like(*words):
    return [a for a in r3._all if all(w in a.get_actor_label() for w in words)]


def reimport(name, folder=f"{R205}/Tex"):
    """A redrawn sheet over the old one; its compression and other settings stay."""
    path, src = f"{folder}/{name}", f"{RTEX}/{name}.png"
    if r3.stale(path, src):
        tx = r3.import_file(src, folder, name)
        if name.endswith(("_N", "_M")):
            tx.set_editor_property("srgb", False)
            tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if name.endswith("_N") else unreal.TextureCompressionSettings.TC_MASKS)
        EAL.save_loaded_asset(tx, only_if_is_dirty=False)
        say(f"round 4 sheet {name} {tx.blueprint_get_size_x()} x {tx.blueprint_get_size_y()}")


def setp(path, **kw):
    m = EAL.load_asset(path)
    for k, v in kw.items():
        if isinstance(v, str):
            MEL.set_material_instance_texture_parameter_value(m, k, EAL.load_asset(v))
        elif isinstance(v, tuple):
            MEL.set_material_instance_vector_parameter_value(m, k, unreal.LinearColor(*v, 1.0) if len(v) == 3 else unreal.LinearColor(*v))
        else:
            MEL.set_material_instance_scalar_parameter_value(m, k, float(v))
    MEL.update_material_instance(m)
    EAL.save_loaded_asset(m, only_if_is_dirty=False)


# ------------------------------------------------------------------------------------------------------------ the motel
def collision():
    """What cannot really be hit: the lamp heads' glass and bowls (the pole and head stop bullets)."""
    for a in like("R3_Lamp_Lens") + like("R3_Lamp_Refl") + like("R3_Corner_"):
        a.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        a.static_mesh_component.set_collision_profile_name("NoCollision")
        a.set_actor_enable_collision(False)
        say("no collision: " + a.get_actor_label())


CV = "/Game/CitySampleVehicles/vehicle02_Car/Material"


def car():
    """E3-11, E3-22: the navy wagon. Its lamp bowls and chrome were pure mirrors with a black night to mirror, so a torch found nothing:
    they get a cast-aluminium look that answers light. The plate moves up onto the bumper in a holder; the cabin goes dark grey, with belts,
    a screen and somebody's rubbish, behind dustier glass."""
    remove("R4_Car")
    fr, gl = find("Car0_SM_Frame"), find("Car0_SM_All_Trans")
    c, g = fr.static_mesh_component, gl.static_mesh_component
    bowl = V("MetalLampBowl", Tint=(.80, .80, .78), Rough=.20, Metallic=.55, Specular=.8, Vary=.1)
    chrome = V("MetalGrilleChrome", Tint=(.62, .62, .61), Rough=.24, Metallic=.60, Specular=.8, Vary=.25)
    black = V("PlasticGrille", Tint=(.022, .022, .023), Rough=.48)
    cabin = r3.mi("MI_R4_PlasticCabin", f"{CV}/MI/MI_vehCar_vehicle02_12", **{"Val Mult": .30, "Sat Mult": .45})
    for car_ in (c, find("R3_Far_1_SM_Frame").static_mesh_component):
        for i, m in ((11, bowl), (7, chrome), (9, chrome), (2, black), (6, cabin)):
            car_.set_material(i, m)
    lens = r3.mi("MI_R4_GlassLampLens", f"{CV}/MI/MI_vehCar_vehicle02_4", **{"Opacity Facing": .05, "Opacity Edge": .55, "Dust Amt PI": .18})
    g.set_material(4, lens)
    T = fr.get_actor_transform()

    def at(p):
        q = T.transform_location(unreal.Vector(*p))
        return (q.x, q.y, q.z)
    yaw = fr.get_actor_rotation().yaw
    pl, ins = glb("SM_R4_Plate"), glb("SM_R4_CarInside")
    t = {"Plate": EAL.load_asset(f"{MOT}/Instances/MI_ExtPlate_0"), "Holder": V("PlasticHolder", Rough=.5), "Bolt": V("MetalBolt", Rough=.45, Metallic=.6)}
    put_label("Car_Plate_F", pl, by(pl, t), at((236.6, 0, 57.5)), yaw, pitch=-2)
    put_label("Car_Plate_R", pl, by(pl, t), at((-236.2, 0, 96.5)), yaw + 180, pitch=5)
    put_label("Car_Inside", ins, by(ins, {"Strap": V("ClothStrap", Rough=.62), "Bolt": t["Bolt"], "Red": V("PlasticRedClip", Rough=.4), "Gloss": V("PlasticScreen", Rough=.10, Specular=.5, Vary=0),
                                          "Paper": V("PaperForms", Rough=.85), "Card": V("CardboardBag", Rough=.88), "Coat": V("ClothCoat", Rough=.95, Specular=.15)}), at((0, 0, 0)), yaw)


PATCH = r"""
// A pothole repair, not a rectangle: cut by hand, so every side bends its own way and the corners are gone; a tar seal brushed round it
// that is thick here and missing there. It writes colour only, so the water lies on it exactly as on the asphalt round it.
struct S { float h(float2 p) { float3 q = frac(float3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return frac((q.x + q.y) * q.z); }
 float n(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3.0 - 2.0 * f); return lerp(lerp(h(i), h(i + float2(1, 0)), f.x), lerp(h(i + float2(0, 1)), h(i + float2(1, 1)), f.x), f.y); }
 float fb(float2 p) { return n(p) * 0.5 + n(p * 2.1 + 7.7) * 0.28 + n(p * 4.3 + 3.1) * 0.15 + n(p * 9.1 + 1.7) * 0.07; } };
S s;
float2 w = WP.xy, cm = (UV - 0.5) * Size.xy;
float2 bend = float2(s.n(float2(cm.y * 0.013, Size.z)), s.n(float2(cm.x * 0.013, Size.z + 5.0))) - 0.5;
float2 p = cm + bend * 46.0 + 7.0 * (s.n(w * 0.09) - 0.5);
float2 q = abs(p) - (0.5 * Size.xy - 46.0);
float e = 22.0 - (length(max(q, 0.0)) + min(max(q.x, q.y), 0.0)) + 5.0 * (s.fb(w * 0.16 + 3.0) - 0.5);
float hi = s.fb(w * 0.9), mid = s.fb(w * 0.07), gap = s.fb(w * 0.021 + 11.0);
float width = 1.2 + 6.5 * saturate(s.fb(w * 0.035 + 2.0) * 1.7 - 0.45);
float tar = (1.0 - smoothstep(width * 0.6, width, abs(e - 1.0 + 1.5 * (hi - 0.5)))) * smoothstep(0.36, 0.50, gap);
float body = smoothstep(0.0, 2.5, e) * (0.50 + 0.20 * mid);
float crumb = step(0.80, s.h(floor(w / 1.7))) * (1.0 - smoothstep(0.0, 12.0, abs(e + 3.0)));
float3 c = lerp(float3(0.020, 0.020, 0.0205), float3(0.044, 0.043, 0.041), hi);
float a = max(body, 0.5 * crumb);
c = lerp(c, float3(0.0065, 0.0065, 0.007), tar);
a = max(a, 0.92 * tar);
return float4(c, saturate(a * Amount));
"""


def patch():
    """E3-19 again: the lot's repairs looked like flat rectangles laid on top."""
    m = r3.new_master("M_R4_Patch", material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
    c = custom(m, PATCH, {"UV": node(m, unreal.MaterialExpressionTextureCoordinate), "WP": node(m, unreal.MaterialExpressionWorldPosition), "Size": vec(m, "Size", (200, 200, 0)),
                          "Amount": sca(m, "Amount", 1)}, CMOT.CMOT_FLOAT4)
    MEL.connect_material_property(mask(m, c, "rgb"), "", MP.MP_BASE_COLOR)
    MEL.connect_material_property(mask(m, c, "a"), "", MP.MP_OPACITY)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m, only_if_is_dirty=False)
    n = 0
    for k in range(60):
        a = find(f"R3_Ground_{k}")
        mi_ = EAL.load_asset(f"/Game/LiveFeed/Round3/Mat/MI_R3_Ground{k}") if a else None
        if not mi_ or MEL.get_material_instance_scalar_parameter_value(mi_, "Kind") > .5:
            continue
        d = a.get_component_by_class(unreal.DecalComponent)
        e = d.get_editor_property("decal_size")
        d.set_decal_material(r3.mi(f"MI_R4_Patch{k}", "M_R4_Patch", Size=(e.z * 2, e.y * 2, k * 3.7), Amount=.95))
        n += 1
    say(f"round 4: {n} patches")


def trees():
    """E3-20: five grown trees in place of three balls on sticks, and brush in patches with dead stems and litter."""
    import random
    leaf, bark = V("FoliageLeaf", Rough=.78, Specular=.2, Wet=.25, Vary=.5), V("WoodBark", Rough=.9, Specular=.2, Wet=.35, Vary=.4)
    T = [glb(f"SM_R4_Tree{i}", True) for i in range(5)]
    B = [glb(f"SM_R4_Brush{i}", True) for i in "ABC"]
    r = random.Random(20)
    hts = [t.get_bounding_box().max.z for t in T]
    n, last = 0, -1
    for a in sorted(like("Tree_"), key=lambda a: a.get_actor_label()):
        l = a.get_actor_label()
        if not l[5:].isdigit():
            if l.endswith("_Leaf"):
                a.set_actor_hidden_in_game(True)
                a.set_is_temporarily_hidden_in_editor(True)
                a.static_mesh_component.set_visibility(False)
                a.static_mesh_component.set_cast_shadow(False)
            continue
        k = r.choices(range(5), (28, 26, 22, 14, 10))[0]
        while k == last:
            k = r.randrange(5)
        last = k
        h = r.uniform(360, 760) if k != 4 else r.uniform(300, 560)
        swap(a, T[k], by(T[k], {"Leaf": leaf, "Bark": bark}), scale=h / hts[k])
        a.static_mesh_component.set_visibility(True)
        n += 1
    for a in like("Scrub_"):
        l = a.get_actor_label()
        if not l[6:].isdigit():
            continue
        p, k = a.get_actor_location(), r.randrange(3)
        south = p.y < -2700                                                          # the strip between the lot and the pavement is 125 cm deep
        if south:
            k, p.y = 2, -2776.0
        s = r.uniform(.8, 1.15)
        a.set_actor_location(p, False, False)
        swap(a, B[k], by(B[k], {"Leaf": leaf, "Bark": bark}), r=rot(r.choice((0, 180)) + r.uniform(-3, 3) if south else 90 * r.choice((1, -1)) + r.uniform(-25, 25)))
        a.set_actor_scale3d(unreal.Vector(s, .50 if south else s, s * r.uniform(.85, 1.2)))
    say(f"round 4: {n} trees")


def tubes():
    """E3-17: from the lot a 26 mm tube is under a pixel high and breaks into dashes. Past 9 m a wider, dimmer stand-in takes its place: the
    same light over more pixels, the same tags, so it flickers and dies with the real one."""
    remove("R4_TubeFar")
    n = 0
    for a in like("Tube_"):
        l = a.get_actor_label()
        if not l[5:].isdigit():
            continue
        c = a.static_mesh_component
        m = c.get_material(0)
        m = m if isinstance(m, unreal.MaterialInstanceConstant) else None
        if m is None:
            continue
        b = MEL.get_material_instance_scalar_parameter_value(m, "Bright")
        far = r3.mi(f"MI_R4_{m.get_name()}_Far", m.get_path_name().split(".")[0], Bright=b / 2.4)
        p = a.get_actor_location()
        e = c.get_editor_property("static_mesh").get_bounding_box()
        mid = .5 * (e.min.z + e.max.z)                                              # the tube hangs below its origin: keep its middle where it is
        f = put_label(f"TubeFar_{l[5:]}", c.get_editor_property("static_mesh"), far, (p.x, p.y, p.z + mid * (1 - 2.6)), a.get_actor_rotation().yaw, (1, 2.6, 2.6), shadow=False, light=True,
                      tags=[str(t) for t in a.tags])
        f.static_mesh_component.set_editor_property("min_draw_distance", 900.0)
        n += 1
    say(f"round 4: {n} far tubes")


ROOM = (1620.0, -390.0, 300.0)


def room():
    """E3-31, 33, 34, 35, 36, 38, 43, 44."""
    remove("R4_Room")
    for t in ("WallMarks_M", "BathTile_D", "BathTile_N", "Labels_D", "Bedspread_D", "Bedspread_N"):
        reimport("T_R205_" + t)
    M = f"{R205}/Mat/MI_R205_"
    setp(M + "BathTile", TileU=.5787, TileV=.5787, DirtBase=.18, Streaks=.22, NormalStrength=1.0)
    setp(M + "PaperSheet", Normal2Strength=.18)
    setp(M + "PaperPillow", Normal2Strength=.18)
    setp(M + "PaperBedspread", Normal2Strength=.35)
    setp(M + "PaperFoam", Tint=(.50, .48, .42), DirtBase=.42, DirtAmount=1.2)
    setp(M + "PaperWhite", Tint=(.50, .48, .42), DirtBase=.45)
    setp(M + "PaperKraft", DirtBase=.45)
    # the bed
    mats = {"Bedspread": EAL.load_asset(M + "PaperBedspread"), "Sheet": EAL.load_asset(M + "PaperSheet"), "Pillow": EAL.load_asset(M + "PaperPillow")}
    for word, name, loc in (("Bedspread", "SM_R4_BedQuilt", None), ("TopSheet", "SM_R4_BedSheet", None), ("PillowA", "SM_R4_PillowA", (258, 336, 58)), ("PillowB", "SM_R4_PillowB", (326, 338, 58))):
        got = [a for a in like("R205_", word)]
        if len(got) != 1:
            raise RuntimeError(f"ROUND4: {len(got)} actors for {word}")
        sm = glb(name)
        swap(got[0], sm, by(sm, mats), loc and tuple(a + b for a, b in zip(ROOM, loc)), loc and rot(0))
    # walls, bathroom, table
    flakes = V("PaperCurl", Rough=.9, Specular=.2)
    for label, name, t, loc in (
            ("Room_Curls", "SM_R4_PaperCurls", {"Paper": flakes}, ROOM),
            ("Room_BathCeiling", "SM_R4_BathCeiling", {"Ceiling": V("DrywallBathCeiling", Tex="T_R4_BathCeiling", Nrm="T_R4_BathCeiling_N", NormalStrength=1.0, Tint=(.60, .62, .55), Rough=.6, Vary=.08),
                                                       "Flake": V("PaperPaintFlake", Rough=.7)}, ROOM),
            ("Room_Caulk", "SM_R4_Caulk", {"Caulk": V("RubberCaulk", Rough=.45)}, ROOM),
            ("Room_Crumbs", "SM_R4_Crumbs", {"Crumb": V("PaperCrumb", Rough=.85)}, (1686, -328, 375.7)),
            ("Room_Water", "SM_R4_Water", {"Water": V("WaterToilet", Rough=.02, Specular=.6, Vary=0)}, (2252, -386.6, 301))):
        sm = glb(name)
        put_label(label, sm, by(sm, t), loc, shadow="Crumb" not in label and "Water" not in label)
    for a in like("R205_Vent"):
        c = a.static_mesh_component
        for i in range(c.get_num_materials()):
            n = c.get_material(i).get_name()
            if "White" in n:
                c.set_material(i, r3.mi("MI_R4_PlasticVentDusty", M + "PlasticWhite", Tint=(.40, .385, .33), DirtBase=1.1, DirtAmount=1.4, DirtColor=(.10, .09, .075), Roughness=.8))
    for a in like("R205_Picture"):
        a.static_mesh_component.set_material(0, r3.mi("MI_R4_WoodGiltFrame", M + "WoodVeneer", Tint=(.62, .42, .20), WearAmount=.28, WearColor=(.20, .135, .07), Roughness=.38, Metallic=.25, DirtBase=.35, TileU=2.5, TileV=2.5))
    # the painted steel doors: a quarter of the sheet each
    n = 0
    for k, tint in enumerate(((1, 1, 1), (.92, .95, 1), (1.06, 1.04, 1), (.95, 1, .98))):
        V(f"SheetMetalDoor{k}", Tex="T_R4_Doors", Nrm="T_R4_Doors_N", NormalStrength=1.0, Cell=(k * .25, 0, .25, 1), Tint=tint, Rough=.42, Vary=.10, Specular=.5)
    for a in r3._all:
        if not isinstance(a, unreal.StaticMeshActor):
            continue
        c = a.static_mesh_component
        for i in range(c.get_num_materials()):
            m = c.get_material(i)
            if m and m.get_name().startswith("MI_Ext_Door_"):
                c.set_material(i, EAL.load_asset(f"{DST}/Mat/MI_R4_SheetMetalDoor{m.get_name()[-1]}"))
                n += 1
    say(f"round 4: {n} doors")


def walks():
    """E3-39, E3-41: the heater units get older, with runs below them; the walks become poured concrete with joints."""
    remove("R4_Walk")
    I = f"{MOT}/Instances/MI_Ext_SheetMetal_AC_"
    setp(I + "0", Tint=(.36, .30, .185), Grime=1.15, Streaks=1.25, Variation=.30, RoughnessMul=.85)
    setp(I + "1", Tint=(.27, .225, .14), Grime=1.4, Streaks=1.35, Variation=.35, RoughnessMul=.95)
    setp(I + "2", Tint=(.40, .36, .27), Grime=.95, Streaks=1.1, Variation=.28, RoughnessMul=.80)
    B2 = "/Game/Textures4K/BrushedConcrete2/T_BrushedConcrete2_4K_"
    deck = r3.mi("MI_R4_ConcreteWalk", "/Game/Textures4K/Motel/MI_Motel4K_Walkway", TileCm=310, Tile2Cm=430, Mix=.5, Variation=.30, Grime=1.15, Tint=(.36, .345, .31),
                 BaseColorA=B2 + "D", NormalA=B2 + "N", ORMA=B2 + "ARM")
    for l in ("A_Sidewalk", "B_Sidewalk", "A_WalkDeck", "B_WalkDeck", "Walk_N_W", "Walk_N_E"):
        find(l).static_mesh_component.set_material(0, deck)
    j = glb("SM_R4_Joints")
    put_label("Walk_Joints", j, by(j, {"Dirt": V("ConcreteJoint", Rough=.7, Specular=.25, Wet=.3)}), shadow=False)
    st = r3.mi("MI_R4_DripStain", "M_R4_Stain", Tex="T_R4_DripStain", Amount=1.0, Rough=.75)
    n = 0
    for a in r3._all[:]:
        l = a.get_actor_label()
        if not l.endswith("_AC"):
            continue
        p, y = a.get_actor_location(), a.get_actor_rotation().yaw
        o, e = a.get_actor_bounds(False)
        bottom = o.z - e.z
        alongx = e.x > e.y                                                            # wing A faces -Y, wing B -X
        d = acts.spawn_actor_from_class(unreal.DecalActor, unreal.Vector(o.x if alongx else p.x, p.y if alongx else o.y, bottom - 13), rot(0))
        d.set_actor_label(f"R4_Walk_Drip_{n}")
        fwd, down = (unreal.Vector(0, 1, 0) if alongx else unreal.Vector(1, 0, 0)), unreal.Vector(0, 0, -1)
        d.set_actor_rotation(unreal.MathLibrary.make_rot_from_xz(fwd, down), False)      # decal X goes into the wall; its Z is the picture's V
        q = d.get_component_by_class(unreal.DecalComponent)
        q.set_editor_property("decal_size", unreal.Vector(9, 62, 15))
        q.set_decal_material(st)
        n += 1
    say(f"round 4: {n} drip stains")


# ------------------------------------------------------------------------------------------------------------ the range
def board():
    """E3-26: eight different notices, curled and pinned over one another."""
    remove("R4_Board")
    remove(exact=("Set_NoticesFace_PaperSign",))
    sm = glb("SM_R4_Notices")
    t = {"Notice": V("PaperNotices", Tex="T_R4_Notices", Rough=.85, Vary=.06, Tint=(.86, .85, .82))}
    for n, c in (("PinRed", (.42, .03, .02)), ("PinBlue", (.03, .07, .30)), ("PinSteel", (.45, .45, .44)), ("Hole", (.02, .015, .01))):
        t[n] = V("Plastic" + n, Tint=c, Rough=.35 if n != "Hole" else .9, Metallic=.8 if n == "PinSteel" else 0)
    put_label("Board_Notices", sm, by(sm, t))


def boxes():
    """E3-27: crushed cartons with printed sides and torn tape; a lined bin with folded sheets and torn targets."""
    remove("R4_Boxes", "R4_Bin", "X_BinFill")
    remove(exact=("Set_Boxes_Cardboard", "Set_BoxesFace_PaperSign", "Set_Boxes_Paper", "Set_Bin_RubberPlastic_Black"))
    sm, b = glb("SM_R4_Boxes"), glb("SM_R4_BinFill")
    card = V("CardboardCarton", Tex="T_R4_Box", Rough=.88, Specular=.2, Vary=.12, Tint=(.72, .70, .66))
    paper = V("PaperRoll", Tint=(.62, .61, .57), Rough=.85)
    put_label("Boxes", sm, by(sm, {"Card": card, "Tape": V("PlasticTape", Tint=(.42, .35, .24), Rough=.22, Specular=.5), "Paper": paper, "PinRed": EAL.load_asset(f"{DST}/Mat/MI_R4_PlasticPinRed")}), solid=True)
    put_label("BinFill", b, by(b, {"Liner": V("RubberBinLiner", Tint=(.012, .012, .013), Rough=.26, Specular=.5), "Target": V("PaperTornTarget", Tex="T_R4_Target", Rough=.85, Tint=(.80, .79, .75)),
                                   "Kraft": V("PaperKraftScrap", Tint=(.30, .21, .125), Rough=.88)}), (-566, -322, 0))


def brass():
    """E3-28: straight, hollow 9 mm cases, settled in a heap."""
    remove("R4_Brass", "X_BrassFill")
    sm = glb("SM_R4_BrassFill")
    t = {"Brass": V("MetalBrassFired", Tint=(.62, .42, .185), Rough=.34, Metallic=.92, Vary=.7, Specular=.5), "BrassDark": V("MetalBrassSmoked", Tint=(.085, .062, .038), Rough=.72, Metallic=.45, Vary=.5)}
    for k, (x, y, yaw) in enumerate(((-566, 395, 0), (-24, 117, 130), (-22, -332, -110))):
        put_label(f"Brass_{k}", sm, by(sm, t), (x, y, 0), yaw)


def mats():
    """E3-30: the ribbed runner; LFRangeManager lays SM_R4_Mat behind the booths."""
    sm = glb("SM_R4_Mat", True)
    sm.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    own(sm, by(sm, {"Pile": V("RubberRunner", Rough=.93, Specular=.15, Vary=.25)}))


def dividers():
    """E3-25: gouges, soot and torn rubber instead of white lines, and tape that wrinkles."""
    remove("R4_Tape")
    m = r3.mi("MI_R4_DividerWear", "M_R4_Stain", Tex="T_R4_DividerWear", Amount=.95, Rough=.82)
    n = 0
    for a in r3._all:
        if a.get_actor_label() == "Set_DividerWear":
            a.get_component_by_class(unreal.DecalComponent).set_decal_material(m)
            n += 1
    sm = glb("SM_R4_Tape")
    t = by(sm, {"Pile": V("ClothTape", Rough=.42, Specular=.45, Vary=.1)})
    for k, (y, side, x, z, roll) in enumerate(((-300, 1, -82, 121, 4), (-150, -1, -40, 92, -84), (0, 1, -96, 148, 7), (0, 1, -93.5, 141, -4), (150, -1, -70, 64, 12), (300, -1, -55, 133, -6))):
        put_label(f"Tape_{k}", sm, t, (x, y + side * 6.15, z), 0 if side > 0 else 180, pitch=roll)
    say(f"round 4: {n} divider decals")


def lumber():
    """E3-45: the target stands become sawn timber: the CC0 rough_wood scan, its grey warmed to pine, patches of cleaner veneer mixed in."""
    src = ROOT + "Incoming/Textures/04_Wood_Plywood_Motel/"
    P = {}
    for name in ("rough_wood", "oak_veneer_01"):
        for part in ("diffuse", "nor_dx", "arm"):
            stem = f"{name}_{part}_4k"
            path = f"/Game/Textures4K/PH_{name}/{stem}"
            if not EAL.does_asset_exist(path):
                f = next(f"{src}{name}/{stem}.{e}" for e in ("jpg", "png") if os.path.exists(f"{src}{name}/{stem}.{e}"))
                t = r3.import_file(f, f"/Game/Textures4K/PH_{name}", stem)
                if part != "diffuse":
                    t.set_editor_property("srgb", False)
                    t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if part == "nor_dx" else unreal.TextureCompressionSettings.TC_MASKS)
                EAL.save_loaded_asset(t, only_if_is_dirty=False)
            P[name, part] = path
    setp("/Game/Textures4K/Range/C/MI_Scan_Wood", BaseColorA=P["rough_wood", "diffuse"], NormalA=P["rough_wood", "nor_dx"], ORMA=P["rough_wood", "arm"],
         BaseColorB=P["oak_veneer_01", "diffuse"], NormalB=P["oak_veneer_01", "nor_dx"], ORMB=P["oak_veneer_01", "arm"],
         TileCm=85, Tile2Cm=60, Mix=.45, Variation=.30, Saturation=.9, Tint=(1.25, .98, .66))


MO, RA = "Lvl_Motel_Slice", "Lvl_Range"
STEPS = {"collision": (MO, collision), "car": (MO, car), "patch": (MO, patch), "trees": (MO, trees), "tubes": (MO, tubes), "room": (MO, room), "walks": (MO, walks),
         "corner": (RA, collision), "board": (RA, board), "boxes": (RA, boxes), "brass": (RA, brass), "mats": (RA, mats), "dividers": (RA, dividers), "lumber": (RA, lumber)}


def main():
    global GAMMA
    for d in ("", "/Mat", "/Mesh", "/Tex"):
        if not EAL.does_directory_exist(DST + d):
            EAL.make_directory(DST + d)
    if not EAL.does_asset_exist(f"{DST}/Mat/M_R4_Surface") or "mats0" in ONLY:
        masters()
    # The importer writes linear colours as sRGB bytes; the shader reads the bytes as they are. Measured once, on the toilet water's throat.
    f = f"{SRC}/gamma.json"
    if not os.path.exists(f):
        sm, g = glb("SM_R4_Water"), None
        try:
            dm = unreal.DynamicMesh()
            unreal.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(sm, dm, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
            lst = unreal.GeometryScript_VertexColors.get_mesh_per_vertex_colors(dm)
            cols = unreal.GeometryScript_List.convert_color_list_to_array(next(x for x in (lst if isinstance(lst, tuple) else (lst,)) if isinstance(x, unreal.GeometryScriptColorList)))
            g = min(q.g for q in cols)
        except Exception as e:
            say(f"gamma: {e}")
        say(f"round 4: darkest vertex green {g} (written .022)")
    GAMMA = float(os.environ.get("R4_GAMMA", "2.2"))
    steps = [k for k in STEPS if not ONLY or k in ONLY]
    for lv in (MO, RA):
        mine = [k for k in steps if STEPS[k][0] == lv]
        if mine:
            r3.open_map(lv)
            for k in mine:
                try:
                    STEPS[k][1]()
                    say(f"round 4 step {k} done")
                except Exception as e:
                    import traceback
                    unreal.log_error(f"LIVE FEED: round 4 step {k} FAILED: {e}\n{traceback.format_exc()}")
            r3.close_map()
            say(f"round 4: {mine} in {lv}")


if __name__ == "__main__":
    main()
