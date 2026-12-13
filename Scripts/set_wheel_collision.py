# LIVE FEED - bullets flew through the car wheels (S2-34): the wheel meshes had no complex collision, or their parts in the map had
# no collision. Sets both on every static mesh whose name has "Wheel" under CitySampleVehicles and lists what the map uses.
# Run: Scripts/lf_tool.sh py Scripts/set_wheel_collision.py
import unreal

EAL = unreal.EditorAssetLibrary
for path in EAL.list_assets("/Game/CitySampleVehicles", recursive=True):
    if "SM_Wheel" not in path:
        continue
    sm = EAL.load_asset(path)
    if not isinstance(sm, unreal.StaticMesh):
        continue
    bs = sm.get_editor_property("body_setup")
    before = bs.get_editor_property("collision_trace_flag") if bs else None
    profile = "?"
    if bs:
        # The map's wheel actors take the mesh's own collision, and City Sample ships wheels with none.
        body = bs.get_editor_property("default_instance")
        profile = str(body.get_editor_property("collision_profile_name"))
        if before != unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE or profile != "BlockAll":
            bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            body.set_editor_property("collision_profile_name", "BlockAll")
            bs.set_editor_property("default_instance", body)
            sm.modify()
            EAL.save_loaded_asset(sm)
        profile += " -> " + str(bs.get_editor_property("default_instance").get_editor_property("collision_profile_name"))
    unreal.log(f"LIVE FEED: {sm.get_name()}: profile {profile}, was {before}, materials {[str(m.material_interface.get_name()) for m in sm.static_materials if m.material_interface]}")
