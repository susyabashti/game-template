---
name: new-sound
description: Make a sound effect, a background for a place, or a piece of music for the game, and have it play at the right moment.
---
# Make a sound

Sounds are functions in Python, built on free recordings. Nothing is edited by hand, so each can be changed and made again.

## Steps

1. **Listen to the real thing** in recordings or films: what comes first, how long it rings, what is loud in it. Describe it in one
   sentence.
2. **Write it** in a file of `art/audio` with `@sound(...)`, as in `art/audio/yard.py`. A new file goes into `MODULES` in
   `art/audio/build.py`. `art/audio/kit/bank.py` explains `loud`, `near`, `far`, `variants` and `bus`.
3. **Make it:** `python3 art/audio/build.py <beginning of its name>`. The first time it downloads the recordings, several hundred
   megabytes.
4. **Play it** in `game/sound/sounds.cpp`: `voices_.play("lamps/lit")`, or `play_at` with a place.
5. **Show it** (skill `review-page`, kind `sound`), and let the owner also hear it in the game.

## What makes it good

- **Start from recordings.** Sounds made only from numbers are fine for menus. Anything made of wood, metal, cloth or air needs real
  ones.
- **Several variants** of what is heard often, at least four for steps. The engine never plays the same one twice in a row.
- **Dry.** No echo in the sound itself: the engine adds that of the place.
- **Quiet enough.** Put it next to the steps and the music, and set `loud` there.
- **Nothing useful is hidden.** If one has to hear something to play well, music and background leave its pitch free.

## Music

`art/audio/music.py` writes for a small orchestra (`players.py`) with notes and beats.

- **One tune for the whole game,** seven notes or so, which comes back in every piece: slow in the menu, fast at the end, in full when
  one wins. The owner approves that tune first, alone.
- A piece for play loops, leaves room, and starts again without a seam. `music_.over(...)` lays the last, hurried part on top.
- Sounds for winning and losing come from the same tune and key.

## Recordings from others

Only what may be changed, published and sold: public domain (CC0) or CC BY. Read the licence on the page itself. Add it to
`art/audio/kit/sources.py` with its version, and to `content/licences/licences.json`, which the game shows. Nothing from other games,
films or video sites.
