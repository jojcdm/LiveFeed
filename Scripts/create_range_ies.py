# LIVE FEED - light profile for the range's overhead strip lights.
# Writes Import/Lights/LED_Strip_Lensed.ies (IESNA LM-63-2002, type C) and imports it as
# /Game/LiveFeed/Range/IES_LEDStrip. ALFRangeManager puts it on every "RangeLight" at BeginPlay.
#
# A 4 ft surface LED strip behind a prismatic acrylic lens (the usual range/garage fixture): no uplight, a soft
# batwing across the strip (light thrown out to the lanes and walls between rows), narrower along it. Without a
# profile UE spreads a rect light as a plain cosine, which over-lights the floor right under each fixture and leaves
# the walls flat; the batwing gives the bright pools between rows and the wall scallops of real ranges.
# Only the shape matters: the lights keep their lumens (UE ignores the profile's own brightness by default).
# Run: UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=Scripts/create_range_ies.py
import math
import os

V = [5.0 * i for i in range(37)]     # 0 (straight down) .. 180 (straight up)
H = [0.0, 22.5, 45.0, 67.5, 90.0]   # quadrant symmetric: C0 along the strip, C90 across it
PEAK = 1600.0                        # candela at nadir (shape only)


def candela(v, h):
    if v >= 90.0:
        return 0.0
    t = math.radians(v)
    c = math.cos(t)
    along = c ** 1.15                                       # end-on: a little narrower than cosine
    across = (c ** 0.55) * (1.0 + 0.22 * math.sin(2.0 * t))  # prismatic batwing, peak near 35-40 deg
    w = math.sin(math.radians(h)) ** 2                       # blend C0 -> C90
    i = (1.0 - w) * along + w * across
    # The lens edge: a soft cut-off over the last 10 degrees.
    if v > 80.0:
        i *= (90.0 - v) / 10.0
    return PEAK * i


def write_ies(path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    lines = [
        "IESNA:LM-63-2002",
        "[TEST] LiveFeed synthetic profile",
        "[MANUFAC] LiveFeed",
        "[LUMCAT] LF-STRIP-4FT-PRISM",
        "[LUMINAIRE] 4 ft surface LED strip, prismatic acrylic lens, 5000 K",
        "[LAMP] LED, 4500 lm",
        "TILT=NONE",
        # lamps, lumens/lamp, multiplier, n vertical, n horizontal, type C (1), units m (2), width, length, height
        f"1 4500 1 {len(V)} {len(H)} 1 2 0.18 1.22 0.05",
        "1 1 36",
        " ".join(f"{v:g}" for v in V),
        " ".join(f"{h:g}" for h in H),
    ]
    for h in H:
        lines.append(" ".join(f"{candela(v, h):.1f}" for v in V))
    with open(path, "w", newline="\r\n") as f:
        f.write("\n".join(lines) + "\n")


if __name__ == "__main__" or True:
    here = os.path.dirname(os.path.abspath(__file__))
    ies = os.path.normpath(os.path.join(here, "..", "Import", "Lights", "LED_Strip_Lensed.ies"))
    write_ies(ies)
    try:
        import unreal
    except ImportError:
        print("wrote", ies)
    else:
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", ies)
        task.set_editor_property("destination_path", "/Game/LiveFeed/Range")
        task.set_editor_property("destination_name", "IES_LEDStrip")
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", True)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        unreal.log(f"IES: imported {ies} -> {list(task.get_editor_property('imported_object_paths'))}")
