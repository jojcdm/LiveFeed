"""Offline checks. Runs the actual generator up to Unreal import."""
from pathlib import Path
import ast
import math
import struct
import tempfile
import zlib

root = Path(__file__).resolve().parent


def check_kernel(path):
    tree = ast.parse(path.read_text(encoding="utf-8-sig"))
    keep = []
    for node in tree.body:
        if isinstance(node, ast.Assign) and ast.unparse(node.targets[0]).startswith("KERNEL_"):
            keep.append(node)
        if isinstance(node, ast.FunctionDef) and node.name in ("_write_png16_rgb", "build_streak_kernel"):
            if node.name == "build_streak_kernel":
                node.body = node.body[:next(i for i, stmt in enumerate(node.body) if ast.unparse(stmt).startswith("out_dir ="))]
                node.body += ast.parse("return values").body
            keep.append(node)
    ns = {}
    exec(compile(ast.Module(body=keep, type_ignores=[]), str(path), "exec"), ns)
    n = ns["KERNEL_SIZE"]
    v = ns["build_streak_kernel"]()
    c = n // 2
    assert abs(sum(v) - 13) < 1e-6 and v[c*n+c] == max(v) == 1
    with tempfile.TemporaryDirectory() as folder:
        png = Path(folder) / "k.png"
        ns["_write_png16_rgb"](png, n, v)
        data = png.read_bytes()
        assert data[24:26] == bytes([16, 2])
        raw = zlib.decompress(data[41:41 + int.from_bytes(data[33:37], "big")])
        def pixel(x,y):
            return struct.unpack_from(">H", raw, (c+y)*(6*n+1)+1+6*(c+x))[0]
        assert pixel(0,0)==65535 and pixel(-c,-c)==0
        assert pixel(80,-63)==pixel(-80,63)>pixel(80,63)
        print(path.name, "16-bit intensity at offset (80,-63)", pixel(80,-63), "scatter", round(sum(v)-1,6))


if __name__ == "__main__":
    for name in ("create_bodycam_assets.py","create_motel_assets.py","lf_rebuild_r2.py"):
        compile((root/name).read_bytes(), name, "exec")
    m = (root/"create_motel_assets.py").read_text()
    assert m.count("d * 0.00165") == 2 and "CenterWS=center" in m
    assert "uvA * 1.65" in m and "CenterWS + V * sp" in m
    def smooth(t):
        t = min(1,max(0,t))
        return t*t*(3-2*t)
    for d in range(315,451):
        near = 1-smooth((d-450*.7)/(450*.3))
        far = smooth((d-315)/(315*3/7))
        assert math.isclose(near+far,1)
    check_kernel(root/"create_bodycam_assets.py")
    print("R2 offline checks passed")
