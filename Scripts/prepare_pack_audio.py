# LIVE FEED - cut the asset pack's CC0 Freesound clips into game-ready one-shots.
# In:  Incoming/Audio/wav/<Category>/*.wav   (48 kHz mono, converted from the pack's MP3s)
# Out: Import/Audio/<Category>/<name>_NN.wav (one hit per file, leading silence trimmed, 5 ms fade in,
#      the natural tail kept to the next gap, peak -3 dBFS so the game sets the level per category)
# Multi-hit recordings (14 s of brass drops, 4 ricochets in one file...) are split on gaps of >= 120 ms below -40 dB.
# Run: python -I Scripts/prepare_pack_audio.py <ffmpeg.exe>
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "Incoming", "Audio", "wav")
DST = os.path.join(ROOT, "Import", "Audio")
FF = sys.argv[1]

# Which recordings hold several separate hits. The rest are used whole.
SPLIT = ("brass_casing_drop", "impact_concrete_breaks", "nearmiss_ricochet_4vars")
SHORT = {  # (category, source prefix) -> game name
    "brass_casing_drop": "Brass_Concrete",
    "impact_concrete_breaks": "Impact_Concrete",
    "impact_concrete_debris": "Impact_ConcreteDebris",
    "impact_drywall": "Impact_Drywall",
    "impact_glass": "Impact_Glass",
    "impact_metal_clang": "Impact_SteelClang",
    "impact_metal_RyanKingArt": "Impact_Metal",
    "impact_wood_door": "Impact_WoodDoor",
    "nearmiss_bullet_flyby": "NearMiss_Flyby",
    "nearmiss_ricochet_4vars": "Ricochet",
    "nearmiss_ricochet_cedarstudios": "Ricochet_Long",
    "nearmiss_subsonic_crack": "NearMiss_Crack",
    "window_break": "Glass_Window",
    "glass_shards": "Glass_Shards",
    "mirror_break": "Glass_Mirror",
}


def duration(path):
    out = subprocess.run([FF, "-i", path], capture_output=True, text=True).stderr
    h, m, s = re.search(r"Duration: (\d+):(\d+):([\d.]+)", out).groups()
    return int(h) * 3600 + int(m) * 60 + float(s)


def sounding_spans(path):
    """[(start, end)] of the parts above -40 dB, gaps of 120 ms or more between them."""
    out = subprocess.run([FF, "-i", path, "-af", "silencedetect=noise=-40dB:d=0.12", "-f", "null", "-"],
                         capture_output=True, text=True).stderr
    starts = [float(x) for x in re.findall(r"silence_start: ([\d.]+)", out)]
    ends = [float(x) for x in re.findall(r"silence_end: ([\d.]+)", out)]
    total = duration(path)
    spans, t = [], 0.0
    for s, e in zip(starts, ends + [total] * (len(starts) - len(ends))):
        if s - t > 0.04:
            spans.append((t, s))
        t = e
    if total - t > 0.04:
        spans.append((t, total))
    return spans


def cut(src, dst, start, end):
    length = end - start + 0.12   # keep a little of the decay into the gap
    fade_out = min(0.08, length * 0.3)
    out = subprocess.run([FF, "-ss", f"{start:.3f}", "-t", f"{length:.3f}", "-i", src, "-af", "volumedetect", "-f", "null", "-"],
                         capture_output=True, text=True).stderr
    peak = float(re.search(r"max_volume: (-?[\d.]+) dB", out).group(1))
    af = f"afade=t=in:d=0.005,afade=t=out:st={length - fade_out:.3f}:d={fade_out:.3f},volume={-3.0 - peak:.2f}dB"
    subprocess.run([FF, "-y", "-loglevel", "error", "-ss", f"{start:.3f}", "-t", f"{length:.3f}", "-i", src,
                    "-af", af, "-ac", "1", "-ar", "48000", "-sample_fmt", "s16", dst], check=True)


def main():
    made = 0
    for cat in sorted(os.listdir(SRC)):
        for f in sorted(os.listdir(os.path.join(SRC, cat))):
            key = next((k for k in SHORT if f.startswith(k)), None)
            if not key:
                print("skip", f)
                continue
            src = os.path.join(SRC, cat, f)
            os.makedirs(os.path.join(DST, cat), exist_ok=True)
            spans = sounding_spans(src)
            if not any(f.startswith(k) for k in SPLIT):
                spans = [(spans[0][0], spans[-1][1])] if spans else []
            spans = [s for s in spans if s[1] - s[0] >= 0.05]
            for i, (a, b) in enumerate(spans):
                dst = os.path.join(DST, cat, f"{SHORT[key]}_{i + 1:02d}.wav")
                cut(src, dst, max(a - 0.004, 0.0), b)
                made += 1
                print(f"{dst}  {b - a:.2f}s")
    print("made", made)


main()
