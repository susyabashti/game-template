---
name: new-prop
description: Make an object for the game, such as a lamp, a chair, a crate or a machine, as a finished model with textures. Use for single things; a whole place is new-map.
---
# Make an object

An object is a short Python function that puts shapes together. Blender, without its window, turns it into one model with three
textures. `art/props/sets/yard.py` has two to copy from.

## Steps

1. **Look at the real thing.** Find five photos and its real size. Note how it is put together, what it is made of, where it is worn.
   Know what each part is for before you build it.
2. **Write the function** in `art/props/sets/<set>.py`, where a set is a place or a theme. Metres, +Z up, standing on 0, front towards
   -Y. `@prop(size, id, name, look, body, sound, ...)` is explained in `art/props/kit/catalog.py`.
3. **Try the shape:** `python3 art/props/bake.py --quick <id>` takes a few seconds. Turn it around on a page, with "Shape" chosen.
   If it cannot be recognised as plain clay, no texture will save it.
4. **Make it:** `python3 art/props/bake.py <id>` writes `content/props/<set>/<id>.glb` and `props.json`, in about a minute.
5. **Show it** (skill `review-page`, kind `model`), beside others of its set.

## The kit

| In `art/props/kit` | For |
| :--- | :--- |
| `shapes.py` | `box`, `beam`, `cyl`, `ball`, `lathe` for everything round, `tube` along a path, `plate` cut from a sheet, `rope`, `sheet` for cloth, `gear`, `carve` to cut away, `melt` to fuse into one soft body |
| `bits.py` | Whole parts: barrels, wheels, leaves, flowers, handles, folded cloth |
| `materials.py` | `oak`, `timber`, `painted`, `enamel`, `brass`, `copper`, `iron`, `steel`, `terracotta`, `glazed`, `stone`, `plaster`, `canvas`, `velvet`, `leather`, `glass`, `glow` and more, each with a colour and its wear |
| `prints.py` | A drawn picture as a label or a sign |

## What makes it good

- **Edges are round,** and catch a line of light. Thin edges look like cardboard.
- **Nothing is quite straight or equal.** `wonk` and `rng()` do that. But repeated parts of a machine are equal.
- **Three sizes of detail:** the outline, the parts, the small things such as nails. Without the last it looks like a toy, and with too
  many of them it is noise.
- **Parts touch for a reason.** A handle has bolts, a shelf has something it lies on, a lid has a gap.
- **Two or three materials** that belong to the look of the game. A new one is approved first.
- No text, mark or shape that belongs to somebody else.

Stay under the triangles in `SIZES`. The script thins out what is above, and that can be seen.
