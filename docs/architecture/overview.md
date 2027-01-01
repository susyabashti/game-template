# How the code is put together

```mermaid
flowchart LR
    engine["engine/<br>what every game needs"] --> game["game/<br>this game"]
    game --> mac["platforms/macos<br>window, Metal, sound"]
    game --> server["platforms/server<br>rules without a screen"]
```

An arrow means "is used by". The engine knows no game, and the game knows no system. Two things keep it that way:

- **`engine/app/game.h` is the only door between a game and a machine.** A platform draws what `scene()`, `camera()` and
  `painter()` hold, passes on keys and sound, and knows nothing else. A new game never changes a platform.
- **Everything except the app also builds on Linux**, and the whole game runs in a test without a window (`game-game`).

## The engine

| Folder | Does |
| :--- | :--- |
| `core` | Maths that gives the same on every machine, JSON, reading bytes safely |
| `assets`, `anim` | Reads `.glb` models, makes simpler versions for far away, plays and blends movements |
| `scene` | What is in the world: shapes, materials, lights, maps. `map_scene` loads a whole map, `puppet` puts a model with bones in it, `slots` shows things that come and go |
| `physics` | What is solid, and `walker`: running, jumping, crouching, steps and slopes. `paths` finds ways for bots |
| `render` | The [look](looks.md), cameras, and the material maths that the graphics chip shares with the tests |
| `effects` | Dust, sparks, flames, splashes, smoke that flows round walls |
| `audio` | Places sounds in the world, echoes, music that follows what happens. See [Sound](audio.md) |
| `input` | Keyboard, mouse and controllers, with keys that players can change, and vibration |
| `net` | Joining a round: messages, a smooth picture of others, a pretend network for tests |
| `ui` | Drawing and using screens, the whole settings screen, credits, reading aloud |
| `opening` | The studio's film at the start |

## The game

| Folder | Does | For a new game |
| :--- | :--- | :--- |
| `rules` | Everything that decides who wins. No pictures, sounds or network | Write anew, first |
| `online` | The server that runs the rules, a player's side that guesses ahead, and the messages | Change the messages |
| `play` | `session` is one visit from Play to leaving. `yard_show` puts a round on screen: figures, flames, camera | Keep the first, write the second anew |
| `ui` | The screens, and what they ask for | Keep most, change the play screen |
| `sound` | Which sound when | Change |
| `game.cpp` | Ties them together and is what the platform sees | Change little |

## Two clocks

- **The rules** go forward sixty times a second in equal steps. Movement and everything that counts only happen there, so the
  game plays the same at any speed.
- **The picture** is drawn as often as the screen shows one, and lies between the last two steps. Looking around uses the newest
  movement of the mouse, so it never waits.

A round plays out the same everywhere. So shared code uses `sin`, `exp` and the like from `core/math.h`, the compiler may not
join a multiplication and an addition, and random numbers are drawn one at a time, never two in one call.

## One picture

| Step | What it does |
| :--- | :--- |
| Bending | Works out the shape of everything with bones |
| Sun's shadows | Four maps, sharp near the eye and soft with distance. Only what moves is drawn again |
| Depth, and dark corners | Grounds everything where it touches something else |
| Sunlit air | Haze and beams of light |
| Smoke | Into a smaller picture |
| Main step | All surfaces with four samples for each pixel, then see-through things |
| Movement | For motion blur, and for pictures in between |
| Glow, and the tone curve | Then saturation, contrast, tint and outlines of the look |
| Enlarging | If the settings ask for it. The interface goes on top, always sharp |

Light that bounces off walls is traced once with rays, for each map and each time of day. The build does that and keeps it with
the app (`packed-light`). A scene without it works it out while it loads, which takes some seconds.

Everything in a scene has to be there before its renderer is made. What comes and goes gets its place at the start and is hidden
until it is needed: see `engine/scene/slots.h`. Another map is another `Scene`, and the platform prepares it in the background.

## Another system

Windows or Linux need a window, a sound output and a renderer that draws the same scene. The material maths is one header for the
processor and the graphics chip (`engine/render/shading.h`), and `engine/scene/light_card.h` holds colours that every renderer
has to hit. Everything in `engine/`, `game/` and `platforms/common` is used as it is.
