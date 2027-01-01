---
name: review-page
description: Make a page on which the owner looks at things, turns them around, walks through a map, listens, and approves each or says what to change. Use for every question about a look or a sound, and to read the owner's answers.
---
# Review page

Anything the owner should judge goes on a page like this, and never in a message as words alone. `art/page` makes it from a list.

## 1. Write the list

`LIST.json`, in `art/page/dist/` (not kept in the repository) or outside it. `python3 art/page/pack.py` without anything explains
every field. `art/page/example.json` is a whole one.

- **One page for each subject**, such as "The harbour map", with everything that belongs to it. A new round goes on the same page.
- **`id` never changes.** Answers are saved under it. Something that was made anew after a "no" gets a new one (`lamp-2`), so that it
  starts without an answer.
- `name` and `note` say what it is and what to look for, in plain words. Say what it is based on.
- Use `"choose": true` where one of several is to be picked. Put the one you would take first and say why.
- Show each thing as it will be met in the game. Add a film for everything that moves, and sounds to play.

## 2. Make it and look at it yourself

```bash
python3 art/page/pack.py LIST.json OUT
python3 -m http.server 8000 -d OUT
```

Open it with Playwright on a wide and a narrow screen, open every 3D view once, and look at the pictures. Mend what you would
complain about. Nobody should have to find a fault that you could have seen.

## 3. Publish it

1. Publish the folder `OUT` as it is, all files, with the title of the page. The first time, this makes a private page.
2. Give it a database, or nothing can be saved: declare the capability `db`, with `{"db": {}}`.
3. To change it later, publish to the same page again. What was approved stays.

Send the owner the link and one sentence on what you need from them. Do not list what is on it.

## 4. Read the answers

They are in the page's database, in the collection `reviews`, one document for each `id`:
`{"status": "approved" | "changes" | "open", "note": "...", "chosen": "...", "at": "..."}`. They are not comments on the page. Look
there whenever the owner says they have answered.

- **approved:** write it into the project's memory with the date, and go on.
- **changes:** the note is the order. Do all of it, show it again under a new `id`, and say in `note` what is different.
- Approval is for what was shown. Something changed afterwards has to be shown again.

## What the page cannot show

Lines around things, flat light and sunlit air only exist in the game. Use pictures from the game for those (skill
`check-the-game`), next to the model that can be turned around.
