# LIVE FEED - imports Scripts/lf_props_extra.py's meshes into /Game/LiveFeed/Props and puts them in both maps. Can be run again: every
# actor it makes is labelled X_... and is replaced. Run it again after create_motel_map.py or create_range_map.py have rebuilt a map.
#   Scripts/lf_tool.sh py Scripts/place_extra_props.py        X_ONLY=mesh (assets only) | place (maps only) | mats | Rag,BinFill (those meshes, then both maps)
import json, os, sys
import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
sys.path.insert(0, ROOT + "Scripts")
import lf_collision
import lf_props_exterior as exterior

EAL, MEL = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
DST, SRC = "/Game/LiveFeed/Props", ROOT + "Saved/ExtraProps"
R205 = "/Game/LiveFeed/Motel/Room205"
ONLY = os.environ.get("X_ONLY", "")
say = lambda s: unreal.log("LIVE FEED: " + s)
T = lambda n: f"{R205}/Tex/T_R205_{n}"
PH = lambda n, part: f"/Game/Textures4K/PH_{n}/{n}_{part}_4k"


def flat(tint, rough, **kw):
    return dict(dict(Tint=tint, Roughness=rough, NormalStrength=0.0), **kw)


def creased(tint, rough, tile=3.0, strength=0.6, **kw):
    return dict(dict(Tint=tint, Roughness=rough, Nrm=T("Creases_N"), TileU=tile, TileV=tile, NormalStrength=strength), **kw)


# Slots that room 205's list (MI_R205_*) does not have. The name carries the ballistics word, as there.
MATS = {
    "XLabels": ("PaperLabels", dict(Tex=f"{DST}/Tex/T_X_Labels_D", Roughness=0.5, NormalStrength=0.0, Tint=(0.82, 0.82, 0.82), DirtBase=0.15)),
    "Brass": ("MetalBrassCase", flat((0.66, 0.45, 0.19), 0.26, Metallic=1.0, DirtBase=0.25, DirtColor=(0.10, 0.065, 0.03), Variation=0.5)),
    "BrassDark": ("MetalBrassSoot", flat((0.06, 0.045, 0.03), 0.7, Metallic=0.4)),
    "CartonDark": ("CardboardCarton", flat((0.015, 0.034, 0.026), 0.6)),
    "TargetInk": ("PaperTarget", flat((0.09, 0.088, 0.085), 0.9, Variation=0.6)),
    "Tape": ("PaperTape", creased((0.52, 0.42, 0.24), 0.55, 4.0, 0.15)),
    "MuffShell": ("PlasticMuff", flat((0.035, 0.05, 0.035), 0.35, DirtBase=0.3)),
    "PlugFoam": ("PaperPlug", flat((0.75, 0.30, 0.04), 0.9)),
    "RagCloth": ("PaperRag", dict(Tint=(0.30, 0.05, 0.04), Tex=PH("cotton_jersey", "diffuse"), Nrm=PH("cotton_jersey", "nor_dx"), Nrm2=T("Creases_N"), TileU=5.0, TileV=5.0, Tile2=2.0, Saturation=0.0, NormalStrength=0.8,
                                 Normal2Strength=0.6, Roughness=0.95, Specular=0.2, DirtAmount=1.0, DirtBase=0.4, DirtColor=(0.02, 0.018, 0.015))),
    "FanShell": ("SheetMetalFan", flat((0.06, 0.065, 0.07), 0.45, DirtBase=0.35)),
    "Bristle": ("PaperBristle", flat((0.20, 0.13, 0.06), 0.9, Variation=0.8)),
    "LeafBrown": ("PaperLeafBrown", creased((0.10, 0.048, 0.02), 0.22, 9.0, 0.5, Variation=0.9)),
    "LeafOchre": ("PaperLeafOchre", creased((0.21, 0.115, 0.03), 0.25, 9.0, 0.5, Variation=0.9)),
    "LeafDark": ("PaperLeafDark", creased((0.04, 0.024, 0.014), 0.18, 9.0, 0.5, Variation=0.9)),
    "HoseGreen": ("RubberHose", flat((0.014, 0.05, 0.022), 0.45, DirtBase=0.5)),
    "ValveRed": ("SheetMetalValve", flat((0.38, 0.025, 0.018), 0.35, DirtBase=0.25)),
    "MeterGrey": ("SheetMetalMeter", flat((0.27, 0.28, 0.27), 0.5, DirtBase=0.35, Streaks=0.5, DirtColor=(0.13, 0.075, 0.04))),
    "Galv": ("SheetMetalGalv", flat((0.42, 0.43, 0.43), 0.42, Metallic=1.0, DirtBase=0.4, Streaks=0.3)),
    "TrayBrown": ("PlasticTray", flat((0.085, 0.04, 0.022), 0.4, DirtBase=0.2)),
    "Sauce": ("PaperSauce", flat((0.14, 0.02, 0.006), 0.15, Variation=0.8)),
    "Coffee": ("PlasticCoffee", flat((0.02, 0.009, 0.004), 0.04)),
    "ShoeLeather": ("RubberShoe", creased((0.045, 0.026, 0.016), 0.38, 6.0, 0.45, DirtBase=0.5, DirtColor=(0.10, 0.08, 0.055))),
    "CaseShell": ("PlasticCase", flat((0.035, 0.045, 0.075), 0.32, DirtBase=0.3, WearAmount=0.6, WearColor=(0.16, 0.17, 0.19), DirtColor=(0.10, 0.09, 0.075))),
    "IceBrown": ("PlasticIce", flat((0.12, 0.065, 0.03), 0.4)),
    "SoapGreen": ("PlasticSoap", flat((0.25, 0.50, 0.24), 0.12)),
    "PillOrange": ("PlasticPill", flat((0.62, 0.16, 0.015), 0.12)),
    "ShirtPlaid": ("PaperShirt", dict(Tex=f"{DST}/Tex/T_X_Plaid_D", Nrm=PH("cotton_jersey", "nor_dx"), Nrm2=T("Creases_N"), TileU=4.0, TileV=4.0, Tile2=1.4, NormalStrength=0.6, Normal2Strength=0.8, Roughness=0.95, Specular=0.2, DirtBase=0.1)),
}


def task(src, folder, name):
    t = unreal.AssetImportTask()
    for k, v in (("filename", src), ("destination_path", folder), ("destination_name", name), ("replace_existing", True), ("automated", True), ("save", False)):
        t.set_editor_property(k, v)
    return t


def materials():
    files = sorted(os.listdir(f"{SRC}/tex"))
    tools.import_asset_tasks([task(f"{SRC}/tex/{f}", f"{DST}/Tex", f[:-4]) for f in files])
    for f in files:
        EAL.save_loaded_asset(EAL.load_asset(f"{DST}/Tex/{f[:-4]}"), only_if_is_dirty=False)
    surf = EAL.load_asset(f"{R205}/M_R205_Surface")
    for name, params in MATS.values():
        p = f"{DST}/Mat/MI_X_{name}"
        m = EAL.load_asset(p) if EAL.does_asset_exist(p) else tools.create_asset(f"MI_X_{name}", f"{DST}/Mat", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        MEL.clear_all_material_instance_parameters(m)
        m.set_editor_property("parent", surf)
        for k, v in params.items():
            if isinstance(v, str):
                MEL.set_material_instance_texture_parameter_value(m, k, EAL.load_asset(v))
            elif isinstance(v, tuple):
                MEL.set_material_instance_vector_parameter_value(m, k, unreal.LinearColor(*v, 1.0))
            else:
                MEL.set_material_instance_scalar_parameter_value(m, k, float(v))
        EAL.save_loaded_asset(m, only_if_is_dirty=False)
    moth()


MOTH = r"""
// Each moth's phase is its vertex colour; UV.x is 1 at a wing's tip. Loops round the lamp, with jerks.
float3 p = VC.rgb * 6.2832;
float3 w = 1.5 + VC.gbr * 1.6;
float3 o = sin(T * w + p) + 0.45 * sin(T * w.yzx * 2.7 + p.zxy) + 0.12 * sin(T * 11.0 + p.yzx);
return o * float3(20.0, 20.0, 12.0) + float3(0.0, 0.0, UV.x * 1.4 * sin(T * 75.0 + p.x));
"""


def moth():
    p = f"{DST}/Mat/M_X_Moth"
    m = EAL.load_asset(p) if EAL.does_asset_exist(p) else tools.create_asset("M_X_Moth", f"{DST}/Mat", unreal.Material, unreal.MaterialFactoryNew())
    MEL.delete_all_material_expressions(m)
    m.set_editor_property("two_sided", True)
    N = lambda cls, y: MEL.create_material_expression(m, cls, -700, y)
    c = N(unreal.MaterialExpressionCustom, 0)
    ins = []
    for n in ("VC", "UV", "T"):
        i = unreal.CustomInput()
        i.set_editor_property("input_name", n)
        ins.append(i)
    c.set_editor_property("inputs", ins)
    c.set_editor_property("code", MOTH)
    c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    for n, e in (("VC", N(unreal.MaterialExpressionVertexColor, 100)), ("UV", N(unreal.MaterialExpressionTextureCoordinate, 200)), ("T", N(unreal.MaterialExpressionTime, 300))):
        MEL.connect_material_expressions(e, "", c, n)
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    k = N(unreal.MaterialExpressionConstant3Vector, 400)
    k.set_editor_property("constant", unreal.LinearColor(0.36, 0.31, 0.23, 1))
    MEL.connect_material_property(k, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = N(unreal.MaterialExpressionConstant, 500)
    r.set_editor_property("r", 0.9)
    MEL.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m, only_if_is_dirty=False)


def room_mats():
    """Room 205's slot -> asset name, read from its import script without running it."""
    import ast
    tree = ast.parse(open(ROOT + "Scripts/import_room205.py", encoding="utf8").read())
    d = next(n.value for n in tree.body if isinstance(n, ast.Assign) and getattr(n.targets[0], "id", "") == "MATS")
    return {k.value: v.elts[0].value for k, v in zip(d.keys, d.values)}


def meshes():
    lib, old = unreal.EditorStaticMeshLibrary, room_mats()
    info = json.load(open(f"{SRC}/mesh/meshes.json"))
    box = unreal.ScriptingCollisionShapeType.BOX if hasattr(unreal, "ScriptingCollisionShapeType") else unreal.ScriptCollisionShapeType.BOX
    for name, d in info.items():
        if ONLY[:1].isupper() and name[5:] not in ONLY.split(","):
            continue
        tmp = f"{DST}/ImportTmp"
        tools.import_asset_tasks([task(f"{SRC}/mesh/{name}.glb", tmp, name)])
        sm = next((a for a in (EAL.load_asset(p) for p in EAL.list_assets(tmp, recursive=True)) if isinstance(a, unreal.StaticMesh)), None)
        if not sm:
            unreal.log_error(f"LIVE FEED: import failed {name}")
            continue
        for i, s in enumerate(sm.get_editor_property("static_materials")):
            slot = str(s.material_slot_name)
            key = next((k for k in sorted([*MATS, *old, "Moth"], key=len, reverse=True) if k in slot), None)
            path = f"{DST}/Mat/M_X_Moth" if key == "Moth" else f"{DST}/Mat/MI_X_{MATS[key][0]}" if key in MATS else f"{R205}/Mat/MI_R205_{old.get(key)}"
            mat = EAL.load_asset(path)
            if not mat:
                unreal.log_error(f"LIVE FEED: {name} slot {slot} -> {path}?")
            sm.set_material(i, mat)
        ns = sm.get_editor_property("nanite_settings")
        ns.enabled = False
        sm.set_editor_property("nanite_settings", ns)
        lib.remove_collisions(sm)
        if d["collision"] == "box":
            lib.add_simple_collisions(sm, box)
        elif d["collision"] == "complex":
            sm.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        dst = f"{DST}/Mesh/{name}"
        if EAL.does_asset_exist(dst):
            EAL.delete_asset(dst)
        EAL.rename_loaded_asset(sm, dst)
        EAL.save_asset(dst, only_if_is_dirty=False)
        EAL.delete_directory(tmp)
    # Room 205's paper balls never had a body.
    for n in ("PaperBallA", "PaperBallB"):
        sm = EAL.load_asset(f"{R205}/Mesh/SM_R205_{n}")
        if lib.get_simple_collision_count(sm) == 0:
            lib.add_simple_collisions(sm, box)
            EAL.save_loaded_asset(sm, only_if_is_dirty=False)
    say(f"{len(info)} extra meshes")


# ------------------------------------------------------------------------------------------------------------ placing
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
acts = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
COUNT = [0]
rot = lambda yaw=0.0, pitch=0.0, roll=0.0: unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


def loose(a, kg):
    """A small thing the player can knock about: it sleeps where it was put until something touches it."""
    c = a.static_mesh_component
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_collision_profile_name("PhysicsActor")
    c.set_editor_property("can_ever_affect_navigation", False)
    b = c.get_editor_property("body_instance")
    b.set_editor_property("simulate_physics", True)
    b.set_editor_property("start_awake", False)
    b.set_editor_property("override_mass", True)
    b.set_editor_property("mass_in_kg_override", kg)
    b.set_editor_property("linear_damping", 0.2)
    b.set_editor_property("angular_damping", 1.2)
    c.set_editor_property("body_instance", b)


def put(name, x, y, z, yaw=0.0, pitch=0.0, roll=0.0, scale=1.0, kg=0.0, solid=False, shadow=True, far=0.0, mesh=None, mat=None, tag=None):
    sm = mesh or EAL.load_asset(f"{DST}/Mesh/SM_X_{name}")
    a = acts.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, z), rot(yaw, pitch, roll))
    COUNT[0] += 1
    a.set_actor_label(f"X_{name}_{COUNT[0]}")
    a.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    c = a.static_mesh_component
    c.set_static_mesh(sm)
    for i, m in enumerate(mat if isinstance(mat, (list, tuple)) else [mat] if mat else []):
        c.set_material(i, m)
    c.set_cast_shadow(shadow)
    if far:
        c.set_editor_property("ld_max_draw_distance", far)
    if tag:
        a.tags = [unreal.Name(tag)]
    if kg:
        loose(a, kg)
    elif not solid:
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    return a


def mark(x, y, z, cell, w, h, op, yaw=0.0, floor=True, rough=0.6, depth=3.0):
    """One cell of the motel's decal sheet, as motel_exterior.mark makes them."""
    COUNT[0] += 1
    folder, name = "/Game/LiveFeed/Motel/Instances", f"MI_ExtDecal_{cell[0]}{cell[1]}_{round(op * 100)}_{int(floor)}_{int(rough * 100)}"
    p = f"{folder}/{name}"
    if not EAL.does_asset_exist(p):
        m = tools.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        m.set_editor_property("parent", EAL.load_asset("/Game/LiveFeed/Motel/Exterior/M_ExtDecal"))
        for k, v in (("Opacity", op), ("FloorOnly", 1.0 if floor else 0.0), ("Roughness", rough)):
            MEL.set_material_instance_scalar_parameter_value(m, k, v)
        MEL.set_material_instance_vector_parameter_value(m, "Cell", unreal.LinearColor(cell[0] / 4 + 0.004, cell[1] / 4 + 0.004, (cell[0] + 1) / 4 - 0.004, (cell[1] + 1) / 4 - 0.004))
        EAL.save_loaded_asset(m)
    a = acts.spawn_actor_from_class(unreal.DecalActor, unreal.Vector(x, y, z), rot(yaw, -90) if floor else rot(yaw))
    a.set_actor_label(f"X_Mark_{COUNT[0]}")
    d = a.get_component_by_class(unreal.DecalComponent)
    d.set_decal_material(EAL.load_asset(p))
    d.set_editor_property("decal_size", unreal.Vector(depth, w / 2.0, h / 2.0))
    d.set_editor_property("fade_screen_size", 0.004)


PRINT, SCUFF, SPILL, GUM, OIL, WATER, DIRT = (0, 0), (2, 0), (3, 0), (0, 1), (1, 1), (2, 2), (3, 3)


def plain(name, tint, rough):
    """A painted, world-aligned instance of the motel's surface master, as motel_exterior.surf makes them."""
    p = f"{DST}/Mat/MI_X_{name}"
    m = EAL.load_asset(p) if EAL.does_asset_exist(p) else tools.create_asset(f"MI_X_{name}", f"{DST}/Mat", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    m.set_editor_property("parent", EAL.load_asset("/Game/LiveFeed/Motel/M_MotelSurface"))
    for k, v in (("NormalStrength", 0.0), ("RoughnessMul", rough), ("Variation", 0.12)):
        MEL.set_material_instance_scalar_parameter_value(m, k, v)
    MEL.set_material_instance_vector_parameter_value(m, "Tint", unreal.LinearColor(*tint, 1.0))
    EAL.save_loaded_asset(m, only_if_is_dirty=False)
    return m


def clear():
    for a in acts.get_all_level_actors():
        if a.get_actor_label().startswith("X_"):
            acts.destroy_actor(a)


def motel():
    """Lot z 0, walkway z 16, upper deck z 302. Wing A's wall is y = 0 facing -Y with doors at x 89 + 400 n; wing B's is x = 1600 facing -X."""
    load = lambda n: EAL.load_asset(n)
    concrete, rail = load("/Game/Textures4K/Motel/MI_Motel4K_Walkway"), load("/Game/LiveFeed/Motel/Scanned/MI_MotelScan_Rail")
    # These meshes have no vertex colours (read as full dirt by room 205's master), so they wear the motel's own.
    galv, red, dark = plain("SheetMetalSpout", (0.40, 0.385, 0.35), 0.55), plain("SheetMetalFireBox", (0.36, 0.022, 0.016), 0.4), plain("GlassFireBox", (0.02, 0.022, 0.022), 0.08)
    FAR = 2600.0
    # The lot: parking stones at the heads of the stalls, one shoved aside; what wind and water leave against them.
    for x, y, yaw in ((-50, -398, 1.5), (250, -392, -1), (550, -400, 2), (850, -394, 0.5), (1150, -372, 11)):
        put("WheelStop", x, y, 0, yaw, mesh=exterior.mesh("SM_WheelStop", "box"), mat=concrete, solid=True)
    for i, (x, y, yaw) in enumerate(((-90, -420, 20), (300, -418, 200), (560, -424, 95), (900, -420, 10), (1210, -400, 160), (640, -215, 60), (1090, -214, 240), (180, -212, 130), (2060, -1180, 45), (2360, -1180, 190),
                                     (1690, -838, 80), (2150, -842, 300), (-300, -190, 30))):
        put("LeavesA" if i % 2 else "LeavesB", x, y, 0.2, yaw, scale=(0.8, 1.0, 0.9)[i % 3], far=FAR)
    for x, y, z, yaw in ((-18, -60, 16, 70), (1395, -40, 16, 15), (1585, -790, 16, 100), (30, -30, 302, 40), (1580, -700, 302, 10), (1440, -330, 302, 80), (640, -20, 302, 190)):
        put("LeavesB", x, y, z + 0.2, yaw, scale=0.75, far=FAR)
    for x, y, yaw in ((420, -520, 33), (1010, -760, 200), (2090, -1120, 100)):
        put("CupFlat", x, y, 0.2, yaw, far=FAR)
    for x, y, z, yaw in ((150, -60, 16, 0), (955, -70, 16, 120), (1415, -262, 16, 210), (700, -440, 0, 80), (1560, -170, 302, 40), (1180, -52, 302, 300), (-20, -215, 0, 10)):
        put("Butts", x, y, z + 0.1, yaw, shadow=False, far=1400.0)
    for x, y, z in ((1418, -290, 16), (960, -95, 16), (1552, -200, 302)):
        mark(x, y, z, DIRT, 46, 40, 0.3)
    # Water and power on the walls.
    put("HoseBib", 400, 0, 16, 180)
    put("HoseCoil", 400, 0, 16, 180, far=3000.0)
    mark(400, -34, 16, WATER, 95, 80, 0.45, 30, rough=0.2)
    mark(400, 0, 40, (1, 3), 34, 60, 0.45, 90, False, depth=8)
    put("Meters", 2190, -820, 150, 180, solid=True)
    put("CableRun", 600, 0, 268, 180)
    put("CableRun", 1000, 0, 269, 180)
    put("CableRun", 1600, -560, 268, 90)
    put("CableRun", 1600, -520, 566, 90)
    for x in (1625, 2395):
        put("Downspout", x, -820, 0, 0, mesh=exterior.mesh("SM_Downspout"), mat=galv)
        mark(x, -862, 0, WATER, 110, 90, 0.6, 20, rough=0.12)
        put("LeavesB", x + 10, -868, 0.2, 50 + x, scale=0.6, far=FAR)
    # A fire extinguisher's box between two doors, below and above.
    for x, z in ((800, 128), (400, 414)):
        put("FireCabinet", x, 0, z, mesh=exterior.mesh("SM_FireCabinet", "box"), mat=red, solid=True)
        put("FireGlass", x, 0, z, mesh=exterior.mesh("SM_FireCabinet_Glass"), mat=dark)
        put("FireSign", x, 0, z + 50, 180)
    # What the guests put out: a tray, shoes, an ashtray.
    put("MealTray", 1568, -428, 302, 78, solid=True)
    put("ShoesPair", 1575, -552, 302, 172, kg=0.9)
    put("ShoesPair", 566, -22, 16.1, 262, kg=0.9, scale=0.93)
    put("ButtCan", 1584, -160, 302, 120, solid=True)
    put("ButtCan", 962, -14, 16, 250, solid=True)
    r5 = lambda n: EAL.load_asset(f"{R205}/Mesh/SM_R205_{n}")
    for n, x, y, z, yaw, p, kg in (("BeerBottle", 1440, -236, 302, 0, 0, 0.35), ("BeerBottle", 1446, -226, 302, 50, 0, 0.35), ("CanA", 975, -30, 16, 0, 0, 0.03), ("CanCrushed", 330, -455, 3.2, 40, 90, 0.02),
                                   ("SodaCup", 1425, -300, 16, 20, 0, 0.03), ("PaperBallB", 760, -150, 16, 30, 0, 0.02), ("CigPack", 1418, -60, 16, 70, 0, 0.02), ("CanB", 1540, -775, 302, 0, 0, 0.03)):
        put(n, x, y, z + 0.15, yaw, p, mesh=r5(n), kg=kg, far=3000.0)
    # Moths where a lamp has been burning: the stair's bulb, two of the walkway's tubes.
    for x, y, z in ((-30, -45, 505), (1515, -230, 552), (640, -95, 252)):
        put("Moths", x, y, z, shadow=False, far=1500.0).static_mesh_component.set_bounds_scale(40.0)

    # Room 205 (origin 1620, -390, 300).
    R = lambda name, x, y, z, yaw=0.0, **k: put(name, 1620 + x, -390 + y, 300 + z, yaw, **k)
    R("Suitcase", 447, 23, 1.2, 4, solid=True, tag="LF_Mat_Cloth")
    R("ShirtPale", 438, 152, 1.2, 64)
    R("ChargerPhone", 230, 52, 1.2, 50)
    R("RoomKeys", 393, 54, 77.9, 12, kg=0.05)
    R("PillBottle", 386, 368, 57.9, 200, kg=0.03)
    R("IceBucket", 730, 258, 110.4, 30, kg=0.5)
    R("NoodleBox", 181, 264, 1.2, 70, kg=0.1)
    R("Toothbrush", 619, 13, 89.2, 0, solid=True)
    R("SoapPump", 538, 9.5, 80.3, -8, kg=0.25)
    for x, y, yaw, w, op in ((662, 96, 20, 70, 0.5), (640, 60, 130, 45, 0.45), (560, 92, 75, 60, 0.4)):
        mark(1620 + x, -390 + y, 301.5, WATER, w, w * 0.8, op, yaw, rough=0.1)
    for x, y, yaw in ((618, 118, 170), (590, 100, 176), (556, 121, 168), (526, 104, 181)):
        mark(1620 + x, -390 + y, 301.5, PRINT, 27, 27, 0.3, yaw - 90, rough=0.15)
    n = 0
    KG = {"CanA": 0.03, "CanB": 0.03, "CanCrushed": 0.02, "BeerBottle": 0.35, "SodaCup": 0.04, "CigPack": 0.02, "Remote": 0.12, "WaterBottle": 0.04, "PaperBallA": 0.01, "PaperBallB": 0.02}
    for a in acts.get_all_level_actors():
        l = a.get_actor_label()
        if l.startswith("R205_") and l[5:].rsplit("_", 1)[0] in KG:
            loose(a, KG[l[5:].rsplit("_", 1)[0]])
            n += 1
    say(f"motel: {COUNT[0]} things, {n} of room 205's small things are loose")


def rng():
    """Firing line x 0; shelves at x -12, top z 100, lane centres y -375 + 150 i; shooters stand at x -60 to -110 and cases land on their right (+Y)."""
    for a in acts.get_all_level_actors():
        if a.get_actor_label() in ("Set_BrassBucket_SheetMetal_Brass", "Set_Bin_Paper"):
            acts.destroy_actor(a)
    b = EAL.load_asset("/Game/FloorMat/Meshes/SM_FloorMat").get_bounding_box()
    mat = b.max.z - b.min.z + 0.15      # ALFRangeManager lays a rubber mat in every booth, x -235 to -35
    for x, y, yaw in ((-566, 395, 0), (-24, 117, 130), (-22, -332, 250)):
        put("BrassFill", x, y, 24.0, yaw)
    put("BinFill", -566, -322, 52.6, 20)
    for i, (n, x, y, yaw) in enumerate((("BrassA", -104, -372, 10), ("BrassB", -100, -200, 140), ("BrassA", -110, -66, 200), ("BrassC", -104, 110, 70), ("BrassB", -92, 244, 300), ("BrassA", -108, 384, 95),
                                        ("BrassC", 46, -290, 20), ("BrassC", 52, 80, 160), ("BrassC", -230, 60, 45), ("BrassC", -560, 360, 10))):
        put(n, x, y, mat if -235 < x < -60 else 0.1, yaw, shadow=False, far=1800.0)
    top = 100.2
    for n, x, y, yaw, kg in (("AmmoBox", -14, -414, 84, 0.6), ("AmmoBox", -10, -405, 97, 0.6), ("EarMuffs", -13, -340, 25, 0.25),
                             ("AmmoTray", -14, -196, 88, 0.3), ("AmmoBox", -12, -258, 80, 0.6), ("SafetyGlasses", -10, -224, 160, 0.03),
                             ("AmmoBox", -11, 40, 100, 0.6), ("StapleGun", -13, 206, 60, 0.7), ("TapeRoll", -10, 246, 0, 0.1), ("TapeRoll", -15, 258, 80, 0.1),
                             ("AmmoTray", -12, 345, 95, 0.3), ("AmmoBox", -14, 408, 86, 0.6), ("SafetyGlasses", -12, 384, 200, 0.03)):
        put(n, x, y, top, yaw, kg=kg)
    put("Rag", -12, 92, top - 0.3, 30)
    put("Clipboard", -578, -160, 47.4, 80)
    put("EarMuffs", -574, -206, 47.4, 100, kg=0.25)
    put("FloorFan", -548, 112, 0, -82, solid=True)
    put("PushBroom", -372, 449, 0, 180)
    put("EarPlugs", -512, -300, 0.1, 30, shadow=False, far=1200.0)
    for x, y, yaw in ((120, -230, 0), (90, 215, 130), (-500, -330, 80)):
        put("TargetScraps", x, y, 0.1, yaw, far=2500.0, shadow=False)
    for x, y, yaw, w in ((-92, -372, 0, 60), (-86, -222, 90, 55), (-95, -72, 30, 70), (-90, 78, 200, 60), (-92, 228, 120, 55), (-88, 372, 60, 65), (-470, 240, 10, 80)):
        mark(x, y, mat, SCUFF, w, w, 0.35, yaw)
    for x, y in ((-300, -90), (-420, 150), (-210, 300)):
        mark(x, y, 0, GUM, 26, 24, 0.45, x)
    say(f"range: {COUNT[0]} things")


if ONLY != "place":
    materials()
if ONLY not in ("mats", "place"):
    meshes()
if ONLY in ("", "place") or ONLY[0].isupper():
    for path, fn in (("/Game/LiveFeed/Maps/Lvl_Motel_Slice", motel), ("/Game/LiveFeed/Maps/Lvl_Range", rng)):
        les.load_level(path)
        COUNT[0] = 0
        clear()
        fn()
        lf_collision.hold(acts)
        les.save_current_level()
say("extra props done")
