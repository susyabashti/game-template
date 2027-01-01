---
name: finish-a-change
description: Hand in finished work - tests, pull request, checks, merging, and writing down what was decided. Use whenever a piece of work is ready.
---
# Finish a change

1. **The branch** is named after the work: `feature/snowy-map`, `fix/kitchen-walls`. It starts from `dev`, and `dev` is merged into it
   before you hand in.
2. **Test** what you changed, then everything once (skill `check-the-game`).
3. **Look at what you are about to hand in:** `git diff dev`. No files that do not belong, nothing private, nothing over 50 MB. Whatever
   others made is in `content/licences/licences.json`.
4. **Open a pull request.** Its title says what players or the owner get. Its text says what changed, how you checked it, and what you
   could not check.
5. **Wait for GitHub's Macs.** `CONTRIBUTING.md` explains what each one checks and what "Cancelled" means. Look at the pictures.
6. **Merge** according to "Permissions of this game" in `CLAUDE.md`. Without a permission there, ask the owner. New looks, sounds and
   movements need their yes in any case, and it has to be for exactly what is merged.
7. **Write it down:**
   - In the project's memory: what was decided, by whom and when, and what is still open. One note for each subject.
   - In `docs/`: how it works, if the next one would have to find out again. A choice that is hard to take back gets a page in
     `docs/decisions/`.
   - As a skill here: how to make another one of these, if you had to learn it. Add what went wrong to the skill you used.
8. **Tell the owner** in two or three sentences what they can now see or do, with a picture. Not how it was done.
