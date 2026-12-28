---
name: make-tiny9-game
description: Write, test and package Lua games for the Tiny9 console (400x240, 1-bit, PICO-8-style API). Use when asked to make or fix a Tiny9 console game or any `-- name:` / `-- id:` Lua game file. Runs the game headless with the `tiny9` CLI or the page's ?debug=1 console, LOOKS at screenshots of it, scores them, fixes, repeats (at least 3 rounds), then packs a share link.
---

# Tiny9 console games: write, run headless, look, score, fix

You write ONE Lua 5.4 file for the Tiny9 console. The engine is the real one; `tiny9` runs it headless, so you can test and look at every edit yourself instead of guessing. A game that only passes `tiny9 check` is not finished: look at screenshots and fix it in rounds, as below.

**Language.** Write every text of the game in the language the user writes to you in: the title in `-- name:`, the `-- how:` and `-- controls:` lines, menus, labels, messages. The examples in these documents are in English only because the documents are. The font has Latin, Cyrillic, Greek, kana and common Chinese and Japanese characters. Only `-- id:` stays ASCII.

## In a chat, without a shell
If you can open links but cannot run commands at all, do only this (a chat with a container goes on with "Setup"):
1. Open and read https://raw.githubusercontent.com/ablazered/tiny9/main/ai/ai.md (the API) and https://raw.githubusercontent.com/ablazered/tiny9/main/ai/prompts/short.md (how to make the game good). For more than flat shapes and sprites there is https://raw.githubusercontent.com/ablazered/tiny9/main/ai/prompts/advanced-graphics.md (3D, light, landscapes, reflections, techniques, and finished games of the repository as examples of working code). If a page comes back cut off, open the rest of it. If you cannot open them, say so and ask the user to paste them: do not write the game from memory.
2. Write the whole game, with its texts in the language of the request, and answer with ONE Lua code block that has the complete file.
3. Tell the user to paste it into https://ablazered.github.io/tiny9/ and press "Run", and to send you the text from "Copy the report for the AI" if the page finds problems. Answer a report with the whole fixed file.
Skip the rest of this document.

## In a chat with a container
Work as described below, with the CLI. The user does not see your container, so end your answer with ONE Lua code block that has the complete file, and tell the user to paste it into https://ablazered.github.io/tiny9/ and press "Run". A game in C is given as the `.t9` file from `tiny9 pack`: the user opens it there with "Choose a file".

## Setup (once)
- The CLI is `tiny9`, one executable file. Check for it: `tiny9 --version`. If it is missing, run `pip install tiny9`. Without pip, download it yourself from https://github.com/ablazered/tiny9/releases/latest/download/ + `tiny9-linux-x86_64`, `tiny9-linux-aarch64`, `tiny9-macos-aarch64`, `tiny9-macos-x86_64` or `tiny9-windows-x86_64.exe`, make it executable and call it by its path. In a clone of the repository `./t9 build` builds it into `cli/dist/`. Without a shell, use the console page with `?debug=1` instead (step 4).
- Everything you need is in the tool, without a clone and without access to GitHub: the documents are printed with `tiny9 docs NAME`, the source of finished games is written into a folder with `tiny9 examples NAME`. The names below (`ai.md`, `ai/prompts/short.md`) are the names of these files in the repository.
- Read the API once: `tiny9 docs ai` (the same text is ai.md). Advanced (sheets, maps, `life()`, `astar()`): `tiny9 docs advanced`. Hard facts: 400x240 screen, 1 bit per pixel, 10 buttons (use d-pad + A/B), 30 fps `_update()`/`_draw()`, no mouse, no files, per-frame budget about 25 to 40 thousand Lua instructions (more in a game with a small Lua heap).
- Read `tiny9 docs short` (`ai/prompts/short.md`, about 4,000 tokens): it is the default for every model. Open the others when you need them:
  - `tiny9 docs critique`: exact commands, the rubric and the critic prompt. Read it before round 1.
  - `tiny9 docs art`: helpers and 18 recipes, when the art looks flat.
  - `tiny9 docs genres`: the numbers of the genre.
  - `tiny9 docs demake`: to recreate a known game closely.
  - `tiny9 docs graphics` (`ai/prompts/advanced-graphics.md`): 3D, light, landscapes, reflections, techniques, and games in C for speed.
  - `tiny9 docs api`: the reference of every function.
- `tiny9 examples` prints the list of finished, working games and examples whose source you can read, `tiny9 examples gnomon --out ref/` writes one of them.
- A `tiny9` older than 1.0.1 does not have all of this: update it with `pip install -U tiny9`, or read the documents at https://raw.githubusercontent.com/ablazered/tiny9/main/ai/prompts/short.md and next to it.

## The loop (not optional)
1. **Write** the whole game to `game.lua`, with its texts in the language of the request. Start with `-- name: Title`, `-- id: short-id`, `-- how:` (one short item per line, at most 6 words each) and `-- controls: A=jump left/right=move`; then the concept lines of `ai/prompts/short.md` (`-- hook:`, `-- design:`). The console draws the "How to play" screen from `how` and `controls`, so the instructions go there, complete and true for every button the game reads; the game draws no help screen and no list of buttons. Start from the minimal game in ai.md section 2, not from a blank file.
2. **Check**: `tiny9 check game.lua --out out/`. It runs 1600 frames with a standard input sweep and prints a verdict:
   - `PROBLEMS (fix these first)`: load or syntax error with the line, runtime errors, unknown functions, blank screen, no reaction to input.
   - `WARNINGS`: things the engine silently tolerated (nil index, unknown sound name), missing `-- how:` / `-- controls:` lines, and "long sentence in game text" (a string of more than 6 words: show it with icons, a label or a number, `ai/prompts/short.md` "No text"; a demake's original text may trip it). They are bugs; fix them too.
   - `chip model`: ms per frame on the real chip against the budget (33.3 ms at 30 fps), frames over budget, Lua instruction counts.
   - A game laid out from `SCREEN_W` / `SCREEN_H` also gets `tiny9 check game.lua --sizes --out out/`: the same run on screens from the game's minimum (`-- screen: min 400x240`) up to 640x480; it fails (exit 1) on text cut by an edge and on an edge band a sixth of the screen wide that stays empty where the smallest screen drew, and lists drawing outside the screen with file:line. `size-<W>x<H>.png` shows each size.
3. **Look** (this is the step that moves quality): take the four pictures of `ai/prompts/critique.md` and open every PNG; do not guess:
   `mkdir -p out; tiny9 -c "load game.lua; run 45; shot out/1-title.png; press a 2; run 150; shot out/2-play5s.png; press right 60; press a 3; run 600; shot out/3-play30s.png"`, then a game over shot (`poke lives 0`, or the variable of your game). `tiny9 gif game.lua --frames 240 --keys "0-1 a; 30-240 right" --out out/clip.gif` records motion. `out/contact.png` from `check` is a quick overview.
4. **Critique and fix**: if you can start a sub-agent or a second model call, do it every round: give it ONLY the four pictures, the request and the critic prompt of `ai/prompts/critique.md` ("Separate critic"; no code, no history; a strong model with image input), and apply its FIXES in order after the PROBLEMS and WARNINGS. Otherwise score the 18 rubric items yourself (0, 1, 2, one line of evidence from a picture each, in a scratch file) and fix the lowest first. Return to step 2. At least 3 rounds; stop when every item scores 2 after round 3, or after round 6.
   - **Browser only**: open the console page with `?debug=1`; type the same commands in the panel under the screen or call `await window.tiny9.command("...")`. A link `<page>?debug=1&run=run+300%3Bshot#cart=<cart>` (see `tiny9 pack`) runs the commands by itself, shows the picture and writes the report into the page (`#tiny9-report`) and the verdict into the tab title.
   - **No image input**: you cannot look. Do one round: fix every PROBLEM and WARNING, stop.
   - Commands: `tiny9 -c "load game.lua; press right 30; press a 2; screen; peek player.x; report"`. `screen` shows the 1-bit screen as 100x60 characters (`screen full x y w h` zooms to pixels), `peek expr` / `poke name value` read and set game variables, `save a` / `restore a` return to an exact moment, `record on` ... `record off bug` / `replay bug` keep a reproduction. `tiny9 help` lists all commands. `tiny9 run game.lua --frames 600 --keys "0-30 right; 31 a" --shots 60,300 --out out/` gives the JSON report and PNGs of one scripted run (input format: `tiny9 docs input`).
5. **Polish**: go through `tiny9 docs checklist` item by item.
6. **Pack** when everything passes: `tiny9 pack game.lua --out dist/` writes the `.t9` cartridge, the `#cart=` share link (`--page URL` of the console page) and the base32768 share text. Give the user the link or text.

## Rules that save iterations
- Use only functions from ai.md section 4. An unknown function does nothing and shows up as a PROBLEM.
- Draw with color 7 on paper (0). Text in color 0 or 1 erases. Put a color-0 `rectfill` behind text on a dithered area.
- Do not loop over every pixel or every cell every frame; use `rectfill`, `map`, `life()`, `overlaps()`. Build sprites once, never in `_draw`.
- Never name your own function or variable `shake freeze emit popup flash tween transition tone title gameover jingle`: it hides the engine's.
- Initialize everything `_update`/`_draw` read in `_init` or at the top of the file; an error skips the whole frame.
- Same input and same `--seed` give the same run, so a failing run can be repeated exactly.
- Do not edit the engine. Do not guess at screenshots you did not open: look at them.
