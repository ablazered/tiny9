# Critique loop: build, look, score, fix

`tiny9 check` PASS means the game loads, runs 1,600 frames and reacts to input; it says nothing about whether the game is good. This loop is what makes a game good, more than long rules do, and the critique is better written by a **separate critic** that sees only the pictures than by the builder: such a critic improves the game more than a self-check, and a weak builder gains only if the critic is a stronger model. It works the same in the `tiny9` CLI and on the console page with `?debug=1` (the same commands in its panel, or `window.tiny9.command("...")`).

Modes, the first that fits: **(1) tools and image input:** the loop below, at least 3 rounds. **(2) tools, no image input:** one round, `tiny9 check`, fix every PROBLEM and WARNING. **(3) chat only:** "Chat only" at the end.

## Each round (mode 1)
1. `tiny9 check game.lua --out out/`. Fix every PROBLEM and WARNING first (a missing `-- how:` or `-- controls:` is one).
2. Take four pictures (30 fps; adapt the keys to your game; `shot` writes a 2x PNG, the folder must exist):
   ```sh
   mkdir -p out
   tiny9 -c "load game.lua; run 45; shot out/1-title.png; press a 2; run 150; shot out/2-play5s.png; press right 60; press a 3; run 600; shot out/3-play30s.png"
   tiny9 -c "load game.lua; press a 2; run 30; poke p.hp 0; run 90; shot out/4-over.png"
   ```
   `poke name value` sets a global or a field (`poke p.hp 0`, `poke lives 0`): reach game over through your game's own variable, and take a hit shot after any immunity blink ends. Shots 2 frames apart show an effect: `tiny9 run game.lua --frames 400 --keys "0-1 a; 20-400 right; 60 a" --shots 58,60,62,64 --out out/`. A clip: `tiny9 gif game.lua --frames 240 --keys "0-1 a; 30-240 right" --out out/clip.gif`. On the console page: `<page>?debug=1&run=run+150%3Bshot#cart=<cart>` (the picture in `#dbg-shot`, the report in `#tiny9-report`).
3. Look at every PNG before you read your own code. Without image input use `screen` (100x60 characters) and `screen full x y w h`.
4. Score each item of the table under "Rubric" 0, 1 or 2 with one line of evidence from a picture, in a scratch file, not in the game.
5. Fix the lowest first, one or two changes per round, then back to 1. Rounds that find a missing title, a static idle screen or missing feedback matter most; polishing rounds matter least. Stop when every item scores 2 after round 3, or after round 6. For art, hold your picture next to `gallery/gallery-1.png` to `gallery-3.png`: if yours is flatter, name the recipe of `art.md` that is missing.

## Separate critic
Each round, a fresh context (a sub-agent, a new chat, or a second model call with no history) gets the four pictures, the request and the prompt below, and nothing else: no code, no earlier rounds. Its answer goes to the builder unchanged, with the `tiny9 check` text; the builder fixes the PROBLEMS and WARNINGS first, then the FIXES in order. Use a strong model with image input; a weak model criticizing its own game does not help.

```text
You are a harsh outside critic of a small game. You have NOT seen its code and you do not write code: you only see pictures. The game was written by someone else for a 400 x 240 pixel, 1-bit console (black ink on white paper, d-pad plus buttons A and B, 30 frames per second). Pictures of 800 x 480 are the screen at 2x: halve every size you measure.

The request was: "<paste the request here>"
<For a demake, add:> This is a demake of <GAME>: its HUD, original screens, names and text are required; judge how well they are drawn, never propose removing them.

The pictures below are screenshots of the game: the title, play after 5 and 30 seconds, and the game over (some may show a menu): judge what you see.

Compare with the best small 1-bit games you know (Downwell, Celeste Classic, Mars After Midnight, Return of the Obra Dinn, Pico-8 jam winners). Be strict: a score of 2 means a stranger would say "that looks like a real small game".

Score each item 0, 1 or 2 with one short line of evidence from a picture (write "n/a" for what the pictures cannot show):
1. Identity: a stranger names the requested game and its goal from the title and the 5 s picture.
2. Hook: one thing a player will remember (a twist on the rule, a moment, a sight) is visible and large.
3. Silhouettes: player, enemies and pickups differ when imagined filled black; each has a detail (eyes, tool, spikes); not plain squares or circles.
4. Size: characters are 20 to 40 px, nothing important under 8 px, the play field uses the screen.
5. Clean field: half or more of the field is paper; no ink on ink; no text over a pattern; no dither that would flicker in motion.
6. Direction: all pictures share one look: one outline width, one drawing style.
7. Life: across the pictures, 3 or more things differ that the player did not cause (background, enemies, particles, blinking prompt).
8. Feedback: around a hit or pickup there are 2 or more visible layers (particles, a popup, a flash, a shake).
9. Screens: the title has a big name, motion, a best score and a prompt; a game over (if you see one) shows score or progress and best and says how to restart.
10. Fair: nothing hurts in the first seconds; the cause of a loss is visible.
11. No text: the game needs no reading; a line longer than a name or a label counts against it (numbers and labels of an interface do not); a lock that does not show what opens it scores 0.
12. Design: across the pictures, the game teaches by doing: the first picture of play asks for one simple action with nothing dangerous near, later pictures add one new thing at a time, and every danger or challenge is visible before it must be answered.
13. Buttons: every on-screen hint matches what the button does; no picture shows a restart, quit or a deleted save that a single press could have caused (no "press START to restart").

Then write, in this order:
FIXES: the 3 changes that would improve the game most, most important first, each one sentence that names WHAT to draw or change and WHERE (for example "the hero is an 8 px square: draw a 20 px cat with ears and eyes and a paper ring"). Visual changes first (look, size, clutter, screens, feedback), then rules.
VERDICT: one sentence: would you keep playing this game, and why not.

At most 25 lines in all. Do not write code.
```

## Rubric
The builder scores itself with this table. Its numbers differ from those of the critic prompt.

| # | Item | 2 = | If low |
|---|---|---|---|
| 1 | Identity | a stranger names the game and its goal from the title and 5 s pictures | the request is played down: redo the title and the first screen |
| 2 | Hook | the `-- hook:` is visible in picture 2 or 3 | too small or too late: move it into the first 20 s, make it larger |
| 3 | Silhouettes | player, enemies, pickups differ when imagined filled black; each has a detail | `art.md` recipes 1, 2, 4: `hmirror`, `outlined`, eyes, one detail outside the body |
| 4 | Size | characters 20 to 40 px, nothing important under 8 px, the field uses the screen | `chunky`, draw larger |
| 5 | Clean field | half or more is paper; no ink on ink; no text over a pattern; no moving dither | drop the background dither, paper ring, HUD in a band (recipes 1, 11) |
| 6 | Direction | the pictures match one look: one outline width, one drawing style | one recipe per surface (hatching 7, big shapes 9, night 10) |
| 7 | Life | with no input 3 or more things move (`screen` twice 30 frames apart) | idle bob, a background layer, a blinking prompt, slow particles |
| 8 | Feedback | around a hit, 2 or more layers (particles, popup, flash, shake); every action has a sound, and the main sounds and the level-clear tune are made for this game, not stock | short.md "Feedback" |
| 9 | Screens | title: big name, motion, best, blinking prompt; game over: score or progress, best, new best, a pause before restart; no help screen or button list drawn by the game | recipe 12 for the title, short.md "Screens" |
| 10 | Tells | none of: a figure that faces away from the way it moves; text on the picture with no solid backing under it; light and shadows from more than one direction; a world pixel drawn over the HUD; a character that is a rectangle, circle or letter; objects under 12 px; the score in font 0 as the whole HUD; a title of small text on empty paper; "GAME OVER" over the last frame; random pixel stars redrawn per frame; a dithered moving object; things that pop in without a sound; a screen where nothing moves; the ai.md example game renamed; the same large effect on every event; a generic dodger or shooter for a named request | fix the tell named |
| 11 | Fair | nothing hurts in the first 2.5 s; every attack is warned 10 frames ahead; the cause of death is visible | `genres.md` "Timing" |
| 12 | Tech and fields | PASS, no warnings; `-- how:` and `-- controls:` true, no goal or story, every button the game reads named; chip worst frame under 33 ms (`report`) | fill the header; sprites built once, no per-pixel loops |
| 13 | No text | pictures, icon bubbles, places and sound speak; no string over 5 words (except a demake's original text); every lock shows what opens it; no "long sentence in game text" warning | short.md "No text" |
| 14 | Design | short.md "Design": step 1 costs nothing to fail; each step adds at most one mechanic, met alone before it is mixed; nothing gets harder before its easier form is beaten; every challenge is seen before it is due; the `-- design:` lines exist | write the `-- design:` lines, give each mechanic a step of its own |
| 15 | Content | counts of enemies, items, levels and parts match the original's inventory (a demake) or the play time the game needs | short.md "Design" 9: variants of what works |
| 16 | Music | a track per area, mode or phase, each 1 to 3 min with sections; `tiny9 check` music lines show the lengths (a demake: the original's tracks for those places) | short.md "Music" |
| 17 | Signature moment | (a demake) the original's scene-change moments are there, in motion, with its working HUD; (any game where it fits) one moment where the world visibly changes scale, view or state | demake.md "Signature moments" |
| 18 | Buttons | each button does what its hint says; losing the game itself (restart, quit, new game over a save, deleting a save) never on one press | a confirm screen for those; restart only from the console menu |

A score of 0 on items 1, 2, 9 or 12 of this table means the game is not ready to send: fix it first. Judge "controls" by item 12 and the header text, never by whether the game draws a button list: it should not.

## Chat only (the user has no tools, only the chat and the game)
You cannot run the game, so do round 1 in your head: picture the title, second 5 and the game over at the real size, check them against short.md and this rubric, fix the code, answer, and end with the one line asked for in short.md. The user takes the screenshots and passes the critique back:
1. Open the game on the console page and take screenshots of the title, about 10 seconds into play, and the game over (a phone screenshot, or `shot` in the `?debug=1` panel).
2. Open a **new chat** with the strongest model you have (it does not need the code); paste the critic prompt above with your request filled in, and the screenshots.
3. Copy the critic's answer into the chat that wrote the game, with this line:

```text
An outside critic who has not seen the code looked at screenshots of your game and wrote the critique below. Fix the game by its FIXES, most important first, keep it the game I asked for, and send the WHOLE file again in one code block.
```

A game that fails to start: paste the error text the page shows ("Copy for the AI" button) into the builder chat instead. Two or three rounds are enough.
