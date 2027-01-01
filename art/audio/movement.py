"""Steps and landings, made for each kind of ground. A new kind needs a name in SURFACES and a recipe in `heel`."""
from kit import modal, dsp
from kit.bank import sound
from kit.dsp import curve, decay, noise, place, tone
from kit.sources import foley
from stuff import brass, china, chips, kenney, leather, real, straw, unit, wood

SURFACES = {"stone": "stone", "wood": "wood", "soft": "a rug or grass", "metal": "metal", "water": "a puddle"}


def heel(rng, surface, i):
    """One boot: the heel lands, then the sole rolls down."""
    roll = rng.uniform(0.055, 0.085)
    if surface == "stone":
        edge = unit(modal.knock(0.0010, rng, 7500, 900))
        sole = unit(dsp.bandpass(noise(0.07, rng), 1600, 6500) * decay(0.07, 0.05, 0.010))
        return place(0.30, (0, kenney("footstep_concrete", i, rng), 0.9), (0, edge, 0.40), (0, china(rng, rng.uniform(700, 900), 0.02), 0.16), (roll, sole, 0.20), (roll, kenney("footstep_concrete", i + 2, rng, 1.2), 0.35), (0.01, chips(rng, 0.10, 90, 2500, 9000), 0.06))
    if surface == "wood":
        return place(0.38, (0, kenney("footstep_wood", i, rng), 0.95), (0, wood(rng, rng.uniform(150, 200), 0.09), 0.45), (0, unit(modal.knock(0.0014, rng, 5000, 500)), 0.28), (roll, kenney("footstep_wood", i + 2, rng, 1.2), 0.38))
    if surface == "soft":
        return place(0.34, (0, kenney("footstep_carpet", i, rng), 1), (roll, kenney("footstep_carpet", i + 1, rng, 1.1), 0.4), (0.004, straw(rng, 0.18), 0.05))
    if surface == "metal":
        return place(0.55, (0, kenney("footstep_concrete", i, rng), 0.7), (0, brass(rng, rng.uniform(300, 420), 0.35, 0.001), 0.45), (roll, brass(rng, rng.uniform(430, 560), 0.22, 0.001), 0.16))
    s = 0.10
    drop = tone(curve([(0, 380), (0.02, 340), (s, 1050 * rng.uniform(0.85, 1.2))], s, "exp")) * decay(s, 0.09, 0.004)
    return place(0.45, (0, real(f"opengameart/splash-{2 if i % 2 else 5}", rng.uniform(1.25, 1.6)), 0.7), (0, kenney("footstep_concrete", i, rng, 0.95), 0.5), (rng.uniform(0.07, 0.13), drop, 0.22), (rng.uniform(0.16, 0.22), drop, 0.10))


for _s, _on in SURFACES.items():
    @sound(f"steps/{_s}", f"A step on {_on}", group="steps", variants=6, bus="steps", loud=-23, near=1.8, far=26, pitch=0.05, priority=4, window=0.08)
    def _(rng, i, s=_s):
        return place(0.6, (0, heel(rng, s, i), 1), (0.03, leather(rng, i), 0.05))

    @sound(f"steps/land-{_s}", f"Someone lands on {_on}", group="steps", variants=3, bus="steps", loud=-18, near=2.2, far=32, pitch=0.04, priority=5)
    def _(rng, i, s=_s):
        weight = tone(curve([(0, 130), (0.12, 55)], 0.16, "exp")) * decay(0.16, 0.14, 0.002)
        return place(0.75, (0, heel(rng, s, i), 1), (0.022, heel(rng, s, i + 3), 0.8), (0, weight, 0.7), (0.03, leather(rng, i), 0.18), (0.10, leather(rng, i + 1), 0.10))


@sound("steps/jump", "Someone jumps", group="steps", variants=3, bus="steps", loud=-26, near=1.6, far=18, pitch=0.05, priority=4)
def _(rng, i):
    push = unit(dsp.bandpass(noise(0.09, rng), 900, 4500) * decay(0.09, 0.07, 0.015))
    return place(0.4, (0, push, 0.35), (0.02, leather(rng, i), 0.8), (0.05, unit(foley(f"rpg-audio/cloth{2 + i % 3}")), 0.5))
