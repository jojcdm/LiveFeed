# LIVE FEED - values of round 3's shooting fixes that live in data assets (they override the defaults in the code).
# Run: Scripts/lf_tool.sh py Scripts/set_round3_shooting.py
import unreal

EAL = unreal.EditorAssetLibrary
V, R = unreal.Vector, unreal.Rotator


def put(path, values):
    a = EAL.load_asset(path)
    for k, v in values.items():
        was = a.get_editor_property(k)
        a.set_editor_property(k, v)
        unreal.log(f"LIVE FEED: {k}: {was} -> {v}")
    EAL.save_loaded_asset(a)


# The sight view: the eye a little closer, so post and notch are larger. The reload poses: both hands in view, well uncovered.
put("/Game/LiveFeed/Bodycam/DA_Bodycam", {
    "sight_view_sight_cm": 56.0,
    "reload_grip": V(53.0, 7.0, -3.0),
    "reload_rotation": R(roll=38, pitch=22, yaw=-14),
})
# Impact dust: a fast thin jet of torn, pale powder that is gone within a second; sparks on steel light next to nothing.
put("/Game/LiveFeed/Weapon/DA_GunSmoke", {
    "impact_puffs": 22, "impact_speed_min": 60.0, "impact_speed_max": 1500.0, "impact_start_size_cm": 3.0,
    "impact_growth_cm_per_sqrt_second": 30.0, "impact_max_size_cm": 32.0, "impact_life_seconds": 0.85, "impact_opacity": 0.4,
    "impact_spark_scale": 0.1, "spark_seconds": 0.02,
})
