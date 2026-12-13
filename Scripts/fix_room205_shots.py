# LIVE FEED - room 205: bullets, aiming and the weapon light follow the real surfaces of the hand-modelled room (2026-12-13).
# Some of its parts (walls, trim, bathroom floor...) are one mesh with ONE solid box round the whole room. Seen from inside, every
# trace hit at once: the gun turned into the lens and the server refused the shots. They now collide by their own triangles.
# The game logs "camera inside <part>" if this ever happens again. (Traces from this script see no level physics: test in the game.)
#   Scripts/lf_tool.sh py Scripts/fix_room205_shots.py
import unreal
for part in ("Walls", "Trim", "BathFloor", "PeelFlaps", "Curtains", "Closet", "Cables"):
    m = unreal.load_asset(f"/Game/LiveFeed/Motel/Room205/Mesh/SM_R205_Room_{part}")
    m.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    unreal.log(f"LIVE FEED: {part} saved {unreal.EditorAssetLibrary.save_loaded_asset(m, only_if_is_dirty=False)}")
