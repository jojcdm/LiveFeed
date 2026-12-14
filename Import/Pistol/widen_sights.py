"""LF-9: a sight picture that can be read through the body camera (round 3). Works on SKM_LF9.glb in place, so build123d isn't
needed: the rear notch goes from 3.6 to 5.4 mm wide, the front post from 3.4 to 3.2 mm. From the eye (56 cm behind the notch)
the post then stands in the notch with about 1.2 mm of light on either side. lf9.py has the same sizes for a full rebuild.
Run once after build_glb.py:  python Import/Pistol/widen_sights.py   then Scripts/import_lf9.py and add_lf9_support_socket.py"""
import json, struct
from pathlib import Path
import numpy as np
F = Path(__file__).parent / 'SKM_LF9.glb'
raw = bytearray(F.read_bytes())
jl = struct.unpack_from('<I', raw, 12)[0]
g = json.loads(raw[20:20 + jl]); base = 20 + jl + 8
slide = next(p for p in g['meshes'][0]['primitives'] if g['materials'][p['material']]['name'] == 'Slide')
acc = g['accessors'][slide['attributes']['POSITION']]
off = base + g['bufferViews'][acc['bufferView']]['byteOffset']
v = np.frombuffer(raw, np.float32, acc['count'] * 3, off).reshape(-1, 3).copy()
x, z, y = v[:, 0] * 1000, v[:, 1] * 1000, v[:, 2] * 1000      # mm: across, up, along the bore (game frame)
notch = (y > 3.9) & (y < 16.2) & (np.abs(x) < 1.95) & (z > 39.0)      # the notch's walls, floor and the groove under it
rear = np.abs(x[notch]).max()
post = (y > 170.5) & (y < 179.5) & (np.abs(x) < 1.75) & (z > 38.5)
print('notch verts', notch.sum(), 'half width', rear, 'z', z[notch].min(), z[notch].max(), '| post verts', post.sum(), np.abs(x[post]).max())
if rear > 2.0:
    raise SystemExit('already widened')
v[notch, 0] *= 2.7 / 1.8
v[post, 0] *= 1.6 / 1.7
raw[off:off + v.nbytes] = v.tobytes()
F.write_bytes(raw)
print('written')
