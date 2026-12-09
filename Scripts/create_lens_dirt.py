# LIVE FEED - T_LensDirt: smudges and specks on the bodycam's lens window, for the bloom dirt mask
# (ULFBodycamSettings::LensDirtMask, 2026-12-09, Jack's list 2). Procedural: a few soft finger smears, water-spot rings
# and fine dust, darker in the middle (the wiped part) than at the edges. Seeded, so re-running gives the same texture.
# Writes Saved/T_LensDirt.png with Python's standard library only (no PIL in the editor), then imports it.
# Run: UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=Scripts/create_lens_dirt.py
import math
import os
import random
import struct
import zlib

import unreal

W, H = 512, 288
rng = random.Random(4417)
img = [[0.0] * W for _ in range(H)]


def blob(cx, cy, rx, ry, angle, strength, ring=False):
    ca, sa = math.cos(angle), math.sin(angle)
    r = int(max(rx, ry) * 2) + 2
    for y in range(max(0, int(cy) - r), min(H, int(cy) + r)):
        for x in range(max(0, int(cx) - r), min(W, int(cx) + r)):
            dx, dy = x - cx, y - cy
            u = (dx * ca + dy * sa) / rx
            v = (-dx * sa + dy * ca) / ry
            d = math.sqrt(u * u + v * v)
            if ring:
                a = math.exp(-((d - 1.0) / 0.18) ** 2) * 0.8 + math.exp(-(d / 0.9) ** 2) * 0.2
            else:
                a = math.exp(-d * d * 2.2)
            img[y][x] += strength * a


# Finger smears: long, soft, mostly near the edges.
for _ in range(7):
    edge = rng.random() < 0.75
    cx = rng.choice([rng.uniform(0, 140), rng.uniform(W - 140, W)]) if edge else rng.uniform(140, W - 140)
    cy = rng.uniform(0, H)
    blob(cx, cy, rng.uniform(40, 90), rng.uniform(10, 22), rng.uniform(0, math.pi), rng.uniform(0.25, 0.5))
# Dried water spots.
for _ in range(40):
    s = rng.uniform(2.5, 9)
    blob(rng.uniform(0, W), rng.uniform(0, H), s, s * rng.uniform(0.8, 1.2), 0, rng.uniform(0.2, 0.55), ring=True)
# Dust specks.
for _ in range(400):
    x, y = rng.randrange(W), rng.randrange(H)
    img[y][x] += rng.uniform(0.2, 0.7)

# Cleaner in the middle, where the lens gets wiped.
rows = []
for y in range(H):
    row = bytearray([0])
    for x in range(W):
        nx, ny = (x / W - 0.5) * 2, (y / H - 0.5) * 2
        k = 0.35 + 0.65 * min(1.0, (nx * nx + ny * ny) ** 0.7)
        v = int(max(0, min(255, img[y][x] * k * 255)))
        row += bytes((v, v, v))
    rows.append(bytes(row))


def png(path, w, h, raw):
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(b"".join(raw), 9)) + chunk(b"IEND", b""))


out = os.path.join(unreal.Paths.project_saved_dir(), "T_LensDirt.png")
png(out, W, H, rows)
t = unreal.AssetImportTask()
t.set_editor_property("filename", out)
t.set_editor_property("destination_path", "/Game/LiveFeed/Bodycam")
t.set_editor_property("destination_name", "T_LensDirt")
t.set_editor_property("replace_existing", True)
t.set_editor_property("automated", True)
t.set_editor_property("save", True)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
unreal.log("LENSDIRT: imported /Game/LiveFeed/Bodycam/T_LensDirt")
