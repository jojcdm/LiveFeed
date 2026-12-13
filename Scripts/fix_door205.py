# LIVE FEED - one-off (2026-12-12): let the player through the parts of room 205 marked walk=1, in the saved map, without rebuilding it.
import re, sys, unreal
sys.path.insert(0, unreal.Paths.project_dir() + "Scripts")
import lf_collision, motel_room205 as r
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.load_level("/Game/LiveFeed/Maps/Lvl_Motel_Slice")
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
walk = {t[0] for t in r.THINGS if t[7].get("walk")}
seen = set()
for a in actors.get_all_level_actors():
    m = re.match(r"R205_(.+)_\d+$", a.get_actor_label())
    if m and m.group(1) in walk:
        a.static_mesh_component.set_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN, unreal.CollisionResponseType.ECR_IGNORE)
        seen.add(m.group(1))
lf_collision.hold(actors)
unreal.log(f"LIVE FEED: walk-through {len(seen)} of {len(walk)}, missing {sorted(walk - seen)}")
les.save_current_level()
les.load_level("/Game/LiveFeed/Maps/Lvl_Range")
les.load_level("/Game/LiveFeed/Maps/Lvl_Motel_Slice")
for a in actors.get_all_level_actors():
    if a.get_actor_label().startswith(("R205_Room_Walls", "R205_Room_Trim", "R205_Room_Carpet", "Sky")) and a.get_components_by_class(unreal.StaticMeshComponent):
        c = a.get_components_by_class(unreal.StaticMeshComponent)[0]
        unreal.log(f"LIVE FEED: {a.get_actor_label()} {c.get_collision_profile_name()} pawn {c.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN)}")
