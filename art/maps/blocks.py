"""A layout as plain coloured blocks, to walk through before any art is made: python art/maps/blocks.py lantern-yard OUT.glb

The review page does this by itself for a map that has no map.glb yet, or with "plain": true.
"""
import importlib
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
from glb import Glb  # noqa: E402

# By look. `wood:red` takes its own colour if it has one, or else that of `wood`. Add what a map needs.
COLOURS = {
    "paving": "#b9ac98", "stone": "#b3a48c", "trim": "#cbb894", "earth": "#6b5846", "sand": "#dcc190", "snow": "#eef4fa", "ice": "#bfe0ea", "frozen": "#a9d6e8",
    "plaster": "#e6d5b8", "plaster:cream": "#ead7b4", "plaster:rose": "#e2b79a", "plaster:ochre": "#dfae74", "plaster:white": "#dcdacd", "brick": "#b9785a", "tile": "#c27651", "clay": "#c98660", "enamel": "#e9e6db",
    "wood": "#a9774a", "dark": "#6d4a2e", "planks": "#a8957c", "timber": "#7d634a", "hull": "#8d5a3b", "shingle": "#8b7763", "oak": "#b08d47", "cherry": "#9a4d20", "cork": "#c0935a", "card": "#b58a5a", "paper": "#e6e0d0",
    "iron": "#4b4a50", "steel": "#b9c0c2", "copper": "#d0703f", "brass": "#d9a441", "skin": "#c9d0d4", "alloy": "#9aa7ae",
    "canvas": "#c5352b", "velvet": "#8f2f3c", "rope": "#cba56c", "hay": "#d9b04c", "seat": "#2f7f86", "foam": "#8a8f96", "leaf": "#7f9f42", "water": "#5fa6ad", "glass": "#cfe3ea", "paint": "#2b8f88",
    "red": "#c9483c", "green": "#5d8a5a", "yellow": "#e0a93a", "blue": "#3f73b8"}
BOX = np.array([(x, y, z) for x in (-.5, .5) for y in (0, 1) for z in (-.5, .5)], "f8")
SIDES = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]


def colour(look):
    return COLOURS.get(look) or COLOURS.get(look.split(":")[-1]) or COLOURS.get(look.split(":")[0]) or "#bdb5aa"


def faces(s):
    """Every flat side of a piece as its corners in order, before it is turned and moved."""
    size, shape = np.array(s["size"]), s["shape"]
    if shape == "cylinder":
        a = np.linspace(0, 2 * np.pi, 25)[:-1]
        low = np.stack([np.cos(a) / 2, 0 * a, np.sin(a) / 2], 1)
        high = low + (0, 1, 0)
        return [f * size for f in (high[::-1], low, *(np.array([low[i - 1], high[i - 1], high[i], low[i]]) for i in range(len(a))))]
    if shape in ("gable", "pyramid"):
        b = BOX[[0, 4, 5, 1]]                    # Once around the foot.
        if shape == "pyramid":
            top = np.array((0, 1, 0))
            return [f * size for f in (b, *(np.array([b[i], top, b[(i + 1) % 4]]) for i in range(4)))]
        ends = np.array([(-.5, 1, 0), (.5, 1, 0)]) if s["ridge"] == "x" else np.array([(0, 1, -.5), (0, 1, .5)])
        if s["ridge"] == "x":
            return [f * size for f in (b, np.array([b[0], ends[0], ends[1], b[1]]), np.array([b[2], ends[1], ends[0], b[3]]), np.array([b[1], ends[1], b[2]]), np.array([b[3], ends[0], b[0]]))]
        return [f * size for f in (b, np.array([b[1], ends[0], ends[1], b[2]]), np.array([b[3], ends[1], ends[0], b[0]]), np.array([b[0], ends[0], b[1]]), np.array([b[2], ends[1], b[3]]))]
    return [BOX[list(f)] * size for f in SIDES]


def spin(q):
    x, y, z, w = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def write(layout, path):
    d = layout.everything()
    groups = {}

    def put(look, corners):
        """A flat side, seen from outside."""
        n = np.cross(corners[1] - corners[0], corners[2] - corners[0])
        long = np.linalg.norm(n)
        if long < 1e-9:
            return
        p, normal, index = groups.setdefault(look, ([], [], []))
        first = len(p)
        p.extend(corners)
        normal.extend([n / long] * len(corners))
        index.extend((first, first + i, first + i + 1) for i in range(1, len(corners) - 1))

    for s in d["solids"] + d["drawn"]:
        if s["look"] == "unseen":
            continue
        turn, at = spin(s["turn"]), np.array(s["at"])
        sides = [f @ turn.T + at for f in faces(s)]
        middle = np.mean([c for f in sides for c in f], 0)
        for f in sides:                          # Whichever way round its corners are, a side faces outwards.
            n = np.cross(f[1] - f[0], f[2] - f[0])
            put(s["look"], f if n @ (f.mean(0) - middle) >= 0 else f[::-1])
    for w in d["waters"]:
        (x0, _, z0), (x1, y, z1) = w["lo"], w["hi"]
        put("water", np.array([(x0, y, z0), (x0, y, z1), (x1, y, z1), (x1, y, z0)], "f8"))
    for g in d["grounds"]:
        looks = {m["letter"]: m["look"] for m in g["materials"]}
        for j, row in enumerate(g["cover"]):
            for i, letter in enumerate(row):
                if letter == " ":
                    continue
                a, b, c, e = (np.array((g["at"][0] + (i + u) * g["cell"], g["at"][1] + g["heights"][j + v][i + u], g["at"][2] + (j + v) * g["cell"])) for u, v in ((0, 0), (1, 0), (0, 1), (1, 1)))
                for t in ([(a, c, e), (a, e, b)] if abs(a[1] - e[1]) <= abs(b[1] - c[1]) else [(a, c, b), (b, c, e)]):
                    put(looks[letter], np.array(t[::-1] if g.get("ceiling") else t))
    out = Glb()
    for look, (p, n, i) in groups.items():
        rgb = [(int(colour(look)[k:k + 2], 16) / 255) ** 2.2 for k in (1, 3, 5)]
        out.node(look, out.mesh(look, [out.part(np.array(p), np.array(n), np.array(i), out.material(look, (*rgb, 1), rough=.85))]))
    out.write(path)


if __name__ == "__main__":
    write(importlib.import_module(sys.argv[1].replace("-", "_") + ".plan").build(), sys.argv[2])
