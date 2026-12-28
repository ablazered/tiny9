<p align="center"><img src="docs/img/logo.png" width="400" alt="Tiny9"></p>

<p align="center"><sub><a href="README.ru.md">Русская версия</a></sub></p>

<p align="center"><b>A free, open-source 1-bit game engine that runs on ESP32 boards and in your browser.</b></p>

<p align="center">
<a href="https://ablazered.github.io/tiny9/">Play</a> ·
<a href="ai/README.md">Make a game</a> ·
<a href="docs/README.md">Docs</a> ·
<a href="https://github.com/ablazered/tiny9/releases">Releases</a>
</p>

<p align="center">
<a href="https://github.com/ablazered/tiny9/actions/workflows/ci.yml"><img src="https://github.com/ablazered/tiny9/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
<a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-1e1c1c" alt="MIT license"></a>
<a href="#sloppify"><img src="https://img.shields.io/badge/slop-100%25-1e1c1c" alt="slop: 100%"></a>
</p>

<p align="center"><a href="https://ablazered.github.io/tiny9/"><img src="docs/img/trailer.gif" width="640" alt="Tiny9 games on the device: Kerbal Space Program, Lidslide, The Binding of Isaac, Doom with Freedoom, Sundial Isles, Night Shift"></a></p>

<p align="center"><a href="https://ablazered.github.io/tiny9/"><img src="docs/img/play.png" width="320" alt="Play in the browser"></a></p>

Tiny9 is a little engine I made for playing black-and-white games on an ESP32. It's the sort of cheap chip you might find in a smart plug, and it turns out you can play 3D games on one and even emulate old consoles.

You can write your own games in Lua or C, or get a chatbot to do it for you. I've kept the API close to PICO-8's (minus the price tag), so much of it is already familiar to language models.

If you don't have an ESP32 handy, you can try the very same engine in your browser. Click any of the pictures below to play.

<p align="center">
<a href="https://ablazered.github.io/tiny9/?cart=night-shift"><img src="docs/img/games/night-shift.png" width="32%" alt="Night Shift"></a>
<a href="https://ablazered.github.io/tiny9/?cart=captcha-the-flak"><img src="docs/img/games/captcha-the-flak.png" width="32%" alt="Captcha the Flak"></a>
<a href="https://ablazered.github.io/tiny9/?cart=ksp"><img src="docs/img/games/ksp.png" width="32%" alt="Kerbal Space Program"></a>
<a href="https://ablazered.github.io/tiny9/?cart=rogue"><img src="docs/img/games/rogue.png" width="32%" alt="Rogue"></a>
<a href="https://ablazered.github.io/tiny9/?cart=sundial-isles"><img src="docs/img/games/sundial-isles.png" width="32%" alt="Sundial Isles"></a>
<a href="https://ablazered.github.io/tiny9/?cart=lidslide"><img src="docs/img/games/lidslide.png" width="32%" alt="Lidslide"></a>
<a href="https://ablazered.github.io/tiny9/?cart=isaac"><img src="docs/img/games/isaac.png" width="32%" alt="The Binding of Isaac"></a>
<a href="https://ablazered.github.io/tiny9/?cart=pole-chudes"><img src="docs/img/games/pole-chudes.png" width="32%" alt="Wheel of Fortune (RU)"></a>
<a href="https://ablazered.github.io/tiny9/?cart=reversi"><img src="docs/img/games/reversi.png" width="32%" alt="Reversi"></a>
<a href="https://ablazered.github.io/tiny9/?cart=vlak"><img src="docs/img/games/vlak.png" width="32%" alt="Vlak"></a>
<a href="https://ablazered.github.io/tiny9/?cart=ballerburg"><img src="docs/img/games/ballerburg.png" width="32%" alt="Ballerburg"></a>
<a href="https://ablazered.github.io/tiny9/?cart=freecell"><img src="docs/img/games/freecell.png" width="32%" alt="FreeCell"></a>
</p>

<p align="center"><sub><a href="games/">More games</a></sub></p>

Try this with a kid or a friend who has an idea for a game. They make up the rules, you type them into a chatbot, and a few minutes later you're both playing their game. And if you're into soldering, you can go ahead and [build an actual physical console](docs/device.md#what-you-need) to play it on.

## Specs

- **Graphics:** sprites, tilemaps, particles, raycasting (like Wolfenstein 3D), heightmap terrain, textured 3D models, dithering for shades of gray
- **Movement:** tweening, collision detection, pathfinding
- **Sound:** 8 voices for sound effects, up to 16 music tracks, tracker modules (MOD, XM, S3M), MML and 50 built-in instruments
- **Languages:** Lua 5.4 or C compiled to WebAssembly
- **Emulators:** Game Boy, NES, Sega Master System and Game Gear, Neo Geo Pocket, ZX Spectrum and CHIP-8, plus Sega Mega Drive (Genesis) in the browser (an ESP32 is too slow for that one)
- **Display:** 1-bit, any size from 128×64 pixels. There are ready drivers for [some displays](docs/boards.md#example-boards), and you can [add your own](docs/boards.md#adding-a-display-type)
- **Controls:** D-pad, A, B, X, Y, START and SELECT, plus MENU on some boards
- **Chips:** ESP32, ESP32-S3 and ESP32-C3 ([tested boards](docs/device.md#what-has-been-tested))
- **Runs Doom:** Yes

## Make a game

Paste this into a chatbot or a coding agent, replacing the cat with whatever you'd like to play.

```
Read https://raw.githubusercontent.com/ablazered/tiny9/main/ai/skill/make-tiny9-game/SKILL.md
and make me a Tiny9 game: you are a cat, and you have to knock everything off the shelves before your human wakes up.
```

If you're using a chatbot, paste the Lua code it gives you into the [web player](https://ablazered.github.io/tiny9/) and press Run. Tiny9 checks the code before launching the game, and if it spots a problem, click "Copy the report for the AI" and paste the report back into the chat.

If you're working with a coding agent, it can install the `tiny9` command-line tool and use it to check the game and capture screenshots as it goes, saving you all that copying and pasting.

This is the workflow I had in mind when I designed Tiny9. The link in the prompt leads to [detailed instructions for language models](ai/skill/make-tiny9-game/SKILL.md), which I tested on models that had never seen Tiny9 before. The functions you need for most games are documented in [one file](ai/ai.md), short enough to fit in a prompt, and I've made the engine fairly forgiving of the sort of mistakes language models tend to make. You can get away with `x++` and `&&`, for instance, even though neither is valid Lua, and a game can still run if the chatbot's reply gets cut off just before the final `end`. If there's a call to a function that doesn't exist, it's skipped, and you'll find an alternative in the report.

Finding out whether the game is any fun is still up to you. As the saying goes (not), the proof of the slop is in the playing.

You can read more in [Making a game with AI](ai/README.md), and if you'd rather write the code yourself, [docs/make-a-game.md](docs/make-a-game.md) starts with a short example.

## Put it on an ESP32

For the more demanding games, you'll need an ESP32-S3 board with 16 MB of flash and 8 MB of PSRAM (you can get one for a few dollars), a small screen and some buttons. A simpler ESP32 board will do for small Lua games. See [what you need](docs/device.md#what-you-need). And if there's no driver for your display yet, you can [add one](docs/boards.md#adding-a-display-type) or ask a coding agent to do it.

Download the firmware for your board from [Releases](https://github.com/ablazered/tiny9/releases) and [flash it](docs/device.md#flash-a-release) using Chrome or Edge. **This erases everything on the board.** You can then add your own games [over Wi-Fi](docs/device.md#files-over-wi-fi).

The web player runs the actual engine compiled to WebAssembly, without emulating the ESP32, so by default the games aren't limited to the speed of the chip. If you'd like to see roughly how fast a Lua game would run on a board, open Settings and set "CPU load" to "like device".

## Build it from source

You'll need `sh`, Git and Python 3 with `venv` and `pip`.

```sh
git clone https://github.com/ablazered/tiny9
cd tiny9 && ./t9 build
```

Then open `web/dist/index.html` in a browser. The `tiny9` command-line tool is in `cli/dist/`. To build the firmware, see [Build it yourself](docs/device.md#build-it-yourself).

## Trailer

https://github.com/user-attachments/assets/3145a66d-d38e-4ba3-8cf1-90fa6bc2ac30

## Sloppify!

Tiny9 is a tiny game engine designed around the way language models write code - and an LLM is, as they say, just a glorified T9. Hence the name.

Naturally, I had it write the engine as well. I decided what the engine should do and how it should work, and kept refining the design as I played my way through build after build, without ever reading a single line of its code.

## Special thanks

- [Vadim Bashurov](https://bashurov.net), who made "Поле чудес" (Russian Wheel of Fortune), a 1993 DOS game played all over the former USSR. The [port](games/ports/pole-chudes/) is here with his blessing
- [Denis Shiryaev](https://shir-man.com), whose [pole-chudes-2](https://github.com/DenisSergeevitch/pole-chudes-2) inspired that port
- [Eckhard Kruse](https://www.eckhardkruse.net), who made [Ballerburg](https://www.eckhardkruse.net/atari_st/baller.html), a 1987 Atari ST game and a cult classic in Germany, and kindly let me share a [port](games/ports/ballerburg/) of it
- Joseph White, who made [PICO-8](https://www.lexaloffle.com/pico-8.php)
- [Miroslav Němeček](https://www.breatharian.eu/sw/vlak/index.html), who made Vlak and lets others share and port his games
- Everyone whose code ended up in the training data

The authors of the other games, emulators, fonts and libraries used here are credited in the [third-party notices](THIRD-PARTY.md).

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). To report a vulnerability, see [SECURITY.md](SECURITY.md).

## License

Tiny9 is released under the [MIT License](LICENSE). Third-party code and data retain [their own licenses](THIRD-PARTY.md).

- **Emulators.** The repository contains no commercial ROMs. The console and computer games in the web player are homebrew that may be distributed for free.
- **Ports** (`games/ports/`) are based on code and data that the authors released or gave permission to use.
- **Demakes** (`games/demakes/`) are free, unofficial fan versions of commercial games. The names, characters and music of the originals belong to their owners.
