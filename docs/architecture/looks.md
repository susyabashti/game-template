# Looks

One small file decides the light, the air and the style of a whole game: `content/looks/<name>.json`. Nothing else has to change,
neither models nor maps nor code. The sample comes with five.

![The five looks](../pictures/looks.jpg)

| File | Is |
| :--- | :--- |
| `lantern-yard` | Warm late sun, as the sample is played |
| `storybook` | Soft, bright, a little washed out |
| `ink` | Flat colours with dark outlines, like a comic |
| `cold-station` | Blue night, strong lamps, hard contrast |
| `fog` | Grey, little colour, and one cannot see far |

```bash
"build/platforms/macos/Lantern Yard.app/Contents/MacOS/Lantern Yard" --screenshot ink.png --screen play --bare --look ink
```

In the app, the menu View has all of them under Look. The game itself starts with the one that `game/game.cpp` names.

## The file

A game has three moments: `morning`, `day` and `evening`. They are only names, and a game can use them for any three moods, such
as calm, alarm and the end. `always` holds for all three, and each can change what it likes. What is left out stays as it is in
`engine/render/look.cpp`.

```json
{"name": "Warm storybook", "always": {"sun": "#ffdcae", "sunHeight": 38, "saturation": 1.18}, "evening": {"sunHeight": 8}}
```

| Light | |
| :--- | :--- |
| `sun`, `sunPower`, `sunHeight` | Colour, strength (3 is usual), and degrees above the horizon, 5 to 85. Where it stands belongs to the map |
| `shadowSoftness` | How fast the edge of a shadow gets soft. 0 is sharp, 0.022 usual |
| `fromAbove`, `fromAround`, `fromHorizon`, `fromGround` | The light that is not the sun's, by where it comes from. This is what colours the shadows |
| `skyPower` | How much of it. Low makes dark shadows |
| `lamps` | Strength of all lamps. 1 by day, 2 to 4 at night |
| `edgeLight`, `edgePower` | A bright edge round characters |

| Sky and air | |
| :--- | :--- |
| `skyTop`, `skyLow`, `haze` | The sky as it is seen: overhead, low down, and at the horizon. Far things fade into `haze` |
| `airDensity` | 0 for clear, 0.004 usual, 0.14 for thick fog |
| `airFalloff`, `airGlow`, `airDistance` | How fast it thins upwards, how much it glows towards the sun, and how many metres of it are worked out |

| Picture | |
| :--- | :--- |
| `exposure` | Brightness. 0.5 is usual |
| `bloom` | Glow around bright things |
| `cornerShadow`, `cornerReach` | How dark corners get, and how far from them, in metres |
| `saturation`, `contrast`, `tint` | Colour, contrast, and a colour over everything |

| Style | |
| :--- | :--- |
| `lightSteps` | Light falls off in this many flat steps, as in a drawing. 0 for smoothly, 2 or 3 for a cartoon |
| `outline`, `outlineColor` | Lines around things, in pixels on a screen 1080 high, 1 to 4. 0 for none |

## What a look cannot do

It changes light and style, not shapes and surfaces. A cartoon also needs round, simple shapes and plain surfaces, and a horror
game needs wear and dirt. Those are made by the materials in `art/props/kit/materials.py` and the surfaces of each map. Use the
skill `design-the-look` to settle both together before anything is made.

Looks that need a new kind of drawing, such as visible brush strokes, large pixels or a flat world seen from the side, need work in
the renderer: `platforms/macos/metal`. Ask for a trial picture first.
