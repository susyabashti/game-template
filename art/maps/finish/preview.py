"""Pictures of a finished map without a Mac, lit like the approved art book. Good for a page to look at, not for the last word:

    python art/maps/finish/preview.py lantern-yard MAP.glb OUT [view ...]

The views are in the map's own plan.py: VIEWS = {name: (eye, what it looks at, lens in millimetres)}. DIM says how much longer
a picture is lit, where it is dark. SCALE and SPP in the environment make quick, small pictures.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE), os.path.join(HERE, "..", "..", "props")]

import bpy  # noqa: E402
from kit import build, setting  # noqa: E402
from make import part_of  # noqa: E402
from PIL import Image, ImageEnhance  # noqa: E402

def turned(p):
    return p[0], -p[2], p[1]


def from_the_front(m):
    """The game draws surfaces from the front only, so whatever faces the wrong way must be missing here too."""
    t = m.node_tree
    out = next(n for n in t.nodes if n.type == "OUTPUT_MATERIAL")
    surface = out.inputs["Surface"].links[0].from_socket
    mix, clear, side = (t.nodes.new("ShaderNode" + n) for n in ("MixShader", "BsdfTransparent", "NewGeometry"))
    t.links.new(side.outputs["Backfacing"], mix.inputs[0])
    t.links.new(surface, mix.inputs[1])
    t.links.new(clear.outputs[0], mix.inputs[2])
    t.links.new(mix.outputs[0], out.inputs["Surface"])


def finish(png, webp):
    """A small lift in colour and contrast."""
    im = ImageEnhance.Color(Image.open(png).convert("RGB")).enhance(1.14)
    ImageEnhance.Contrast(im).enhance(1.05).save(webp, quality=86, method=5)


def water(s, w):
    lo, hi = (w["lo"], w["hi"]) if isinstance(w, dict) else w[:2]
    me = bpy.data.meshes.new("water")
    y = hi[1]
    me.from_pydata([turned(p) for p in ((lo[0], y, lo[2]), (lo[0], y, hi[2]), (hi[0], y, hi[2]), (hi[0], y, lo[2]))], [], [(0, 1, 2, 3)])
    m = bpy.data.materials.new("water")
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value, b.inputs["Roughness"].default_value, b.inputs["Alpha"].default_value = (.05, .42, .50, 1), .06, .55
    me.materials.append(m)
    s.collection.objects.link(bpy.data.objects.new("water", me))


def main(name, model, out, wanted):
    plan = part_of(name, "plan")
    layout, views, dims = plan.build(), plan.VIEWS, getattr(plan, "DIM", {})
    s = build.reset()
    bpy.ops.import_scene.gltf(filepath=model)
    for m in bpy.data.materials:
        if m.use_nodes and m.name not in ("foliage", "Grass", "clear", "fall", "net"):
            from_the_front(m)
    setting.light(s, azimuth=180 - layout.sun_heading, clouds=(.35, .2, 0), tones=getattr(plan, "SKY", None))
    for l in layout.lamps:
        data = bpy.data.lights.new("lamp", "POINT")
        data.energy, data.shadow_soft_size = 26 * (l["strength"] if l["strength"] < 30 else l["strength"] * .15) * (l["radius"] / 5) ** 2, .06
        data.color = [((int(l["colour"][i:i + 2], 16) / 255 + .055) / 1.055) ** 2.4 for i in (1, 3, 5)]
        ob = bpy.data.objects.new("lamp", data)
        ob.location = turned(l["at"])
        ob.visible_shadow = True
        s.collection.objects.link(ob)
    for w in layout.waters:  # The game draws the water that one can swim in. This only stands in for it.
        water(s, w)
    for o in bpy.data.objects:  # Lamp glass must not hold its own light in.
        if o.type == "MESH" and any(m and m.name.split(".")[0] in ("glow", "flame", "ember", "clear") for m in o.data.materials):
            o.visible_shadow = False
    if dims:  # Indoors the game brightens the picture, as eyes do. An even light in every corner stands in for that.
        s.cycles.use_fast_gi, s.cycles.fast_gi_method, s.cycles.ao_bounces_render = True, "ADD", 2
        s.world.light_settings.ao_factor, s.world.light_settings.distance = .10, 2.5
    scale, spp = float(os.environ.get("SCALE", 1)), int(os.environ.get("SPP", 48))
    os.makedirs(out, exist_ok=True)
    for view in wanted or views:
        eye, at, lens = views[view]
        dim = dims.get(view, 0)
        setting.picture(s, "/tmp/preview.png" if not os.environ.get("TAG") else f"/tmp/preview{os.environ['TAG']}.png", turned(eye), turned(at), lens, (int(1600 * scale), int(900 * scale)), spp, .75 + dim)
        finish(s.render.filepath, os.path.join(out, view + ".webp"))
        print("view", view, flush=True)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:])
