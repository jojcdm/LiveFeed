"""Build /Game/LiveFeed/Maps/Lvl_Motel_Slice: the Bluebird Motor Inn at 2 AM in the rain, a vertical slice.
# After a rebuild of this map run Scripts/place_round3.py: it swaps in the round 3 props, shops, stair, lamps, trap and cloth.

From Jack's art pack (ArtRef/, Bluebird_Motor_Inn_Handoff_Pack.md): a run-down L-shaped two-storey roadside motor
inn. Layout (cm; +X along the long wing, -Y towards the lot; ground Z = 0, upper floor Z = 300, roof Z = 600):
  - Wing A, rooms 101-104 / 201-204: X 0..1600, Y 0..800, facing -Y.
  - Wing B, rooms 105-106 / 205-206: X 1600..2400, Y -800..0, facing -X; its back block (Y 0..800) closes the L.
  - Walkways 1.8 m deep in front of both wings on both floors, the upper one under the roof overhang, with a rusty
    baluster railing; it turns the inner corner of the L at (1420..1600, -180..0).
  - An open concrete stair at the west end (X -400..0) up to the upper walkway, a block wall on its left.
  - Room 205 (just round the corner) is open: carpet, wood wainscot, stained plaster, a bed, a static-filled CRT, an
    overturned chair, takeout clutter, and a bathroom at the back right with a failing fluorescent tube.
  - The lot: soaked, puddled asphalt, three sodium lamps, ice and soda machines in the corner, a dumpster, the sign.
The player starts at the foot of the stair facing up it. Two static suspects: in room 205 by the bathroom, and in
the lot by the dumpster.

Needs Scripts/create_motel_assets.py run first (and the C++: ALFMotelAmbience, ALFTestSuspect).
Run: UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=Scripts/create_motel_map.py
"""
import math
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import lf_bevel  # noqa: E402
import motel_exterior as ext  # noqa: E402

DST = "/Game/LiveFeed/Maps/Lvl_Motel_Slice"
MOTEL = "/Game/LiveFeed/Motel"

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EAL = unreal.EditorAssetLibrary

CUBE = EAL.load_asset("/Engine/BasicShapes/Cube.Cube")
CYL = EAL.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")

if EAL.does_asset_exist(DST):
    unreal.EditorLoadingAndSavingUtils.load_map(DST)
    for a in actors.get_all_level_actors():
        if not isinstance(a, (unreal.WorldSettings, unreal.Brush)):
            actors.destroy_actor(a)
elif not levels.new_level(DST, False):
    raise RuntimeError("could not create " + DST)


def mat(scan_name, fallback):
    """The scanned instance where the download exists (local only), else the committed fallback."""
    p = f"{MOTEL}/Scanned/{scan_name}"
    if scan_name and EAL.does_asset_exist(p):
        return EAL.load_asset(p)
    return EAL.load_asset(f"{MOTEL}/Materials/{fallback}")


# Jack's 4K packs (Scripts/create_textures4k.py, local only like the scans): preferred where imported. LF_MOTEL_VARIANT
# picks the side of each texture trial: A = cream stucco outside, peeling paint inside, blue tiles in the bathroom;
# B = blue weathered plaster outside, decrepit wallpaper inside, the linoleum bathroom.
VARIANT = os.environ.get("LF_MOTEL_VARIANT", "B").upper()   # B was closer to the art pack in the 2026-12-09 captures
T4K = "/Game/Textures4K/Motel"


# Poly Haven candidates (2026-12-10): LF_MOTEL_TEX=PH builds the map with every *_PH instance that exists (the A/B);
# KEEP_PH lists the ones that won and are used by default.
TEX_PH = os.environ.get("LF_MOTEL_TEX", "") == "PH"
# A/B 2026-12-10 (Saved/Playtest/r9_tex_ab*.jpg): asphalt_01 won on the lot (darker, wetter, no repeating crack
# lines; the night photos put our lot too bright). Lost or made no visible difference: concrete_pavement on the
# walkway (read as bright floor tiles), floor_tiles_02 in the bath, plaster_brick_pattern on the walls, green_metal_rust
# on the dumpster.
KEEP_PH = {"MI_Motel4K_Asphalt"}


def pick4k(name, fallback):
    for n in ((name + "_PH",) if (TEX_PH or name in KEEP_PH) else ()) + (name,):
        p = f"{T4K}/{n}"
        if EAL.does_asset_exist(p):
            return EAL.load_asset(p)
    return fallback


def asset(path):
    return EAL.load_asset(path)


WALL_EXT = mat("MI_MotelScan_WallExt", "MI_Motel_Fabric")
WALL_INT = mat("MI_MotelScan_WallInt", "MI_Motel_Fabric")
OVERHANG = mat("MI_MotelScan_Overhang", "MI_Motel_Fabric")
WALKWAY = mat("MI_MotelScan_Walkway", "MI_Motel_Linoleum")
STAIRS = mat("MI_MotelScan_Stairs", "MI_Motel_Linoleum")
ASPHALT = mat("MI_MotelScan_Asphalt", "MI_Motel_Rubber")
DOOR = mat("MI_MotelScan_Door", "MI_Motel_BlockTurquoise")
RAIL = mat("MI_MotelScan_Rail", "MI_Motel_DarkMetal")
WALL_EXT = pick4k("MI_Motel4K_WallExt_Stucco" if VARIANT == "A" else "MI_Motel4K_WallExt_Blue", WALL_EXT)
WALL_INT = pick4k("MI_Motel4K_WallInt_Peeling" if VARIANT == "A" else "MI_Motel4K_WallInt_Wallpaper", WALL_INT)
OVERHANG = pick4k("MI_Motel4K_Overhang", OVERHANG)
WALKWAY = pick4k("MI_Motel4K_Walkway", WALKWAY)
STAIRS = pick4k("MI_Motel4K_Stairs", STAIRS)
ASPHALT = pick4k("MI_Motel4K_Asphalt", ASPHALT)
DOOR = pick4k("MI_Motel4K_Door", DOOR)
METAL = mat("MI_MotelScan_Metal", "MI_Motel_DarkMetal")
BLOCK = mat(None, "MI_Motel_BlockTurquoise")
CARPET = mat(None, "MI_Motel_Carpet")
PANEL = mat(None, "MI_Motel_WoodPanel")
WAINSCOT = pick4k("MI_Motel4K_WoodPanels", PANEL)   # the 4K wood panels: wainscot and headboard only
CEILING = mat(None, "MI_Motel_Ceiling")
LINO = mat(None, "MI_Motel_Linoleum")
CARPET = pick4k("MI_Motel4K_Carpet", CARPET)
BATH_FLOOR = pick4k("MI_Motel4K_BathTiles", LINO) if VARIANT == "A" else LINO
PORCELAIN = mat(None, "MI_Motel_Porcelain")
RUBBER = mat(None, "MI_Motel_Rubber")
DARKMETAL = mat(None, "MI_Motel_DarkMetal")
FABRIC = mat(None, "MI_Motel_Fabric")
MATTRESS = mat(None, "MI_Motel_Mattress")
BEDSPREAD = pick4k("MI_Motel4K_Bedspread", FABRIC)   # 2026-12-10 pack: Poly Haven fabric_pattern_07 (local, Textures4K)

# Soft edges (2026-12-09, Jack's soft-edges batch): chamfer by what the box is made of. Block, stucco and drywall
# corners 1-2 cm, concrete walkway and stair edges 1 cm, wood 5 mm, metal 2-3 mm, soft goods rounder. Flat floor
# finishes (carpet, linoleum, asphalt, paint) stay as they are.
BEVELS = {}
for _m, _b in ((FABRIC, 1.5), (BEDSPREAD, 1.5), (MATTRESS, 3.0), (PORCELAIN, 1.0), (CEILING, 1.0), (PANEL, 0.5), (WAINSCOT, 0.5),
               (DARKMETAL, 0.2), (METAL, 0.3), (RAIL, 0.2), (DOOR, 0.4), (STAIRS, 1.0), (WALKWAY, 1.0), (OVERHANG, 1.0),
               (BLOCK, 1.5), (WALL_INT, 1.5), (WALL_EXT, 1.5), (CARPET, 0.0), (LINO, 0.0), (BATH_FLOOR, 0.0), (ASPHALT, 0.0),
               (RUBBER, 0.5)):
    if _m is not None:
        BEVELS[_m.get_path_name()] = _b
GLASS = asset(f"{MOTEL}/M_MotelGlass")
GLOW = asset(f"{MOTEL}/M_MotelGlow")
PANEL_MAT = asset(f"{MOTEL}/M_MotelPanel")
DECAL_MAT = asset(f"{MOTEL}/M_MotelDecal")
CRT = asset(f"{MOTEL}/M_MotelCRT")
PLATES = asset(f"{MOTEL}/Tex/T_Motel_RoomPlates")
SIGN = asset(f"{MOTEL}/Tex/T_Motel_SignFace")
GRIME = asset(f"{MOTEL}/Tex/T_Motel_GrimeDecals")

MEL = unreal.MaterialEditingLibrary
_mi_cache = {}


def mi(parent, name, scalars=None, vectors=None, textures=None):
    """A saved instance in /Game/LiveFeed/Motel/Instances (one per distinct look the map needs)."""
    key = name
    if key in _mi_cache:
        return _mi_cache[key]
    folder = f"{MOTEL}/Instances"
    if not EAL.does_directory_exist(folder):
        EAL.make_directory(folder)
    path = f"{folder}/{name}"
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    m = EAL.load_asset(path) if EAL.does_asset_exist(path) else tools.create_asset(
        name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    m.set_editor_property("parent", parent)
    for k, v in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(m, k, float(v))
    for k, v in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(m, k, unreal.LinearColor(*(list(v) + [1.0] * (4 - len(v)))))
    for k, v in (textures or {}).items():
        MEL.set_material_instance_texture_parameter_value(m, k, v)
    EAL.save_loaded_asset(m)
    _mi_cache[key] = m
    return m


# Painted stucco that was cream once, so the walls keep their own colour under the green tubes (realism round 1).
ext.setup(globals())
WALL_EXT = ext.surface_from(WALL_EXT, "MI_Ext_WallExt", "WhiteStucco", "WornPlasterWall", {"TileCm": 210, "Tile2Cm": 330, "Mix": 0.75,
                            "Variation": 0.28, "Saturation": 0.8, "Grime": 1.0, "Streaks": 1.0, "Wet": 0.2}, (0.60, 0.50, 0.35))
BEVELS[WALL_EXT.get_path_name()] = 1.5


# NB: unreal.Rotator's positional order is (roll, pitch, yaw): always pass keywords.
def rot(yaw=0.0, pitch=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


N_ACTORS = [0]


def box(label, centre, size, material, r=None, tags=None, shadow=True, collide=True, mesh=None, bevel=None):
    a = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*centre), r or rot())
    a.set_actor_label(label)
    if bevel is None:
        bevel = BEVELS.get(material.get_path_name(), 0.0) if material is not None else 0.0
    # A chamfer needs room: none on boxes thinner than 2.5x the bevel (glass, plates, trim stays crisp).
    if mesh is None and bevel > 0.0 and min(size) >= 2.5 * bevel:
        mesh = lf_bevel.box_mesh(size, bevel)
        size = (100.0, 100.0, 100.0)
    a.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    smc = a.static_mesh_component
    smc.set_static_mesh(mesh or CUBE)
    smc.set_material(0, material)
    smc.set_cast_shadow(shadow)
    if not collide:
        smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    if tags:
        a.tags = [unreal.Name(t) for t in tags]
    N_ACTORS[0] += 1
    return a


def span(label, x0, y0, z0, x1, y1, z1, material, **kw):
    """A box between two corners."""
    return box(label, ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (abs(x1 - x0), abs(y1 - y0), abs(z1 - z0)), material, **kw)


def light(cls, label, loc, r=None, lumens=1000.0, kelvin=None, color=None, radius=1200.0, shadows=True, tags=None, **props):
    a = actors.spawn_actor_from_class(cls, unreal.Vector(*loc), r or rot())
    a.set_actor_label(label)
    c = a.get_component_by_class(unreal.LightComponent)
    c.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    c.set_editor_property("intensity_units", unreal.LightUnits.LUMENS)
    c.set_intensity(lumens)
    if kelvin:
        c.set_editor_property("use_temperature", True)
        c.set_editor_property("temperature", kelvin)
    if color:
        c.set_light_color(unreal.LinearColor(color[0], color[1], color[2], 1.0))
    c.set_editor_property("attenuation_radius", radius)
    c.set_editor_property("cast_shadows", shadows)
    for k, v in props.items():
        c.set_editor_property(k, v)
    if tags:
        a.tags = [unreal.Name(t) for t in tags]
    return a


def decal(label, loc, r, size, cell, tint=(1, 1, 1), opacity=0.85):
    name = f"MI_MotelDecal_{cell[0]}{cell[1]}_{int(opacity * 100)}_{int(tint[0] * 100)}"
    c = (cell[0] / 3.0 + 0.01, cell[1] / 3.0 + 0.01, (cell[0] + 1) / 3.0 - 0.01, (cell[1] + 1) / 3.0 - 0.01)
    m = mi(DECAL_MAT, name, {"Opacity": opacity}, {"Cell": c, "Tint": tint}, {"Atlas": GRIME})
    a = actors.spawn_actor_from_class(unreal.DecalActor, unreal.Vector(*loc), r)
    a.set_actor_label(label)
    dc = a.get_component_by_class(unreal.DecalComponent)
    dc.set_decal_material(m)
    dc.set_editor_property("decal_size", unreal.Vector(*size))
    return a


# Decal sheet cells (column, row) on the 3 x 3 sheet.
WATER_STAIN, RUST_DRIP, BURNS = (0, 0), (1, 0), (2, 0)
BOOTS, COFFEE, SCUFFS = (0, 1), (1, 1), (2, 1)
TAG_RED, TAG_BLUE, CRACKS = (0, 2), (1, 2), (2, 2)



def surface_pole():
    return mi(asset(f"{MOTEL}/M_MotelSurface"), "MI_Ext_Wood_Pole", {"NormalStrength": 0.0, "RoughnessMul": 0.9, "Streaks": 0.8, "Wet": 0.5,
              "Variation": 0.25}, {"Tint": (0.12, 0.09, 0.065)})


Z_UP, Z_ROOF, STOREY = 300.0, 600.0, 280.0
WALK = 180.0
ROOM = 400.0

# ------------------------------------------------------------------------------------------------------------
# Ground: the lot and the desert beyond.
# ------------------------------------------------------------------------------------------------------------
span("Lot", -1800, -2800, -20, 3200, 0, 0, ASPHALT)
span("Lot_Back", -1800, 0, -20, -0.5, 1200, 0, ASPHALT)
ext.setup(globals())
ext.build_materials()
ext.background(ASPHALT, WALKWAY, surface_pole(), RAIL)
# Faded parking stripes in front of wing A (paint, mostly worn away).
STRIPE = mi(asset(f"{MOTEL}/M_MotelSurface"), "MI_Motel_StripePaint",
            {"NormalStrength": 0.0, "RoughnessMul": 0.6, "Wet": 1.0, "Puddle": 0.3, "PuddleScaleCm": 420, "Variation": 0.4},
            {"Tint": (0.42, 0.41, 0.36)})
for i in range(8):
    x = -200 + 300 * i
    span(f"Stripe_{i}", x - 5, -980, 0, x + 5, -420, 0.4, STRIPE, shadow=False, collide=False)

# ------------------------------------------------------------------------------------------------------------
# Building shell.
# ------------------------------------------------------------------------------------------------------------
def facade(label, origin, along, n_rooms, numbers, open_room=None, lit=()):
    """Facade walls with a door and window per room, both storeys. origin: (x, y) of the facade's start;
    along: unit (dx, dy) along the facade; the outward normal is along rotated -90 deg (to the walkway side)."""
    ox, oy = origin
    dx, dy = along
    nx, ny = dy, -dx   # outward
    for floor, z0 in ((0, 0.0), (1, Z_UP)):
        for r in range(n_rooms):
            num = numbers[floor][r]
            u0 = r * ROOM

            def seg(tag, ua, ub, za, zb, material=WALL_EXT):
                cx, cy = ox + dx * (u0 + (ua + ub) / 2) - nx * 10, oy + dy * (u0 + (ua + ub) / 2) - ny * 10
                w = ub - ua
                size = (abs(dx) * w + abs(nx) * 20, abs(dy) * w + abs(ny) * 20, zb - za)
                box(f"{label}_{num}_{tag}", (cx, cy, z0 + (za + zb) / 2), size, material)

            seg("A", 0, 40, 0, STOREY)
            seg("B", 140, 200, 0, STOREY)
            seg("C", 360, ROOM, 0, STOREY)
            seg("DoorHead", 40, 140, 210, STOREY)
            seg("Sill", 200, 360, 0, 95)
            seg("WinHead", 200, 360, 215, STOREY)
            # Window glass (dark, wet, glossy), some rooms lit behind drawn curtains.
            gx, gy = ox + dx * (u0 + 280) - nx * 8, oy + dy * (u0 + 280) - ny * 8
            glow = 2.2 if num in lit else 0.0
            g = mi(GLASS, f"MI_MotelGlass_{int(glow * 10)}", {"CurtainGlow": glow})
            box(f"{label}_{num}_Glass", (gx, gy, z0 + 155), (abs(dx) * 160 + abs(nx) * 2, abs(dy) * 160 + abs(ny) * 2, 120), g)
            ext.room_front(label, num, floor, origin, along, u0, z0, num == open_room)   # frame, sill, AC, door hardware, dirt
            # The door: hinge at u0 + 40, closed unless this is the open room.
            hx, hy = ox + dx * (u0 + 40) - nx * 6, oy + dy * (u0 + 40) - ny * 6
            yaw = math.degrees(math.atan2(dy, dx))
            swing = 0.0   # all closed; the open room's door is pushed open in play (ALFMotelAmbience, PushDoor)
            push = num == open_room
            a = math.radians(yaw + swing)
            cx, cy = hx + math.cos(a) * 49, hy + math.sin(a) * 49
            door = box(f"{label}_{num}_Door", (cx, cy, z0 + 104), (98, 4.5, 207), ext.MATS["doors"][num * 7 % 4], r=rot(yaw=yaw + swing),
                       tags=["PushDoor"] if push else None)
            if push:
                door.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
            # Number plate on the outside face.
            px, py = hx + math.cos(a) * 49 + math.cos(a - math.pi / 2) * 3, hy + math.sin(a) * 49 + math.sin(a - math.pi / 2) * 3
            plate_cell = PLATE_CELLS[num]
            pm = mi(PANEL_MAT, f"MI_MotelPlate_{num}", {"CutBlack": 1.0, "Roughness": 0.45}, {"Cell": plate_cell}, {"Atlas": PLATES})
            box(f"{label}_{num}_Plate", (px, py, z0 + 160), (16, 1, 11), pm, r=rot(yaw=yaw + swing), shadow=False, collide=False,
                tags=["PushDoorPart"] if push else None)
            # Frame trim round the door.
            for tag, ua, ub, za, zb in (("JambL", 34, 40, 0, 216), ("JambR", 140, 146, 0, 216), ("FrameTop", 34, 146, 210, 216)):
                tx, ty = ox + dx * (u0 + (ua + ub) / 2) + nx * 1.5, oy + dy * (u0 + (ua + ub) / 2) + ny * 1.5
                w = ub - ua
                box(f"{label}_{num}_{tag}", (tx, ty, z0 + (za + zb) / 2), (abs(dx) * w + abs(nx) * 3, abs(dy) * w + abs(ny) * 3, zb - za),
                    DOOR, shadow=False)


# Room plate cells on the 4 x 3 sheet: 101-104 / 105, 106, 201, 202 / 203-206.
PLATE_ORDER = [101, 102, 103, 104, 105, 106, 201, 202, 203, 204, 205, 206]
PLATE_CELLS = {}
for i, n in enumerate(PLATE_ORDER):
    c, r = i % 4, i // 4
    cx, cy = 0.137 + 0.242 * c, 0.172 + 0.328 * r
    PLATE_CELLS[n] = (cx - 0.112, cy - 0.105, cx + 0.112, cy + 0.105)

ext.facade_materials(DOOR)
facade("WingA", (0.0, 0.0), (1.0, 0.0), 4, [[101, 102, 103, 104], [201, 202, 203, 204]], lit=(102, 203))
facade("WingB", (1600.0, 0.0), (0.0, -1.0), 2, [[105, 106], [205, 206]], open_room=205, lit=(106,))

# Slabs: the upper floor and roof over both wings and the walkways, fascias, back and end walls.
for z, tag in ((STOREY, "UpperSlab"), (Z_ROOF - 20, "Roof")):
    shelter = ["RainShelter"] if tag == "Roof" else None   # ALFMotelAmbience keeps the rain out from under these
    span(f"A_{tag}", 0, -WALK, z, 1420, 800, z + 20, OVERHANG, tags=shelter)
    span(f"B_{tag}", 1420, -800, z, 2400, 800, z + 20, OVERHANG, tags=shelter)
    span(f"A_{tag}_Fascia", 0, -WALK - 6, z - 12, 1426, -WALK, z + 26, WALL_EXT)
    span(f"B_{tag}_Fascia", 1420, -806, z - 12, 1426, -WALK, z + 26, WALL_EXT)
span("Roof_Parapet_A", 0, -WALK - 6, Z_ROOF, 1426, -WALK + 10, Z_ROOF + 40, WALL_EXT)
span("Roof_Parapet_B", 1420, -806, Z_ROOF, 1436, -WALK, Z_ROOF + 40, WALL_EXT)
span("A_Back", 0, 790, 0, 1600, 810, Z_ROOF, WALL_EXT)
span("B_Back", 2400, -800, 0, 2420, 810, Z_ROOF, WALL_EXT)
span("A_EndWest", -20, 0, 0, 0, 810, Z_ROOF, BLOCK)
span("B_EndSouth", 1600, -820, 0, 2420, -800, Z_ROOF, WALL_EXT)
span("Corner_Block", 1600, -10, 0, 2400, 10, Z_ROOF - 20, WALL_INT, tags=["LF_Mat_Concrete"])
# Walkway ground slabs (curb 15 cm) and the upper walkways' slab already in the UpperSlab above.
span("A_Sidewalk", -420, -WALK - 20, 0, 1420, 0, 15, WALKWAY)
span("B_Sidewalk", 1420, -820, 0, 1600, 0, 15, WALKWAY)
# Upper walkway deck (2026-12-09 look pass): a 1.5 cm concrete topping over the slab along the walkways, so the deck
# you walk on is the grimy walkway concrete; it was the slab's pale stucco (OVERHANG) and read near white.
span("A_WalkDeck", 0, -WALK, Z_UP, 1420, 0, Z_UP + 1.5, WALKWAY)
span("B_WalkDeck", 1420, -800, Z_UP, 1600, 0, Z_UP + 1.5, WALKWAY)
# Party walls of room 205 (the others are closed boxes behind their doors and glass).
span("R205_WallN", 1600, -10, Z_UP, 2400, 10, Z_ROOF - 20, WALL_INT, tags=["LF_Mat_Concrete"])
span("R205_WallS", 1600, -410, Z_UP, 2400, -390, Z_ROOF - 20, WALL_INT, tags=["LF_Mat_Concrete"])
span("R205_WallBack", 2380, -400, Z_UP, 2400, 0, Z_ROOF - 20, WALL_INT, tags=["LF_Mat_Concrete"])
# Ground-floor ceiling under room 205 / the rest of wing B is the UpperSlab; seal the closed rooms behind the facades.
span("A_Interior_Seal", 0, 20, 0, 1600, 790, Z_ROOF - 20, WALL_INT, shadow=False)
span("B_Interior_Seal_Low", 1620, -800, 0, 2400, 0, STOREY, WALL_INT, shadow=False)
span("B_Interior_Seal_206", 1620, -800, Z_UP, 2400, -410, Z_ROOF - 20, WALL_INT, shadow=False)

# Overhang posts (square steel) at the walkways' outer edge, both storeys.
for i, x in enumerate(range(0, 1421, 355)):
    for z0, z1, s in ((15, STOREY, "Low"), (Z_UP, Z_ROOF - 20, "Up")):
        span(f"PostA_{s}_{i}", x - 5, -WALK + 2, z0, x + 5, -WALK + 12, z1, RAIL)
for i, y in enumerate((-180, -490, -800)):
    for z0, z1, s in ((15, STOREY, "Low"), (Z_UP, Z_ROOF - 20, "Up")):
        span(f"PostB_{s}_{i}", 1422, y - 5 if y > -800 else y, z0, 1432, y + 5 if y > -800 else y + 10, z1, RAIL)

# Upper walkway railing: posts, top and mid rails, close balusters (wing A from the stair head, wing B to its end).
def railing(label, mesh, p0, yaw):
    ext.put(label, mesh, RAIL, (p0[0], p0[1], Z_UP), yaw, collide="complex")


railing("RailA", "SM_Railing_A", (40, -WALK + 7), 0)
railing("RailB", "SM_Railing_B", (1427, -WALK + 7), -90)
railing("RailB_End", "SM_Railing_BEnd", (1427, -800), 0)

# ------------------------------------------------------------------------------------------------------------
# The west stair: 18 risers of 16.7 cm, treads 22 cm, X -400..0, Y -150..-30, block wall on its left.
# ------------------------------------------------------------------------------------------------------------
N_STEPS = 18
RISE, RUN = Z_UP / N_STEPS, 400.0 / N_STEPS
ext.stairs(N_STEPS, RISE, RUN, STAIRS)
span("Stair_Head", 0, -160, STOREY, 40, -20, Z_UP, STAIRS)
span("Stair_Wall", -420, -20, 0, 0, 0, Z_UP + 110, BLOCK)
span("Stair_Wall_Cap", -425, -24, Z_UP + 110, 0, 4, Z_UP + 118, WALKWAY)
# Pipe handrail on the open side: posts and a sloped rail.
slope = math.degrees(math.atan2(Z_UP, 400.0))
for i in range(5):
    x = -390 + i * 95
    z = (x + 400) / 400.0 * Z_UP
    span(f"StairPost_{i}", x - 2.5, -158, z, x + 2.5, -153, z + 95, RAIL)
L = math.hypot(400.0, Z_UP)
box("Stair_Handrail", (-200, -155.5, Z_UP / 2 + 95), (L, 5, 5), RAIL, r=rot(pitch=slope))
box("Stair_Handrail_Mid", (-200, -155.5, Z_UP / 2 + 48), (L, 3, 3), RAIL, r=rot(pitch=slope))
# Graffiti and rust on the stair wall, a burnt patch and boot prints on the steps.
decal("Decal_Tag1", (-260, -21, 190), rot(yaw=-90), (6, 70, 55), TAG_RED, opacity=0.8)
decal("Decal_Tag2", (-120, -21, 300), rot(yaw=-90), (6, 60, 45), TAG_BLUE, opacity=0.7)
decal("Decal_StairRust", (-40, -21, 360), rot(yaw=-90), (6, 30, 70), RUST_DRIP, opacity=0.8)
decal("Decal_StairStain", (-330, -21, 80), rot(yaw=-90), (6, 80, 60), WATER_STAIN, opacity=0.7)

# ------------------------------------------------------------------------------------------------------------
# Room 205: X 1620..2380, Y -390..-10, Z 300..580. Bathroom at the back right. Built by Scripts/motel_room205.py, after
# the light helpers below.
# ------------------------------------------------------------------------------------------------------------
Z0 = Z_UP

# ------------------------------------------------------------------------------------------------------------
# The lot: ice and soda machines in the corner, a dumpster, the sign.
# ------------------------------------------------------------------------------------------------------------
span("IceMachine", 1440, -150, 15, 1515, -80, 190, mi(asset(f"{MOTEL}/M_MotelSurface"), "MI_Motel_Machine",
     {"NormalStrength": 0.0, "RoughnessMul": 0.5, "Grime": 0.8, "Streaks": 0.6}, {"Tint": (0.6, 0.6, 0.58)}))
span("SodaMachine", 1440, -260, 15, 1520, -170, 200, mi(asset(f"{MOTEL}/M_MotelSurface"), "MI_Motel_Soda",
     {"NormalStrength": 0.0, "RoughnessMul": 0.35, "Grime": 0.6}, {"Tint": (0.45, 0.03, 0.03)}))
ext.machine_fronts()
ext.dumpster(2250, -1265, 0)
# The sign: a pole and a lit face (Jack's sign art), standing at the lot's front corner.
span("Sign_Pole", -1020, -1810, 0, -980, -1790, 640, RAIL)
span("Sign_Pole2", -620, -1810, 0, -580, -1790, 640, RAIL)
sign_mi = mi(PANEL_MAT, "MI_MotelSign", {"Glow": 0.8, "Roughness": 0.5}, {"Cell": (0, 0, 1, 1)}, {"Atlas": SIGN})
box("Sign_Face", (-800, -1800, 760), (520, 26, 290), sign_mi, r=rot(yaw=0))

# ------------------------------------------------------------------------------------------------------------
# Walkway, stair and lot marks at human scale (R0-06, R0-31).
ext.floor_marks()

# Lights. Practical sources only (the art pack): sodium lamps, failing fluorescents under the walkways, the neon
# sign, the machines, the room's lamp, CRT and bathroom tube. Tags: Flicker / Fail / CRT drive ALFMotelAmbience.
# ------------------------------------------------------------------------------------------------------------
SODIUM = (1.0, 0.62, 0.28)
# Measured fixture profiles from Jack's asset pack (2026-12-10, Scripts/import_asset_pack.py). The profile only shapes
# the light: lumens, colour (sodium stays sodium, tubes stay green) and the flicker tags are unchanged.
def ies(name):
    p = f"/Game/LiveFeed/Lighting/IES/{name}"
    return EAL.load_asset(p) if EAL.does_asset_exist(p) else None
IES_COBRA, IES_T8_WET, IES_T8_ENCL = ies("IES_Lot_CobraHead_TypeII"), ies("IES_Motel_T8_WetLocation"), ies("IES_Motel_T8_Enclosed")
def with_ies(p, profile):
    if profile:
        p["ies_texture"] = profile
    return p
FLUO = (0.70, 1.0, 0.58)   # 2026-12-09 look pass: old magnetic-ballast tubes read green on the bodycam (was 0.86, 1, 0.78)
ext.lights(RAIL, WALKWAY, IES_COBRA)
# Walkway fixtures under each overhang (both storeys), one per room; some flicker, one dead.
n = 0
spots = [(1, x + 210, -95, 0) for x in range(0, 1600, 400)] + [(2, 1515, -(y + 210), 90) for y in range(0, 800, 400)]
for wing, x, y, yaw in spots:
    for z, s in ((STOREY - 2, "Low"), (Z_ROOF - 22, "Up")):
        n += 1
        tag = ["Flicker", f"G{n}"] if n in (2, 3, 6, 9, 10) else (["Dead"] if n == 11 else None)
        ext.walkway_tube(n, x, y, z, yaw, tag, ext.MATS["alu"], IES_T8_WET)
# Stair: a caged bulb on the wall at the landing.
box("StairBulb", (-30, -26, Z_UP + 210), (12, 12, 16), mi(GLOW, "MI_MotelGlow_Bulb", {"Emissive": 30.0}, {"Color": (1.0, 0.8, 0.55)}),
    shadow=False, collide=False)
light(unreal.PointLight, "StairBulb_Light", (-30, -45, Z_UP + 205), lumens=1400.0, kelvin=2900.0, radius=800.0, source_radius=10.0, shadow_resolution_scale=3.0,
      tags=["Flicker"])
# The sign's neon wash and the vacancy glow, the machines' light.
light(unreal.RectLight, "Sign_Wash", (-800, -1760, 760), rot(yaw=90), lumens=2500.0, color=(0.45, 0.85, 1.0), radius=1600.0,
      source_width=500.0, source_height=260.0, shadows=False)
light(unreal.PointLight, "Sign_Vacancy", (-800, -1740, 650), lumens=900.0, color=(1.0, 0.25, 0.12), radius=1200.0, shadows=False,
      tags=["Flicker"])
light(unreal.RectLight, "Soda_Glow", (1420, -215, 120), rot(yaw=180), lumens=500.0, color=(1.0, 0.92, 0.88), radius=600.0,
      source_width=70.0, source_height=150.0, shadows=False)
light(unreal.RectLight, "Ice_Glow", (1420, -115, 150), rot(yaw=180), lumens=150.0, color=(0.7, 0.85, 1.0), radius=400.0,
      source_width=50.0, source_height=40.0, shadows=False)
# Room 205 and its bathroom: walls behind the finishes, props and lights.
import motel_room205  # noqa: E402
motel_room205.build(globals())

# Night sky: low rain cloud lit by the town (R0-11, R0-12). It is also the ambient light, through the sky light.
ext.sky()
fog = actors.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, -50))
fog.set_actor_label("RainHaze")
fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
fc.set_editor_property("fog_density", 0.02)
fc.set_editor_property("fog_height_falloff", 0.25)
fc.set_editor_property("fog_inscattering_luminance", unreal.LinearColor(0.004, 0.0045, 0.006, 1.0))
fc.set_volumetric_fog(True)
fc.set_editor_property("volumetric_fog_scattering_distribution", 0.6)
fc.set_editor_property("volumetric_fog_extinction_scale", 1.0)
fc.set_editor_property("volumetric_fog_distance", 3500.0)

# Weather and failing lights, rain.
if hasattr(unreal, "LFMotelAmbience"):
    actors.spawn_actor_from_class(unreal.LFMotelAmbience, unreal.Vector(0, 0, 0)).set_actor_label("MotelAmbience")
else:
    unreal.log_warning("MOTELMAP: ALFMotelAmbience not compiled in; no flicker or rain")

# Static suspects: one in room 205 by the bathroom door, one in the lot behind the dumpster.
if hasattr(unreal, "LFTestSuspect"):
    actors.spawn_actor_from_class(unreal.LFTestSuspect, unreal.Vector(2040, -300, Z0), rot(yaw=90)).set_actor_label("Suspect_205")
    actors.spawn_actor_from_class(unreal.LFTestSuspect, unreal.Vector(2420, -1420, 0), rot(yaw=135)).set_actor_label("Suspect_Lot")

# Parked cars (2026-12-10): Epic's City Sample Vehicles from Fab (unbranded; Content/CitySampleVehicles is local only,
# like the other Fab downloads: on a clone without it the lot is simply empty). Each car's Blueprint is a driveable
# Chaos vehicle pawn, which the ballistics would read as a body (flesh). So the Blueprint is spawned only to let it
# assemble itself (body, glass and wheels on its rig's bones, paint colour in custom primitive data), then every
# visible static mesh part is copied out as a plain static mesh actor at the same transform and the Blueprint goes.
# The copies keep their own materials, so bullets classify by name: glass/window/windshield -> Glass, the rest of a
# vehicle -> SheetMetal, tyres -> Rubber (LFBallistics::FromName), and complex collision gives per-face materials.
CSV = "/Game/CitySampleVehicles"
CARS = (  # (blueprint, stall centre x, nose toward the building?, extra yaw jitter)
    ("vehicle02_Car/BP_vehicle02_Car", 250.0, True, 3.0),
    ("vehicle04_Truck/BP_vehicle04_Truck", 850.0, True, -2.0),
    ("vehicle06_Car/BP_vehicle06_Car", 1150.0, False, 4.0),
    ("vehicle01_Van/BP_vehicle01_Van", 1750.0, True, -5.0),
)


CAR_WINDOW = EAL.load_asset(f"{MOTEL}/M_CarWindow") if EAL.does_asset_exist(f"{MOTEL}/M_CarWindow") else None


def park_car(bp_path, x, nose_in, jitter, n):
    cls = unreal.EditorAssetLibrary.load_blueprint_class(f"{CSV}/{bp_path}") if EAL.does_asset_exist(f"{CSV}/{bp_path}") else None
    if not cls:
        unreal.log_warning(f"MOTELMAP: no {bp_path} (City Sample Vehicles not in the project): stall left empty")
        return 0
    tmp = actors.spawn_actor_from_class(cls, unreal.Vector(0, 0, 0), rot())
    parts = [c for c in tmp.get_components_by_class(unreal.StaticMeshComponent) if c.get_editor_property("static_mesh")
             and c.is_visible()]
    if not parts:
        actors.destroy_actor(tmp)
        return 0
    # The car's footprint in its own frame: which way is long, and where the tyres touch.
    lo = [1e9, 1e9, 1e9]
    hi = [-1e9, -1e9, -1e9]
    for c in parts:
        o, e, _ = unreal.SystemLibrary.get_component_bounds(c)
        for k, v in enumerate((o.x, o.y, o.z)):
            ev = (e.x, e.y, e.z)[k]
            lo[k] = min(lo[k], v - ev)
            hi[k] = max(hi[k], v + ev)
    long_x = (hi[0] - lo[0]) >= (hi[1] - lo[1])
    centre = unreal.Vector((lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, lo[2])
    # Nose-in parking runs the car along Y. City Sample cars face +X, so +90 points the nose at the building.
    yaw = (90.0 if nose_in else -90.0) if long_x else (0.0 if nose_in else 180.0)
    yaw += jitter
    place = unreal.Transform(unreal.Vector(x, -700.0, 0.0), rot(yaw=yaw), unreal.Vector(1, 1, 1))
    made = 0
    for c in parts:
        wt = c.get_world_transform()
        local = unreal.Transform(wt.translation - centre, wt.rotation.rotator(), wt.scale3d)
        t = unreal.MathLibrary.compose_transforms(local, place)
        a = actors.spawn_actor_from_class(unreal.StaticMeshActor, t.translation, t.rotation.rotator())
        a.set_actor_scale3d(t.scale3d)
        a.set_actor_label(f"Car{n}_{c.get_name()}")
        smc = a.static_mesh_component
        sm = c.get_editor_property("static_mesh")
        # City Sample ships the cars with simple hulls only: a box around the whole glass mesh caught every round as
        # "glass" and returned no face (so no per-window material). Complex-as-simple makes bullets meet the real
        # body panels and panes (the local copy of Epic's mesh is changed; it is not in git).
        try:
            bs = sm.get_editor_property("body_setup")
            if bs and bs.get_editor_property("collision_trace_flag") != unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE:
                bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
                sm.modify()
                EAL.save_loaded_asset(sm)
                unreal.log(f"MOTELMAP: complex collision on {sm.get_name()}")
        except Exception as e:
            unreal.log_warning(f"MOTELMAP: could not set complex collision on {sm.get_name()}: {e}")
        smc.set_static_mesh(sm)
        for i in range(c.get_num_materials()):
            m = c.get_material(i)
            # Side and rear windows (City Sample's M_veh_window) get M_CarWindow, which can show shot-out panes.
            chain, p = [], m
            while p and len(chain) < 8:
                chain.append(p.get_name())
                p = p.get_editor_property("parent") if isinstance(p, unreal.MaterialInstance) else None
            if CAR_WINDOW and "M_veh_window" in chain:
                m = CAR_WINDOW
            else:
                m = ext.car_material(m, chain, n)   # wet paint with road grime, its own number plate
            smc.set_material(i, m)
        try:   # the paint colour and grime the traffic system packs into custom primitive data
            smc.set_editor_property("custom_primitive_data", c.get_editor_property("custom_primitive_data"))
        except Exception:
            pass
        a.tags = [unreal.Name(t) for t in (("ParkedCar", "RainShelter") if c.get_name() == "SM_Frame" else ("ParkedCar",))]
        made += 1
        N_ACTORS[0] += 1
    actors.destroy_actor(tmp)
    unreal.log(f"MOTELMAP: parked {bp_path} at x={x:.0f} yaw={yaw:.0f} ({made} parts, {hi[0]-lo[0]:.0f}x{hi[1]-lo[1]:.0f}x{hi[2]-lo[2]:.0f} cm)")
    return made


for _n, (_bp, _x, _in, _j) in enumerate(CARS):
    park_car(_bp, _x, _in, _j, _n)

actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-560, -90, 100), rot(yaw=0)).set_actor_label("PlayerStart")

import lf_collision  # noqa: E402
lf_collision.hold(actors)
levels.save_current_level()
unreal.log("MOTELMAP: saved %s (%d meshes)" % (DST, N_ACTORS[0]))
