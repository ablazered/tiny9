# Night Shift

A street race at night after rain. You begin with one of three cars, win money in races, buy parts and beat six rivals: Duke, Tessa, Big Lee, Mina, Falk and Varga. The four tracks are in one city with a tower, a Ferris wheel, a harbor and a bridge.

## How to play

- Brake before the bend, then let go and turn. The faster you go, the wider the car runs.
- The hand brake turns the car round in a tight bend. A slide through a bend fills the nitro, and so does a close pass by an oncoming taxi.
- The rivals drive by the same rules as you and never get faster because you are ahead.
- In CAREER you race each rival alone. You get money for every place in a street race, and a little even when you lose to a rival. In the garage you can see what a part adds before you buy it. After Big Lee you can buy the parts and the body of a supercar, which goes over 320 km/h, and three more rivals wait.
- QUICK RACE has every track in both directions, three cars and three levels. ALONE is a race against your own best lap.

The career is saved after every purchase and every finish. If you leave a race, you get nothing for it and lose nothing.

## Controls

| Button | In a race |
|---|---|
| A | gas |
| B | brake, then backwards |
| X | nitro |
| Y | hand brake |
| left, right | steer |
| up, down | gears, with GEARS - MANUAL |
| START | pause |

With GAS - AUTO the car drives by itself and A is the nitro.

## Screens

You need a screen of 240x168 or more. The game is drawn for 400x240 and 400x300.

## Build

Run `sh pack.sh` to build the C source in `src/` and get two cartridges in `engine/build/carts`: `night-shift.t9` is the program, `night-shift-city.t9` is the city from `data/city.dat`. You need both. Run the tests with `sh test.sh`. On a board the program needs machine code (`engine/aot/README.md`), and the board has to be an ESP32-S3 with PSRAM.

## Rights

Night Shift is an original game. Code, pictures, sounds and music were made for this repository and are under the MIT license of the repository (`../../../LICENSE`), the same as the engine. The cars and the drivers are invented. The letters are drawn with the fonts Orbitron and Rajdhani (SIL Open Font License 1.1, `licenses/`).
