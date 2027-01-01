"""The sounds that only Lantern Yard has: its lamps, and how a round ends."""
import numpy as np

from kit import dsp, modal
from kit.bank import sound
from kit.band import Piece, notes
from kit.dsp import curve, decay, noise, place
from players import drum, who
from stuff import bell, brass, glitter, puff, unit


@sound("lamps/lit", "A lamp is lit", say="A match flares, the wick takes, and the glass hums.", variants=3, bus="actions", loud=-19, near=2, far=30, pitch=0.03)
def _(rng, i):
    flare = unit(dsp.sweep_band(noise(0.42, rng), curve([(0, 5200), (0.06, 3800), (0.42, 700)], 0.42, "exp"), 0.8) * decay(0.42, 0.34, 0.012))
    return place(1.5, (0, unit(modal.grit(0.09, rng, 900, 9000, 2500, 0.001)), 0.45), (0.05, flare, 0.9), (0.16, bell("glock_soft_G6_01.wav", (-5, -3, 0)[i], 1.1), 0.55), (0.20, glitter(rng, 0.4, 8), 0.14), (0.16, brass(rng, 620, 0.7, 0.002), 0.08))


@sound("lamps/out", "The wind blows a lamp out", say="A puff and a sizzle.", variants=2, bus="actions", loud=-20, near=3, far=45, pitch=0.04)
def _(rng, i):
    hiss = unit(modal.grit(0.5, rng, 500, 9000, 3500, 0.001, np.exp(-np.arange(dsp.seconds(0.5)) / dsp.SR / 0.16)))
    return place(0.9, (0, puff(rng, 0.34, 1900, 280), 1), (0.06, hiss, 0.22), (0.02, bell("glock_soft_C6_01.wav", -9, 0.5), 0.25))


def end(rng, tune, low, bells, tail=2.2):
    p = Piece(96, 6, rng, tail)
    p.part(who("marimba"), notes(tune, 0.5, 0.75, 0.9), -7, -0.2, 0.35)
    p.part(who("clarinet"), notes(tune, 0.5, 0.6, 0.8), -12, 0.1, 0.4)
    p.part(who("bass"), notes(low, 0.5, 0.75, 0.9), -9, 0.3, 0.25)
    p.part(who("glockenspiel"), notes(bells, 0.5, 0.45), -17, 0.35, 0.5)
    return p


@sound("moments/won", "Every lamp burns", say="The yard's tune, home at last.", bus="music", loud=-17, stereo=True, priority=9)
def _(rng, i):
    p = end(rng, "D4 F#4 A4 B4 A4 D5! . . F#5+D5! . . .", "D2 . A1 . G1 A1 . . D2! . . .", ". . . . . . . D6 F#6 A6 D7 .")
    p.part(who("triangle"), drum("X", 1, 0.5), -20, 0.4, 0.5)
    return p.mix(size=1.3)


@sound("moments/lost", "Night falls", say="The same tune gives up half way.", bus="music", loud=-19, stereo=True, priority=9)
def _(rng, i):
    return end(rng, "D4 F4 A4 . G4 F4 . E4 D4 . . .", "D2 . . . A#1 . . A1 D2 . . .", ". . . . . . . . A5 . . .").mix(size=1.6)
