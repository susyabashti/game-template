"""What the finished maps are made of: sheets with a picture, and plain colours.

A material in a map is written as "sheet" or "sheet:tint". Add a new sheet in sheets.py, its name here, and its size in
mesh.py. Add a new tint of a sheet here. Keep each game to one list, so that its maps belong together.
"""
import numpy as np

SHEETS = ("cobbles", "flags", "masonry", "brick", "planks", "boards", "paving", "plaster", "details", "toys", "metal", "fabric", "stone", "clay", "cloth", "foliage", "siding", "pier", "sand", "wharf", "net")
CUTOUTS = dict(foliage=.45, net=.3)               # Sheets with holes, and how solid a dot must be to be drawn.


def linear(c):
    v = np.array([int(c[i:i + 2], 16) for i in (1, 3, 5)]) / 255
    return np.where(v <= .04045, v / 12.92, ((v + .055) / 1.055) ** 2.4)


PLASTER = linear("#efe3cc")                       # About how light that sheet is.
WALLS = dict(cream="#ead9b8", rose="#dfae96", ochre="#dfae74", apricot="#e8c294", tan="#dcc49c", sage="#b9c0a0", blue="#a9bcc0", white="#efeade", dusty="#a89f8f")
TINTS = {"cobbles": (1.10, 1.03, .95), "cobbles:dark": (.80, .76, .74), "planks:dark": (.62, .52, .46), "planks:warm": (.95, .84, .74), "boards:warm": (1.05, .92, .80),
         "paving:warm": (1.04, .98, .90), "pier:warm": (1.10, 1.0, .88), "sand:wet": (.42, .45, .46), **{"plaster:" + k: linear(c) / PLASTER for k, c in WALLS.items()}}
SHINY = {"sand:wet": .09}                         # How rough these are, as a part of what their sheet says.
# How much of a metal these are. Pure metal shows only what it mirrors, and indoors the game's one picture for that is too
# dark, so large surfaces of it need less.
METAL = {}
PLAIN = {  # Colour, roughness, metal, and light given off.
    "glow": ("#ffcf86", .5, 0, ("#ffae4a", 5.0)), "pane": ("#2f4a63", .10, 0, None), "ember": ("#5a1e0c", .9, 0, ("#ff5a14", 3.0)), "flame": ("#ffb04a", .8, 0, ("#ff9430", 7.0)),
    "lamp glass": ("#cdb98f", .22, 0, None), "soot": ("#2b2522", .95, 0, None), "soil": ("#5b3f2c", .95, 0, None), "linen": ("#eee4cf", .9, 0, None), "crust": ("#c98a45", .75, 0, None),
    "cutwood": ("#d2a873", .85, 0, None), "leafcore": ("#38502a", .9, 0, None), "dial": ("#efe2c4", .35, 0, None), "water": ("#3f8a8e", .04, 0, None),
    "far:land": ("#8d8a5e", .95, 0, None), "far:roof": ("#bd7a58", .9, 0, None), "far:hill": ("#8f9a80", 1, 0, None), "far:haze": ("#a3adad", 1, 0, None)}
