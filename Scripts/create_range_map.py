"""Build /Game/LiveFeed/Maps/Lvl_Range: a 25 m, 6-lane indoor police range for checking gun mechanics.
# After a rebuild of this map run Scripts/place_round3.py: it swaps in the round 3 props, shops, stair, lamps, trap and cloth.

Layout (cm, +X is downrange, the firing line is X = 0):
  - concrete floor, painted block side walls, acoustic ceiling at 3.2 m
  - lane partitions and a shelf at the firing line, rubber-faced side and overhead baffles
  - angled steel deflector and a rubber-granulate trap at the back (25-30 m)
  - paper targets on stands at 3, 7, 15 and 25 m (and two more at 7 and 15 m in the outer lanes)
  - 33 overhead strip lights (5000 K LED, about 400 lux at the firing line); L switches them off (night mode)
The player starts in lane 3, 1.2 m behind the firing line, facing the 7 m target.

Needs the C++ classes (LFRangeTarget, LFRangeManager) and Scripts/create_range_assets.py run first.
Run: UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=Scripts/create_range_map.py
"""

import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import lf_bevel  # noqa: E402
import range_set_dressing as dressing  # noqa: E402

dressing.build_assets()

DST = "/Game/LiveFeed/Maps/Lvl_Range"
R = "/Game/LiveFeed/Range"

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EAL = unreal.EditorAssetLibrary

CUBE = EAL.load_asset("/Engine/BasicShapes/Cube.Cube")


def mat(name):
    return EAL.load_asset(f"{R}/{name}")


if EAL.does_asset_exist(DST):
    unreal.EditorLoadingAndSavingUtils.load_map(DST)
    for a in actors.get_all_level_actors():
        if not isinstance(a, (unreal.WorldSettings, unreal.Brush)):
            actors.destroy_actor(a)
elif not levels.new_level(DST, False):
    raise RuntimeError("could not create " + DST)


# NB: unreal.Rotator's positional order is (roll, pitch, yaw): always pass keywords.
# Soft edges (2026-12-09, Jack's soft-edges batch): every box gets real chamfered edges with weighted normals, sized
# by what it is made of: 1-2 cm on block and drywall corners, 3-10 mm on wood and laminate, 1-5 mm on metal and
# plastic. Kept sharp: the steel plate's cut edges, floor tape and paint.
BEVEL_BY_MATERIAL = {
    "MI_Range_Concrete": 1.0, "MI_Range_Wall": 1.5, "MI_Range_Ceiling": 1.5, "MI_Range_Baffle": 0.6,
    "MI_Range_Bench": 0.6, "MI_Range_Berm": 2.0, "MI_Range_Steel": 0.0, "MI_Range_Paint": 0.0, "M_RangeFixture": 0.3,
}


def box(label, centre, size, material, rot=unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), tags=None, shadow=True, collide=True, bevel=None):
    a = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*centre), rot)
    a.set_actor_label(label)
    if bevel is None:
        bevel = BEVEL_BY_MATERIAL.get(material.get_name(), 0.0)
    smc = a.static_mesh_component
    if bevel > 0.0:
        smc.set_static_mesh(lf_bevel.box_mesh(size, bevel))
    else:
        a.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
        smc.set_static_mesh(CUBE)
    smc.set_material(0, material)
    smc.set_cast_shadow(shadow)
    if not collide:
        smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    if tags:
        a.tags = [unreal.Name(t) for t in tags]
    return a


LENGTH_FRONT, LENGTH_BACK = -600.0, 3000.0
HALF_W, HEIGHT = 450.0, 320.0
LEN = LENGTH_BACK - LENGTH_FRONT
MID_X = 0.5 * (LENGTH_FRONT + LENGTH_BACK)

concrete, wall, baffle, steel = mat("MI_Range_Concrete"), mat("MI_Range_Wall"), mat("MI_Range_Baffle"), mat("MI_Range_Steel")
berm, ceiling, bench, paint = mat("MI_Range_Berm"), mat("MI_Range_Ceiling"), mat("MI_Range_Bench"), mat("MI_Range_Paint")
fixture_mat = EAL.load_asset(f"{R}/M_RangeFixture")

# Shell.
box("Floor", (MID_X, 0, -10), (LEN, 2 * HALF_W + 40, 20), concrete)
box("Ceiling", (MID_X, 0, HEIGHT + 10), (LEN, 2 * HALF_W + 40, 20), ceiling)
# The walls run 20 cm down into the floor slab (2026-12-09, Jack's list 2): no coincident faces at Z = 0, which left
# black Lumen blotches along the wall/floor seams.
SINK = 20.0
box("Wall_L", (MID_X, -HALF_W - 10, (HEIGHT - SINK) / 2), (LEN, 20, HEIGHT + SINK), wall)
box("Wall_R", (MID_X, HALF_W + 10, (HEIGHT - SINK) / 2), (LEN, 20, HEIGHT + SINK), wall)
box("Wall_Rear", (LENGTH_FRONT - 10, 0, (HEIGHT - SINK) / 2), (20, 2 * HALF_W, HEIGHT + SINK), wall)
box("Wall_Back", (LENGTH_BACK + 10, 0, (HEIGHT - SINK) / 2), (20, 2 * HALF_W, HEIGHT + SINK), steel)

# A 10 cm dark rubber cove base along the foot of every wall (covers the seam, as on a real range).
cove = mat("MI_Range_Berm")
COVE_H, COVE_T = 10.0, 1.5
box("Cove_L", (MID_X, -HALF_W + COVE_T / 2, COVE_H / 2), (LEN, COVE_T, COVE_H), cove, shadow=False, collide=False, bevel=0.0)
box("Cove_R", (MID_X, HALF_W - COVE_T / 2, COVE_H / 2), (LEN, COVE_T, COVE_H), cove, shadow=False, collide=False, bevel=0.0)
box("Cove_Rear", (LENGTH_FRONT + COVE_T / 2, 0, COVE_H / 2), (COVE_T, 2 * HALF_W, COVE_H), cove, shadow=False, collide=False, bevel=0.0)

# Floor paint: firing line, and thin distance marks at 3, 7, 15 and 25 m.
box("Line_Firing", (0, 0, 0.3), (10, 2 * HALF_W, 0.6), paint, shadow=False, collide=False)
for d in (3, 7, 15, 25):
    box(f"Line_{d}m", (d * 100.0, 0, 0.3), (4, 2 * HALF_W, 0.6), paint, shadow=False, collide=False)

# Firing line: partitions between the six 1.5 m lanes, a shelf in each lane.
for y in (-300, -150, 0, 150, 300):
    box(f"Partition_{y}", (-60, y, 95), (160, 6, 190), baffle)
for i in range(6):
    y = -375 + 150 * i
    box(f"Shelf_{i + 1}", (-12, y, 98), (36, 138, 4), bench)

# Shelf brackets (2026-12-09, Jack's brackets batch): two 3 mm steel L-brackets with a gusset under each end of every
# shelf, bolted to the partition (or the side wall) with four hex bolts and washers; the shelf sits on them.
BRACKET = lf_bevel.bracket_mesh()
BOLT = lf_bevel.bolt_mesh()
bracket_steel = mat("MI_Range_BracketSteel")
bolt_rust = mat("MI_Range_BoltRust")
SHELF_BOTTOM = 96.0
# The range manager faces each partition with a plywood sheet at play time (0.2 cm off the face, the sheet's own
# thickness): the brackets go on that sheet, not under it.
PLY = "/Game/Fab/Megascans/3D/Industrial_New_Wood_Sheet_Plywood_S_xmijbhd/High/SM_xmijbhd_tier_1/StaticMeshes/SM_xmijbhd_tier_1"
FACING = 0.0
if EAL.does_asset_exist(PLY):
    # The manager puts the sheet's pivot extent.z + 0.2 off the face and stands it up with a 90 degree roll, which
    # turns the sheet's local +Z outwards (measured in the captures): its outer face is max.z past the pivot.
    _ply = EAL.load_asset(PLY)
    FACING = 0.2 + _ply.get_bounds().box_extent.z + _ply.get_bounding_box().max.z
FACING += 0.05   # just clear of the sheet
unreal.log("RANGEMAP: partition facing %.2f cm" % FACING)
for i in range(6):
    y = -375 + 150 * i
    for end in (-1, 1):
        # The face the bracket is fixed to: the partition's (3 cm past the shelf's end) or the side wall's.
        face = y + end * ((72.0 - FACING) if abs(y + end * 75) < HALF_W else 75.0)
        yaw = 0.0 if end < 0 else 180.0   # the bracket's +Y (out from the face) points back under the shelf
        for j, bx in enumerate((-22.0, -2.0)):
            a = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(bx, face, SHELF_BOTTOM),
                                              unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
            a.set_actor_label(f"Bracket_{i + 1}_{'L' if end < 0 else 'R'}{j}")
            a.static_mesh_component.set_static_mesh(BRACKET)
            a.static_mesh_component.set_material(0, bracket_steel)
            b = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(bx, face, SHELF_BOTTOM),
                                              unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
            b.set_actor_label(f"BracketBolts_{i + 1}_{'L' if end < 0 else 'R'}{j}")
            b.static_mesh_component.set_static_mesh(BOLT)
            b.static_mesh_component.set_material(0, bolt_rust)
            b.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)

# Side baffles: angled rubber-faced panels along both walls every 3 m.
for x in range(300, 2700, 300):
    for side in (-1, 1):
        # 2026-12-11 (R0-34): screwed-down boards with a seam, scuffs and worn edges; they were blank gradients up close.
        panel = EAL.load_asset(f"{dressing.DRESS}/MI_Set_BafflePanel{(x // 300 * 2 + (side > 0)) % 4}")
        box(f"SideBaffle_{x}_{'L' if side < 0 else 'R'}", (x, side * (HALF_W - 35), 150), (90, 8, 260), panel, bevel=0.6,
            rot=unreal.Rotator(roll=0.0, pitch=0.0, yaw=side * 30.0))
# Overhead baffles: angled panels across the range, so a high shot can't leave it.
for x in range(500, 2600, 400):
    box(f"OverheadBaffle_{x}", (x, 0, 265), (110, 2 * HALF_W - 20, 6), baffle, rot=unreal.Rotator(roll=0.0, pitch=-35.0, yaw=0.0))

# Bullet trap: rubber granulate berm under an angled steel deflector.
box("Deflector", (2780, 0, 160), (440, 2 * HALF_W - 4, 3), steel, rot=unreal.Rotator(roll=0.0, pitch=42.0, yaw=0.0))
box("Berm", (2880, 0, 55), (240, 2 * HALF_W - 4, 110), berm)

# Targets.
targets = [(1, 7), (2, 3), (3, 7), (4, 15), (5, 25), (6, 15)]
for lane, dist in targets:
    y = -375 + 150 * (lane - 1)
    t = actors.spawn_actor_from_class(unreal.LFRangeTarget, unreal.Vector(dist * 100.0, y, 0), unreal.Rotator(0, 0, 0))
    t.set_actor_label(f"Target_L{lane}_{dist}m")
    t.set_editor_property("distance_m", float(dist))

# Overhead strip lights: 11 rows x 3, 5000 K LED. Each a 4500 lm rect light under a glowing diffuser.
n = 0
for x in range(-450, 2100, 300):
    for y in (-300, 0, 300):
        n += 1
        for group, material in (("FixtureLens", "M_RangeFixture"), ("FixtureBody", dressing.M("White"))):
            f = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, HEIGHT))
            f.set_actor_label(f"{group}_{n}")
            f.static_mesh_component.set_static_mesh(EAL.load_asset(dressing.mesh_path(group, material)))
            f.static_mesh_component.set_cast_shadow(False)
            f.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            if group == "FixtureLens":
                f.tags = [unreal.Name("RangeFixture")]
        lt = actors.spawn_actor_from_class(unreal.RectLight, unreal.Vector(x, y, HEIGHT - 8), unreal.Rotator(roll=0, pitch=-90, yaw=0))
        lt.set_actor_label(f"RangeLight_{n}")
        lt.tags = [unreal.Name("RangeLight")]
        c = lt.get_component_by_class(unreal.RectLightComponent)
        c.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        c.set_editor_property("intensity_units", unreal.LightUnits.LUMENS)
        c.set_intensity(4500.0)
        c.set_editor_property("use_temperature", True)
        c.set_editor_property("temperature", 4400.0)
        c.set_editor_property("source_width", 120.0)
        c.set_editor_property("source_height", 12.0)
        c.set_editor_property("barn_door_angle", 60.0)
        c.set_editor_property("attenuation_radius", 600.0)
        # Shadows only from the lights over the shooter and the near targets (cost).
        c.set_editor_property("cast_shadows", -150 <= x <= 750)

# The props, and the light through and under the door: with the EXIT sign, all the dark room has (2026-12-11, R0-39, R0-45).
dressing.dress(actors, FACING)

# A little bounce so the corners aren't pure black (no sky indoors).
sky = actors.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 200))
sky.set_actor_label("SkyLight_Fill")
sc = sky.get_component_by_class(unreal.SkyLightComponent)
sc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
sc.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
sc.set_intensity(0.0)

# The targets' wooden posts and base: 6 mm chamfered boxes of their exact sizes (ALFRangeTarget picks them up by name).
target_cdo = unreal.get_default_object(unreal.LFRangeTarget)
for part in ("post_l", "post_r", "base"):
    sc = target_cdo.get_editor_property(part).get_editor_property("relative_scale3d")
    lf_bevel.box_mesh((sc.x * 100.0, sc.y * 100.0, sc.z * 100.0), 0.6)

mgr = actors.spawn_actor_from_class(unreal.LFRangeManager, unreal.Vector(0, 0, 0))
mgr.set_actor_label("RangeManager")

actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-120, -75, 100), unreal.Rotator(0, 0, 0)).set_actor_label("PlayerStart")

import lf_collision  # noqa: E402
lf_collision.hold(actors)
levels.save_current_level()
unreal.log("LIVE FEED: RANGEMAP: saved %s (%d lights)" % (DST, n))
