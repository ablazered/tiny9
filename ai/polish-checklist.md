# Tiny9 console: polish checklist

Go through it after `tiny9 check` passes. Each item names how to verify it. The file is ready for `tiny9 pack` when every line is true.

## Must pass (tiny9 check reports these)
1. `RESULT: PASS`: the file loads as written, no runtime error, no call to an unknown or unavailable function, no syntax error that the engine repaired.
2. No warnings: nothing under WARNINGS. Notes such as `nil indexed` or `sfx("x") is not a preset` are bugs the engine hides; fix each one.
3. The `chip model:` line of the report ends with `0 frames over` on `esp32s3-ls027b7dh01-400x240`, and the worst frame is under the budget. If not, cut per-frame loops (ai.md section 5), use `rectfill`/`map`/`life()`/`overlaps()` instead of per-pixel or per-cell Lua loops.
4. The screen changes with input (`input changes the screen: yes`) and is not blank. A game that needs START or A to leave its title screen must show that on the title.

## Look at the screenshots (contact.png, f<frame>.png)
5. The game fills the 400x240 screen (the ink bounding box is not stuck in the top-left 128x128).
6. Player, enemies and goals are different shapes of at least 10x10 px; text is readable (color 7 on paper, a color-0 box behind text over dithered fills).
7. The controls are in the `-- controls:` line, and the game draws no list of buttons.
8. A score, lives or progress indicator is visible during play; the end state (win or game over) shows a message and how to restart.

## Play it with `tiny9 run` and an input script
9. Restart works: a `--keys` script reaches the end state of your game and then presses A or START (for example `--keys "0-300 right; 301 a"` where walking right loses), and a clean game starts (state, score and tables reset in `_init`).
10. The first 5 seconds are playable without reading anything: the first screen reacts to the d-pad or A.
11. Sounds fire on events (`tiny9 check` prints `N sounds started`; 0 means a silent game); the main sounds and the tunes for a cleared level, a win and a loss are the game's own, not `sfx("coin")` or `jingle("win")`; a looping `music()` is started once, not every frame.
12. Edge cases from the ai.md self-check section 7: every variable read in `_update`/`_draw` is set before the first frame; table indices are whole numbers (`flr`); lists you delete from are walked with `all()`.

## Before packing
13. `-- name:` and `-- id:` are the first two lines (id: lowercase letters, digits, `-`, `_`), followed by `-- how:` and `-- controls:` (`A=jump left/right=move`), with no `-- goal:` line. The console draws its "How to play" screen from them and `tiny9 check` warns when one is missing. `how` is a list of items, each at most 6 words, or it warns too.
14. No `require`, no `peek/poke`, no external assets.
15. `tiny9 pack game.lua` prints a cart size; the link must stay under 64000 characters (about 170 KB of source).
