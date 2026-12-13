# LIVE FEED - stores the round 2 aim, muzzle flash and camera values in DA_Bodycam (it holds its own copies, so new defaults in
# LFBodycamSettings.h alone change nothing). Run: Scripts/lf_tool.sh py Scripts/set_aim_and_flash.py
import unreal

VALUES = {
    "aim_cant_deg": 0.0,            # upright while aiming (Jack, 2026-12-12)
    "aim_gun_lateral_cm": 0.0,      # 4 cm right of the lens the slide ran up to the left in the picture
    "muzzle_light_candela": 500.0,
    "muzzle_light_radius_cm": 2000.0,
    "muzzle_hand_light_candela": 70.0,
    "camera_flinch_deg": 0.4,
    "camera_flinch_roll_deg": 0.25,
    "camera_flinch_seconds": 0.13,
    "external_chest_roll_follow": 0.9,   # body camera against the real clips (P2-26, P2-53)
    "external_sprint_chest_follow": 1.0,
    "sprint_twist_scale": 1.3,
    "sprint_rock_pitch_degrees": 8.0,
    # Reload (S2-08, S2-30): the well faces the left hand, high enough to see the magazine go in.
    "reload_grip": unreal.Vector(47.0, 9.0, -6.0),
    "reload_rotation": unreal.Rotator(roll=65.0, pitch=8.0, yaw=0.0),
}
da = unreal.EditorAssetLibrary.load_asset("/Game/LiveFeed/Bodycam/DA_Bodycam")
for k, v in VALUES.items():
    da.set_editor_property(k, v)
unreal.EditorAssetLibrary.save_loaded_asset(da)
for k in VALUES:
    unreal.log(f"LIVE FEED: {k} = {da.get_editor_property(k)}")

# Impact dust (S2-43): a paler, thinner puff that shoots out of the hole instead of a dark ball beside it.
smoke = unreal.EditorAssetLibrary.load_asset("/Game/LiveFeed/Weapon/DA_GunSmoke")
for k, v in {"impact_cone_deg": 24.0, "impact_opacity": 0.4, "impact_dust_color": unreal.LinearColor(0.75, 0.73, 0.69, 1.0)}.items():
    unreal.log(f"LIVE FEED: {k} was {smoke.get_editor_property(k)}")
    smoke.set_editor_property(k, v)
unreal.EditorAssetLibrary.save_loaded_asset(smoke)
