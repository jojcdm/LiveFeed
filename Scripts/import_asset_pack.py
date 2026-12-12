# LIVE FEED - bring Jack's LIVE_FEED_Asset_Pack (2026-12-10) into the project.
#   Import/Lights/*.ies (manufacturer LM-63 files)  -> /Game/LiveFeed/Lighting/IES/IES_<name>
#   Import/Audio/<Category>/*.wav (CC0 Freesound, cut by Scripts/prepare_pack_audio.py)
#                                                     -> /Game/LiveFeed/Audio/<Category>/<name>
#   The bodycam mic chain as a submix every imported sound is routed to:
#     /Game/LiveFeed/Audio/SM_BodycamMic  EQ (-10 dB above ~3 kHz: the small capsule behind a grille) then a limiter
#     (the recorder's hard ceiling). The 150 Hz high-pass and 15.5 kHz low-pass are per voice, in ULFSoundSubsystem.
# The bedspread textures go through Scripts/create_textures4k.py (Content/Textures4K, local only).
# Run: UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=Scripts/import_asset_pack.py
import os
import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace("\\", "/")
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
IES = {
    "range_4ft_led_strip_4000K_BLWD.ies": "IES_Range_LEDStrip_BLWD",
    "motel_walkway_4ft_T8_fluorescent_wetloc_TCP.ies": "IES_Motel_T8_WetLocation",
    "motel_walkway_4ft_T8_enclosed_TCP.ies": "IES_Motel_T8_Enclosed",
    "lot_cobra_head_4000K_TypeII.ies": "IES_Lot_CobraHead_TypeII",
}


def folder(p):
    if not EAL.does_directory_exist(p):
        EAL.make_directory(p)


def import_file(src, dst_dir, name):
    folder(dst_dir)
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", src)
    t.set_editor_property("destination_path", dst_dir)
    t.set_editor_property("destination_name", name)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", True)
    tools.import_asset_tasks([t])
    got = list(t.get_editor_property("imported_object_paths"))
    if not got:
        unreal.log_error(f"PACK: failed to import {src}")
        return None
    return EAL.load_asset(got[0])


def new_asset(name, path_dir, cls, factory=None):
    """factory None: AssetTools picks the factory registered for the class."""
    folder(path_dir)
    p = f"{path_dir}/{name}"
    return EAL.load_asset(p) if EAL.does_asset_exist(p) else tools.create_asset(name, path_dir, cls, factory)


def build_mic_submix():
    d = "/Game/LiveFeed/Audio"
    # EQ: the "presence" cut of a body-worn mic. Submix EQ bands are peaking filters, so three wide bands stand in for
    # a high shelf: about -10 dB from 3 kHz up (the 15.5 kHz low-pass per voice takes the top off).
    eq = new_asset("SFX_BodycamMic_EQ", d, unreal.SubmixEffectSubmixEQPreset)
    bands = []
    for freq, bw, gain in ((4000.0, 1.2, -7.0), (7000.0, 1.2, -10.0), (11000.0, 1.5, -10.0)):
        b = unreal.SubmixEffectEQBand()
        b.set_editor_property("frequency", freq)
        b.set_editor_property("bandwidth", bw)
        b.set_editor_property("gain_db", gain)
        b.set_editor_property("enabled", True)
        bands.append(b)
    s = eq.get_editor_property("settings")
    s.set_editor_property("eq_bands", bands)
    eq.set_editor_property("settings", s)
    EAL.save_loaded_asset(eq)
    # Limiter: the recorder's AGC/limiter that flattens every loud transient to the same ceiling.
    lim = new_asset("SFX_BodycamMic_Limiter", d, unreal.SubmixEffectDynamicsProcessorPreset)
    ls = lim.get_editor_property("settings")
    ls.set_editor_property("dynamics_processor_type", unreal.SubmixEffectDynamicsProcessorType.LIMITER)
    ls.set_editor_property("threshold_db", -3.0)
    ls.set_editor_property("attack_time_msec", 1.0)
    ls.set_editor_property("release_time_msec", 120.0)
    lim.set_editor_property("settings", ls)
    EAL.save_loaded_asset(lim)
    sm = new_asset("SM_BodycamMic", d, unreal.SoundSubmix)
    sm.set_editor_property("submix_effect_chain", [eq, lim])
    EAL.save_loaded_asset(sm)
    unreal.log(f"PACK: mic submix {sm.get_path_name()} ({len(bands)} EQ bands + limiter)")
    return sm


def main():
    n_ies = 0
    for f, name in IES.items():
        src = f"{ROOT}/Import/Lights/{f}"
        if os.path.exists(src) and import_file(src, "/Game/LiveFeed/Lighting/IES", name):
            n_ies += 1
    mic = build_mic_submix()
    n_wav = 0
    base = f"{ROOT}/Import/Audio"
    for cat in sorted(os.listdir(base)):
        if cat in ("Shots", "Weapon", "Steps", "Body", "Beds", "Radio"):
            continue   # synthesised: Scripts/import_synth_audio.py (the beds need their loop settings)
        for f in sorted(os.listdir(f"{base}/{cat}")):
            if not f.lower().endswith(".wav"):
                continue
            w = import_file(f"{base}/{cat}/{f}", f"/Game/LiveFeed/Audio/{cat}", os.path.splitext(f)[0])
            if not w:
                continue
            w.set_editor_property("sound_submix_object", mic)
            EAL.save_loaded_asset(w)
            n_wav += 1
    unreal.log(f"PACK: imported {n_ies} IES profiles, {n_wav} sounds")


main()
