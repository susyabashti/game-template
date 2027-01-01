---
name: design-the-look
description: Decide how the game looks before anything is made - light, shapes, materials, colours and lettering. Use at the start of a game, when the owner wants another style, or when new art does not fit with the rest.
---
# Design the look

Four things are decided once and then hold for everything: **light, shapes, materials, colours**. They are approved before any map,
object or character, because changing them later means making everything again.

## 1. Look at real things

Collect ten to twenty pictures: photos of real places, films, paintings, games the owner named. Look for what they share: where the
light comes from, how dark shadows are and in which colour, how worn things are, how round or thin. Write that down in five lines.
Other people's pictures are for looking. They never go into the repository.

## 2. Three directions

Do not ask "which style do you want?". Make three that differ clearly, and show the same place in each:

1. Write a file for each in `content/looks/`. `docs/architecture/looks.md` explains every number. Start from the nearest of the five.
2. Draw them with a real Mac or GitHub's: the skill `check-the-game` has the commands. `--screen play --bare --look NAME`.
3. Put them on a page with `"choose": true` (skill `review-page`), each with one sentence on how it feels.

A look only changes light and style. If the game needs other shapes and surfaces, such as a cartoon or a horror game, also make one
object three times: same object, three ways of building and surfacing it.

## 3. Write down what was chosen

Put these into `docs/spec/game-design-document.md` under "Look", in a table that somebody else could work from:

- **Light:** the look file, and what each of the three moments is for.
- **Shapes:** how thick, how round, how straight. "Edges are 1 to 2 cm round. Nothing is thinner than a thumb." Real proportions
  or larger than life? For people too.
- **Materials:** eight to twelve that everything is made of, each with its colour, shine and wear. Add them to
  `art/props/kit/materials.py`, or change those there.
- **Colours:** about twelve, each with its job. One is for what matters in play and appears nowhere else.
- **What gives something away.** If players search or hide, say what never glows, sparkles or stands out.

Set the interface to match: colours in `content/ui/theme.json`, letters in `content/ui/fonts`. Fonts need a licence that allows
them in a game that is sold (the Open Font License does), and an entry in `content/licences/licences.json`.

## 4. Get a yes for the foundations

One page: a sheet of the materials, five sample objects, the sample place in the three moments, the lettering. After the yes, delete
look files that were not chosen, and name the chosen one in `game/game.cpp`.

## What goes wrong

- Everything equally bright, clean and colourful. Pick where the eye goes first and calm down the rest.
- Shadows that are grey. They take the colour of `fromAbove` and `fromAround`.
- Judging on a preview. The browser and Blender only come close. The last word is a picture from the game.
- Perfect new surfaces. Real things are worn where hands and feet touch them, and dirty where nobody cleans.
