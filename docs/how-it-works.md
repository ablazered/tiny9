# How it works

Tiny9 has one engine core, written in C (`engine/core`). It is compiled into the web page, into the firmware for ESP32 boards and into the `tiny9` command-line tool, so a game runs on the same code in all three.

## From a game to the screen

```mermaid
flowchart TD
    lua["Game in Lua<br>main.lua"] --> pack
    c["Game in C<br>main.c"] -->|compiled to WebAssembly| pack
    pack["Packer<br>pack.py or tiny9 pack"] --> cart["Cartridge .t9<br>header and compressed program"]
    cart --> launch["The core reads the header<br>and unpacks the program"]
    launch -->|Lua| rl["Lua 5.4"]
    launch -->|WebAssembly| rw["wasm3, or the browser's own engine,<br>or native code on ESP32-S3"]
    rl --> api["Engine functions<br>drawing, sound, input, saves"]
    rw --> api
    api --> fb["1-bit framebuffer<br>and PCM audio"]
    fb --> out["Browser page, board display<br>or PNG files"]
```

1. **The game** is a Lua file with `_update` and `_draw`, or a C program that exports `init`, `update` and `draw`, and both call the same engine functions. You can see how to start in [Write a game](make-a-game.md) and find the functions in [the API](api.md).
2. **The cartridge** is one `.t9` file: a header with the name, the kind of program and what it needs, then the compressed program. A Lua game is stored as source text, a C game as a WebAssembly module. The bytes are described in [the cartridge format](cart.md).
3. **Launching** is in `engine/core/launch.c`. Lua programs run in Lua 5.4 (`run_lua.c`). WebAssembly programs run in wasm3 (`run_wasm.c`). Heavy ones can run faster: the page can use the browser's own WebAssembly engine, and a cartridge can contain [AOT-compiled native code for the ESP32-S3](../engine/aot/README.md).
4. **The functions** shared by Lua and WebAssembly are declared once, in `engine/tools/api.def`. The bindings and the C header `engine/include/tc_api.h` are generated from that file.
5. **The picture** is drawn into the 1-bit framebuffer of the core. The page copies it to a canvas, the firmware sends it to the display, and in `tiny9` it is saved as PNG.

The menu with the list of games is a Lua cartridge too: [the launcher](../engine/launcher/README.md). Boards with little memory have a simpler menu written in C (`engine/core/shell_c.inc`).

## What is built from what

```mermaid
flowchart TD
    core["engine/core<br>with Lua and wasm3"] --> page["Web page<br>web/build.sh"]
    core --> fw["Firmware<br>firmware/t9/build.sh"]
    core --> cli["tiny9 tool<br>cli/build.sh"]
    carts["Cartridges<br>games, examples, emulators, launcher"] --> page
    carts --> full["Flash image with games<br>firmware/t9/full.sh"]
    fw --> full
    boards["boards/*.json and boards/chips/*.json"] --> gen["boards/tools/board_gen.py"]
    gen --> fw
    gen -->|catalog of boards| page
    gen -->|catalog of boards| cli
```

- **The page.** `web/build.sh` compiles the core to WebAssembly and packs the cartridges. `web/assemble.py` puts them, the scripts and the styles into one file, `web/dist/index.html`, which also works without a network connection.
- **The firmware.** `firmware/t9` is an ESP-IDF project around the core. `boards/tools/board_gen.py` turns the JSON file of a board into the pins, memory limits and settings of its build ([boards](boards.md)). `engine/panels` converts the picture to the format of each display. `firmware/t9/full.sh` adds the cartridges and writes one flash image ([flashing](device.md)). Partitions, saves and power are described in [firmware internals](device-internals.md).
- **The tool.** With `tiny9` you can run a game headless, save screenshots, estimate its speed on the chip and pack it ([commands](../cli/README.md)).

## Emulators

An emulator is an ordinary WebAssembly program that uses the same API as a game, and a ROM is a data cartridge for it. The core has no code for a particular old machine. Arduboy games are compiled from their sources, and Playdate games run from their Lua sources on a compatibility layer. See [emulators and compatibility layers](platforms.md).
