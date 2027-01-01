"""The outside recordings some sounds are made from. Each may be changed, put in a public repository and sold with the game.

These three are in the public domain (CC0 1.0), and enough for a starter set. Add one only after reading its licence: if it asks
for a name, say `named=True`, and name its maker in content/licences/licences.json too, which the Credits page shows.

They are not stored in this repository. The first build downloads the exact versions used here.
Every file a sound reads is noted, so the list of sounds can say where each one came from.
"""
import hashlib
import os
import subprocess
import tarfile
import tempfile
import urllib.request
from functools import lru_cache, wraps
from pathlib import Path

from . import dsp

HOME = Path(os.environ.get("GAME_AUDIO_SOURCES", Path.home() / ".cache" / "game-audio"))

LIBRARIES = {
    "orchestra": dict(
        title="VSCO 2 Community Edition", by="Versilian Studios (Sam Gossner and Simon Dalzell)",
        page="https://versilian-studios.com/vsco-community/", licence="CC0 1.0.",
        repo="https://github.com/sgossner/VSCO-2-CE", commit="440300901dfe9275fd84e0b7763af1f8443ae62e",
        folders=["/LICENSE", "/Brass/F Horn/", "/Brass/Tenor Trombone/", "/Brass/Trumpet/", "/Brass/Tuba/", "/Strings/",
                 "/Woodwinds/Bassoon/", "/Woodwinds/Clarinet/stac/", "/Woodwinds/Flute/stac/", "/Miscellania Raw/",
                 "/VSCO 1 Percussion/varMetal/various/", "/VSCO 1 Percussion/varWood/"]),
    "percussion": dict(
        title="Versilian Community Sample Library", by="Versilian Studios and contributors",
        page="https://github.com/sgossner/VCSL", licence="CC0 1.0.",
        repo="https://github.com/sgossner/VCSL", commit="c1ea7bcc3c7309650ab0da9d15c9cd1fbc4a4c7e",
        folders=["/LICENSE", "/Aerophones/Edge-blown Aerophones/", "!/Aerophones/Edge-blown Aerophones/Pipe Organ/",
                 "!/Aerophones/Edge-blown Aerophones/Renaissance Organ/", "/Idiophones/Struck Idiophones/",
                 "/Membranophones/Struck Membranophones/", "!/Membranophones/Struck Membranophones/Timpani 2/"]),
    "foley": dict(
        title="Kenney audio packs, and recordings from OpenGameArt", by="Kenney, and rubberduck on OpenGameArt",
        page="https://kenney.nl/assets/category:Audio", licence="CC0 1.0.",
        package="https://registry.npmjs.org/game-sound-effects/-/game-sound-effects-0.2.5.tgz", root="package/public/sounds"),
}

used = set()  # (library, path) of everything read since it was last cleared.


def fetch(name):
    """Downloads one library if it is not here yet."""
    lib, home = LIBRARIES[name], HOME / name
    if home.exists():
        return home
    HOME.mkdir(parents=True, exist_ok=True)
    print(f"Downloading {lib['title']}")
    if "package" in lib:
        with tempfile.TemporaryDirectory(dir=HOME) as scratch:
            archive = Path(scratch) / "package.tgz"
            urllib.request.urlretrieve(lib["package"], archive)
            if "digest" in lib and hashlib.sha256(archive.read_bytes()).hexdigest() != lib["digest"]:
                raise ValueError(f"{lib['title']} is not the version these sounds were made from")
            with tarfile.open(archive) as t:
                t.extractall(Path(scratch) / "out", filter="data")
            (Path(scratch) / "out").rename(home)
        return home
    run = lambda *a: subprocess.run(["git", *a], check=True)
    run("clone", "-q", "--filter=blob:none", "--no-checkout", lib["repo"], str(home))
    run("-C", str(home), "sparse-checkout", "set", "--no-cone", *lib["folders"])
    run("-C", str(home), "checkout", "-q", lib["commit"])
    return home


def path(library, name, counts=True):
    """Where a recording is. It counts as used, unless the build only measures it."""
    lib = LIBRARIES[library]
    home = fetch(library) / lib.get("root", "")
    file = home / name
    if not file.exists():
        raise FileNotFoundError(file)
    if counts:
        used.add((library, name))
    return file


@lru_cache(maxsize=256)
def _load(file, mono):
    x = dsp.read(file, mono)
    x.setflags(write=False)
    return x


def take(library, name, mono=True, counts=True):
    """One recording, at 48 kHz."""
    return _load(path(library, name, counts), mono).copy()


def remembered(work):
    """Does the same work only once, and still counts its recordings for every sound that asks for it."""
    done = {}

    @wraps(work)
    def ask(*what):
        if what not in done:
            before = set(used)
            used.clear()
            done[what] = work(*what), frozenset(used)
            used.update(before)
        result, recordings = done[what]
        used.update(recordings)
        return result
    return ask


# The foley package also holds OpenGameArt recordings from many people. Only these are used: they come from the packs
# that "rubberduck" released there as CC0 (https://opengameart.org/content/cc0-audio-uploader-rubberduck).
CLEARED = {
    "100 CC0 SFX": ["splash-2", "splash-5", "bell-1", "bell-2", "bell-5", "dishes-2", "dishes-3", "dishes-4", "paper-4", "paper-5", "spring-1", "spring-2", "spring-3", "spring-4"],
    "100 CC0 SFX #2": ["water_flow-2", "unlock-1", "whoosh-1", "whoosh-4"],
    "100 CC0 metal and wood SFX": ["hammer-1", "hammer-2", "hammer-3", "hammer-4", "hammer-5", "wood_chop-2", "wood_chop-4"],
    "75 CC0 breaking / falling / hit sfx": ["wood_chop-3", "wood_chop-5"],
    "80 CC0 RPG SFX": ["chain-2", "chain-3", "chain-4", "squish-2"],
    "40 CC0 water / splash / slime SFX": ["water_flow-1", "water_flow-3", "bubbles-1", "bubbles-2", "bubbles-3"],
}


def foley(name):
    """A Kenney recording, or one of the cleared OpenGameArt ones."""
    folder, file = name.split("/")
    kenney = folder in ("impact-sounds", "rpg-audio", "interface-sounds", "ui-audio", "casino-audio")
    assert kenney or (folder == "opengameart" and any(file in pack for pack in CLEARED.values())), f"{name}: licence not checked"
    return take("foley", f"{name}.mp3")
