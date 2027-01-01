"""Make a page on which things are looked at and approved: python art/page/pack.py LIST.json OUT

LIST says what is on the page, and file names in it start at the top of the repository or are absolute:

    {"title": "Lantern Yard", "intro": "What this page is for.", "cover": "a picture, if there is one",
     "groups": [{"name": "The place", "about": "One or two sentences.", "items": [ITEM, ...]}]}

Every ITEM has an `id` that never changes, because answers are saved under it, a `name`, a `kind`, and if they help a
`note`, a list of short `facts` and `"wide": true` for the whole width. What else it needs depends on its kind:

    pictures  "pictures": [["Name", "file"], ...]. With `"choose": true` one of them is to be picked.
    model     "model": "a .glb file", and a "cover" picture if the page should not draw one itself.
    map       "map": "lantern-yard", "cover", and "stands" {"Name": [[x, y, z], [look at x, y, z]]} if not the VIEWS of its plan.
              Without a map.glb, or with "plain": true, it is shown as plain blocks.
    sound     "sounds": [["Name", "file"], ...], or names from content/audio/sounds.json.
    film      "film": "an .mp4 file".

A model or a map can name a "look" from content/looks to start with. OUT can be looked at with any small web server
and is published as it is. Needs Pillow and numpy, ffmpeg, and gltfpack from npm.
"""
import base64
import glob
import gzip
import html
import importlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from io import BytesIO

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
CONTENT = os.path.join(ROOT, "content")
EYES = 1.62
# What a look leaves out stays as in engine/render/look.cpp: morning, day and evening.
USUAL = dict(sun=("#ffe8d5", "#ffe0c5", "#ffd5ad"), haze=("#dccdb4", "#dcc4a0", "#d8a878"), sunHeight=(42, 34, 18), sunPower=(3.0, 3.4, 4.0), skyPower=(1, .9, .75), lamps=(.5, 1, 2.6),
             skyTop=("#4a6fa5",) * 3, skyLow=("#6e7fa8",) * 3, fromAbove=("#6e87bd",) * 3, fromAround=("#9eb3d6",) * 3, fromHorizon=("#f5dbb8", "#f8d3a2", "#ffbd7a"), fromGround=("#bf9973",) * 3,
             exposure=(.5,) * 3, saturation=(1,) * 3, contrast=(1,) * 3, airDensity=(.004,) * 3)


def found(file):
    path = os.path.join(ROOT, file)
    if not os.path.isfile(path):
        sys.exit(f"There is no file {file}")
    return path


def picture(file, out, name, most=2000):
    """A picture small enough for the page."""
    to = f"pictures/{name}.webp"
    im = Image.open(found(file))
    im = im.convert("RGBA" if "A" in im.getbands() else "RGB")
    im.thumbnail((most, most), Image.LANCZOS)
    im.save(os.path.join(out, to), quality=88, method=5)
    return to


def apart(path, name, out, most):
    """A published page cannot fetch a model, nor make pictures out of its insides. So its shapes travel squeezed in a .json
    and its pictures become files, no larger than `most` pixels."""
    raw = open(path, "rb").read()
    length = struct.unpack_from("<I", raw, 12)[0]
    doc, body = json.loads(raw[20:20 + length]), raw[28 + length:]
    for m in doc["meshes"]:      # A shape without a material is only for the game, such as what bullets hit.
        m["primitives"] = [p for p in m["primitives"] if "material" in p]
    for n in doc["nodes"]:
        if "mesh" in n and not doc["meshes"][n["mesh"]]["primitives"]:
            del n["mesh"]
    bare = [i for i, m in enumerate(doc["meshes"]) if m["primitives"]]
    for n in doc["nodes"]:
        if "mesh" in n:
            n["mesh"] = bare.index(n["mesh"])
    doc["meshes"] = [doc["meshes"][i] for i in bare]
    taken = set()
    for i, image in enumerate(doc.get("images", [])):
        taken.add(image["bufferView"])
        v = doc["bufferViews"][image.pop("bufferView")]
        start = v.get("byteOffset", 0)
        im = Image.open(BytesIO(body[start:start + v["byteLength"]]))
        im.thumbnail((most, most), Image.LANCZOS)
        file = f"models/{name}-{i}.webp"
        im.save(os.path.join(out, file), quality=86, method=5)
        image.clear()
        image.update(uri=file, mimeType="image/webp")
    data, views, moved = bytearray(), [], {}
    for i, v in enumerate(doc["bufferViews"]):
        if i in taken:
            continue
        data += b"\0" * (-len(data) % 4)
        start, moved[i] = v.get("byteOffset", 0), len(views)
        views.append({**v, "byteOffset": len(data)})
        data += body[start:start + v["byteLength"]]
    for a in doc["accessors"]:
        if "bufferView" in a:
            a["bufferView"] = moved[a["bufferView"]]
    data += b"\0" * (-len(data) % 4)
    doc["bufferViews"], doc["buffers"] = views, [dict(byteLength=len(data))]
    text = json.dumps(doc, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    whole = struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(data)) + struct.pack("<I4s", len(text), b"JSON") + text + struct.pack("<I4s", len(data), b"BIN\0") + data
    to = f"models/{name}.json"
    json.dump(base64.b64encode(gzip.compress(whole, 9)).decode(), open(os.path.join(out, to), "w"))
    return to


def model(file, name, out, most=1024):
    with tempfile.TemporaryDirectory() as tmp:
        small = os.path.join(tmp, "small.glb")
        subprocess.run(["gltfpack", "-i", file, "-o", small, "-km", "-kn", "-vp", "16", "-vt", "14"], check=True, stdout=subprocess.DEVNULL)
        return apart(small, name, out, most)


def map_(item, out):
    """What walking needs: what is solid, where its lamps hang, its rooms, and places to start from."""
    name = item["map"]
    folder = os.path.join(ROOT, "art", "maps")
    sys.path[:0] = [folder] if folder not in sys.path else []
    import blocks
    plan = importlib.import_module(name.replace("-", "_") + ".plan")
    layout = plan.build()
    d, whole = layout.game(), layout.everything()        # The blocks of the layout, which are simpler to walk on than what the game gets.
    stands = item.pop("stands", None) or {k.capitalize(): [[eye[0], eye[1] - EYES, eye[2]], to] for k, (eye, to, _) in getattr(plan, "VIEWS", {}).items() if k != "above"}
    if not stands:
        first = d["spawns"][0]["at"]
        stands = {"Start": [first, [0, first[1] + EYES, 0]]}
    keep = ("shape", "size", "at", "turn", "part")
    walk = dict(bounds=d["bounds"], sunHeading=d["sunHeading"], solids=[{k: s[k] for k in keep if k in s} for s in whole["solids"]], grounds=whole["grounds"], waters=whole["waters"], rooms=[dict(lo=z["lo"], hi=z["hi"]) for z in d["zones"] if z["sound"] == "room"],
                lamps=[s["at"] for s in d["spots"] if s["tag"] == "lamp"] + [l["at"] for l in d["lamps"]], stands=[dict(name=k, at=at, to=to) for k, (at, to) in stands.items()])
    item["map"] = f"models/{item['id']}-walk.json"
    json.dump(walk, open(os.path.join(out, item["map"]), "w"), separators=(",", ":"))
    made = os.path.join(CONTENT, "maps", name, "map.glb")
    with tempfile.TemporaryDirectory() as tmp:
        if item.pop("plain", False) or not os.path.exists(made):
            made = os.path.join(tmp, "blocks.glb")
            blocks.write(layout, made)
        item["model"] = model(made, item["id"], out)


def sounds(item, out):
    bank = {s["id"]: s["files"] for s in json.load(open(os.path.join(CONTENT, "audio", "sounds.json")))["sounds"]}
    wanted = []
    for s in item["sounds"]:
        name, file = (s.split("/")[-1].replace("-", " ").capitalize(), s) if isinstance(s, str) else s
        files = [f"content/audio/{f}.ogg" for f in bank[file]] if file in bank else [file]
        wanted += [(name if len(files) == 1 else f"{name}, {i + 1}", f) for i, f in enumerate(files)]
    item["sounds"] = []
    for i, (name, file) in enumerate(wanted):
        to = f"sounds/{item['id']}-{i}.mp3"      # Safari plays no .ogg.
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", found(file), "-b:a", "192k", os.path.join(out, to)], check=True)
        item["sounds"].append(dict(name=name, file=to))


def looks():
    made = []
    for path in sorted(glob.glob(os.path.join(CONTENT, "looks", "*.json"))):
        d = json.load(open(path))
        moments = []
        for i, part in enumerate(("morning", "day", "evening")):
            own = {**d.get("always", {}), **d.get(part, {})}
            moments.append({k: own.get(k, v[i]) for k, v in USUAL.items()})
        made.append(dict(id=os.path.basename(path)[:-5], name=d["name"], moments=moments))
    return made


def main(file, out):
    page = json.load(open(file))
    shutil.rmtree(out, ignore_errors=True) if os.path.exists(os.path.join(out, "list.json")) else None    # Only a page made here.
    for sub in ("pictures", "models", "sounds", "fonts"):
        os.makedirs(os.path.join(out, sub), exist_ok=True)
    ids = [i["id"] for g in page["groups"] for i in g["items"]]
    wrong = [i for i in ids if ids.count(i) > 1 or not re.fullmatch(r"[a-z0-9-]+", i)]
    if wrong:
        sys.exit(f"Ids have to be different, in small letters, digits and hyphens: {wrong}")
    if page.get("cover"):
        page["cover"] = picture(page["cover"], out, "cover")
    for item in (i for g in page["groups"] for i in g["items"]):
        if item.get("cover"):
            item["cover"] = picture(item["cover"], out, item["id"] + "-cover", 1600)
        if item["kind"] == "pictures":
            item["pictures"] = [dict(name=n, file=picture(f, out, f"{item['id']}-{i}")) for i, (n, f) in enumerate(item["pictures"])]
        elif item["kind"] == "model":
            item["model"] = model(found(item["model"]), item["id"], out)
        elif item["kind"] == "map":
            map_(item, out)
        elif item["kind"] == "sound":
            sounds(item, out)
        elif item["kind"] == "film":
            to = f"pictures/{item['id']}.mp4"
            shutil.copy(found(item["film"]), os.path.join(out, to))
            item["film"] = to
        else:
            sys.exit(f"{item['id']}: there is no kind {item['kind']}")
        print(item["id"], flush=True)
    json.dump(dict(cover=page.get("cover"), groups=page["groups"]), open(os.path.join(out, "list.json"), "w"), indent=1, ensure_ascii=False)
    json.dump(looks(), open(os.path.join(out, "looks.json"), "w"), indent=1)
    for a, b in (("lilita-one", "title"), ("nunito-700", "body"), ("nunito-900", "body-bold")):
        shutil.copy(os.path.join(CONTENT, "ui", "fonts", a + ".ttf"), os.path.join(out, "fonts", b + ".ttf"))
    for f in ("page.css", "page.js", "viewer.js", "walk.js"):
        shutil.copy(os.path.join(HERE, f), out)
    colours = " ".join(f"--{k}:{v};" for k, v in json.load(open(os.path.join(CONTENT, "ui", "theme.json")))["colors"].items())
    kinds = dict(pictures="pictures", model="3D models to turn around", map="a place to walk around in", sound="sounds to play", film="films")
    shown = ", ".join(dict.fromkeys(kinds[i["kind"]] for g in page["groups"] for i in g["items"]))
    say = dict(title=page["title"], intro=page.get("intro", ""), search=f"A page for looking at parts of a video game and approving them. It shows {shown}. Each has buttons to approve it or to say what should change, and the answers are saved. In the colours and lettering of the game. Also known as an asset review sheet.")
    text = open(os.path.join(HERE, "index.html")).read().replace("{{colours}}", colours)
    open(os.path.join(out, "index.html"), "w").write(re.sub(r"\{\{(\w+)\}\}", lambda m: html.escape(say[m[1]]), text))
    for sub in ("pictures", "models", "sounds"):
        if not os.listdir(os.path.join(out, sub)):
            os.rmdir(os.path.join(out, sub))
    files = [os.path.join(b, f) for b, _, fs in os.walk(out) for f in fs]
    print(f"{len(ids)} things, {len(files)} files, {sum(map(os.path.getsize, files)) / 1e6:.1f} MB in {out}")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(*sys.argv[1:])
