"""The list of props. Each file in art/props/sets registers its props here."""
import glob
import importlib
import os
import sys

PROPS = {}
# How many pixels its textures have, and how many triangles it may have. docs/architecture/content-pipeline.md says why.
SIZES = {"large": (2048, 12000), "medium": (1024, 8000), "small": (1024, 5000), "tiny": (256, 300)}


def prop(size, slug, name, look, body="box", sound="wood", surface=None, hull=None, **facts):
    """size: how large it is beside a person, one of SIZES. `tiny` is for things that lie about by the dozen.
    look: what it is made of and what makes it recognisable, in one sentence. The review page shows it.
    body: the simple shape that stands for it when something hits it: box, cylinder, capsule, or None.
    sound: the material it sounds like.
    surface: extra gloss for the whole prop: {"coat": 0 to 1} or {"sheen": 0 to 1}.
    hull: width, depth and height of its body, around the middle, when a handle sticks out of it.
    facts: whatever else this game wants to know about it, such as hp=120. They end up in props.json."""
    assert size in SIZES, f"{slug}: {size} is not one of {list(SIZES)}"

    def wrap(build):
        home = os.path.splitext(os.path.basename(build.__code__.co_filename))[0]
        PROPS[slug] = dict(set=home, size=size, slug=slug, name=name, look=look, body=body, sound=sound, surface=surface or {}, hull=hull, facts=facts, build=build)
        return build
    return wrap


def load():
    """All props of all sets."""
    sets = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "sets")
    sys.path[:0] = [sets] if sets not in sys.path else []
    for path in sorted(glob.glob(os.path.join(sets, "*.py"))):
        importlib.import_module(os.path.splitext(os.path.basename(path))[0])
    return PROPS
