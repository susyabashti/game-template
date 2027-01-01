"""The background of each place. Nobody should notice it, and everybody should miss it when it stops.

Beds are long stereo loops. engine/audio/room.cpp says which bed each kind of room has, so a map only names the kind.
Things that make a noise of their own have a loop at the spot where they stand.
"""
import numpy as np

from kit import dsp, modal
from kit.bank import sound
from kit.dsp import SR, noise, seconds
from stuff import unit

LONG = 24.0


def seamless(x, overlap=2.0):
    """Folds the end over the beginning, so the loop has no seam."""
    n = seconds(overlap)
    up = np.sin(np.linspace(0, np.pi / 2, n))
    up = up if x.ndim == 1 else up[:, None]
    out = x[:-n].copy()
    out[:n] = x[:n] * up + x[-n:] * up[::-1]
    return out


def at(level, x):
    """A layer at a set loudness, so a mix reads as a list of levels in dB."""
    return x / (np.sqrt(np.mean(x ** 2)) + 1e-12) * dsp.db(level)


def slow(rng, s, period, lo=0.0, hi=1.0):
    """A value that wanders between lo and hi."""
    n = int(s / period) + 3
    x = np.interp(np.arange(seconds(s)) / SR, np.arange(n) * period, rng.random(n))
    x = dsp.lowpass(x - x.mean(), 1.5 / period, 1) + x.mean()
    return lo + (hi - lo) * np.clip(x, 0, 1)


def breeze(rng, s, low, high, gusts=6.0):
    """Moving air, a little different in each ear."""
    out = []
    base = slow(rng, s, gusts)
    for _ in range(2):
        swell = 0.35 + 0.65 * (0.7 * base + 0.3 * slow(rng, s, gusts * 0.4)) ** 1.5
        f = np.exp(np.log(low) + (np.log(high) - np.log(low)) * swell)
        out.append(dsp.sweep_band(noise(s, rng, -2), f, 0.9) * swell)
    return np.stack(out, 1)


def leaves(rng, s, density=1.0):
    out = []
    for _ in range(2):
        gust = slow(rng, s, 5.0) ** 2
        out.append(dsp.bandpass(noise(s, rng), 2800, 9000) * gust * (0.6 + 0.4 * slow(rng, s, 0.15)) * density)
    return np.stack(out, 1)


def hum(rng, s, low, high):
    """The sound of a room with nothing in it."""
    return np.stack([dsp.bandpass(noise(s, rng, -4), low, high) for _ in range(2)], 1)


def bed(id, title, say, loud=-38):
    return sound(f"places/{id}", title, group="beds", say=say, bus="places", loud=loud, loop=True, stereo=True, priority=3)


@bed("yard", "The yard", "Warm air, and leaves in the trees past the walls.")
def _(rng, i):
    s = LONG + 2
    return seamless(at(-30, breeze(rng, s, 220, 700)) + at(-36, leaves(rng, s)))


@bed("room", "A small room", "A warm, boxy room. Outside is a murmur behind the door.", loud=-41)
def _(rng, i):
    s = LONG + 2
    outside = dsp.lowpass(breeze(rng, s, 200, 500), 600)
    return seamless(at(-32, hum(rng, s, 80, 320)) + at(-34, outside))


@sound("places/flame", "A lantern", group="places", say="A tiny flutter of flame, close up.", bus="places", loud=-38, near=0.8, far=6, loop=True, priority=2)
def _(rng, i):
    s = 8.0
    return seamless(dsp.bandpass(noise(s, rng, -3), 90, 700) * slow(rng, s, 0.09, 0.1, 1) ** 2 + modal.grit(s, rng, 5, 7000, 1500, 0.001) * 0.4, 1.0)


@sound("places/gust", "A gust of wind", group="places", say="It comes over the wall and is gone.", variants=3, bus="places", loud=-27, stereo=True, priority=3)
def _(rng, i):
    s = 2.4 + 0.3 * i
    swell = np.sin(np.pi * (np.arange(seconds(s)) + 0.5) / seconds(s)) ** 1.6
    return np.stack([unit(dsp.sweep_band(noise(s, rng, -2), 240 * 2 ** (1.9 * swell), 0.9) * swell) + 0.25 * unit(dsp.bandpass(noise(s, rng), 2600, 8000) * swell ** 3) for _ in range(2)], 1)
