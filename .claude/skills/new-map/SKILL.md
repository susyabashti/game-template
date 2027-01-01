---
name: new-map
description: Make a place to play in, from the idea through a plan in plain blocks to the finished map. Also for changing the layout, the art or the light of an existing map.
---
# Make a map

A map is two things in `art/maps/<map>/`: `plan.py`, which says where everything solid is, and `finish.py`, which draws it. Both the
rules and the picture come from the same plan, so they cannot drift apart. `art/maps/lantern_yard` is a small one to copy from.
Folders have `_` in their name, maps have `-`.

## 1. The idea

- **Study real places** of that kind: photos, floor plans, films. Note what one always finds there, sizes, and how people move through.
- Another game may give the theme, the mood and the kind of play. **The floor plan, landmarks, name and look are our own.** Never
  trace or measure another game's map. If the owner asks for one, say so before you begin, and offer an original place with the
  same feeling. With proof of permission from its maker it is another matter.
- Write half a page: what one does here, three landmarks that can be seen from afar, the two or three ways between them, where it is
  tight and where open, and what is different here from every other map.

## 2. The plan, in plain blocks

Write `plan.py` with `art/maps/layout.py`, in metres, +Y up, north is -Z. Give it `VIEWS`, which are also the places where one can stand
on the page.

| | |
| :--- | :--- |
| A way for two | At least 1.7 m wide |
| A door | At least 1.1 m wide and 2.2 m high |
| A step | Under 0.32 m. What is higher has to be jumped, up to 0.95 m |
| A slope one can walk | Up to 50° |
| An outer wall | At least 0.5 m thick |

- Every room has two ways out, and no place can be held by one player against everybody.
- Nobody can get out of the map or be stuck. Put invisible walls where it ends.
- Names of objects differ between all maps.

```bash
python3 art/maps/build.py <map> --plain      # content/maps/<map>/map.json, in seconds
```

Show it (skill `review-page`, kind `map`): without a finished model the page shows plain blocks to walk through. **Do no art before
the owner has walked through it and said yes.** Put a drawing of the floor plan with the ways on it beside it.

## 3. The finished art

`finish.py` has `build(layout)`. It gives every solid a surface and adds what is not solid. `finish/parts.py` has windows, doors, roofs,
plants and furniture, `finish/colours.py` the list of surfaces, which all maps share.

```bash
python3 art/maps/finish/sheets.py SHEETS             # once, and after new surfaces. Slow
python3 art/maps/finish/make.py <map> SHEETS         # content/maps/<map>/map.glb
python3 art/maps/build.py <map>                      # solids that follow what is drawn, a minute or two
SCALE=0.5 SPP=16 python3 art/maps/finish/preview.py <map> content/maps/<map>/map.glb OUT
```

Finish one corner completely first, and show it. Then the rest in the same way.

Each file of a program says at its top what it does. After every change to the art, run these and mend what they list:

| | Finds |
| :--- | :--- |
| `finish/holes.py <map>` | Floors and walls that nobody drew |
| `finish/doubles.py MAP.glb` | Two surfaces in one place, which flicker in the game |
| `python3 -I art/maps/finish/stretch.py MAP.glb` | Pictures that are stretched |

## 4. Light, sound and play

- Three moments of a day come from the look. Lamps in the map are for evening and for dark rooms.
- Give each part its `zone` with an echo and a background, and places where something can be heard.
- Play a whole round on a real Mac, from every side, **before** asking for approval. That finds what pictures of single places hide.
- Ask for approval with pictures from the game of every view, at the three times of day, and a film of a walk.

## What went wrong before

- Writing on something that can be seen from behind was mirrored there.
- The floor of a cave and the ground outside had different heights, and one got stuck on the edge.
- A cliff was drawn in another place than it was solid. Shots stopped in the air.
- Lamps behind ice or coloured glass looked dull. They need to be nearly white, and brighter than the preview suggests.
- Everything was equally detailed. Walls one runs past can be calm. Put the detail where people stop and look.
