"""Menu sounds: paper, wood and a small bell. Short, soft, and never in the way."""
from kit import modal
from kit.bank import sound
from kit.dsp import place, seconds
from stuff import bell, paper, unit, wood


def ui(id, title, say, loud=-24, **options):
    return sound(f"interface/{id}", title, group="interface", say=say, bus="interface", loud=loud, stereo=True, priority=8, **options)


@ui("press", "Press a button", "A wooden button that travels and lands.", variants=3)
def _(rng, i):
    return place(0.12, (0, wood(rng, 760, 0.02), 0.35), (0.018, wood(rng, 520 + 25 * i, 0.045), 1), (0.018, unit(modal.knock(0.001, rng, 5000, 700)), 0.20))


@ui("hover", "Point at something", "Barely there.", loud=-36, variants=3)
def _(rng, i):
    return place(0.05, (0, wood(rng, 1150 + 60 * i, 0.018), 1))


@ui("back", "Go back", "The same button, lower.")
def _(rng, i):
    return place(0.14, (0, wood(rng, 560, 0.03), 0.6), (0.026, wood(rng, 390, 0.05), 1))


@ui("open", "A panel opens", "Paper sliding into place.", loud=-27, variants=2)
def _(rng, i):
    return place(0.4, (0, paper(rng, i, 1.15), 1), (0.10, wood(rng, 620, 0.03), 0.22))


@ui("close", "A panel closes", "The paper goes back.", loud=-28, variants=2)
def _(rng, i):
    x = paper(rng, i + 1, 1.35)
    return place(0.35, (0, x[::-1][:seconds(0.22)], 0.7), (0.17, wood(rng, 430, 0.04), 0.4))


@ui("tab", "Change tab", "A quick flick.", loud=-27, variants=2)
def _(rng, i):
    return place(0.16, (0, paper(rng, i, 1.9)[:seconds(0.10)], 0.6), (0.012, wood(rng, 820, 0.03), 0.8))


@ui("on", "Switch on", "Up.")
def _(rng, i):
    return place(0.18, (0, wood(rng, 560, 0.03), 0.8), (0.045, wood(rng, 840, 0.04), 1))


@ui("off", "Switch off", "Down.")
def _(rng, i):
    return place(0.18, (0, wood(rng, 840, 0.03), 0.8), (0.045, wood(rng, 560, 0.04), 1))


@ui("slide", "Move a slider", "One notch.", loud=-34, variants=2)
def _(rng, i):
    return place(0.04, (0, wood(rng, 980 + 40 * i, 0.014), 1))


@ui("message", "A message", "One soft plink.", loud=-26)
def _(rng, i):
    return place(0.5, (0, bell("glock_soft_C6_01.wav", 4, 0.45), 1))
