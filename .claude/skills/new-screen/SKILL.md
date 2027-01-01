---
name: new-screen
description: Design or change a screen of the game - menu, play screen, result, a dialog, a setting. Use for everything that is drawn flat over the world.
---
# Make a screen

## 1. As a picture first

Draw it at 1440 by 900 as an HTML page with the colours of `content/ui/theme.json` and the letters of `content/ui/fonts`, over a
picture from the game. Make two or three versions if the question is open. Show them with the skill `review-page`. Only what was
approved is built.

- **One thing to do on each screen,** the largest and in `sun`. Everything else is quieter.
- While playing, show only what one needs now, at the edges. The middle stays free.
- Nothing smaller than 14 points, and strong contrast over every background.
- Say what happened and what one can do. No codes, no blame.

## 2. Build it

Screens are in `game/ui/interface.cpp`, and the parts to build them from in `engine/ui/ui.h`. A screen is 1440 by 900 points and
fits itself to every window.

1. Add it to `Screen` and, if players can ask for something new there, to `Request`.
2. Write its function: what it shows comes in from outside, in `Hud`, and what players want goes out with `ask()`. A screen knows no
   rules, so it can be looked at with made-up numbers.
3. Name every part for the voice: `ui_.name(id, ...)`, `ui_.kind(id, "button")`. Buttons do it by themselves.
4. Say where the keyboard and controller start: `ui_.focus_first(id)`. Escape and the right controller button always go back.
5. Add its name to `screens()` and `show_screen()` in `game/game.cpp`, with sample numbers as full as they can get.

A new icon is an SVG in `art/screens/icons`, 24 by 24, in one colour. The build takes it in. A new setting needs a field in
`engine/ui/settings.h` and a row in `engine/ui/settings_screen.cpp`.

## 3. Check it

- `game-game` walks through every screen with keys alone, and looks at every one in small and large windows and with large letters.
- Look at the picture: `--screenshot FILE --screen NAME`, and also with `--text-size 2` and a narrow `--size`.
- Use it once with the mouse, once with keys, once with a controller, once read aloud.
- "Less motion" and "Soften flashes" in Settings have to hold for it: `ui_.calm`.
