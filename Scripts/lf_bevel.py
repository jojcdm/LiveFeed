# LIVE FEED - bevelled box meshes (2026-12-09, Jack's soft-edges batch): no hard 90 degree edges. Each mesh is a box
# of an exact size (cm) with every edge chamfered by `bevel` cm and weighted normals (each vertex normal is the
# area-weighted mean of the faces round it, so the big faces stay flat and only the narrow chamfer strips turn the
# light, the way a rounded edge catches it). UVs as the engine cube's: 0-1 across each face.
# Written as OBJ and imported once per size; later calls reuse the asset. Imported by the map scripts:
#   import lf_bevel; mesh = lf_bevel.box_mesh((w, d, h), bevel)
import math
import os

import unreal

EAL = unreal.EditorAssetLibrary
DEST = "/Game/LiveFeed/Bevel"
_cache = {}
AXIS_CHECKED = [None]


def _name(size, bevel, tag):
    f = lambda v: ("%.1f" % v).rstrip("0").rstrip(".").replace(".", "p")
    return "SM_%s_%sx%sx%s_b%s" % (tag, f(size[0]), f(size[1]), f(size[2]), f(bevel))


def chamfer_box(size, bevel, origin=(0.0, 0.0, 0.0)):
    """Vertices and polygons (outward, counter-clockwise seen from outside) of a box centred on origin."""
    h = [s / 2.0 for s in size]
    b = min(bevel, 0.45 * min(size))
    verts, index = [], {}

    def v(c, a):
        key = (c, a)
        if key not in index:
            p = [c[i] * (h[i] - (0.0 if i == a else b)) + origin[i] for i in range(3)]
            index[key] = len(verts)
            verts.append(p)
        return index[key]

    corners = [(x, y, z) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]
    polys = []
    for a in range(3):
        for s in (-1, 1):
            polys.append([v(c, a) for c in corners if c[a] == s])
    if b > 1e-4:
        for a in range(3):
            p, q = [i for i in range(3) if i != a]
            for sp in (-1, 1):
                for sq in (-1, 1):
                    cs = [c for c in corners if c[p] == sp and c[q] == sq]
                    polys.append([v(cs[0], p), v(cs[0], q), v(cs[1], q), v(cs[1], p)])
        for c in corners:
            polys.append([v(c, 0), v(c, 1), v(c, 2)])
    return verts, [_orient(verts, poly, origin) for poly in polys]


def _sub(a, b):
    return [a[0] - b[0], a[1] - b[1], a[2] - b[2]]


def _cross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def _dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def _orient(verts, poly, origin):
    """Orders a convex polygon's vertices round its centre, counter-clockwise seen from outside."""
    pts = [verts[i] for i in poly]
    c = [sum(p[k] for p in pts) / len(pts) for k in range(3)]
    n = _cross(_sub(pts[1], pts[0]), _sub(pts[2], pts[0]))
    if _dot(n, n) < 1e-12:
        n = _cross(_sub(pts[2], pts[0]), _sub(pts[3], pts[0]))
    out = _sub(c, origin)
    if _dot(n, out) < 0:
        n = [-x for x in n]
    # Basis in the polygon's plane.
    u = _sub(pts[0], c)
    w = _cross(n, u)
    order = sorted(poly, key=lambda i: math.atan2(_dot(_sub(verts[i], c), w), _dot(_sub(verts[i], c), u)))
    return order


def write_obj(path, parts, size):
    """parts: [(verts, polys)]. Writes positions converted to OBJ's Y-up frame, weighted normals and face UVs."""
    lines = ["# LIVE FEED bevelled box"]
    vi = vn = vt = 0
    for verts, polys in parts:
        acc = [[0.0, 0.0, 0.0] for _ in verts]
        fn = []
        for poly in polys:
            p = [verts[i] for i in poly]
            area = [0.0, 0.0, 0.0]
            for k in range(1, len(p) - 1):
                cr = _cross(_sub(p[k], p[0]), _sub(p[k + 1], p[0]))
                area = [area[j] + cr[j] for j in range(3)]
            fn.append(area)
            for i in poly:
                acc[i] = [acc[i][j] + area[j] for j in range(3)]
        for x, y, z in verts:
            lines.append("v %.4f %.4f %.4f" % _to_obj(x, y, z))
        for n in acc:
            l = math.sqrt(_dot(n, n)) or 1.0
            lines.append("vn %.5f %.5f %.5f" % _to_obj(n[0] / l, n[1] / l, n[2] / l))
        for poly, area in zip(polys, fn):
            # Face UV: project on the axis the face mostly looks along, 0-1 across the box (as the engine cube).
            a = max(range(3), key=lambda k: abs(area[k]))
            u_ax, v_ax = [(1, 2), (0, 2), (0, 1)][a]
            uvs = []
            for i in poly:
                p = verts[i]
                uvs.append((p[u_ax] / size[u_ax] + 0.5, 1.0 - (p[v_ax] / size[v_ax] + 0.5)))
            idx = []
            for (u, w), i in reversed(list(zip(uvs, poly))):
                lines.append("vt %.5f %.5f" % (u, w))
                vt += 1
                idx.append("%d/%d/%d" % (vi + i + 1, vt, vn + i + 1))
            lines.append("f " + " ".join(idx))
        vi += len(verts)
        vn += len(verts)
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")


def _to_obj(x, y, z):
    # The OBJ importer maps OBJ (x, y, z) to Unreal (x, -y, z) (measured: SM_AxisTest2), so write (x, -y, z). The
    # mirror turns the winding round as well: write_obj lists each face's corners backwards to make up for it.
    return (x, -y, z)


def _import(obj_path, name):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", obj_path)
    t.set_editor_property("destination_path", DEST)
    t.set_editor_property("destination_name", name)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", False)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    sm = None
    for p in t.get_editor_property("imported_object_paths"):
        o = EAL.load_asset(p)
        if isinstance(o, unreal.StaticMesh):
            sm = o
        elif o is not None and not isinstance(o, unreal.StaticMesh):
            # Importers may add a default material: not wanted, the scripts set their own.
            EAL.delete_asset(p)
    return sm


def mesh(name, parts, size, collision=True):
    path = "%s/%s" % (DEST, name)
    if path in _cache:
        return _cache[path]
    if EAL.does_asset_exist(path):
        _cache[path] = EAL.load_asset(path)
        return _cache[path]
    tmp = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "Bevel")
    os.makedirs(tmp, exist_ok=True)
    obj = os.path.join(tmp, name + ".obj")
    write_obj(obj, parts, size)
    sm = _import(obj, name)
    if sm is None:
        raise RuntimeError("BEVEL: import failed for " + name)
    # The subsystem isn't there in a commandlet; the older library does the same.
    ses = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.EditorStaticMeshLibrary
    ses.remove_collisions(sm)
    if collision:
        ses.add_simple_collisions(sm, unreal.ScriptCollisionShapeType.BOX)
    EAL.save_loaded_asset(sm)
    _cache[path] = sm
    return sm


def box_mesh(size, bevel, tag="Box"):
    """A size[0] x size[1] x size[2] cm box, centred, every edge chamfered by bevel cm."""
    size = tuple(round(float(s), 1) for s in size)
    bevel = round(float(bevel), 2)
    return mesh(_name(size, bevel, tag), [chamfer_box(size, bevel)], size)


def check_axes():
    """Imports a 10 x 20 x 30 cm test box and logs its bounds (must come back 10, 20, 30 on X, Y, Z)."""
    sm = box_mesh((10.0, 20.0, 30.0), 1.0, "AxisTest")
    b = sm.get_bounding_box()
    ext = (b.max.x - b.min.x, b.max.y - b.min.y, b.max.z - b.min.z)
    unreal.log("BEVEL: axis test extent %.1f %.1f %.1f" % ext)
    return ext


# ---------------------------------------------------------------------------------------------------------------
# Shelf hardware (2026-12-09, Jack's brackets batch). Frame: origin at the bracket's corner on the wall face, +Y out
# from the face (under the shelf), -Z down the wall, X along the face.
BRACKET_W = 6.0     # leg width, cm
PLATE = 0.3         # 3 mm steel
LEG_OUT = 25.0      # the leg under the shelf
LEG_DOWN = 20.0     # the leg on the wall
BOLT_AT = [(-1.6, -5.5), (1.6, -5.5), (-1.6, -15.0), (1.6, -15.0)]   # (x, z) on the wall leg


def prism(profile, x0, x1, bevel=0.0):
    """A plate along X (x0..x1) with the given convex outline in the Y-Z plane; its faces at x0 and x1 are inset by
    bevel so the plate's edges come out chamfered."""
    n = len(profile)
    cy = sum(p[0] for p in profile) / n
    cz = sum(p[1] for p in profile) / n

    def inset(k):
        y, z = profile[k]
        dy, dz = y - cy, z - cz
        l = math.hypot(dy, dz) or 1.0
        return (y - dy / l * bevel, z - dz / l * bevel)

    rings = [(x0, [inset(k) for k in range(n)])]
    if bevel > 0:
        rings += [(x0 + bevel, profile), (x1 - bevel, profile)]
    rings += [(x1, [inset(k) for k in range(n)] if bevel > 0 else profile)]
    verts, polys = [], []
    for x, ring in rings:
        for y, z in ring:
            verts.append([x, y, z])
    for r in range(len(rings) - 1):
        for k in range(n):
            a, b = r * n + k, r * n + (k + 1) % n
            polys.append([a, b, b + n, a + n])
    polys.append(list(range(n)))
    polys.append([(len(rings) - 1) * n + k for k in range(n)])
    origin = [(x0 + x1) / 2, cy, cz]
    return verts, [_orient(verts, p, origin) for p in polys]


def lathe(rings, sides, centre, axis_y=True):
    """A round or hex part along +Y: rings = [(radius, y)], from the wall out. Caps at both ends."""
    verts, polys = [], []
    for r, y in rings:
        for k in range(sides):
            t = 2 * math.pi * (k + 0.5) / sides
            verts.append([centre[0] + r * math.cos(t), centre[1] + y, centre[2] + r * math.sin(t)])
    for i in range(len(rings) - 1):
        for k in range(sides):
            a, b = i * sides + k, i * sides + (k + 1) % sides
            polys.append([a, b, b + sides, a + sides])
    polys.append(list(range(sides)))
    polys.append([(len(rings) - 1) * sides + k for k in range(sides)])
    mid = [centre[0], centre[1] + (rings[0][1] + rings[-1][1]) / 2, centre[2]]
    return verts, [_orient(verts, p, mid) for p in polys]


def bracket_mesh():
    """L-bracket: the wall leg, the shelf leg and a triangular gusset, 2.5 mm chamfers (the plate's rolled edge)."""
    b = 0.12
    wall = chamfer_box((BRACKET_W, PLATE, LEG_DOWN), b, (0.0, PLATE / 2, -LEG_DOWN / 2))
    shelf = chamfer_box((BRACKET_W, LEG_OUT, PLATE), b, (0.0, LEG_OUT / 2, -PLATE / 2))
    g = 13.0
    gusset = prism([(PLATE, -PLATE), (g, -PLATE), (PLATE, -g)], -PLATE / 2, PLATE / 2, 0.08)
    size = (BRACKET_W, LEG_OUT, LEG_DOWN)
    return mesh("SM_ShelfBracket", [wall, shelf, gusset], size, collision=True)


def bolt_mesh():
    """Four hex-head bolts with washers, on the bracket's wall leg (the frame of bracket_mesh)."""
    parts = []
    for x, z in BOLT_AT:
        y0 = PLATE
        washer = lathe([(0.82, y0), (0.9, y0 + 0.04), (0.9, y0 + 0.16), (0.82, y0 + 0.2)], 16, (x, 0.0, z))
        head = lathe([(0.64, y0 + 0.2), (0.64, y0 + 0.62), (0.52, y0 + 0.72)], 6, (x, 0.0, z))
        parts += [washer, head]
    return mesh("SM_BracketBolts", parts, (BRACKET_W, 1.0, LEG_DOWN), collision=False)
