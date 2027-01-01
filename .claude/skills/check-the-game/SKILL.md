---
name: check-the-game
description: Build the game, run its tests, draw pictures or films of it, and measure its speed, with or without a Mac. Use after every change, and before showing or claiming anything.
---
# Check the game

## Build and test

```bash
cmake -S . -B build -G Ninja && cmake --build build
ctest --test-dir build --output-on-failure -R game     # only what the change touches
ctest --test-dir build --output-on-failure             # all, once, at the end
```

On Linux this builds everything but the app, so rules, screens, sounds, maps and online play can be tested without a Mac. Apple's
compiler is stricter in two ways that GitHub's Macs will tell you about: include what you use, and take `sin`, `max` and the like
from `core/math.h`.

`build/game/game_rules_tests` and the like can also be started on their own.

## Pictures

The app draws without opening a window. This needs a Mac, and GitHub has some:

- **Every pull request** has `pictures` under Artifacts on the page of its run: all screens, maps, looks and graphics settings.
  `gh api repos/OWNER/REPO/actions/runs/RUN/artifacts` lists them, and the `archive_download_url` gives the file.
- **Your own:** start a run on your branch with a list of pictures. `CONTRIBUTING.md` has the command, and the top of
  `tools/pictures.sh` explains the lines.
- **On a real Mac:** `tools/pictures.sh OUT LIST`.

| To see | Line |
| :--- | :--- |
| A screen | `menu --screen menu`, and smaller or with large letters: `--size 1024x640 --text-size 2` |
| A place in a map | `gate --map lantern-yard --phase evening --from-point 1,1.7,5,0,1.5,-6` (from, then towards) |
| The world without a screen over it | `yard --screen play --bare --look ink` |
| A film of a real round | `round --game --keys 1:Return,7:+W,9:-W --seconds 12`. `+` holds a key, `-` lets it go |

`platforms/macos/app/offscreen.h` lists every option. Join the pictures of a film with
`ffmpeg -framerate 30 -pattern_type glob -i 'round/*.jpg' -c:v libx264 -pix_fmt yuv420p -crf 18 round.mp4`.

**Look at every picture yourself.** A test says that something was drawn, not that it looks right.

## On the owner's Mac

Play a whole round in the real window, with sound. Before you do, tell them, because a window opens. Only one program may run while
speed is measured.

Speed only counts there: frames a second and the longest frame, in the busiest place, at the size of their screen, after five
minutes. `docs/architecture/performance-budget.md` has the goals. GitHub's Macs are virtual, and say nothing about speed.

## If a test fails

Find out why. Never switch a test off, or make it expect less, to get past it. Run only that one again until it passes.
