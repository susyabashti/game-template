# How we make games here

The owner decides what the game is and how it looks, sounds and feels. Everything else is ours. They are not a programmer, so
write to them about what they will see and do, never about code.

## The rules

1. **Show it, then ask.** Every look, sound, map, screen and movement gets a page on which it can be seen or heard and approved.
   A question about a look always comes with a picture. Use the skill `review-page`.
2. **Real things first.** Before making anything that exists in the world, study photos, films and recordings of it. Then say on
   the page what it is based on. Most work that was turned down was made from memory.
3. **Plain before finished.** A map is walked through in plain blocks before any art. A screen is a picture before it is code.
   A weapon or a character is a shape before it has a surface.
4. **Foundations first.** Light, shapes, materials and colours are approved once, at the start. Everything after follows them, so
   it fits together and needs fewer rounds.
5. **Ours, not theirs.** Another game can give us a theme, a mood or a kind of play. Floor plans, characters, names and marks are
   always our own.
6. **Measure.** Say how fast, how loud or how large, from a measurement. Speed only counts on a real Mac.
7. **Watch it in the game.** A whole round, from every side, before asking for approval. Still views hide mistakes.
8. **The look is approved by the owner, the code by its tests.** Ask once, at the start of a game, whether finished code whose
   tests pass may be merged without asking. Write the answer into this file.

## How the work is split

- One thread for each subject, such as the map, the characters, the screens or the sound. Each stays in its own folders.
- Write what was decided into the project's memory, in one note for each subject: what was approved, when, and what is open.
- New looks, movements and hard bugs need the strongest model. The tenth prop after nine good ones does not. Once something
  was made well, write down how, as a skill, so that the next one costs less.
- Every branch is named after the work in it, such as `feature/snowy-map`, `fix/kitchen-walls` or `docs/new-weapon-recipe`.

## Where things are

| Folder | Holds |
| :--- | :--- |
| `game.cmake` | The name of the game. Everything that shows it takes it from here |
| `engine/` | What every game needs. Knows nothing about this one |
| `game/` | This game: `rules`, `online`, `play`, `ui`, `sound` |
| `platforms/` | What is different on each system: `macos`, `server`, and `common` for what they share |
| `content/` | What the game loads: maps, props, sounds, looks, letters |
| `art/` | The scripts that make all of `content/`, and the review page |
| `docs/` | [The design of the game](docs/spec/game-design-document.md), and how everything works |

**Where new code goes:** if another game would want it, it belongs in `engine/`. If it says what this game is, in `game/`. If it
calls the operating system, in `platforms/`. The engine never includes anything from the game, and the game nothing from a platform.

## Skills

| To | Use |
| :--- | :--- |
| Start a game from this template | `new-game` |
| Decide how it looks | `design-the-look` |
| Show something for approval | `review-page` |
| Make a place | `new-map` |
| Make an object | `new-prop` |
| Make a screen | `new-screen` |
| Make a sound or music | `new-sound` |
| See whether it works, and draw pictures of it | `check-the-game` |
| Hand in a change | `finish-a-change` |

[More in Prop Hunt](docs/more-in-prop-hunt.md) lists what our first game has beyond this template, such as characters, weapons,
replays and voice chat, and where to copy it from.

## Code

- C++20 and Metal. No new library without a reason in `docs/decisions/`.
- Comments say why, in plain words. Names are words, not abbreviations.
- Rules and everything else in the match use `sin`, `exp` and the like from `core/math.h`, never those of `std::`, and random
  numbers one at a time. So a round plays out the same on every machine.
- Every number in a file from outside is checked before it is used.
- No secrets, private details or material without a licence in the repository. Whatever others made gets an entry in
  `content/licences/licences.json`.
- No file over 50 MB, and nothing that a script here can make again, except what the game loads.

## Permissions of this game

None given yet. `new-game` asks for them and writes them here.
