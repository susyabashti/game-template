"""Make the models of props: python art/props/bake.py [--quick] [--jobs N] [set or prop ...]

They go to content/props/<set>/, with props.json beside them. `--quick` makes small, rough textures in a few seconds,
for looking at a shape. Needs Python 3.13 with the `bpy` package (pip install bpy==5.3.1)."""
import argparse
import json
import os
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from kit.catalog import PROPS, load  # noqa: E402

OUT = os.path.normpath(os.path.join(HERE, "..", "..", "content", "props"))


def one(slug, out, spp, scale):
    import bpy  # noqa: F401  (it has to come before the kit)
    from kit import build, export
    d = load()[slug]
    s = build.reset()
    if os.environ.get("BAKE_THREADS"):
        s.render.threads_mode = "FIXED"
        s.render.threads = int(os.environ["BAKE_THREADS"])
    print("FACTS", json.dumps(export.bake(slug, os.path.join(out, d["set"]), spp, scale)))


def write(out, slug, made):
    """props.json: what the game needs to know about each prop."""
    d = PROPS[slug]
    path = os.path.join(out, d["set"], "props.json")
    old = {p["id"]: p for p in json.load(open(path))["props"]} if os.path.exists(path) else {}
    w, deep, h = made["size"]
    old[slug] = {"id": slug, "name": d["name"], "model": slug + ".glb", "look": d["look"], "size": [w, h, deep], "collision": d["body"], "sound": d["sound"],
                 "triangles": made["tris"], "texture": made["texture"], **d["facts"]}
    json.dump({"format": 1, "props": [old[s] for s, p in PROPS.items() if p["set"] == d["set"] and s in old]}, open(path, "w"), indent=1)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("names", nargs="*")
    ap.add_argument("--quick", action="store_true")
    ap.add_argument("--jobs", type=int, default=os.cpu_count())
    ap.add_argument("--out", default=OUT)
    ap.add_argument("--one", help=argparse.SUPPRESS)
    a = ap.parse_args()
    spp, scale = (4, .25) if a.quick else (16, 1)
    if a.one:
        return one(a.one, a.out, spp, scale)
    props = load()
    unknown = [n for n in a.names if n not in props and n not in {d["set"] for d in props.values()}]
    if unknown:
        sys.exit(f"There is no set or prop {unknown}")
    todo = [s for s, d in props.items() if not a.names or s in a.names or d["set"] in a.names]
    env = dict(os.environ, BAKE_THREADS="1" if a.jobs > 1 and len(todo) > 1 else "")
    running, failed, logs = {}, [], tempfile.mkdtemp()
    while todo or running:
        while todo and len(running) < a.jobs:
            s = todo.pop(0)
            log = open(os.path.join(logs, s), "w+")
            command = [sys.executable, __file__, "--one", s, "--out", a.out] + (["--quick"] if a.quick else [])
            running[s] = (subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT, env=env), log, time.time())
        time.sleep(.3)
        for s, (p, log, began) in list(running.items()):
            if p.poll() is None:
                continue
            del running[s]
            log.seek(0)
            lines = log.read().splitlines()
            made = [json.loads(line[6:]) for line in lines if line.startswith("FACTS ")]
            if made:
                write(a.out, s, made[0])
                print(f"{s}: {made[0]['tris']} triangles, {made[0]['bytes'] / 1e6:.1f} MB, {time.time() - began:.0f} s", flush=True)
            else:
                failed.append(s)
                print(f"{s} FAILED\n" + "\n".join(lines[-12:]), flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
