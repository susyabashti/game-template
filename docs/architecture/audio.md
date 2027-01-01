# Sound

Every sound and all music is made by scripts in `art/audio` from free recordings, and mixed by the engine while one plays. The
skill `new-sound` has the steps for making one.

| Part | Does |
| :--- | :--- |
| `content/audio/sounds.json` | Every sound: its files, how loud, how far it is heard, and which slider in Settings it belongs to. Written by `art/audio/build.py` |
| `engine/audio/voices` | Plays sounds by name, at a place or not. Picks another variant each time. When there are too many, the least important stop |
| `engine/audio/hearing` | Left, right, front, behind and above, for headphones or speakers. Walls in between make a sound dull |
| `engine/audio/room` | Echoes of each kind of place. A map's zones name one, such as `room` or `yard` |
| `engine/audio/music` | Loops that change over on the beat, and one piece over another |
| `game/sound/sounds.cpp` | What this game plays when |

- **Sounds in the world are dry.** Distance, walls and echo come from the engine, so a recording must not have any.
- **Sounds load in the background.** One that is not there yet is left out.
- **Mono and "soften" settings** are in Settings already. A new slider needs a field in `engine/ui/settings.h` and a bus in
  `engine/audio/mixer.h`.
