"""Lantern Yard, the map of the sample game: a walled yard with a gallery round two sides, and ten lamps to light.

The plan, seen from above (north is up, one letter is a metre):

    GGGGGGGGGGGG GGGGGG     G the gallery upstairs, with the store room under its east end
    GGGGGGGGGGGGRRRRRRR
    GG                      S the stair up to it
    S        W              W the well
    S                 TTT   T the raised terrace under the vines
    S                 TTT
        gate          TTT
"""
from layout import Layout, Opening

UP = 3.0                     # The gallery's floor.
EAST, WEST, NORTH, SOUTH = 9.0, -9.0, -7.0, 7.0
LAMPS = [                    # Where each flame is.
    (-4.6, UP + 1.95, NORTH + .36), (4.4, UP + 1.95, NORTH + .36), (-4.5, 2.2, -5.7), (.4, 2.2, -5.7), (6.3, 2.15, -5.9),
    (WEST + .36, 2.05, 5.0), (.6, 1.95, .6), (-1.75, 2.05, SOUTH - .36), (1.75, 2.05, SOUTH - .36), (EAST - .36, 2.55, 3.4)]
VIEWS = {  # For pictures: the eye, what it looks at, and how wide the lens is in millimetres.
    "yard": ((5.2, 1.62, 6.2), (-3.2, 1.9, -4.5), 19), "gate": ((-1.5, 1.62, -3.6), (1.6, 1.6, 6.0), 20), "stair": ((-3.2, 1.62, 5.6), (-8.4, 2.2, -2.0), 20),
    "gallery": ((-8.0, UP + 1.62, -2.4), (4.0, UP + .2, -5.0), 20), "store": ((3.5, 1.62, -6.5), (8.4, 1.0, -5.2), 17), "terrace": ((1.6, 1.62, -1.6), (7.6, 1.9, 4.4), 22), "above": ((14, 15, 17), (0, 0, 0), 30)}


def build():
    m = Layout("lantern-yard", "Lantern Yard", (-10.5, -1, -8.5), (10.5, 9.5, 8.5), 215)
    ground(m)
    gallery(m)
    walls(m)
    terrace(m)
    things(m)
    beyond(m)
    for at in LAMPS:
        m.spot("lamp", at)
    for x, z in ((-1.2, 4.6), (1.2, 4.6), (-3.4, 3.6), (3.4, 3.2)):
        m.spawn((x, 0, z))
    m.zone("Store room", "room", (3, 0, NORTH), (EAST, UP, -4.75))
    m.sound("places/gust", (0, 7, 0))
    m.reflection = dict(at=[0, 2.2, 0], lo=[WEST, 0, NORTH], hi=[EAST, 5, SOUTH])
    return m


def ground(m):
    m.area = "Yard"
    m.slab((-10, -8, 10, 8), -.4, 0, look="paving")


def gallery(m):
    m.area = "Gallery"
    m.slab((WEST, NORTH, EAST, -4.6), UP - .2, UP, look="wood")
    m.slab((WEST, -4.6, -6.9, -1.0), UP - .2, UP, look="wood")
    m.stairs((-7.95, 0, 3.2), "-z", 1.9, UP, look="stone", under=0)
    for x in (-6.9, -3.6, -.3):
        m.box((x - .1, 0, -4.8), (x + .1, UP - .2, -4.6), "wood", part="post")
    m.box((-7.1, 0, -1.25), (-6.9, UP - .2, -1.05), "wood", part="post")
    rails = [((-6.95, UP, -4.65), (EAST, UP, -4.65)), ((-6.95, UP, -4.65), (-6.95, UP, -1.0)), ((-7.04, .2, 2.9), (-7.04, UP, -1.0))]
    for a, b in rails:
        m.rail(a, b)
    m.area = "Store room"
    m.wall_x(3, EAST, -4.9, -4.6, 0, UP - .2, [Opening(4.3, 1.1, 0, 2.2), Opening(7.2, 1.1, .95, 2.05, "window")], "plaster:cream")
    m.wall_z(NORTH, -4.9, 3, 3.25, 0, UP - .2, look="plaster:cream")


def walls(m):
    m.area = "North house"
    m.wall_x(-9.4, 9.4, -7.5, NORTH, 0, 6.2, look="plaster:ochre")
    m.area = "West house"
    m.wall_z(NORTH, 3.9, -9.5, WEST, 0, 5.6, look="plaster:rose")
    m.area = "Yard"
    m.wall_z(3.9, SOUTH, -9.45, WEST, 0, 3.4, look="stone")
    m.wall_z(NORTH, SOUTH, EAST, 9.45, 0, 3.4, look="stone")
    m.wall_x(-9.45, 9.45, SOUTH, 7.45, 0, 3.4, look="stone")
    for rect in ((-9.5, 7.0, 9.5, 7.45), (9.0, -7.4, 9.45, 7.4), (-9.45, 3.9, -9.0, 7.4)):
        m.edge_wall(rect, 3.4, 8.0)                  # Nobody climbs out.


def terrace(m):
    m.area = "Terrace"
    m.slab((5.6, 1.6, EAST, SOUTH), 0, .6, look="stone")
    m.stairs((5.0, 0, 3.2), "+x", 1.6, .6, look="stone", under=0)
    for x, z in ((5.8, 1.8), (5.8, 6.8)):
        m.box((x - .08, .6, z - .08), (x + .08, 2.9, z + .08), "wood", part="post")
    m.add("box", (3.5, .4, 5.3), (7.3, 2.9, 4.3), "leaf", "fabric", solid=False, part="vines")
    m.box((6.6, .6, 4.9), (8.2, 1.04, 5.4), "wood", part="bench")
    m.box((8.3, .6, 2.0), (8.9, 1.15, 2.6), "clay", part="pot")


def things(m):
    m.area = "Yard"
    m.cylinder((.6, 0, .6), 1.7, .8, "stone", part="well")
    for x in (-.35, 1.55):
        m.box((x - .07, .8, .53), (x + .07, 2.5, .67), "wood", part="post")
    m.add("box", (2.5, .5, 1.5), (.6, 2.45, .6), "tile", "ceramic", solid=False, part="well roof")
    m.box((-8.9, 0, 5.9), (-7.4, .9, 6.9), "wood", part="logs")
    for i, (x, z, s) in enumerate(((3.3, 6.3, .75), (4.15, 6.45, .6), (3.45, 6.35, .55))):
        y = .75 if i == 2 else 0
        m.box((x - s / 2, y, z - s / 2), (x + s / 2, y + s, z + s / 2), "wood", part="crate")
    for x in (7.2, 8.3):
        m.cylinder((x, 0, -6.4), .78, 1.0, "wood", part="barrel")
    m.box((3.35, 0, -6.95), (5.6, .9, -6.35), "wood", part="counter")
    for at, s in (((-2.5, 0, 6.5), .62), ((-6.2, 0, -6.5), .62), ((2.35, 0, -4.1), .56), ((8.5, 0, .9), .62)):
        m.box((at[0] - s / 2, 0, at[2] - s / 2), (at[0] + s / 2, s * .8, at[2] + s / 2), "clay", part="pot")
    m.box((-3.0, 0, 1.0), (-1.8, .006, 2.2), "water", see_through=True, part="puddle")


def beyond(m):
    """Roofs and hills that are only seen."""
    m.area = "Beyond"
    m.gable((-10.0, -11.5, 10.0, -6.7), 6.2, 1.9, "x")
    m.gable((-13.4, -7.6, -8.7, 4.2), 5.6, 1.6, "z")
