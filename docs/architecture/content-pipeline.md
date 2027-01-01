# Content

Everything the game loads is in `content/`, and scripts in `art/` make nearly all of it. Change the script and make it again,
never the result by hand.

| In `content/` | Made by | Skill |
| :--- | :--- | :--- |
| `maps/<map>/map.json`, `map.glb` | `art/maps` | `new-map` |
| `props/<set>/*.glb`, `props.json` | `art/props` | `new-prop` |
| `audio/` | `art/audio` | `new-sound` |
| `looks/*.json` | Written by hand | `design-the-look` |
| `ui/theme.json`, `ui/fonts` | Written by hand | `design-the-look` |
| `licences/licences.json` | Written by hand. The Credits screen shows it | |

The app's icon comes from `art/logo`, and the small pictures in the interface from `art/screens/icons` (drawn with SVG, in one
colour, 24 by 24).

## Models

- glTF 2.0 in one file (`.glb`), with its pictures inside.
- Metres, +Y up, facing +Z. The origin is in the middle of the base, so it stands on the floor when it is placed there.
- Edges that one sees against the background are really rounded. Smaller ones are in the normal picture.
- A shape called `collision` stands for the object when something hits it. It is not drawn.
- At most one picture each for colour, for normals, and for occlusion, roughness and metal together.
- At most 128 bones in a skeleton, and 4 pulling on one corner. At most 64 expressions, 8 of them at once.
- Movements have names and run at 30 keys a second. They may be in a file of their own on the same skeleton.
- No mirrored parts: apply the scale before exporting.

| | Triangles, at most | Pictures, pixels |
| :--- | ---: | ---: |
| A character | 40,000 | 2048 |
| What one holds in first person | 90,000 | 4096 |
| A large, medium, small object | 12,000, 8,000, 5,000 | 2048, 1024, 1024 |
| Tiny things that lie about by the dozen | 300 | 256 |

The loader checks every number and says what is wrong with a file it refuses. It makes simpler versions for far away by itself.

### Put one on screen

```cpp
std::string error;
auto model = load_model(content + "/props/yard/rain-barrel.glb", error);   // assets/model.h
const uint32_t barrel = add_model(scene, model);                           // scene/puppet.h
```

`engine/scene/puppet.h` explains how to place, move and dress it. It has to happen before the renderer is made, so in
`YardShow::create()` or wherever a game fills its scene.

## Maps

`map.json` is all that the rules read, and the server needs nothing else. `map.glb` is what one sees.

| In `map.json` | |
| :--- | :--- |
| `bounds`, `sunHeading` | The space players are in, and where the sun stands, in degrees from north |
| `solids` | What is solid: `box`, `cylinder` or `hull`, with a `material` that decides how steps sound and what flies off when it is hit. `seeThrough` ones hide nothing |
| `grounds`, `waters` | Uneven ground, and water one can swim in |
| `spots` | Places with a name that the rules look for, such as `lamp` |
| `spawns` | Where players begin, and on which side |
| `lamps` | Lights that always burn |
| `zones`, `sounds` | Which echo and background a part of the map has, and what can be heard from one place |
| `sky`, `reflection` | Another sky for this map, and where shiny things take their reflections from |

In `map.glb`, a material called `Grass` sways and bends away from whoever walks through, and cloth that carries how loose each of its
corners is moves in the wind. Whatever lies outside `bounds` takes its light from the open sky.

## Sizes

No file over 50 MB, because GitHub refuses it. The whole game should stay under 3 GB.
