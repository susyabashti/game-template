# Working on it

This is for the people who make the game. It is [not open source](LICENSE) and takes no contributions from outside.

## Branches

- `dev` always holds something that works. All other work happens on a branch named after it.
- Several people or agents on one Mac each take a worktree: `git worktree add .worktrees/snowy-map -b feature/snowy-map dev`.
- A change that needs another part of the repository changes as little there as it can, in a commit of its own.

## Build and test

```bash
cmake -S . -B build -G Ninja && cmake --build build
ctest --test-dir build --output-on-failure
```

Without a Mac, the same commands build the engine, the game, the tests and the server on Linux. Only the app is left out.
With `g++` or `clang++`, CMake 3.28 and Ninja nothing else has to be installed.

| Tests | What they look at |
| :--- | :--- |
| `engine-...` | Each part of the engine on its own |
| `game-rules`, `game-online`, `game-game` | The rules, a round over a bad network, and the whole game with its screens and sounds, without a window |
| `network` | Invitations, real sockets, encryption |
| `mac_...` | Only on a Mac: every shader, a round in a window, the opening, the colours of the light, the graphics settings, sound and voice |

## What GitHub does

Every pull request is built and tested on two of GitHub's Macs (`.github/workflows/mac.yml`), for free while the repository is
public.

- **Apple silicon** runs every test and draws pictures of all screens, maps and looks. They are kept for two weeks as `pictures`
  under Artifacts on the page of the run. That machine has no ray tracing, so the light is a little grainier than on a real Mac.
- **Intel** compiles the same app and runs the tests that need no graphics.
- **"Cancelled" on Apple silicon** means that GitHub had no such machine free. Run it again if the change is about the app or
  the drawing. Otherwise Intel is enough.
- Speed, and the last word on looks, need a real Mac.
- Machines whose label ends in `-large` or `-xlarge` cost money. In a private repository all of them do.

To draw something else, start a run on your branch and say what. `tools/pictures.sh` explains the lines, and draws the same on
your own Mac:

```bash
gh api -X POST repos/OWNER/REPOSITORY/actions/workflows/mac.yml/dispatches -f ref=BRANCH \
  -f 'inputs[pictures]=gate --map lantern-yard --phase evening --from-point 1,1.7,5,0,1.5,-6
inked --screen play --bare --look ink'
```

## Files

- Names are small letters with hyphens: `rain-barrel.glb`.
- Keep every file under 50 MB.
- Nothing secret or private, and nothing we have no right to publish.
