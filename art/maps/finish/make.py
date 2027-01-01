"""Make the finished model of a map: python art/maps/finish/make.py lantern-yard SHEETS [OUT]

SHEETS is the folder that sheets.py filled. Everything is sorted into squares on each storey, with one
piece for each material in a square, so that the game can skip what is out of view. Wheels that turn are apart.

The map's own finish.py has build(layout), and may set STOREYS (the heights that part its storeys), SQUARE (metres, 8 where
nothing is said) and HALF (sheets that cover little of it, which then take a quarter of the memory).
"""
import importlib
import os
import sys
import tempfile
from collections import defaultdict

import numpy as np
from PIL import Image
from scipy.spatial.transform import Rotation

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import puddles  # noqa: E402
from colours import CUTOUTS, METAL, PLAIN, SHEETS, SHINY, TINTS, linear  # noqa: E402
from glb import Glb  # noqa: E402

ROOT = os.path.join(HERE, "..", "..", "..")


def part_of(map, part):
    """A map's plan.py or finish.py. The map "lantern-yard" lives in art/maps/lantern_yard."""
    return importlib.import_module(f"{map.replace('-', '_')}.{part}")


def finished(map):
    return os.path.exists(os.path.join(HERE, "..", map.replace("-", "_"), "finish.py"))


def materials(g, sheets, used, wet, half=(), folder=""):
    """`wet` are the files for the puddles. The sheets in `half` go into `folder` first, at half their size."""
    out = {}
    for name in sorted(used):
        sheet = "foliage" if name == "Grass" else name.split(":")[0]  # The game sways whatever is called Grass.
        if sheet in SHEETS:
            files = [f"{sheets}/{sheet}-{what}.webp" for what in ("colour", "normal", "orm")]
            if sheet in half:
                small = [os.path.join(folder, os.path.basename(file)) for file in files]
                for file, to in zip(files, small):
                    im = Image.open(file)
                    im.resize((im.width // 2, im.height // 2), Image.LANCZOS).save(to, quality=92, method=5)
                files = small
            more = dict(alphaMode="MASK", alphaCutoff=CUTOUTS[sheet], doubleSided=True) if sheet in CUTOUTS else {}
            out[name] = g.material(name, (*TINTS.get(name, (1, 1, 1)), 1), SHINY.get(name, 1), METAL.get(name, 1), files, **more)
        elif name == "puddle":
            out[name] = g.material(name, (1, 1, 1, puddles.HIDES), 1, 1, wet, alphaMode="BLEND")
        elif name == "fall":
            out[name] = g.material(name, (.80, .93, .92, .45), .05, 0, alphaMode="BLEND")
        elif name == "Water":  # The game draws its own water here.
            out[name] = g.material(name, (.35, .70, .72, .6), .05, 0, alphaMode="BLEND")
        elif name == "clear":  # Glass in a window. The sun shines through whatever is see-through.
            out[name] = g.material(name, (.86, .93, .92, .10), .04, 0, alphaMode="BLEND")
        else:
            c, rough, metal, light = PLAIN[name]
            more = {}
            if light:
                more = dict(emissiveFactor=[round(float(v), 4) for v in linear(light[0])], extensions=dict(KHR_materials_emissive_strength=dict(emissiveStrength=light[1])))
            out[name] = g.material(name, (*linear(c), 1), rough, metal, **more)
    return out


def joined(pieces):
    """Several pieces (positions, normals, uvs, slack, triangles) as one."""
    first, tri = 0, []
    for p, *_, t in pieces:
        tri.append(t + first)
        first += len(p)
    p, n, uv, slack = (np.concatenate([q[i] for q in pieces]) for i in range(4))
    assert np.isfinite(p).all() and np.isfinite(uv).all() and np.isfinite(n).all()
    return p, n, np.concatenate(tri), uv - np.floor(uv.min(0)), slack


def all_the_way_round(turn, back):
    """Nine turns as x, y, z, w that take something once round its own Z, beginning and ending at `turn`, a 3 x 3 matrix."""
    out = (Rotation.from_matrix(turn) * Rotation.from_euler("z", np.arange(9)[:, None] * (-45 if back else 45), degrees=True)).as_quat()
    for i in range(1, 9):  # Each has two ways to write it. Neighbours have to agree, or what is between them goes the long way.
        out[i] *= 1 if out[i] @ out[i - 1] > 0 else -1
    return out


def main(name, sheets, out):
    own = part_of(name, "finish")
    f = own.build(part_of(name, "plan").build())
    low, up = getattr(own, "STOREYS", (-.36, 3.04))
    side = getattr(own, "SQUARE", 8.0)
    groups = defaultdict(list)
    for (mat, p, n, uv, t), slack in zip(f.mesh.pieces(), f.mesh.slacks()):
        mid = (p.min(0) + p.max(0)) / 2
        far = abs(mid[0]) > 27 or mid[2] > 21 or mid[2] < -24
        square = ("far", 0, 0) if far else (int(mid[1] > low) + int(mid[1] > up), int((mid[0] + 60) // side), int((mid[2] + 60) // side))
        floor = 0.0
        if mat == "Grass":  # The game bends grass by its height above the ground, so its own zero lies on its floor.
            floor = round(float(p[:, 1].min()) + .004, 2)
            square = (f"at {floor}", *square[1:])
        groups[square, mat, bool(slack.any())].append((p - (0, floor, 0), n, uv, slack, t))
    g = Glb()
    with tempfile.TemporaryDirectory() as folder:
        wet = puddles.draw(f.mesh, sheets, f.wet, folder) if f.wet else None
        made = materials(g, sheets, {m for _, m, _ in groups} | {mat for wheel, *_ in f.mesh.wheels for mat in wheel.parts}, wet, getattr(own, "HALF", ()), folder)
    count, corners, per = 0, 0, defaultdict(int)
    for (square, mat, loose), pieces in sorted(groups.items(), key=lambda i: (str(i[0][0]), *i[0][1:])):
        p, n, t, uv, slack = joined(pieces)
        title = f"{mat} {' '.join(map(str, square))}{' loose' * loose}"
        g.node(title, g.mesh(title, [g.part(p, n, t, made[mat], uv, slack=slack if loose else None)]), (0, float(square[0][3:]) if mat == "Grass" else 0, 0))
        count += len(t)
        corners += len(p)
        per[mat] += len(t)
    # What turns has a node of its own at its axle, and an animation that takes it round once.
    for i, (wheel, at, turn, seconds) in enumerate(f.mesh.wheels):
        parts = defaultdict(list)
        for (mat, *piece, t), slack in zip(wheel.pieces(), wheel.slacks()):
            parts[mat].append((*piece, slack, t))
        shapes = []
        for mat, pieces in sorted(parts.items()):
            p, n, t, uv, _ = joined(pieces)
            shapes.append(g.part(p, n, t, made[mat], uv))
            count += len(t)
            corners += len(p)
            per[mat] += len(t)
        keys = all_the_way_round(turn, seconds < 0)
        node = g.node(f"wheel {i}", g.mesh(f"wheel {i}", shapes), at, keys[0])
        g.turning(f"wheel {i}", node, np.linspace(0, abs(seconds), 9), keys)
    g.write(out)
    print(f"{name}: {count:,} triangles, {corners:,} corners, {len(groups)} pieces, {len(f.mesh.wheels)} wheels, {len(made)} materials, {os.path.getsize(out) / 1e6:.1f} MB")
    print("  " + ", ".join(f"{m} {c:,}" for m, c in sorted(per.items(), key=lambda i: -i[1])))


if __name__ == "__main__":
    name, sheets = sys.argv[1:3]
    main(name, sheets, sys.argv[3] if len(sys.argv) > 3 else os.path.join(ROOT, "content", "maps", name, "map.glb"))
