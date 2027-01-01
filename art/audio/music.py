"""The music of Lantern Yard: one small tune in D, played by pizzicato strings, a marimba and a clarinet.

Loops are whole bars long and meet themselves without a seam. `hurry` is laid over `yard` for the last seconds, so both run
at 96 beats a minute. Write the tune first: everything else a game plays should come from it.
"""
from kit.band import Piece, later, notes, repeat, softer
from kit.bank import sound
from players import drum, who

TUNE = "D4 . F#4 A4 . B4 A4 . | F#4 . E4 D4 . . A3 . | B3 . D4 F#4 . G4 F#4 . | E4 . . A4 . . . ."
REPLY = "D5 . B4 A4 . F#4 A4 . | B4 . A4 F#4 . . D4 . | G4 . F#4 E4 . D4 B3 . | D4 . . . . . . ."
CHORDS = "D2 A2 D3 A2 F#3 A2 D3 A2 | B1 F#2 B2 F#2 D3 F#2 B2 F#2 | G1 D2 G2 D2 B2 D2 G2 D2 | A1 E2 A2 E2 C#3 E2 A2 E2"
BASS = "D2 . . . A1 . . . | B1 . . . F#1 . . . | G1 . . . D2 . . . | A1 . . . A1 . C#2 ."


def music(id, title, say, loud=-20):
    return sound(f"music/{id}", title, group="music", say=say, bus="music", loud=loud, loop=True, stereo=True, priority=10)


@music("menu", "The menu", "The tune, slowly, with room around it.")
def _(rng, i):
    p = Piece(76, 32, rng)
    p.part(who("marimba"), repeat(notes(CHORDS, 0.5, 0.36, 0.9, 12), 16, 2), -10, -0.3, 0.35)
    p.part(who("bass"), repeat(notes(BASS, 0.5, 0.5, 0.9), 16, 2), -12, 0.35, 0.25)
    p.part(who("clarinet"), notes(TUNE, 0.5, 0.5, 0.95), -10, 0.05, 0.45)
    p.part(who("harp"), later(notes(REPLY, 0.5, 0.5, 1.6), 16), -9, 0.25, 0.45)
    p.part(who("glockenspiel"), later(notes("D6 . . . . . . . | . . . . A5 . . . | B5 . . . . . . . | . . . . A5 . . .", 0.5, 0.3), 16), -20, 0.4, 0.55)
    return p.mix(loop=True, size=1.7)


@music("yard", "A round", "Light feet: pizzicato, a clock and a shaker. Quiet, so that everything in the yard can be heard.", loud=-24)
def _(rng, i):
    p = Piece(96, 64, rng)
    p.part(who("viola"), repeat(notes(CHORDS, 0.5, 0.45, 0.6, 12), 16, 4), -11, -0.25, 0.3)
    p.part(who("bass"), repeat(notes(BASS, 0.5, 0.6, 0.8), 16, 4), -11, 0.35, 0.22)
    p.part(who("marimba"), later(notes(TUNE, 0.5, 0.5, 0.9), 16) + later(notes(REPLY, 0.5, 0.5, 0.9), 32), -10, -0.1, 0.3)
    p.part(who("flute"), later(softer(notes(REPLY, 0.5, 0.5, 0.5), 0.9), 48), -14, 0.15, 0.4)
    p.part(who("woodblock"), repeat(drum("x...o...x...o...", 0.25, 0.3, -4), 4, 16), -21, 0.25, 0.35)
    p.part(who("shaker-up"), repeat(drum("..o...o...o...oo", 0.25, 0.35), 4, 16)[16:], -23, -0.45, 0.2)
    return p.mix(loop=True, size=1.1)


@music("hurry", "The last seconds", "Strings and drums over the round's music: it is getting dark.", loud=-20)
def _(rng, i):
    p = Piece(96, 16, rng)
    p.part(who("cello-bow"), notes("D3! . D3 D3 . D3 D3 . | B2! . B2 B2 . B2 B2 . | G2! . G2 G2 . G2 B2 . | A2! . A2 A2 A2 . C#3 C#3", 0.5, 0.6, 0.6), -8, 0.3, 0.2)
    p.part(who("violin-bow"), notes("F#4 F#4 . A4 . F#4 . . | F#4 F#4 . D4 . F#4 . . | G4 G4 . B4 . G4 . . | E4 E4 . A4 . C#5! . .", 0.5, 0.6, 0.6), -11, -0.35, 0.25)
    p.part(who("frame"), repeat(drum("x..x..x.x..x..x.", 0.25, 0.55), 4, 4), -11, 0, 0.25)
    p.part(who("tambourine"), repeat(drum("....x.......x...", 0.25, 0.45), 4, 4), -20, -0.3, 0.25)
    return p.mix(loop=True, size=0.9)
