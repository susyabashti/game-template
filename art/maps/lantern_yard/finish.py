"""The finished Lantern Yard. Everything general is in art/maps/finish; this file says what this one place is made of."""
import math

import numpy as np

import parts as P
from builder import FACE, Finish, boxed_in

UP = 3.0
STOREYS = (-.36, UP + .04)
OUT_OF_REACH = 5.4
HALF = ("toys", "cloth", "planks", "stone")
ROOMS = [(3.25, -7.0, 9.0, -4.9, 0, UP - .2, "flags")]             # x0, z0, x1, z1, floor, ceiling, what the floor is made of.
# Parts that have a shape of their own below, instead of the flat sides of their solid.
CUSTOM = {"post", "rail", "well", "logs", "crate", "barrel", "counter", "pot", "bench", "puddle", "vines", "well roof"}
VINES, PINK = ("vine-0", "vine-1"), ("bougainvillea-0", "bougainvillea-1", "vine-1")


def look(s, axis, sign, p):
    """What a piece of a wall or floor is covered with."""
    part, kind = s.get("part"), s["look"].split(":")[0]
    if part in CUSTOM or kind == "unseen":
        return None
    if part == "step":
        return ("masonry" if boxed_in(s, axis, sign) else None) if axis != 1 else None
    if axis == 1 and sign > 0:
        if s["at"][1] < -.1:
            return "flags" if ROOMS[0][0] < p[0] < ROOMS[0][2] and ROOMS[0][1] < p[2] < ROOMS[0][3] else "cobbles"
        return {"wood": "planks", "stone": "flags"}.get(kind, s["look"])
    return {"wood": "planks", "stone": "masonry", "paving": "masonry"}.get(kind, s["look"])


def build(layout):
    f = Finish(layout, ROOMS, {})
    f.surfaces(look, covers=lambda s: s.get("part") not in CUSTOM)
    f.along_walls(lambda p: f.room_at(p) is None and p[1] < 2.5)
    f.copings(lambda s: s["look"] == "stone" and s["size"][1] > 3)
    f.steps()
    f.rails()
    f.openings(lambda o, sign, outside: dict(wall="plaster:cream", paint="teal", leaf=1 if o["kind"] == "door" else None, rise=.26))
    f.beams((3.25, -7.0, 9.0, -4.9), UP - .2, "z", 1.1)
    f.beams((-9.0, -7.0, 3.0, -4.6), UP - .2, "z", 1.1)
    f.beams((-9.0, -4.6, -6.9, -1.0), UP - .2, "x", 1.1)
    for d in layout.drawn:
        if d["shape"] == "gable":
            f.gable(d, "plaster:ochre" if d["ridge"] == "x" else "plaster:rose")
    lamps(f)
    things(f)
    fronts(f)
    green(f)
    f.puddles("puddle")
    k = f.maker("hills")                                             # Far beyond the walls.
    for seed, (x, z, wide, deep, high, mat) in enumerate(((-90, 130, 120, 60, 40, "far:hill"), (110, 120, 130, 70, 46, "far:hill"), (160, -20, 70, 130, 44, "far:haze"), (0, 220, 260, 60, 52, "far:haze"))):
        P.hill(k, (x, -12, z), wide, deep, high, mat, seed)
    k.quad((-300, -.5, 300), (300, -.5, 300), (300, -.5, -300), (-300, -.5, -300), "far:land")
    return f


def lamps(f):
    """A lantern round every flame. Its glass is dark: the game adds the flame once somebody has lit it."""
    for i, s in enumerate(f.layout.spots):
        x, y, z = s["at"]
        k = f.maker(f"lamp{i}")
        wall = {-6.64: "+z", 6.64: "-z"}.get(round(z, 2)) or {-8.64: "+x", 8.64: "-x"}.get(round(x, 2))
        if wall:
            out = dict(zip("xz", ((.36, 0), (0, .36))))[wall[1]]
            sign = 1 if wall[0] == "+" else -1
            with k.placed((x - sign * out[0], y, z - sign * out[1]), FACE[wall]):
                P.lantern(k, .36, glass="lamp glass")
        else:
            with k.placed((x, y, z)):
                P.hanging_lantern(k, (UP - .2 if z < -4 else 2.56) - y, glass="lamp glass")


def things(f):
    for i, s in enumerate(f.solids):
        part, (w, h, d), at = s.get("part"), s["size"], s["at"]
        k = f.maker(f"{part}{i}")
        with k.placed(at):
            if part == "post":
                P.post(k, w, h, False, f.braces(s) if h > 2 else ())
            elif part == "well":
                well(k, w / 2, h)
            elif part == "logs":
                P.logs(k, w, h, d)
            elif part == "crate":
                crate(k, w)
            elif part == "barrel":
                barrel(k, w / 2, h)
            elif part == "counter":
                P.counter(k, w, h, d)
            elif part == "bench":
                P.slab_top(k, w, d, h, .06)
                for x in (-w / 2 + .15, w / 2 - .15):
                    k.block((.09, h - .06, d - .06), (x, (h - .06) / 2, 0), "timber", .012, skip="-y+y", grain="y")
                k.block((w - .3, .10, .05), (0, h * .45, 0), "timber", .01, grain="x")
            elif part == "pot":
                P.pot(k, w / .64, "geranium-red" if i % 2 else "herb")


def well(k, r, h):
    """A round wall of cut stone with a cap, and dark water deep inside."""
    n = 14
    for row in range(3):
        g = (h - .14) / 3
        for i in range(n):
            with k.placed(yaw=360 * (i + row % 2 * .5) / n):
                k.block((2 * math.pi * r / n * .985, g * .97, .24), (0, g * (row + .5), r - .13), "mossy" if row == 0 else "stone", .025, wonk=.02, grain="x")
    for i in range(n):
        with k.placed(yaw=360 * i / n):
            k.block((2 * math.pi * r / n * 1.0, .14, .34), (0, h - .07, r - .15), "stone", .035, wonk=.015, grain="x")
    k.lathe([(0, h - .45), (r - .24, h - .45)], "water", sides=24)
    for s in (-1, 1):                                                # Its own small roof, on a bar that the lamp hangs from.
        with k.placed((0, 2.45 + .42, s * .02), 0 if s > 0 else 180):
            with k.placed((0, -.42, .70), turn=P.rot_y(180) @ P.rot_x(-math.degrees(math.atan2(.42, .70)))):
                P.tiles(k, 2.4, math.hypot(.42, .70))
    P.ridge(k, (-1.2, 2.45 + .47, 0), (1.2, 2.45 + .47, 0))
    k.beam((-1.05, 2.60, 0), (1.05, 2.60, 0), .10, .12, "timber", .015)
    for x in (-1, 1):
        k.beam((x, 2.47, -.62), (x, 2.47, .62), .07, .09, "timber", .012)


def crate(k, w):
    for yaw in (0, 90, 180, 270):
        with k.placed((0, 0, 0), yaw):
            with k.placed((0, 0, w / 2 - .02)):
                P.boards(k, w - .05, w - .04, 4, "honey", upright=False)
                for s in (-1, 1):
                    k.block((.07, w, .025), (s * (w / 2 - .045), w / 2, .008), "timber", .006, skip="-z-y", grain="y")
    P.slab_top(k, w - .06, w - .06, w, .03, .02, "honey", 4)


def barrel(k, r, h):
    bulge = lambda t: r * (1 - .14 * (2 * t - 1) ** 2)
    t = np.linspace(0, 1, 8)
    k.lathe(np.stack([bulge(t), t * h], 1), "oak", sides=22)
    for u in (.06, .28, .72, .94):
        k.lathe([(bulge(u - .025) + .008, u * h - .03), (bulge(u + .025) + .008, u * h + .03)], "iron", sides=22)
    k.lathe([(bulge(1), h), (bulge(1) - .035, h), (bulge(1) - .035, h - .04), (0, h - .04)], "timber", sides=22)


def fronts(f):
    """What hangs on the walls: windows, doors, the gate, an awning and washing."""
    n = 0

    def on(at, face):
        nonlocal n
        n += 1
        k = f.maker(f"front{n}")
        return k, k.placed(at, FACE[face])
    for x, flowers in ((-7.2, None), (-2.0, ("geranium-red",)), (1.6, None), (7.0, ("geranium-pink", "daisy"))):
        k, place = on((x, UP + .95, -7.0), "+z")
        with place:
            P.closed_window(k, .9, 1.25, "teal", flowers=flowers)
    k, place = on((-4.6 - 1.6, UP, -7.0), "+z")
    with place:
        P.closed_door(k, 1.0, 2.15, "olive")
    k, place = on((-1.9, 0, -7.0), "+z")
    with place:
        P.closed_door(k, 1.1, 2.2, "red")
    k, place = on((-9.0, UP + .95, -3.0), "+x")
    with place:
        P.closed_window(k, .9, 1.25, "blue")
    k, place = on((0, 0, 7.0), "-z")                                 # The gate: two leaves under an arch.
    with place:
        P.closed_door(k, 2.1, 2.7, "teal")
        k.block((.05, 2.2, .03), (0, 1.1, .075), "iron", .006, skip="-z-y")
    k, place = on((7.2, 2.62, -4.6), "+z")
    with place:
        P.awning(k, 2.0, .75, .32, "red")
    for i, (at, face) in enumerate((((-7.0, 1.4, 7.0), "-z"), ((-9.0, 4.3, 1.6), "+x"), ((-3.6, UP + .6, -7.0), "+z"), ((5.4, 1.5, -4.6), "+z"))):
        k, place = on(at, face)
        with place:
            P.bare_bricks(k, ((3, 4, 5, 4, 2), (2, 4, 3))[i % 2])
    P.washing(f.maker("washing"), (-8.95, 5.0, 2.9), (8.95, 3.25, -1.4), .22, 7)


def green(f):
    vines = next(d for d in f.layout.drawn if d.get("part") == "vines")
    with (k := f.maker("vines")).placed(vines["at"]):
        P.vine_roof(k, vines["size"][0], vines["size"][2], VINES)
    for i, (path, thick, kinds, dense, spread, back) in enumerate((
            ([(8.94, .6, 6.5), (8.92, 1.4, 6.4), (8.94, 2.3, 6.5), (8.94, 3.0, 5.9)], .045, VINES, 60, .5, (-1, 0, 0)),
            ([(3.6, 0, 6.94), (3.9, .9, 6.94), (3.7, 1.9, 6.94), (4.5, 2.8, 6.94), (6.0, 3.1, 6.94)], .05, PINK, 60, .55, (0, 0, -1)),
            ([(-8.94, 0, 4.2), (-8.94, 1.3, 4.3), (-8.94, 2.6, 4.1), (-8.94, 3.6, 3.2), (-8.94, 3.9, 1.9)], .045, ("ivy", "vine-0"), 55, .55, (1, 0, 0)))):
        P.climber(f.maker(f"climber{i}"), P.smooth(path), thick, kinds, dense, spread, back=back)
    for i, (x, z, h, r) in enumerate(((12.4, 3.4, 7.6, .9), (13.4, .8, 6.4, .8), (12.8, -4.6, 7.0, .85), (-6.8, 10.8, 7.4, .9), (4.6, 11.4, 6.6, .8), (-12.2, 7.4, 6.8, .8))):
        with (k := f.maker(f"cypress{i}")).placed((x, -.5, z), 40 * i):
            P.cypress(k, h, r)
    k = f.maker("grass")                                             # Along the feet of the walls.
    for axis, sign, at, a, b, foot, top, _ in f.surface.runs(lambda c: c[7].split(":")[0] in ("plaster", "masonry")):
        middle = np.zeros(3)
        middle[axis], middle[2 - axis], middle[1] = at + sign * .2, (a + b) / 2, foot + .4
        if top - foot < .4 or b - a < .6 or foot > .1 or f.room_at(middle) or not f._on_floor(axis, sign, at, (a + b) / 2, foot) or np.abs(middle[[0, 2]]).max() > 9:
            continue
        for u in np.arange(a + .2, b - .2, .8):
            if k.r.random() < .6:
                p = np.zeros(3)
                p[axis], p[2 - axis], p[1] = at + sign * .10, u + k.r.uniform(-.3, .3), foot
                P.grass(k, p, k.r.integers(3, 6), .09, .24)
