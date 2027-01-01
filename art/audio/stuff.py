"""What small things sound like when they are touched. The other files build on these."""
import numpy as np

from kit import dsp, modal
from kit.dsp import clock, curve, decay, fade, noise, place, seconds
from kit.sources import foley, take

GLOCK, XYLOPHONE = "Idiophones/Struck Idiophones/Glockenspiel/", "Idiophones/Struck Idiophones/Xylophone/Hard Mallets/"


def unit(x):
    return x / (dsp.peak(x) + 1e-9)


def real(name, speed=1.0, low=0, high=0):
    """A recorded knock, trimmed to its start and at full level."""
    x = foley(name)
    x = dsp.varispeed(x[max(dsp.onset(x, 0.12) - 40, 0):], speed)
    x = dsp.highpass(x, low) if low else x
    x = dsp.lowpass(x, high) if high else x
    return unit(x)


def kenney(kind, i, rng, speed=1.0, **filters):
    return real(f"impact-sounds/{kind}_{i % 5:03d}", speed * rng.uniform(0.95, 1.05), **filters)


def chips(rng, s, rate, low, high, grain=0.0015):
    """Small bits flying off, thick at first and then thinning out."""
    return unit(modal.grit(s, rng, rate, high, low, grain, np.exp(-clock(s) / (s * 0.3))))


def wood(rng, pitch, t60=0.07):
    """A hollow thock: a few dull tones in a box that keeps them for a moment."""
    x = modal.struck(pitch, np.array([1, 1.62, 2.41, 3.9, 5.7, 8.1]), 0.35, rng, t60=t60 * 1.9, damping=0.75, tilt=0.55, hit=0.0013, hit_gain=0.45, bright=5000)
    return unit(dsp.drive(unit(x), 1.5))


def brass(rng, pitch, t60=0.9, hard=0.0004):
    return modal.struck(pitch, modal.PLATE, max(0.35, t60 * 1.2), rng, t60=t60, damping=0.55, tilt=0.45, hit=hard, hit_gain=0.8, bright=14000)


def china(rng, pitch, t60=0.11):
    return modal.struck(pitch, np.array([1, 1.47, 2.09, 2.56, 3.39, 4.72]), 0.30, rng, t60=t60, damping=0.6, tilt=0.35, hit=0.0004, hit_gain=0.7, bright=13000)


def straw(rng, s=0.4):
    return unit(modal.grit(s, rng, 900, 10000, 2600, 0.0012, np.sin(np.pi * np.clip(clock(s) / s, 0, 1)) ** 0.7 * np.exp(-clock(s) / (s * 0.45))))


def puff(rng, s=0.30, bright=2600, dark=500):
    x = dsp.sweep_band(noise(s, rng, -2), curve([(0, dark), (s * 0.15, bright), (s, dark)], s, "exp"), 0.8)
    return unit(x * decay(s, s * 0.95, 0.010))


def bell(name="glock_soft_C6_01.wav", shift=0, longest=0.8):
    x = take("percussion", GLOCK + name)
    x = x[max(int(np.argmax(np.abs(x) > dsp.peak(x) * 0.1)) - 30, 0):]
    return fade(unit(dsp.semitones(x, shift)[:seconds(longest)]), 0, 0.1)


def glitter(rng, s, count=14, climb=1.0):
    """Tiny bright pings running upward."""
    out = []
    for k in range(count):
        at = s * 0.75 * (k / count) ** 0.8 + rng.uniform(0, 0.012)
        f = 2300 * 2 ** (climb * k / count * 1.6 + rng.uniform(-0.12, 0.12))
        out.append((at, modal.ring([f, f * 2.76], [1, 0.3], [0.28, 0.12], 0.3, rng, 0.004), rng.uniform(0.3, 0.8) * (1 - 0.5 * k / count)))
    return unit(place(s + 0.25, *out))


def paper(rng, i, speed=1.0):
    return unit(dsp.varispeed(dsp.highpass(foley(f"rpg-audio/{('bookFlip1', 'bookFlip2', 'bookFlip3')[i % 3]}"), 500), speed))


def leather(rng, i, level=1.0):
    x = dsp.highpass(foley(f"rpg-audio/{('handleSmallLeather', 'handleSmallLeather2', 'cloth1', 'cloth3')[i % 4]}"), 500)
    return unit(x[:seconds(0.22)]) * level
