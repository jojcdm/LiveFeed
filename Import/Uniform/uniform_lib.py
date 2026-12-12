"""Shared helpers for build_uniform_mesh.py: cloth fold noise, limb tubes, ray fitting, map baking, mesh collection."""
from pathlib import Path
import json

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, gaussian_filter1d, map_coordinates

B = Path(__file__).parent / 'build'
TAU = 2 * np.pi


def load(n):
    return (np.fromfile(B / f'{n}_v.bin', 'f4').reshape(-1, 3).astype(float),
            np.fromfile(B / f'{n}_t.bin', 'i4').reshape(-1, 3))


def smooth01(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def gauss(x, c, s):
    return np.exp(-0.5 * ((x - c) / s) ** 2)


class Noise:
    """Smooth 3D noise (cubic-interpolated random lattice), about -1..1, wrapping every 32 cells."""
    def __init__(self, seed):
        self.g = np.random.default_rng(seed).uniform(-1, 1, (32, 32, 32))

    def __call__(self, x, y, z):
        x, y, z = np.broadcast_arrays(x, y, z)
        c = [np.asarray(a, float).ravel() for a in (x, y, z)]
        return 1.6 * map_coordinates(self.g, c, order=3, mode='grid-wrap').reshape(x.shape)


def folds(seed, th, s, twist, across, along, warp=0.5, sharp=0.75):
    """Cloth folds along a helix: twist rad/cm, across = lattice cells round the limb, along = cm per cell. 0..1.2"""
    n, w = Noise(seed), Noise(seed + 101)
    a = th + twist * s
    ww = warp * w(np.cos(th) * 1.1 + 9, np.sin(th) * 1.1 + 9, s / 9.0)
    v = n(np.cos(a + ww) * across + 5, np.sin(a + ww) * across + 5, s / along + 0.4 * ww)
    return np.clip(np.abs(v), 0, 1.2) ** sharp


def rings(seed, th, s, pitch, bow, centre, sharp=0.7):
    """Compression folds across the limb, bowed so they fan out from the angle 'centre'."""
    n, w = Noise(seed), Noise(seed + 101)
    ss = s + bow * (1 - np.cos(th - centre)) + 1.1 * w(np.cos(th) * 0.9 + 7, np.sin(th) * 0.9 + 7, s / 6.0)
    v = n(np.cos(th) * 0.75 + 4, np.sin(th) * 0.75 + 4, ss / pitch)
    return np.clip(np.abs(v), 0, 1.2) ** sharp


def ray_profile(v, t, centres, dirs, rmax):
    """Furthest hit of the mesh along dirs (K,M,3) from centres (K,3), within rmax. 0 where nothing is hit."""
    out = np.zeros(dirs.shape[:2])
    tri = v[t]
    mid = tri.mean(1)
    for k, c in enumerate(centres):
        T = tri[np.linalg.norm(mid - c, axis=1) < rmax + 4]
        if not len(T):
            continue
        e1, e2 = T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]
        d = dirs[k]
        p = np.cross(d[:, None], e2[None])
        det = (p * e1[None]).sum(2)
        det = np.where(np.abs(det) < 1e-9, 1e-9, det)
        q0 = c - T[:, 0]
        u = (p * q0[None]).sum(2) / det
        q = np.cross(q0, e1)
        w = (d @ q.T) / det
        r = (q * e2).sum(1)[None] / det
        ok = (u >= -1e-3) & (w >= -1e-3) & (u + w <= 1.001) & (r > 0) & (r < rmax)
        out[k] = np.where(ok, r, 0).max(1)
    return out


def low_fourier(r, n=3):
    """Cloth bridges the muscles: keep only the first n harmonics round each ring, lifted clear of the skin."""
    r = r.copy()
    idx = np.arange(r.shape[1])
    for k in range(len(r)):
        good = r[k] > 0
        r[k] = np.interp(idx, idx[good], r[k][good], period=r.shape[1]) if good.sum() >= 4 else np.nan
    bad = np.isnan(r[:, 0])
    if bad.any():
        i = np.arange(len(r))
        for j in range(r.shape[1]):
            r[bad, j] = np.interp(i[bad], i[~bad], r[~bad, j])
    f = np.fft.rfft(r, axis=1)
    f[:, n + 1:] = 0
    lo = np.fft.irfft(f, r.shape[1], axis=1)
    return lo + np.maximum(0, (r - lo).max(1, keepdims=True)) * 0.6


class Limb:
    """A smooth centre line through a bone chain. s = cm down the chain, th = angle from 'front' about the tangent."""
    def __init__(self, pts, front, blend):
        pts = np.array(pts, float)
        seg = np.linalg.norm(np.diff(pts, axis=0), axis=1)
        cum = np.r_[0, np.cumsum(seg)]
        self.joint, self.len = cum[1], cum[-1]
        fine = np.linspace(-30, cum[-1] + 30, 1400)
        P = np.stack([np.interp(fine, cum, pts[:, i]) for i in range(3)], -1)
        lo, hi = fine < 0, fine > cum[-1]
        P[lo] = pts[0] + np.outer(fine[lo], (pts[1] - pts[0]) / seg[0])
        P[hi] = pts[-1] + np.outer(fine[hi] - cum[-1], (pts[-1] - pts[-2]) / seg[-1])
        P = gaussian_filter1d(P, blend / (fine[1] - fine[0]), axis=0, mode='nearest')
        T = np.gradient(P, axis=0)
        T /= np.linalg.norm(T, axis=1, keepdims=True)
        F = front - (T @ front)[:, None] * T
        F /= np.linalg.norm(F, axis=1, keepdims=True)
        self.f, self.P, self.T, self.F, self.S = fine, P, T, F, np.cross(T, F)

    def at(self, s):
        return [np.stack([np.interp(s, self.f, A[:, i]) for i in range(3)], -1) for A in (self.P, self.T, self.F, self.S)]

    def dirs(self, s, th):
        P, _, F, S = self.at(s)
        return P, F[:, None] * np.cos(th)[None, :, None] + S[:, None] * np.sin(th)[None, :, None]


def tube_mesh(limb, s, R, hem, mirror):
    """R(s, j) with the angle th_j = +j (left) or -j (right) steps. hem = (depth, inset) folds the end inwards.
    The seam column is duplicated so u runs 0..1. Returns positions, normals, uv, triangles, s per vertex."""
    nth = R.shape[1]
    th = np.linspace(0, TAU, nth, endpoint=False) * (-1 if mirror else 1)
    P, D = limb.dirs(s, th)
    X = P[:, None] + D * R[..., None]
    depth, inset = hem
    Pe, De = limb.dirs(np.array([s[-1] + 0.05, s[-1] - 0.25, s[-1] - depth]), th)
    r = R[-1][None] - np.array([0.5 * inset, inset, inset + 0.2])[:, None]
    X = np.concatenate([X, Pe[:, None] + De * r[..., None]], 0)
    X = np.concatenate([X, X[:, :1]], 1)
    v = (s - s[0]) / (s[-1] - s[0])
    v, sv = np.r_[v, [v[-1]] * 3], np.r_[s, [s[-1]] * 3]
    U, V = np.meshgrid(np.linspace(0, 1, nth + 1), v)
    n, m = X.shape[:2]
    i, j = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing='ij')
    a = (i * m + j).ravel()
    tri = np.concatenate([np.stack([a, a + 1, a + m], -1), np.stack([a + 1, a + m + 1, a + m], -1)])
    e = np.concatenate([X[:, -2:-1], X, X[:, 1:2]], 1)
    N = np.cross(e[:, 2:] - e[:, :-2], np.gradient(X, axis=0))
    N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-9)
    k = len(s) // 2
    if (N[k] * (X[k] - X[k][:-1].mean(0))).sum() < 0:
        N = -N
    X, N = X.reshape(-1, 3), N.reshape(-1, 3)
    return X, N, np.stack([U, V], -1).reshape(-1, 2), face_out(X, N, tri), np.repeat(sv, m)


def face_out(X, N, tri):
    """Wind the triangles so (b-a)x(c-a) points along the normals."""
    fn = np.cross(X[tri[:, 1]] - X[tri[:, 0]], X[tri[:, 2]] - X[tri[:, 0]])
    return tri[:, ::-1] if (fn * N[tri].mean(1)).sum() < 0 else tri


def vnormals(X, tri):
    fn = np.cross(X[tri[:, 1]] - X[tri[:, 0]], X[tri[:, 2]] - X[tri[:, 0]])
    _, inv = np.unique(np.round(X, 4), axis=0, return_inverse=True)
    inv = inv.ravel()
    acc = np.zeros((inv.max() + 1, 3))
    for i in range(3):
        np.add.at(acc, inv[tri[:, i]], fn)
    N = acc[inv]
    return N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)


def outward(X, tri, ref):
    """Normals and winding pointing away from ref (a point, or one point per vertex)."""
    N = vnormals(X, tri)
    if ((X - ref) * N).sum() < 0:
        return -N, tri[:, ::-1]
    return N, tri


def ring_tris(rings_n, m):
    j = np.arange(m)
    j2 = (j + 1) % m
    out = []
    for i in range(rings_n - 1):
        out += [np.stack([i * m + j, i * m + j2, (i + 1) * m + j], 1), np.stack([i * m + j2, (i + 1) * m + j2, (i + 1) * m + j], 1)]
    return np.concatenate(out)


parts = []


def add(x, n, uv, tri, mat, w):
    parts.append(dict(x=x, n=n, uv=uv, tri=tri, mat=mat, w=w))


def disc(c, n, t, rad, thick, mat, w1):
    """A small domed button. w1 = [(bone, array of one weight)]."""
    b = np.cross(n, t)
    a = np.linspace(0, TAU, 14, endpoint=False)
    X = np.concatenate([c + (np.cos(a)[:, None] * t + np.sin(a)[:, None] * b) * rad * r + n * thick * z
                        for r, z in zip([1, 1, 0.85, 0.5, 0.0], [0, 0.6, 1.0, 0.72, 0.72])])
    N, tri = outward(X, ring_tris(5, 14), c - n * rad)
    add(X, N, np.full((len(X), 2), 0.5), tri, mat, [(bn, np.full(len(X), float(np.ravel(w)[0]))) for bn, w in w1])


def cord(c, rad, mat, bw):
    d = np.gradient(c, axis=0)
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    ref = np.array([0.0, 0, 1]) if abs(d[len(d) // 2][2]) < 0.8 else np.array([0, 1.0, 0])
    s = np.cross(d, ref)
    s /= np.linalg.norm(s, axis=1, keepdims=True)
    u = np.cross(s, d)
    a = np.linspace(0, TAU, 6, endpoint=False)
    X = (c[:, None] + rad * (np.cos(a)[None, :, None] * s[:, None] * 1.5 + np.sin(a)[None, :, None] * u[:, None] * 0.75)).reshape(-1, 3)
    N, tri = outward(X, ring_tris(len(c), 6), np.repeat(c, 6, 0))
    add(X, N, np.zeros((len(X), 2)), tri, mat, bw(X))


def png(name, a):
    Image.fromarray(np.clip(a * 255 + 0.5, 0, 255).astype('u1')).save(B / f'T_{name}.png')


def normal_png(name, gx, gy):
    """Tangent-space normal from slopes along +u and +v (v down the image): DirectX green."""
    n = np.stack([-gx, -gy, np.ones_like(gx)], -1)
    png(name, n / np.linalg.norm(n, axis=-1, keepdims=True) * 0.5 + 0.5)


def bake(name, H, du, dv):
    """Height in cm on a (v, u) grid -> normal map; returns the cavity (0.35..1)."""
    normal_png(f'{name}_N', (np.roll(H, -1, 1) - np.roll(H, 1, 1)) / (2 * du), np.gradient(H, axis=0) / dv)
    wide = gaussian_filter(H, (0.9 / dv, 0.9 / du), mode=('nearest', 'wrap'))
    return np.clip(1 + (H - wide) * 2.2, 0.35, 1.0)


def tiles():
    """Tiling detail: twill weave and boot-leather grain."""
    n, k = 512, 16
    y, x = np.mgrid[0:n, 0:n] / n
    rng = np.random.default_rng(5)

    def blur(s):
        q = gaussian_filter(rng.normal(size=(n, n)), s, mode='wrap')
        return q / q.std()

    def nm(h, s, name):
        normal_png(name, (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * s, (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * s)
    nm((0.5 + 0.5 * np.sin(TAU * k * (x + y))) * (0.875 + 0.125 * np.sin(TAU * k * 3 * x)) + 0.10 * blur(3), 1.6, 'DutyTwill_N')
    nm(sum(a * np.abs(blur(s)) ** 0.8 for s, a in ((10, 1.0), (4, 0.55), (2, 0.3))), 1.1, 'DutyLeather_N')


def write():
    names = sorted({b for p in parts for b, _ in p['w']})
    cols = {k: [] for k in ('x', 'n', 'uv', 'tri', 'mat', 'wb', 'ww')}
    off = 0
    for p in parts:
        nv = len(p['x'])
        w = np.zeros((nv, len(names)))
        for b, v in p['w']:
            w[:, names.index(b)] += v
        i = np.argsort(-w, 1)[:, :4]
        ww = np.take_along_axis(w, i, 1)
        ww /= ww.sum(1, keepdims=True)
        for k, a in (('x', p['x']), ('n', p['n']), ('uv', p['uv']), ('tri', p['tri'] + off), ('mat', np.full(len(p['tri']), p['mat'])), ('wb', i), ('ww', ww)):
            cols[k].append(a)
        off += nv
    out = {k: np.concatenate(v) for k, v in cols.items()}
    for k, a in out.items():
        a.astype('i4' if k in ('tri', 'mat', 'wb') else 'f4').tofile(B / f'uniform_{k}.bin')
    json.dump({'bones': names, 'slots': ['DutySleeve', 'DutyTrouser', 'DutyBoot', 'DutySole', 'DutyLace'],
               'verts': off, 'tris': len(out['tri'])}, open(B / 'uniform.json', 'w'))
    print('verts', off, 'tris', len(out['tri']), 'nan', np.isnan(out['x']).any() or np.isnan(out['n']).any())
