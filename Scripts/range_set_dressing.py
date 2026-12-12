"""LIVE FEED - the props and dressing of Lvl_Range (realism round 1: R0-34, R0-39, R0-45, R0-52).

  build_assets()  imports the sign and wear pictures (Scripts/make_range_art.py -> Import/Range), builds the materials and
                  models every prop as a real mesh (soft edges, crease-aware normals, UVs) in /Game/LiveFeed/Range/Dress.
  dress(...)      places them; called by Scripts/create_range_map.py.

All our own work: the signs are invented, no real department, maker or range. Units cm in the map's own frame: the rear wall's face is
X = -600, the side walls' Y = +-450, the ceiling Z = 320.
Assets only: Scripts/lf_tool.sh py Scripts/range_set_dressing.py
"""
import math
import os
import random
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import create_impact_marks as marks  # noqa: E402
import lf_bevel  # noqa: E402

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
RANGE = "/Game/LiveFeed/Range"
DRESS = RANGE + "/Dress"
OBJ = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Saved", "RangeDress")).replace("\\", "/")

# The sign atlas (px in 2048): the same table as make_range_art.py.
CELLS = {
    "rules": (0, 0, 900, 1200), "exit": (920, 0, 560, 220), "ears": (920, 240, 560, 400), "ext": (920, 660, 240, 480),
    "clock": (1500, 0, 540, 540), "note1": (1500, 560, 260, 340), "note2": (1780, 560, 260, 340), "note3": (1180, 660, 300, 390),
    "door": (1500, 920, 540, 180), "label": (1620, 1220, 420, 120), "box": (0, 1500, 600, 400), "panel": (1620, 1360, 420, 200),
}
CELLS.update({"lane%d" % (i + 1): (266 * i, 1220, 256, 256) for i in range(6)})

# name: colour (linear), roughness, metallic, grunge. The names keep the words the ballistics read (SheetMetal, Wood...).
MATERIALS = {
    "MI_Set_SheetMetal_Door": ((0.085, 0.105, 0.125), 0.46, 0.0, 0.5), "MI_Set_SheetMetal_Cabinet": ((0.20, 0.215, 0.205), 0.50, 0.0, 0.5),
    "MI_Set_SheetMetal_Galv": ((0.42, 0.43, 0.44), 0.46, 0.85, 0.6), "MI_Set_SheetMetal_Alu": ((0.44, 0.44, 0.45), 0.44, 0.8, 0.7),
    "MI_Set_SheetMetal_White": ((0.55, 0.55, 0.52), 0.48, 0.0, 0.35), "MI_Set_SheetMetal_Red": ((0.30, 0.013, 0.011), 0.30, 0.0, 0.3),
    "MI_Set_SheetMetal_Grey": ((0.30, 0.31, 0.31), 0.50, 0.0, 0.5), "MI_Set_RubberPlastic_Black": ((0.022, 0.022, 0.024), 0.50, 0.0, 0.4),
    "MI_Set_RubberPlastic_White": ((0.55, 0.55, 0.50), 0.45, 0.0, 0.35), "MI_Set_RubberPlastic_Bin": ((0.085, 0.088, 0.09), 0.55, 0.0, 0.7),
    "MI_Set_Wood": ((0.34, 0.225, 0.125), 0.60, 0.0, 0.5), "MI_Set_Cardboard": ((0.36, 0.25, 0.145), 0.90, 0.0, 0.4),
    "MI_Set_CardboardCork": ((0.27, 0.165, 0.085), 0.95, 0.0, 0.6), "MI_Set_SheetMetal_Brass": ((0.52, 0.36, 0.14), 0.42, 1.0, 0.9),
    "MI_Set_Paper": ((0.60, 0.585, 0.53), 0.93, 0.0, 0.3),
}

sub, cross, dot = lf_bevel._sub, lf_bevel._cross, lf_bevel._dot


# ------------------------------------------------------------------------------------------------- geometry: parts are (verts, polys, uvs)
def _n(v):
    l = math.sqrt(dot(v, v)) or 1.0
    return [c / l for c in v]


def outward(verts, polys):
    """Turns a closed part the right way out (by its signed volume)."""
    vol = sum(dot(verts[p[0]], cross(verts[p[k]], verts[p[k + 1]])) for p in polys for k in range(1, len(p) - 1))
    return (verts, polys if vol > 0 else [list(reversed(p)) for p in polys], None)


def box(c, size, bevel=0.25, yaw=0.0, pitch=0.0):
    verts, polys = lf_bevel.chamfer_box([float(s) for s in size], bevel)
    cy, sy, cp, sp = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), math.cos(math.radians(pitch)), math.sin(math.radians(pitch))
    out = []
    for x, y, z in verts:
        x, z = x * cp - z * sp, x * sp + z * cp
        x, y = x * cy - y * sy, x * sy + y * cy
        out.append([x + c[0], y + c[1], z + c[2]])
    return outward(out, polys)


def lathe(o, axis, profile, sides=24, wobble=None):
    """Rings (radius, distance along axis) from o; radius 0 closes to a point, open ends are capped."""
    a = _n(axis)
    u = _n(cross([0, 0, 1] if abs(a[2]) < 0.9 else [1, 0, 0], a))
    v = cross(a, u)
    verts, rings, polys = [], [], []
    for i, (r, t) in enumerate(profile):
        ring = []
        for k in range(sides if r > 1e-6 else 1):
            th = 2 * math.pi * k / sides
            rr = r * (1 + (wobble(i, k) if wobble else 0.0))
            ring.append(len(verts))
            verts.append([o[j] + a[j] * t + rr * (u[j] * math.cos(th) + v[j] * math.sin(th)) for j in range(3)])
        rings.append(ring)
    for r0, r1 in zip(rings, rings[1:]):
        for k in range(sides):
            q = [r0[k % len(r0)], r0[(k + 1) % len(r0)], r1[(k + 1) % len(r1)], r1[k % len(r1)]]
            q = [x for i, x in enumerate(q) if x not in q[:i]]
            if len(q) > 2:
                polys.append(q)
    if len(rings[0]) > 1:
        polys.append(list(reversed(rings[0])))
    if len(rings[-1]) > 1:
        polys.append(list(rings[-1]))
    return outward(verts, polys)


def cyl(p0, p1, r, sides=14):
    ax = sub(p1, p0)
    return lathe(p0, ax, [(r, 0), (r, math.sqrt(dot(ax, ax)))], sides)


def tube(points, r, sides=10, corner=0.0):
    """A round bar along a polyline; corner > 0 rounds its bends to that radius."""
    pts = [list(map(float, p)) for p in points]
    if corner > 0:
        out = [pts[0]]
        for a, b, c in zip(pts, pts[1:], pts[2:]):
            d0, d1 = _n(sub(a, b)), _n(sub(c, b))
            p, q = [b[i] + d0[i] * corner for i in range(3)], [b[i] + d1[i] * corner for i in range(3)]
            out += [[(1 - t) ** 2 * p[i] + 2 * t * (1 - t) * b[i] + t * t * q[i] for i in range(3)] for t in (k / 5.0 for k in range(6))]
        pts = out + [pts[-1]]
    verts, polys, n = [], [], len(pts)
    a = _n(sub(pts[1], pts[0]))
    u = _n(cross([0, 0, 1] if abs(a[2]) < 0.9 else [1, 0, 0], a))
    for i in range(n):
        a = _n(sub(pts[min(i + 1, n - 1)], pts[max(i - 1, 0)]))
        u = _n([u[j] - a[j] * dot(u, a) for j in range(3)])
        v = cross(a, u)
        verts += [[pts[i][j] + r * (u[j] * math.cos(t) + v[j] * math.sin(t)) for j in range(3)] for t in (2 * math.pi * k / sides for k in range(sides))]
    for i in range(n - 1):
        for k in range(sides):
            polys.append([i * sides + k, i * sides + (k + 1) % sides, (i + 1) * sides + (k + 1) % sides, (i + 1) * sides + k])
    polys += [list(reversed(range(sides))), [(n - 1) * sides + k for k in range(sides)]]
    return outward(verts, polys)


def quad(c, right, w, h, cell, up=(0, 0, 1), curl=0.0):
    """A picture from the atlas; right = the reader's right. curl lifts its lower edge off the wall (paper)."""
    x, y, cw, ch = CELLS[cell]
    u0, v0, u1, v1 = (x + 2) / 2048.0, (y + 2) / 2048.0, (x + cw - 2) / 2048.0, (y + ch - 2) / 2048.0
    r, up = _n(right), _n(up)
    steps = 8 if curl else 1
    verts, polys, uvs = [], [], []
    toward = cross(up, r)
    for i in range(steps + 1):
        t = i / steps
        for s in (0, 1):
            verts.append([c[j] + r[j] * (s - 0.5) * w + up[j] * (0.5 - t) * h + toward[j] * curl * t ** 3 for j in range(3)])
            uvs.append((u0 + (u1 - u0) * s, v0 + (v1 - v0) * t))
    for i in range(steps):
        p = [2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2]
        fn = cross(sub(verts[p[1]], verts[p[0]]), sub(verts[p[2]], verts[p[0]]))
        polys.append(p if dot(fn, toward) > 0 else list(reversed(p)))
    return (verts, polys, uvs)


def write_obj(path, parts, crease=38.0):
    """Normals are shared only across edges flatter than crease; UVs: the part's own, else a 100 cm box projection."""
    lim = math.cos(math.radians(crease))
    out = ["# LIVE FEED range set"]
    vi = k = 0
    for verts, polys, uvs in parts:
        area, unit, at = [], [], {}
        for f, p in enumerate(polys):
            a = [0.0, 0.0, 0.0]
            for q in range(1, len(p) - 1):
                cr = cross(sub(verts[p[q]], verts[p[0]]), sub(verts[p[q + 1]], verts[p[0]]))
                a = [a[j] + cr[j] for j in range(3)]
            area.append(a)
            unit.append(_n(a))
            for i in p:
                at.setdefault(i, []).append(f)
        out += ["v %.4f %.4f %.4f" % (x, -y, z) for x, y, z in verts]
        for f, p in enumerate(polys):
            ax = max(range(3), key=lambda q: abs(unit[f][q]))
            ua, va = ((1, 2), (0, 2), (0, 1))[ax]
            idx = []
            for i in reversed(p):   # the file is mirrored in Y, so the winding turns round
                s = [0.0, 0.0, 0.0]
                for g in at[i]:
                    if dot(unit[f], unit[g]) > lim:
                        s = [s[j] + area[g][j] for j in range(3)]
                s = _n(s)
                u, v = uvs[i] if uvs else (verts[i][ua] / 100.0, verts[i][va] / 100.0)
                k += 1
                out += ["vn %.4f %.4f %.4f" % (s[0], -s[1], s[2]), "vt %.5f %.5f" % (u, 1.0 - v)]
                idx.append("%d/%d/%d" % (vi + i + 1, k, k))
            out.append("f " + " ".join(idx))
        vi += len(verts)
    with open(path, "w") as f:
        f.write("\n".join(out) + "\n")


# ------------------------------------------------------------------------------------------------- the props
GROUPS, SOLID = {}, set()


def add(group, material, *parts, solid=False):
    GROUPS.setdefault((group, material), []).extend(parts)
    if solid:
        SOLID.add((group, material))


W = -600.0              # the rear wall's face
BACK_R = (0, -1, 0)     # the reader's right on the rear wall
M = lambda s: "MI_Set_SheetMetal_" + s
P = lambda s: "MI_Set_RubberPlastic_" + s
SIGN, PAPER_SIGN, SIGN_EXIT, GLOW = "MI_Set_SheetMetal_Sign", "MI_Set_PaperSign", "MI_Set_SignExit", "MI_Set_CorridorGlow"


def door():
    y, w, h = 250.0, 92.0, 212.0
    f = W + 2.7   # the leaf's face
    add("Door", M("Door"), box((W + 2.4, y - w / 2 - 3, (h + 5) / 2), (6, 6, h + 5), 0.4), box((W + 2.4, y + w / 2 + 3, (h + 5) / 2), (6, 6, h + 5), 0.4),
        box((W + 2.4, y, h + 4), (6, w + 12, 6), 0.4), box((W + 1.2, y, h / 2 + 0.9), (3, w - 0.8, h - 2), 0.25), solid=True)
    # Kick plate, threshold, push bar with its paddle, hinges, the window's frame.
    wy, wz = y - 27, 158
    add("Door", M("Alu"), box((f + 0.12, y, 17), (0.25, w - 6, 26), 0.08), box((W + 1.5, y, 0.4), (9, w + 10, 0.8), 0.3),
        box((f + 2.2, y, 101), (4.4, 74, 6.4), 0.6), box((f + 5.4, y + 4, 101), (2.6, 52, 5), 0.9),
        *[cyl((f + 0.6, y + w / 2 - 0.2, z - 5.5), (f + 0.6, y + w / 2 - 0.2, z + 5.5), 0.75, 10) for z in (22, 106, 190)],
        *[box((f + 0.5, wy + s * 7.6, wz), (1, 2.2, 66), 0.2) for s in (-1, 1)], *[box((f + 0.5, wy, wz + s * 32), (1, 17, 2.2), 0.2) for s in (-1, 1)])
    add("Door", P("Black"), box((f + 2.7, y - 38.5, 101), (5.4, 4, 7.4), 0.8), box((f + 2.7, y + 38.5, 101), (5.4, 6, 7.4), 0.8))
    # Closer, its arm, and the glass's wire.
    add("Door", M("Grey"), box((f + 2.6, y + 22, h - 8), (5.2, 25, 6), 0.6), box((f + 6, y + 8, h - 3.5), (1.6, 30, 0.7), 0.2, yaw=18),
        box((f + 5, y - 10, h - 2.6), (1.6, 24, 0.7), 0.2, yaw=-30),
        *[cyl((f + 0.25, wy + k * 2.6, wz - 31), (f + 0.25, wy + k * 2.6, wz + 31), 0.07, 4) for k in range(-2, 3)],
        *[cyl((f + 0.25, wy - 6.7, wz - 30 + k * 2.6), (f + 0.25, wy + 6.7, wz - 30 + k * 2.6), 0.07, 4) for k in range(24)])
    # The corridor beyond is always lit: through the window and under the door (R0-39's source).
    add("DoorGlow", GLOW, box((f + 0.05, wy, wz), (0.2, 13.4, 62), 0.0), box((W + 2.6, y, 1.2), (0.6, w - 1, 0.7), 0.0))
    add("DoorSign", SIGN, quad((f + 0.1, y + 12, 160), BACK_R, 36, 12, "door"))
    add("ExitSign", P("White"), box((W + 2.6, y, 232), (5.2, 38, 18), 0.8))
    add("ExitSignFace", SIGN_EXIT, quad((W + 5.3, y, 232), BACK_R, 34.5, 14, "exit"))


def rear_wall():
    by = 70.0
    add("RulesBoard", M("Alu"), box((W + 1, by, 152), (2, 94, 124), 0.5))
    add("RulesBoardFace", SIGN, quad((W + 2.05, by, 152), BACK_R, 90, 120, "rules"))
    cz, n = 240.0, 40
    add("Clock", P("Black"), lathe((W, by, cz), (1, 0, 0), [(15.6, 0), (16, 0.5), (16, 3.4), (15.2, 4), (14.6, 3.2), (14.6, 2.4)], 48))
    cx, cy, cw, _ = CELLS["clock"]
    ang = [2 * math.pi * k / n for k in range(n)]
    verts = [[W + 2.6, by - 14.7 * math.cos(a), cz + 14.7 * math.sin(a)] for a in ang]
    poly = list(range(n))
    if cross(sub(verts[1], verts[0]), sub(verts[2], verts[0]))[0] < 0:
        poly.reverse()
    add("ClockFace", SIGN, (verts, [poly], [((cx + cw * (0.5 + 0.49 * math.cos(a))) / 2048, (cy + cw * (0.5 - 0.49 * math.sin(a))) / 2048) for a in ang]))
    ny = -50.0
    add("NoticeBoard", "MI_Set_Wood", *[box((W + 1.2, ny + s * 47, 160), (2.4, 4, 74), 0.4) for s in (-1, 1)], *[box((W + 1.2, ny, 160 + s * 35), (2.4, 94, 4), 0.4) for s in (-1, 1)])
    add("NoticeBoard", "MI_Set_CardboardCork", box((W + 0.7, ny, 160), (1.4, 91, 68), 0.0))
    for i, (cell, dy, dz, w, h, tilt, curl) in enumerate((("note1", 27, 8, 21, 28, 1.5, 1.6), ("note2", 2, 10, 21, 28, -2.5, 0.8), ("note3", -25, 5, 24, 31, 1.0, 2.2), ("note2", 22, -20, 13, 17, 5, 1.2))):
        a = math.radians(tilt)
        add("NoticesFace", PAPER_SIGN, quad((W + 1.55 + 0.12 * i, ny + dy, 160 + dz), (0, -math.cos(a), math.sin(a)), w, h, cell, up=(0, math.sin(a), math.cos(a)), curl=curl))
    # Light switches by the door; conduit from them up to the run along the wall.
    sy, sz = 184.0, 122.0
    add("Switch", M("Alu"), box((W + 0.35, sy, sz), (0.7, 11.5, 11.5), 0.25))
    add("Switch", P("White"), *[box((W + 1.3, sy + s * 2.3, sz + 0.2), (1.6, 0.9, 2.2), 0.2, pitch=-25) for s in (-1, 1)])
    add("Conduit", M("Galv"), tube([(W + 1.6, sy, sz + 6), (W + 1.6, sy, 270), (W + 1.6, -449, 270)], 1.1, 10, 9), tube([(W + 1.6, 448, 264), (W + 1.6, -449, 264)], 1.1),
        *[box((W + 3, y, 267), (6, 12, 14), 0.4) for y in (120, -130, -330)], *[box((W + 0.8, y, 267), (1.5, 2, 12), 0.1) for y in (400, 300, 30, -60, -230, -400)],
        *[box((W + 1.4, sy, z), (2.8, 5, 1.6), 0.1) for z in (150, 200, 245)])
    # A coat rail and a bench under it.
    hy = -175.0
    add("Bench", "MI_Set_Wood", box((W + 1.1, hy, 170), (2.2, 120, 9), 0.5), *[box((x, hy, 45), (9.6, 152, 3.2), 0.6) for x in (-584, -573, -562)], solid=True)
    add("Bench", P("Black"), *[tube([(-586, y, 0.5), (-586, y, 42), (-560, y, 42), (-560, y, 0.5)], 1.6, 10, 4) for y in (hy - 62, hy + 62)], cyl((-573, hy - 62, 12), (-573, hy + 62, 12), 1.1), solid=True)
    add("Hooks", M("Alu"), *[tube([(W + 2, hy - 48 + 24 * k, 171), (W + 7, hy - 48 + 24 * k, 168.5), (W + 8.5, hy - 48 + 24 * k, 173)], 0.35, 8, 1.5) for k in range(5)])
    # The extinguisher and its sign, left of the door.
    y, z, x = 345.0, 92.0, W + 11.5
    add("Extinguisher", M("Red"), lathe((x, y, z - 24), (0, 0, 1), [(6.5, 0), (8.2, 1.2), (8.5, 2.5), (8.5, 38), (7.9, 42), (6, 45), (3.2, 46.6), (2.2, 47)], 32), solid=True)
    add("Extinguisher", M("Alu"), lathe((x, y, z + 22), (0, 0, 1), [(2.3, 0), (2.5, 0.5), (2.5, 4), (1.6, 5), (1.6, 7)], 16), box((x - 9.3, y, z), (2, 5, 42), 0.3), box((x, y, z + 6), (18.4, 17.6, 2.2), 0.3))
    add("Extinguisher", P("Black"), box((x + 4, y, z + 30.5), (15, 2.4, 1), 0.3, pitch=12), box((x + 4, y, z + 27), (13, 2.2, 0.9), 0.3, pitch=-6),
        tube([(x, y - 2, z + 25), (x + 1, y - 10.5, z + 24), (x + 3, y - 11, z + 4), (x + 4, y - 10.6, z - 16)], 1.0, 10, 5), lathe((x + 4, y - 10.6, z - 24), (0, 0, 1), [(2.2, 0), (2.2, 0.5), (1.1, 9)], 12))
    add("ExtinguisherFace", SIGN, quad((W + 0.5, y, 166), BACK_R, 18, 36, "ext"))
    add("ExtinguisherFace", M("Red"), box((W + 0.2, y, 166), (0.5, 18.4, 36.4), 0.1))


def floor_things():
    r = random.Random(4)
    o = (-566, -322, 0)
    add("Bin", P("Bin"), lathe(o, (0, 0, 1), [(20, 0), (21, 0.8), (25.5, 66), (27, 66.5), (27.4, 69), (26.8, 70.5), (25.6, 70), (24.8, 60), (24, 30), (0, 30)], 40), solid=True)
    jag = {}
    add("Bin", P("Black"), lathe(o, (0, 0, 1), [(27.2, 50), (28, 58), (28.3, 70.6), (26.5, 71.6), (24.6, 69), (22.5, 55), (0, 52)], 40, wobble=lambda i, k: jag.setdefault((i, k), r.uniform(-0.024, 0.024))))
    for _ in range(7):    # screwed-up paper targets showing over the rim
        a = r.random() * 6.28
        c = (o[0] + 13 * math.cos(a) * r.random(), o[1] + 13 * math.sin(a), 56 + r.random() * 11)
        add("Bin", "MI_Set_Paper", lathe(c, (r.random() - .5, r.random() - .5, 1), [(0, -6), (4.5, -4), (6.5, 0), (4.6, 4), (0, 6)], 9, wobble=lambda i, k: r.uniform(-0.3, 0.25)))
    for c, s, yaw in (((-568, 6, 19), (46, 64, 38), 3), ((-570, 1, 53), (42, 58, 30), -7)):
        a = math.radians(yaw)
        add("Boxes", "MI_Set_Cardboard", box(c, s, 0.5, yaw=yaw), solid=True)
        add("BoxesFace", PAPER_SIGN, quad((c[0] + (s[0] / 2 + 0.12) * math.cos(a), c[1] + (s[0] / 2 + 0.12) * math.sin(a), c[2]), (math.sin(a), -math.cos(a), 0), s[1] * 0.8, s[2] * 0.8, "box"))
        add("Boxes", "MI_Set_Paper", box((c[0], c[1], c[2] + s[2] / 2 + 0.05), (s[0] + 0.3, 5, 0.12), 0.0, yaw=yaw))
    add("Boxes", "MI_Set_Paper", cyl((-548, -44, 0), (-592, -40, 88), 4.2, 20), cyl((-556, -54, 0), (-594, -50, 84), 3.4, 20))
    # A steel cabinet in the corner.
    cx, cy, w, d, h = -572.0, -402.0, 84.0, 50.0, 188.0
    x1 = cx + d / 2
    add("Cabinet", M("Cabinet"), box((cx, cy, h / 2 + 4), (d, w, h - 8), 0.5), box((cx - 1, cy, 2.5), (d - 4, w - 4, 5), 0.2), *[box((x1 + 0.7, cy + s * (w / 4 - 0.15), h / 2 + 4), (1.4, w / 2 - 1.2, h - 14), 0.4) for s in (-1, 1)], solid=True)
    add("CabinetFace", P("Black"), *[box((x1 + 1.45, cy + s * w / 4, h - 22 - 3 * k), (0.16, 22, 1), 0.0) for s in (-1, 1) for k in range(6)])
    add("Cabinet", M("Alu"), box((x1 + 2, cy - 4.5, 104), (1.4, 3.4, 13), 0.3), tube([(x1 + 2.4, cy - 4.5, 108), (x1 + 5, cy - 4.5, 108), (x1 + 5, cy - 4.5, 96)], 0.7, 8, 1.5))
    add("Boxes", "MI_Set_Cardboard", box((cx - 2, cy + 12, h + 13), (36, 46, 25), 0.5, yaw=11), box((cx, cy - 27, h + 8), (30, 22, 16), 0.5, yaw=-5))
    # Buckets of spent brass: by the extinguisher and under two shelves.
    for bx, by, yaw in ((-566, 395, 0), (-24, 117, 35), (-22, -332, 160)):
        add("BrassBucket", M("Galv"), lathe((bx, by, 0), (0, 0, 1), [(11, 0), (11.4, 0.5), (14.6, 27), (15.4, 27.4), (15.4, 28.4), (14.4, 28.4), (13.9, 24), (0, 22)], 32),
            tube([(bx + 13.5 * math.sin(t), by + 15.8 * math.cos(t), 26 - 8 * math.sin(t)) for t in (math.pi * k / 14 for k in range(15))], 0.28, 6), solid=True)
        cases = []
        for _ in range(110):
            a, q = r.random() * 6.28, 13.0 * math.sqrt(r.random())
            c = (bx + q * math.cos(a), by + q * math.sin(a), 23.2 + 2.6 * (1 - (q / 13) ** 2) + r.random())
            t, e = r.random() * 6.28, r.uniform(-0.7, 0.7)
            dd = (math.cos(t) * math.cos(e) * 0.95, math.sin(t) * math.cos(e) * 0.95, math.sin(e) * 0.95)
            cases.append(cyl([c[i] - dd[i] for i in range(3)], [c[i] + dd[i] for i in range(3)], 0.49, 7))
        add("BrassBucket", M("Brass"), *cases, lathe((bx, by, 20), (0, 0, 1), [(13.6, 0), (13.4, 3), (8, 5), (0, 5.6)], 24))


def walls_and_ceiling():
    # Breaker panel on the +Y wall, the conduit runs along both side walls, the warning signs before the line.
    x, z = -440.0, 150.0
    add("Panel", M("Grey"), box((x, 444.5, z), (52, 11, 82), 0.6), box((x, 438.6, z), (47, 1.2, 77), 0.4), box((x + 19, 437.4, z - 4), (2.4, 1.6, 8), 0.3), solid=True)
    add("PanelFace", SIGN, quad((x - 3, 437.9, z + 20), (-1, 0, 0), 26, 12.4, "panel"))
    add("Panel", M("Galv"), *[tube([(x + dx, 447.4, z + 41), (x + dx, 447.4, 296 - 4 * i), (x + dx + 60, 447.4, 296 - 4 * i)], 1.3, 10, 8) for i, dx in enumerate((-15, 0, 15))])
    for s in (-1, 1):
        runs = [cyl((-598, s * 448.4, 300), (2560, s * 448.4, 300), 1.3, 10)] + [box((k * 100.0, s * 449.2, 297.5), (2.2, 1.6, 12), 0.1) for k in range(-5, 26, 2)]
        for k in (-200, 400, 1000, 1600, 2200):
            runs += [box((k, s * 446.6, 299), (11, 6.5, 11), 0.4), cyl((k, s * 448.4, 305), (k, s * 448.4, 320), 1.1, 8)]
        add("SideRuns%s" % ("R" if s > 0 else "L"), M("Galv"), *runs)
        add("EarsFace", SIGN, quad((-232, s * 449.3, 176), (-s, 0, 0), 49, 35, "ears"))
    # Spiral duct over the rear wall, with supply registers turned down at the walkway.
    x, z, r = -572.0, 296.0, 17.0
    prof = []
    for k in range(60):
        prof += [(r, k * 15 + 0.6), (r, k * 15 + 13.6), (r + 0.5, k * 15 + 14.0), (r + 0.5, k * 15 + 14.6)]
    add("Duct", M("Galv"), lathe((x, -449, z), (0, 1, 0), prof, 32), *[cyl((x + s * (r + 1), y, z), (x + s * (r + 1), y, 320), 0.4, 6) for y in (-380, -200, 0, 170, 350) for s in (-1, 1)])
    a = math.radians(-35)
    for y in (-290, -85, 260):
        c = (x + (r + 1.5) * math.cos(a), y, z + (r + 1.5) * math.sin(a))
        add("Duct", M("Galv"), box(c, (6, 46, 15), 0.3, pitch=-35))
        add("DuctFace", P("Black"), *[box((c[0] + 3.05 * math.cos(a) - k * 1.9 * math.sin(a), y, c[2] + 3.05 * math.sin(a) + k * 1.9 * math.cos(a)), (0.25, 42, 0.9), 0.0, pitch=-35) for k in range(-3, 4)])
    # Lane numbers hung over the line, to read from both sides.
    for i in range(6):
        y = -375 + 150 * i
        add("LaneSigns", M("White"), box((6, y, 238), (0.5, 21, 21), 0.1))
        add("LaneSigns", P("Black"), *[cyl((6, y + s * 8, 248), (6, y + s * 8, 320), 0.16, 5) for s in (-1, 1)])
        add("LaneSignsFace", SIGN, quad((5.7, y, 238), (0, 1, 0), 20, 20, "lane%d" % (i + 1)), quad((6.3, y, 238), (0, -1, 0), 20, 20, "lane%d" % (i + 1)))


def fixture():
    # A 4 ft surface wraparound strip, pivot on the ceiling: a white channel and end caps, and the lens that hangs below it.
    sec = [(-8.6, -1.6), (-7.9, -5.2), (-6.0, -7.0), (6.0, -7.0), (7.9, -5.2), (8.6, -1.6)]
    verts = [[x, y, z] for x in (-63.0, 63.0) for y, z in sec]
    n = len(sec)
    polys = [[k, (k + 1) % n, (k + 1) % n + n, k + n] for k in range(n)] + [list(reversed(range(n))), list(range(n, 2 * n))]
    add("FixtureLens", "M_RangeFixture", outward(verts, polys))
    add("FixtureBody", M("White"), box((0, 0, -0.9), (127, 18.5, 1.8), 0.3), box((-63.8, 0, -3.8), (1.7, 18.8, 7.4), 0.5), box((63.8, 0, -3.8), (1.7, 18.8, 7.4), 0.5))


def model_everything():
    GROUPS.clear()
    SOLID.clear()
    for f in (door, rear_wall, floor_things, walls_and_ceiling, fixture):
        f()


def mesh_path(group, material):
    return "%s/SM_%s_%s" % (DRESS, group, material.replace("MI_Set_", "").replace("SheetMetal_", "").replace("RubberPlastic_", "").replace("M_Range", ""))


# ------------------------------------------------------------------------------------------------- materials
NOISE = r"""
struct FRangeN
{
    float h(float2 p) { p = frac(p * float2(0.1031, 0.1130)); p += dot(p, p.yx + 33.33); return frac((p.x + p.y) * p.x); }
    float v(float2 p)
    {
        float2 i = floor(p), f = frac(p);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(h(i), h(i + float2(1, 0)), f.x), lerp(h(i + float2(0, 1)), h(i + float2(1, 1)), f.x), f.y);
    }
    float fb(float2 p) { return v(p) * 0.55 + v(p * 2.13 + 7.7) * 0.28 + v(p * 4.37 + 3.1) * 0.17; }
MORE};
FRangeN n;
"""

# Painted or bare metal, plastic, wood, card: the colour broken up by handling, dust and fine scratches.
SET_HLSL = NOISE.replace("MORE", "") + r"""
float3 a = abs(VN);
float2 q = a.z >= a.x && a.z >= a.y ? WP.xy : a.x >= a.y ? WP.yz : WP.xz;
float lo = n.fb(q * 0.07 + WP.z * 0.011), hi = n.fb(q * 0.9);
float3 c = Color * (1.0 + Grunge * (0.30 * (lo - 0.5) + 0.22 * (hi - 0.5)));
float dust = saturate(VN.z) * 0.22 * Grunge * (0.4 + lo) + 0.20 * Grunge * exp(-max(WP.z, 0.0) / 12.0);
c = lerp(c, float3(0.15, 0.145, 0.135), dust);
float scr = smoothstep(0.80, 0.90, n.v(q * float2(0.35, 5.0) + 4.0 * n.v(q * 0.08))) * smoothstep(0.5, 0.75, n.fb(q * 0.05 + 50.0));
c = lerp(c, max(c * 1.7, 0.06), 0.45 * Grunge * scr);
return float4(c, saturate(Rough + Grunge * (0.22 * (lo - 0.5) + 0.12 * (hi - 0.5)) + 0.3 * dust));
"""

# Screwed-down boards (the side baffles): UV 0-1 over a board of SizeU x SizeV cm.
PANEL_H = NOISE.replace("MORE", r"""
    float2 screws(float2 p, float2 S)     // distance to the nearest fixing (cm), its random number
    {
        float pitch = (S.y - 7.0) / max(floor((S.y - 7.0) / 41.0), 1.0);
        float2 c = float2(p.x < S.x * 0.5 ? 3.5 : S.x - 3.5, 3.5 + round((p.y - 3.5) / pitch) * pitch);
        float2 c2 = float2(S.x * 0.5, p.y < S.y * 0.5 ? 3.5 : S.y - 3.5);
        float2 o = float2(h(floor(c) + 1.0) - 0.5, h(floor(c) + 2.0) - 0.5) * 0.8;
        return float2(min(length(p - c - o), length(p - c2)), h(floor(c) + 3.0));
    }
    float seam(float2 p, float2 S) { return abs(p.y - S.y * 0.47 - 0.15 * (v(float2(p.x * 0.3, 3.0)) - 0.5)); }
    float H(float2 p, float2 S, float Fine)
    {
        float s = screws(p, S).x;
        float z = 0.24 * fb(p * 0.045);                                  // the board is not flat
        z -= 0.30 * (1.0 - smoothstep(0.10, 0.28, seam(p, S)));
        z += 0.14 * (1.0 - smoothstep(0.75, 0.95, s)) - 0.12 * (1.0 - smoothstep(0.14, 0.24, s));
        return z + Fine * 0.018 * v(p * 5.0);
    }
""") + r"""
float2 S = float2(SizeU, SizeV);
float2 p = UV * S;
float px = max(length(ddx(p)), length(ddy(p)));
float Fine = 1.0 - smoothstep(0.2, 0.7, px);
"""

PANEL_COLOR = PANEL_H + r"""
float2 s = n.screws(p, S);
float lo = n.fb(p * 0.03 + Seed * 7.0), mid = n.fb(p * 0.22 + Seed * 3.0);
float3 c = Color * (0.82 + 0.36 * lo) * (0.92 + 0.16 * mid);
// Lead-grey dust low down, rubs at hip height, scuffs and long scratches.
c = lerp(c, float3(0.17, 0.168, 0.16), 0.30 * smoothstep(0.35, 1.0, UV.y) * (0.3 + lo));
float scr = smoothstep(0.80, 0.88, n.v(float2(p.x * 0.10 + 0.5 * n.v(p * 0.04 + Seed), p.y * 1.9) + Seed * 13.0)) * smoothstep(0.45, 0.62, n.fb(p * 0.035 + 20.0 + Seed));
float scr2 = smoothstep(0.86, 0.93, n.v(float2(p.x * 2.6 + p.y * 0.5, p.y * 0.12) + Seed * 5.0)) * smoothstep(0.5, 0.7, n.fb(p * 0.05 + 60.0));
c = lerp(c, float3(0.24, 0.24, 0.235), 0.55 * max(scr, scr2));
float rub = smoothstep(0.55, 0.78, n.fb(p * float2(0.035, 0.09) + 33.0 + Seed)) * smoothstep(0.35, 0.5, UV.y) * (1.0 - smoothstep(0.6, 0.8, UV.y));
c = lerp(c, float3(0.20, 0.198, 0.19), 0.35 * rub);
float e = min(min(p.x, S.x - p.x), min(p.y, S.y - p.y));
float wear = 1.0 - smoothstep(0.2, 1.5, e + 1.6 * (n.fb(p * 0.6) - 0.35));
c = lerp(c, float3(0.30, 0.295, 0.28), 0.75 * wear);
// Seam, washers, screw recesses.
c *= 1.0 - 0.8 * (1.0 - smoothstep(0.08, 0.30 + px * 0.5, n.seam(p, S)));
float washer = 1.0 - smoothstep(0.85, 0.95 + px * 0.5, s.x);
c *= 1.0 - 0.45 * exp(-pow(max(s.x - 0.95, 0.0) / 0.5, 2.0)) * (1.0 - washer);
c = lerp(c, lerp(float3(0.36, 0.355, 0.34), float3(0.20, 0.13, 0.08), step(0.7, s.y)), washer);
c *= 1.0 - 0.75 * (1.0 - smoothstep(0.16, 0.24 + px * 0.4, s.x)) * Fine;
return float4(c, saturate(Rough + 0.16 * (lo - 0.5) - 0.12 * rub - 0.15 * washer + 0.08 * wear));
"""

PANEL_NORMAL = PANEL_H + r"""
float e = max(0.06, px * 0.75);
float h0 = n.H(p, S, Fine);
float2 g = float2(n.H(p + float2(e, 0), S, Fine) - h0, n.H(p + float2(0, e), S, Fine) - h0) / e;
return normalize(float3(-g / (1.0 + px), 1.0));
"""
MP = unreal.MaterialProperty


class Mat:
    """Short-hand for building one material."""

    def __init__(self, name):
        path = f"{RANGE}/{name}"
        self.m = EAL.load_asset(path) if EAL.does_asset_exist(path) else tools.create_asset(name, RANGE, unreal.Material, unreal.MaterialFactoryNew())
        MEL.delete_all_material_expressions(self.m)
        self.m.set_editor_property("used_with_instanced_static_meshes", True)
        self.y = -600

    def new(self, cls, x=-900):
        self.y += 90
        return MEL.create_material_expression(self.m, cls, x, self.y)

    def scalar(self, n, v):
        e = self.new(unreal.MaterialExpressionScalarParameter)
        e.set_editor_property("parameter_name", n)
        e.set_editor_property("default_value", v)
        return e

    def vector(self, n, v):
        e = self.new(unreal.MaterialExpressionVectorParameter)
        e.set_editor_property("parameter_name", n)
        e.set_editor_property("default_value", unreal.LinearColor(v[0], v[1], v[2], 1))
        return e

    def custom(self, code, inputs, four, desc):
        c = self.new(unreal.MaterialExpressionCustom, -400)
        c.set_editor_property("code", code)
        c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4 if four else unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        c.set_editor_property("description", desc)
        ins = []
        for k in inputs:
            i = unreal.CustomInput()
            i.set_editor_property("input_name", k)
            ins.append(i)
        c.set_editor_property("inputs", ins)
        for k, e in inputs.items():
            MEL.connect_material_expressions(e, "", c, k)
        return c

    def mask(self, src, chans):
        e = self.new(unreal.MaterialExpressionComponentMask, -150)
        for c in "rgba":
            e.set_editor_property(c, c in chans)
        MEL.connect_material_expressions(src, "", e, "")
        return e

    def mul(self, a, b, out=""):
        e = self.new(unreal.MaterialExpressionMultiply, -250)
        MEL.connect_material_expressions(a, out, e, "A")
        MEL.connect_material_expressions(b, "", e, "B")
        return e

    def out(self, e, prop):
        MEL.connect_material_property(e, "", prop)

    def done(self):
        MEL.recompile_material(self.m)
        EAL.save_loaded_asset(self.m)
        return self.m


def instance(parent, name, vectors=None, **scalars):
    path = f"{DRESS}/{name}"
    mi = EAL.load_asset(path) if EAL.does_asset_exist(path) else tools.create_asset(name, DRESS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", parent)
    for k, v in scalars.items():
        MEL.set_material_instance_scalar_parameter_value(mi, k, float(v))
    for k, v in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(v[0], v[1], v[2], 1))
    EAL.save_loaded_asset(mi)
    return mi


def build_materials():
    if not EAL.does_directory_exist(DRESS):
        EAL.make_directory(DRESS)
    m = Mat("M_RangeSet")
    c = m.custom(SET_HLSL, {"WP": m.new(unreal.MaterialExpressionWorldPosition), "VN": m.new(unreal.MaterialExpressionVertexNormalWS), "Color": m.vector("Color", (.3, .3, .3)),
                            "Rough": m.scalar("Rough", .5), "Grunge": m.scalar("Grunge", .5)}, True, "RangeSet")
    m.out(m.mask(c, "rgb"), MP.MP_BASE_COLOR)
    m.out(m.mask(c, "a"), MP.MP_ROUGHNESS)
    m.out(m.scalar("Metallic", 0.0), MP.MP_METALLIC)
    parent = m.done()
    for k, (col, rough, metal, grunge) in MATERIALS.items():
        instance(parent, k, {"Color": col}, Rough=rough, Metallic=metal, Grunge=grunge)

    m = Mat("M_RangeSign")
    m.m.set_editor_property("two_sided", True)
    s = m.new(unreal.MaterialExpressionTextureSampleParameter2D, -650)
    s.set_editor_property("parameter_name", "Tex")
    s.set_editor_property("texture", marks.texture("T_Range_Signs"))
    m.out(m.mul(s, m.scalar("Albedo", 0.75), "RGB"), MP.MP_BASE_COLOR)
    m.out(m.mul(s, m.scalar("Emissive", 0.0), "RGB"), MP.MP_EMISSIVE_COLOR)
    m.out(m.scalar("Rough", 0.5), MP.MP_ROUGHNESS)
    parent = m.done()
    instance(parent, SIGN, Rough=0.42)
    instance(parent, PAPER_SIGN, Rough=0.9)
    instance(parent, SIGN_EXIT, Rough=0.4, Emissive=40.0)

    m = Mat("M_RangeGlow")
    m.out(m.mul(m.vector("Color", (1.0, 0.86, 0.66)), m.scalar("Emissive", 8.0)), MP.MP_EMISSIVE_COLOR)
    m.out(m.vector("Base", (0.1, 0.1, 0.1)), MP.MP_BASE_COLOR)
    instance(m.done(), GLOW)

    m = Mat("M_RangePanel")
    uv, su, sv = m.new(unreal.MaterialExpressionTextureCoordinate), m.scalar("SizeU", 90), m.scalar("SizeV", 260)
    c = m.custom(PANEL_COLOR, {"UV": uv, "SizeU": su, "SizeV": sv, "Seed": m.scalar("Seed", 0), "Color": m.vector("Color", (.10, .104, .108)), "Rough": m.scalar("Rough", .62)}, True, "Panel")
    m.out(m.mask(c, "rgb"), MP.MP_BASE_COLOR)
    m.out(m.mask(c, "a"), MP.MP_ROUGHNESS)
    m.out(m.custom(PANEL_NORMAL, {"UV": uv, "SizeU": su, "SizeV": sv}, False, "PanelNormal"), MP.MP_NORMAL)
    parent = m.done()
    for k in range(4):     # "Baffle" keeps the ballistics reading them as rubber-faced board
        instance(parent, "MI_Set_BafflePanel%d" % k, Seed=k * 3.7)

    instance(marks.build_picture_decal("M_RangeWearDecal", marks.texture("T_Range_DividerWear"), None, (1, 1)), "MI_Set_DividerWear", Rough=0.75, Opacity=0.9)
    # The booth dividers' face, a little lighter (R0-52): the kept copy of create_textures4k.py's instance.
    p = f"{RANGE}/Scanned/MI_Scan_DividerFace"
    if EAL.does_asset_exist(p):
        mi = EAL.load_asset(p)
        MEL.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(0.36, 0.36, 0.37, 1))
        EAL.save_loaded_asset(mi)


def build_meshes():
    os.makedirs(OBJ, exist_ok=True)
    model_everything()
    for (group, material), parts in GROUPS.items():
        path = mesh_path(group, material)
        name = path.rsplit("/", 1)[1]
        write_obj(f"{OBJ}/{name}.obj", parts)
        t = unreal.AssetImportTask()
        for k, v in (("filename", f"{OBJ}/{name}.obj"), ("destination_path", DRESS), ("destination_name", name), ("replace_existing", True), ("automated", True), ("save", False)):
            t.set_editor_property(k, v)
        tools.import_asset_tasks([t])
        for q in t.get_editor_property("imported_object_paths"):
            o = EAL.load_asset(q)
            if o is not None and not isinstance(o, unreal.StaticMesh):
                EAL.delete_asset(q)   # the importer's default material
        sm = EAL.load_asset(path)
        if not isinstance(sm, unreal.StaticMesh):
            raise RuntimeError("RANGESET: import failed for " + name)
        if (group, material) in SOLID:
            sm.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        sm.set_material(0, EAL.load_asset(f"{RANGE}/M_RangeFixture" if material == "M_RangeFixture" else f"{DRESS}/{material}"))
        EAL.save_loaded_asset(sm)


def build_assets():
    build_materials()
    build_meshes()
    unreal.log("LIVE FEED: range set built, %d meshes" % len(GROUPS))


# ------------------------------------------------------------------------------------------------- placing
def dress(actors, facing):
    """Every prop, the dividers' trims and wear, and the corridor's light. facing = how far the plywood's outer face stands off
    each divider (create_range_map.py)."""
    model_everything()
    for group, material in GROUPS:
        if group.startswith("Fixture"):
            continue   # create_range_map.py places those with the lights
        a = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0))
        a.set_actor_label("Set_%s_%s" % (group, material.replace("MI_Set_", "")))
        smc = a.static_mesh_component
        smc.set_static_mesh(EAL.load_asset(mesh_path(group, material)))
        smc.set_cast_shadow(not (group.endswith("Face") or group in ("DoorGlow", "DoorSign") or group.startswith("SideRuns")))
        if (group, material) not in SOLID:
            smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        if group == "ExitSignFace":
            a.tags = [unreal.Name("RangeExitSign")]   # ALFRangeManager adds its glow

    # Dividers: aluminium channel round the three free edges, years of staples and scuffs on both faces.
    alu, wear = EAL.load_asset(f"{DRESS}/{M('Alu')}"), EAL.load_asset(f"{DRESS}/MI_Set_DividerWear")
    t = 6.0 + 2 * facing + 1.0
    for y in (-300, -150, 0, 150, 300):
        for c, s in (((-141.0, y, 95.4), (2.6, t, 190.8)), ((21.0, y, 95.4), (2.6, t, 190.8)), ((-60, y, 191.0), (164.6, t, 2.4))):
            a = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*c))
            a.set_actor_label("Set_DividerTrim")
            a.static_mesh_component.set_static_mesh(lf_bevel.box_mesh(s, 0.35))
            a.static_mesh_component.set_material(0, alu)
        for side in (-1, 1):
            d = actors.spawn_actor_from_class(unreal.DecalActor, unreal.Vector(-60, y + side * (3 + facing), 95), unreal.Rotator(roll=0, pitch=0, yaw=-90.0 * side))
            d.set_actor_label("Set_DividerWear")
            d.decal.set_editor_property("decal_size", unreal.Vector(1.5, 76, 92))
            d.decal.set_decal_material(wear)

    # What little light there is with the tubes off: the corridor through the door's window and under it.
    for label, at, w, h, lm in (("Window", (-595.5, 223, 158), 13, 62, 60.0), ("Gap", (-595.5, 250, 1.6), 90, 0.8, 20.0)):
        l = actors.spawn_actor_from_class(unreal.RectLight, unreal.Vector(*at), unreal.Rotator(roll=0, pitch=0, yaw=0))
        l.set_actor_label("CorridorLight_" + label)
        c = l.get_component_by_class(unreal.RectLightComponent)
        c.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        c.set_editor_property("intensity_units", unreal.LightUnits.LUMENS)
        c.set_intensity(lm)
        c.set_editor_property("use_temperature", True)
        c.set_editor_property("temperature", 3600.0)
        c.set_editor_property("source_width", float(w))
        c.set_editor_property("source_height", float(h))
        c.set_editor_property("attenuation_radius", 700.0)
        c.set_editor_property("cast_shadows", label == "Window")


if __name__ == "__main__":
    build_assets()
