# More in Prop Hunt

Our first game, [susyabashti/prop-hunt](https://github.com/susyabashti/prop-hunt), is where this template comes from. It has much
that a small start does not need. Before building one of these again, add that repository to the project and look there first.

The engine is the same. In Prop Hunt it lies in `game/` instead of `engine/`, its names are in the namespace `ph` instead of `ge`,
and shared macros begin with `PH_` instead of `GE_`. The three times of day are called hiding, hunt and frenzy there, and morning,
day and evening here.

| For | Look at |
| :--- | :--- |
| People who walk, run, crouch, slide and hold things | `art/characters`, `game/play/hunter_motion`, `game/play/hunter_figures` |
| Hands and weapons in first person, reloads, recoil | `art/weapons`, `docs/architecture/new-weapon.md`, `game/play/armory`, `weapon_view`, `carry` |
| Finishes on weapons, painted while the game runs | `game/assets/painting`, `platforms/macos/metal/finish_painter` |
| A screen on which one chooses a character, in 3D | `game/play/hunter_stage`, `game/ui/hunter_picker` |
| Objects that fall, roll and break | `game/play/clutter`, `game/play/magazines` |
| Guns: shots, spread, hits that count although the line is slow | `game/sim`, `game/net/server` (rewind) |
| Bots that play the whole game | `game/sim/bots` |
| A replay of a decisive moment | `game/net/replay`, `game/play/playback`, `game/ui/replay` |
| Talking to each other | `docs/decisions/0004-voice.md`, `platforms/macos/audio/microphone` |
| Friends in different homes, through a small service | `services/lobby`, `docs/architecture/online-lobbies.md` |
| Levels, chests and things to unlock | `docs/architecture/levels-and-barrels.md` |
| Swimming, snow, caves, a map under the sea, a giant kitchen | `art/maps/{baths,layover,lido,kitchen}.py` and `art/maps/finish` |
| Signs, posters and packages with print on them | `art/props/labels.py`, `art/maps/finish/*_prints.py` |
| A film at the start | `art/opening` |
| A soundtrack with a theme of its own | `art/audio/signature.py` |

When you copy something: bring its tests along, take out what only Prop Hunt needs, and put what any game would want into `engine/`.
If it was worth copying, it may be worth having in this template too.
