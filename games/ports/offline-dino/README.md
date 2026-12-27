# Offline Dino

A port of the dinosaur game on the offline page of the Chromium browser. Run, jump over the cactuses and duck under the birds. The run gets faster, and night falls every 700 points. The best score is saved.

Two can play on one device: choose "2 players" on the first screen. The second dinosaur is an outline. Whoever crashes slides out of the picture, and the run goes on until the last one falls. Each mode has its own best score.

## Controls

| Button | One player | Two players: first | Two players: second |
|---|---|---|---|
| jump | A, B or up | up | A |
| duck | down | down | B |

Hold the jump button for a higher jump. Down in the air makes the dinosaur fall fast. START after a crash begins the next run at once. "1 or 2 players" in the system menu goes back to the first screen.

## Screens

The game needs a screen of 240x160 or more. For the 128x64 boards there is a smaller cart for one player with pictures of half the size and no sound.

## What is different

- On a screen narrower than 600 pixels the run starts slower.
- The night comes in from the right. The original fades to a negative picture.

## Build

With `sh pack.sh` you pack the cart for the large screens and the one for the 128x64 boards from the same `main.lua`: lines that end with `--BIG` are only in the large cart, lines that start with `--SMALL` only in the small one. The small cart has to stay within 4096 bytes.

## Rights

The rules, the numbers and the pictures come from the game in the source of Chromium (https://github.com/chromium/chromium, `components/neterror/resources`), © The Chromium Authors, under the BSD license in [LICENSE](LICENSE). The files the port was made from are in `orig/`. The code of the port is under the MIT license of the repository. The port is not made or endorsed by the authors of Chromium.
