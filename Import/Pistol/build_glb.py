"""LF-9: turn the build123d parts (build/lf9_*_mm.stl) into one rigged glTF skeletal mesh for Unreal.

- Game gun frame (what the mesh ends up in inside Unreal), centimetres: X = gun's LEFT, Y = forward along the bore,
  Z = up, origin at the grip web. (Model frame in lf9.py: X forward, Y left, Z up, mm.)
- One bone per moving part, each part skinned 100% to its bone: Root (frame), Slide, Barrel, Trigger, Magazine.
- Smooth shading split at sharp edges; surfaces subdivided to ~3 mm so per-vertex data stays local.
- COLOR_0: R = edge wear (near a sharp convex edge), G = grip stipple region, B = 0, A = 1.
- TEXCOORD_0: box projection, 1 UV unit = 10 cm.
Run with the lf9 venv (Python 3.12, trimesh, numpy, scipy):  python build_glb.py [mapping]
"""
import json, struct, sys
from pathlib import Path
import numpy as np
import trimesh

HERE = Path(__file__).parent
BUILD = HERE / 'build'
OUT = HERE / 'SKM_LF9.glb'

# Parts, their bone and the bone's position in the game frame (cm).
PARTS = [('frame', 'Frame', 'Root'), ('slide', 'Slide', 'Slide'), ('barrel', 'Barrel', 'Barrel'),
         ('trigger', 'Trigger', 'Trigger'), ('magazine', 'Magazine', 'Magazine')]


def model_to_game(p_mm):
    """lf9 model (X fwd, Y left, Z up, mm) -> game (X left, Y fwd, Z up, cm)."""
    p = np.asarray(p_mm, dtype=np.float64) * 0.1
    return np.stack([p[..., 1], p[..., 0], p[..., 2]], axis=-1)


BONES = {
    'Root': model_to_game([0, 0, 0]),
    'Slide': model_to_game([0, 0, 27.0]),        # on the bore axis at the grip web
    'Barrel': model_to_game([0, 0, 27.0]),
    'Trigger': model_to_game([52.0 + 5, 0, -11.0 + 12]),   # top of the trigger blade (its pivot)
    'Magazine': model_to_game([18.7 + 5, 0, -14.0 + 12]),  # top of the magazine well
}
_ANCH = json.load(open(BUILD / 'lf9_anchors.json'))
# Marker bones (no skin weights): Unreal finds them like sockets (GetSocketLocation / DoesSocketExist).
for _name in ('Muzzle', 'ShellEject', 'RearSightNotch', 'FrontSightTop', 'TriggerFace'):
    BONES[_name] = model_to_game(_ANCH[_name])
BONE_ORDER = ['Root', 'Slide', 'Barrel', 'Trigger', 'Magazine', 'Muzzle', 'ShellEject', 'RearSightNotch', 'FrontSightTop', 'TriggerFace']

# Game frame -> glTF frame. glTF is right-handed, Y up, metres; Unreal's importer turns it into its own frame.
# The mapping is chosen so that the imported mesh lands in the game frame (checked after import).
MAPPINGS = {
    # name: 3x3 matrix applied to game-frame column vectors (result in glTF axes), before the cm -> m scale
    'a': np.array([[0, 1, 0], [0, 0, 1], [1, 0, 0]], dtype=np.float64),
    'b': np.array([[0, 1, 0], [0, 0, 1], [-1, 0, 0]], dtype=np.float64),
    'c': np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0]], dtype=np.float64),
    'd': np.array([[-1, 0, 0], [0, 0, 1], [0, 1, 0]], dtype=np.float64),
    'e': np.array([[1, 0, 0], [0, 0, 1], [0, 1, 0]], dtype=np.float64),
    'f': np.array([[-1, 0, 0], [0, 0, 1], [0, -1, 0]], dtype=np.float64),
}


def sharp_edges(mesh, angle_deg=35.0):
    """Segments (N,2,3) of convex edges sharper than angle_deg, in the mesh's units."""
    ang = mesh.face_adjacency_angles
    keep = (ang > np.radians(angle_deg)) & mesh.face_adjacency_convex
    e = mesh.face_adjacency_edges[keep]
    return mesh.vertices[e]


def dist_to_segments(p, seg, chunk=4096):
    if len(seg) == 0:
        return np.full(len(p), 1e9)
    a, b = seg[:, 0], seg[:, 1]
    ab = b - a
    ab2 = np.maximum((ab * ab).sum(1), 1e-12)
    out = np.empty(len(p))
    for i in range(0, len(p), chunk):
        q = p[i:i + chunk, None, :]
        t = np.clip(((q - a) * ab).sum(2) / ab2, 0, 1)
        d = np.linalg.norm(q - (a + t[..., None] * ab), axis=2)
        out[i:i + chunk] = d.min(1)
    return out


def build_part(stl_name, part):
    m = trimesh.load(BUILD / f'lf9_{stl_name}_mm.stl')
    m.merge_vertices()
    # To the game frame (a mirror: swap X and Y), and fix the winding the mirror flips.
    m.vertices = model_to_game(m.vertices)
    m.invert()
    m.fix_normals()
    edges = sharp_edges(m)
    v, f = trimesh.remesh.subdivide_to_size(m.vertices, m.faces, max_edge=0.5)
    m = trimesh.Trimesh(v, f, process=True)
    m = trimesh.graph.smooth_shade(m, angle=np.radians(35.0))
    pos = np.asarray(m.vertices)
    nrm = np.asarray(m.vertex_normals)
    wear = np.clip(1.0 - dist_to_segments(pos, edges) / 0.2, 0.0, 1.0)
    stipple = np.zeros(len(pos))
    if part == 'Frame':
        # The grip below the frame rail, behind the trigger guard (and the whole grip below the guard).
        x_fwd, z_up = pos[:, 1], pos[:, 2]
        stipple = (((z_up < -0.6) & (x_fwd < 3.6)) | (z_up < -4.0)).astype(np.float64)
        stipple *= (z_up > -9.4)
    col = np.stack([wear, stipple, np.zeros(len(pos)), np.ones(len(pos))], 1)
    # Box-projected UVs (1 unit = 10 cm) along the dominant normal axis.
    ax = np.abs(nrm).argmax(1)
    uv = np.where(ax[:, None] == 0, pos[:, [1, 2]], np.where(ax[:, None] == 1, pos[:, [0, 2]], pos[:, [0, 1]])) / 10.0
    return pos, nrm, uv, col, np.asarray(m.faces, dtype=np.uint32)


def main(mapping='a'):
    M = MAPPINGS[mapping]
    to_gltf = lambda p: (np.asarray(p) @ M.T) * 0.01   # cm -> m
    det = np.linalg.det(M)

    bin_data = bytearray()
    buffer_views, accessors = [], []

    def add(arr, comp, typ, target=None, minmax=False):
        nonlocal bin_data
        while len(bin_data) % 4:
            bin_data.append(0)
        raw = arr.tobytes()
        bv = {'buffer': 0, 'byteOffset': len(bin_data), 'byteLength': len(raw)}
        if target:
            bv['target'] = target
        buffer_views.append(bv)
        bin_data += raw
        acc = {'bufferView': len(buffer_views) - 1, 'componentType': comp, 'count': int(arr.shape[0]), 'type': typ}
        if minmax:
            acc['min'] = arr.min(0).tolist()
            acc['max'] = arr.max(0).tolist()
        accessors.append(acc)
        return len(accessors) - 1

    prims, materials, report = [], [], {}
    for stl, part, bone in PARTS:
        pos, nrm, uv, col, faces = build_part(stl, part)
        if det < 0:
            faces = faces[:, ::-1].copy()
        j = BONE_ORDER.index(bone)
        n = len(pos)
        materials.append({'name': part, 'pbrMetallicRoughness': {'baseColorFactor': [0.05, 0.05, 0.05, 1], 'metallicFactor': 0.0, 'roughnessFactor': 0.6}})
        attrs = {
            'POSITION': add(to_gltf(pos).astype(np.float32), 5126, 'VEC3', 34962, True),
            'NORMAL': add((nrm @ M.T).astype(np.float32), 5126, 'VEC3', 34962),
            'TEXCOORD_0': add(uv.astype(np.float32), 5126, 'VEC2', 34962),
            'COLOR_0': add(col.astype(np.float32), 5126, 'VEC4', 34962),
            'JOINTS_0': add(np.tile(np.array([j, 0, 0, 0], np.uint16), (n, 1)), 5123, 'VEC4', 34962),
            'WEIGHTS_0': add(np.tile(np.array([1, 0, 0, 0], np.float32), (n, 1)), 5126, 'VEC4', 34962),
        }
        idx = add(faces.reshape(-1).astype(np.uint32), 5125, 'SCALAR', 34963)
        prims.append({'attributes': attrs, 'indices': idx, 'material': len(materials) - 1})
        report[part] = {'verts': n, 'tris': int(len(faces)), 'min_cm': pos.min(0).round(2).tolist(), 'max_cm': pos.max(0).round(2).tolist()}

    # Skeleton: Root at the origin, the parts as its children.
    nodes = [{'name': 'SKM_LF9', 'mesh': 0, 'skin': 0}]
    root_idx = len(nodes)
    for b in BONE_ORDER:
        t = to_gltf(BONES[b]) if b == 'Root' else to_gltf(BONES[b] - BONES['Root'])
        nodes.append({'name': b, 'translation': [float(x) for x in t]})
    nodes[root_idx]['children'] = list(range(root_idx + 1, root_idx + len(BONE_ORDER)))
    ibm = []
    for b in BONE_ORDER:
        g = to_gltf(BONES[b])
        mat = np.eye(4)
        mat[:3, 3] = -g
        ibm.append(mat.T.reshape(-1))  # column-major
    ibm_acc = add(np.array(ibm, np.float32), 5126, 'MAT4')
    gltf = {
        'asset': {'version': '2.0', 'generator': 'LIVE FEED build_glb.py'},
        'scene': 0,
        'scenes': [{'nodes': [0, root_idx]}],
        'nodes': nodes,
        'meshes': [{'name': 'SKM_LF9', 'primitives': prims}],
        'materials': materials,
        'skins': [{'name': 'LF9', 'joints': list(range(root_idx, root_idx + len(BONE_ORDER))), 'skeleton': root_idx, 'inverseBindMatrices': ibm_acc}],
        'accessors': accessors,
        'bufferViews': buffer_views,
        'buffers': [{'byteLength': len(bin_data)}],
    }
    js = json.dumps(gltf).encode()
    js += b' ' * ((4 - len(js) % 4) % 4)
    while len(bin_data) % 4:
        bin_data.append(0)
    with open(OUT, 'wb') as fh:
        fh.write(struct.pack('<III', 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(bin_data)))
        fh.write(struct.pack('<II', len(js), 0x4E4F534A)); fh.write(js)
        fh.write(struct.pack('<II', len(bin_data), 0x004E4942)); fh.write(bin_data)
    # Anchors in the game frame (cm), for the game settings and the sockets.
    anchors = json.load(open(BUILD / 'lf9_anchors.json'))
    game = {k: model_to_game(v).round(3).tolist() for k, v in anchors.items()
            if isinstance(v, list) and len(v) == 3 and not k.endswith('_dir')}
    game.update({k: [v[1], v[0], v[2]] for k, v in anchors.items() if k.endswith('_dir')})
    game['bones_cm'] = {b: BONES[b].round(3).tolist() for b in BONE_ORDER}
    game['mapping'] = mapping
    json.dump({'parts': report, 'anchors_game_cm': game}, open(HERE / 'lf9_game_frame.json', 'w'), indent=1)
    print(json.dumps(report))
    print('wrote', OUT, 'mapping', mapping, 'tris', sum(r['tris'] for r in report.values()))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'e')
