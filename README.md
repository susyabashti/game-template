# Game template

The base for our games: an engine of our own, a small finished sample game, the tools that make its art and sound, and the way
of working that goes with them. Press **Use this template** on GitHub to start a new game from it.

![The same yard in five looks](docs/pictures/looks.jpg)

The sample is **Lantern Yard**. One to four players light every lantern in an old yard before night falls, and the wind blows
some of them out again. It is small on purpose, but it has one of everything a game needs:

| | What is there |
| :--- | :--- |
| A place | One finished map with a layout, art, light and sound |
| A game | Rules, rounds, and how a round is won or lost |
| Screens | Opening film, main menu, play with friends, settings, pause, result. They work with keyboard, mouse and controller, and can be read aloud |
| Friends | Play together over the network, and a server without a screen |
| Sound | Steps, lamps, wind, menus, three pieces of music |
| Looks | The same place in five styles, from sunny to storybook, ink drawing, cold night and fog |
| Ways to check | Tests, pictures drawn by GitHub's Macs for every pull request, and a page on which everything is approved |

| The main menu | Lighting a lantern |
| :---: | :---: |
| ![The main menu](docs/pictures/menu.jpg) | ![Lighting a lantern](docs/pictures/play.jpg) |

## Start a new game

1. Press **Use this template**, then **Create a new repository**.
2. Add the new repository to a Claude project.
3. Say what the game is and ask for the skill `new-game`. It asks what it has to know, writes the game's design down, and plans
   the work.

[CLAUDE.md](CLAUDE.md) holds the way of working, and [docs](docs/) everything else.

## Run the sample

On a Mac with Apple silicon, macOS 26 or newer and Xcode 26 or newer:

```bash
brew install cmake ninja
cmake -S . -B build -G Ninja && cmake --build build
open "build/platforms/macos/Lantern Yard.app"
```

The first build takes a few minutes. It also works out the light of the map.

## What it can and cannot do

It draws any look that is made of solid shapes, light and air: realistic, toy-like, drawn, dark, foggy. It is made for places of
up to about a hundred metres with up to a dozen people in them. It is not made for huge open worlds, or for flat games seen
from the side. It runs on Macs with Apple silicon. Windows and Linux each need a renderer of their own, and everything else is
ready for them. [Looks](docs/architecture/looks.md) and [Engine](docs/decisions/0001-engine.md) say more.

Not open source. See [LICENSE](LICENSE). Material from others keeps its own licence, see
[licences.json](content/licences/licences.json).
