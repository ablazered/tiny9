# Pole Chudes (Wheel of Fortune)

The Russian version of Wheel of Fortune ("Поле чудес"), a port of the DOS game by Vadim Bashurov (Вадим Башуров, POLE2.EXE, 1993), which was played all over the former USSR in the 1990s. Three players spin the wheel, guess the letters of a hidden word and play for prizes in 8 rounds. The game itself is in Russian, as the original.

## Controls

| Button | Action |
|---|---|
| LEFT / RIGHT | choose: the number of players on the title screen, spin or say the word, a letter on the tape, a cell for the PLUS sector |
| A | confirm, skip a pause, name the letter under the hand |
| START | start the game from the title screen |

On the title screen, choose how many people play. One person sits in seat 2, and two people share the buttons. With no people, the computer plays for all three.

You type your name and the whole word on the on-screen keyboard of the console. To switch the layout to Cyrillic, press the last key of the page with digits and signs. Ё counts as Е. To name one letter, move the hand along the tape with the alphabet, which has 32 letters without Ё, as in the original.

## What is different

- The picture is black and white and smaller: the original has a screen of 640x350 in 16 colors. Small pictures that lost their shape are drawn again.
- You play with the buttons of the console instead of a keyboard and a mouse.
- The table of best scores is kept in the save of the game. After it the game starts again, while the original exits to DOS.

## Build

With `sh pack.sh` you join the files in `parts/` and pack the cart. Run the tests with `sh test.sh`.

## Rights

The pictures, the 686 words with their topics, the first table of best scores and the texts on the screens are © Vadim Bashurov, 1993, from the game "Поле Чудес" (POLE2.EXE).

The port is published with the permission of Vadim Bashurov (December 2026).

The rules come from `fersatgit/Pole2` (https://github.com/fersatgit/Pole2, Unlicense), a version of the game in Delphi made from the disassembled original. The pictures, the words and the table were extracted from the original by `DenisSergeevitch/pole-chudes-2` (https://github.com/DenisSergeevitch/pole-chudes-2, code under MIT, data © Bashurov).
