# Music

A player for tracker modules (MOD, XM, S3M) that runs as an ordinary Tiny9 program. The sound comes from the engine's module player (`music_module`, ibxm).

See [docs/platforms.md](../../docs/platforms.md) for the buttons and what the screen shows.

## Modules

The modules of `games.json` are downloaded and packed with `tools/music_build.py`, one data cart per module. An entry with `file` instead of `url` is read from this folder.

`modules/mountain-king.xm` is "In the Hall of the Mountain King", Edvard Grieg's theme arranged for Tiny9 (MIT). Its credits are in the instrument names, as is usual in XM. 4 samples come from "dovregubbens chip" by Mikromission (Øystein Roghell, 1994), whose module says "use anywhere !!".

## Cart body

A module opened directly is the body as it is. A cart of the set has the body `"T9MU"`, u32 module length, u16 notices length, u16 list length, the module, the notices (UTF-8 lines: the cart name, the author, the source, the license as the source states it, then notes), and the list (the cart names of the set, one a line). LEFT and RIGHT select the module before and after it in the list.

## Limits

- A module is at most 512 KB and takes 1.7 to 6.1 times its size when decoded. On an ESP32-S3 board there is room for about 1700 KB decoded. For a module that does not fit you get "out of memory for this module".
- The level meters are derived from the notes, because the engine gives no level per channel.
- The view shows at most 32 channels. It times the first 16384 rows of a tune, and after that the last timed row stays on the screen until the tune starts again.
