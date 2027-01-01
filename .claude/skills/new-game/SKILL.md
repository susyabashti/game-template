---
name: new-game
description: Start a new game from this template. Use when the repository still holds the sample Lantern Yard and the owner says what they want to make, or asks to begin, plan or rename the game.
---
# Start a new game

The goal of the first days is one small piece of the real game that can be played and looks right, not a little of everything.

## 1. Find out what it is

Read everything the owner has already said. Ask only for what is missing, in one message, each question with your own suggestion so
that "yes" is an answer:

1. What does one do, and when has one won?
2. Alone, together, against each other? How many?
3. From which eyes: one's own, over the shoulder, from above?
4. Where does it take place?
5. How should it look? Show the five looks of the sample, as pictures, and ask for games, films or photos they like.
6. What is it called? A working title will do.

**Say early what does not fit this engine:** huge open worlds, flat games seen from the side, consoles and phones. `README.md` and
`docs/decisions/0001-engine.md` say why. If the game needs one of those, recommend another engine before any work.

If they name another game as the model, take its kind of play and its mood. Say at the start that floor plans, characters, names and
marks will be our own.

## 2. Write it down

Replace `docs/spec/game-design-document.md`. Keep its headings. Mark what you decided for the owner, and list what is open. Then
show it to them as a document and wait for their yes, because everything else follows from it.

## 3. Make the repository this game's

1. `game.cmake`: name, file name, bundle, version 0.1.0.
2. `README.md`: what the game is and how to run it. `CLAUDE.md`: take out what only speaks of the template, keep the rules.
3. `LICENSE`: ask whether it stays view-only. Never call it open source unless the owner chose that.
4. `art/logo/icon.svg`: a first icon, then `python3 art/logo/make.py`. It gets approved with the look.
5. Build, run the tests, open a pull request named "Start <name>".

Leave the sample in place until each part has something better in its stead. It shows how the parts work, and keeps the tests and
pictures running. Rules, play and screens of the new game go into folders of the same names, with a namespace of its own instead of
`yard`.

## 4. Ask for the permissions, once

Write the answers into `CLAUDE.md` under "Permissions of this game":

- May finished code whose tests pass be merged without asking? Looks and sounds are always approved by the owner.
- Public or private? GitHub's Macs are free only for public repositories. In a private one every minute on them costs money, about
  three dollars for each pull request, so the checks would have to move to the owner's own Mac.
- Which commit address? Use the owner's GitHub noreply address, never a private one.

Also suggest these project instructions: "Name every new branch after the work in it, in a few plain lowercase words with a prefix,
such as feature/snowy-map. Every question about a look comes with a picture."

If the cloud environment lacks the art tools, `art/README.md` has the two lines for its setup script.

## 5. Plan the work

| Order | What | Ends with |
| :--- | :--- | :--- |
| 1 | The look: light, shapes, materials, colours (`design-the-look`) | The owner's yes on a page |
| 2 | The rules, in `game/rules`, with tests that play whole rounds | It can be won and lost |
| 2 | The first map in plain blocks (`new-map`) | The owner's yes after walking through it |
| 3 | The screens as pictures (`new-screen`) | The owner's yes |
| 4 | Rules, map and screens together, still plain | The owner plays it on their Mac |
| 5 | Finished art for that map, its objects, characters, sounds and music | Yes for each |
| 6 | Speed on a real Mac, then more maps and everything else | |

What has the same number can go on at the same time, each in a thread of its own. Two threads never work in the same folder. Show the
owner this plan in a few sentences, and start.
