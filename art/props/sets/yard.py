"""Props for Lantern Yard. Two examples to copy from: one of metal and glass that glows, one of wood and iron."""
import math

from kit import materials as M
from kit.bits import cooper, handle_arc
from kit.catalog import prop
from kit.shapes import TAU, ball, beam, box, curve, cyl, hoop, lathe, rounded, tube


@prop("small", "hand-lantern", "Hand lantern", "A brass lantern with four panes of glass, a live flame and a wooden grip.", "cylinder", "metal", hull=(.24, .24, .40))
def hand_lantern():
    brass, dark = M.brass(), M.brass(rough=.42, tarnish=1.0)
    lathe(rounded([(0, 0), (.115, 0, .012), (.122, .030, .010), (.098, .046, .010), (.098, .062, .006), (0, .066)], 3), dark, seg=32)
    for i in range(4):      # The posts between the panes.
        a = TAU * (i + .5) / 4
        x, y = math.cos(a) * .088, math.sin(a) * .088
        box(.020, .020, .190, brass, (x, y, .152), (0, 0, math.degrees(a)), bevel=.005)
        ball(.013, brass, (math.cos(a) * .100, math.sin(a) * .100, .056), sub=2)
    lathe([(.070, .060), (.070, .246)], M.glass("#ffeecb", rough=.04), seg=32)
    cyl(.030, .030, dark, (0, 0, .062), bevel=.006, seg=20)
    lathe(curve([(0, 0), (.015, .014), (.019, .032), (.011, .058), (.003, .078), (0, .084)], 4), M.glow("#ffb04a", 4.5), (0, 0, .094), seg=16)
    lathe(rounded([(0, .240), (.108, .240, .006), (.116, .254, .008), (.094, .274, .012), (.050, .312, .012), (.040, .318, .004), (.040, .340, .006), (.052, .346, .006), (.030, .366, .010), (0, .370)], 3), brass, seg=36)
    for i in range(8):      # Holes for the smoke.
        a = TAU * i / 8
        cyl(.006, .012, M.iron(), (math.cos(a) * .036, math.sin(a) * .036, .329), (0, 90, math.degrees(a)), bevel=.001, seg=8)
    for s in (-1, 1):
        ball(.014, dark, (s * .098, 0, .262), sub=2)
    tube([(-.098, 0, .262), (-.132, 0, .34), (-.098, 0, .440), (-.045, 0, .468), (.045, 0, .468), (.098, 0, .440), (.132, 0, .34), (.098, 0, .262)], .0058, brass, smooth=5, seg=8)
    lathe(curve([(0, -.052), (.015, -.048), (.018, 0), (.015, .048), (0, .052)], 3), M.oak("#8a4b2a"), (0, 0, .468), (0, 90, 0), seg=16)


@prop("medium", "rain-barrel", "Rain barrel", "Weathered staves, iron hoops and a wooden lid with a handle.", "cylinder", "wood")
def rain_barrel():
    high, wide = .92, .34
    radius = cooper(wide, high, M.timber("#8d6b49"), M.iron(), 12, lid_mat=M.timber("#a07a52"))
    top = high * .965
    for s in (-1, 1):
        beam((s * .13, -.22, top + .012), (s * .13, .22, top + .012), .060, .026, M.timber("#7a5a3c"), bevel=.006)
    handle_arc((-.11, 0, top + .02), (.11, 0, top + .02), .085, .012, M.iron())
    hoop(radius(high * .5) + .004, .006, M.iron(), (0, 0, high * .5), n=40, seg=8, flat=.7)
