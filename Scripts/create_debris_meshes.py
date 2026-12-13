# LIVE FEED - the shapes bullets knock out of things (S2-48: they were all little cubes): SM_DebrisChip (a broken lump),
# SM_DebrisShard (a flat five-sided splinter of glass or glaze) and SM_DebrisSplinter (a long sliver of wood). Each fills the same
# 100 cm box as the engine cube, so ALFImpactDebrisActor scales them the same way.
# Run: Scripts/lf_tool.sh py Scripts/create_debris_meshes.py
import unreal

DIR = "/Game/LiveFeed/Weapon/Debris"
EAL = unreal.EditorAssetLibrary


def prism(ring0, ring1):
    """Two rings of the same length, closed: flat-shaded triangles (outwards = (b-a)x(c-a))."""
    n, t = len(ring0), []
    for i in range(1, n - 1):
        t += [(ring0[0], ring0[i + 1], ring0[i]), (ring1[0], ring1[i], ring1[i + 1])]
    for i in range(n):
        j = (i + 1) % n
        t += [(ring0[i], ring0[j], ring1[j]), (ring0[i], ring1[j], ring1[i])]
    return t


SHAPES = {
    "SM_DebrisChip": prism([(-38, -30, -46), (20, -44, -34), (44, 8, -40), (8, 40, -28), (-44, 22, -38)],
                           [(-20, -34, 30), (30, -22, 44), (26, 18, 34), (-6, 30, 48), (-32, 6, 26)]),
    "SM_DebrisShard": prism([(-50, -12, -48), (-8, -46, -48), (48, -20, -48), (30, 34, -48), (-22, 46, -48)],
                            [(-46, -10, 48), (-8, -50, 48), (50, -22, 48), (27, 31, 48), (-20, 42, 48)]),
    "SM_DebrisSplinter": prism([(-50, -14, -20), (-46, 30, -34), (-38, 10, 44)], [(50, -4, -2), (34, 12, -10), (40, 2, 12)]),
}

for name, tris in SHAPES.items():
    dm = unreal.DynamicMesh()
    v, n, uv, idx = [], [], [], []
    for tri in tris:
        p = [unreal.Vector(*q) for q in tri]
        nn = (p[1] - p[0]).cross(p[2] - p[0]).normal()
        k = len(v)
        v += p
        n += [nn] * 3
        uv += [unreal.Vector2D(q.x / 100.0 + 0.5, q.y / 100.0 + 0.5) for q in p]
        idx.append(unreal.IntVector(k, k + 2, k + 1))   # Unreal's front faces turn the other way round
    buf = unreal.GeometryScriptSimpleMeshBuffers()
    buf.set_editor_property("vertices", v)
    buf.set_editor_property("normals", n)
    buf.set_editor_property("uv0", uv)
    buf.set_editor_property("triangles", idx)
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(dm, buf, 0)
    path = f"{DIR}/{name}"
    if not EAL.does_asset_exist(path):
        EAL.duplicate_asset("/Engine/BasicShapes/Cube", path)
    sm = EAL.load_asset(path)
    o = unreal.GeometryScriptCopyMeshToAssetOptions()
    o.set_editor_property("enable_recompute_normals", False)
    o.set_editor_property("enable_recompute_tangents", True)
    r = unreal.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(dm, sm, o, unreal.GeometryScriptMeshWriteLOD())
    EAL.save_loaded_asset(sm)
    unreal.log(f"LIVE FEED: {path}: {len(tris)} triangles, bounds {sm.get_bounding_box()}")
