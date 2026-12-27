# Versioning

A cart written for Tiny9 1.0 runs on the 1.0 engine and all later versions.

From 1.0 on the specification changes only by additions. New games and platforms are distributed as carts.

## Frozen at 1.0

| What | Where | Frozen as |
|---|---|---|
| Cartridge format | `docs/cart.md`, `engine/core/cart.h` | Format version 1 (the loader checks the `version` byte first and returns `TOO_NEW` for larger values), fixed header, flags, existing record tags in 0x00-0x7F, identity rules and body layouts |
| Program API | `engine/tools/api.def`, `docs/api.md`, `engine/include/tc_api.h` | Name, argument order and kinds, result and meaning of each existing Lua global and WASM import `env.*`. `engine/tests/check_api_names.py` checks the list. `realcolors`, `PAL_COLOR` and `PAL_RGB565` are for debugging and can change |
| WASM program contract | `docs/cart.md`, `docs/platforms.md` | The exports `init update draw` (or `run`), `cart_buffer`, `cart_start`, `cart_file` |
| Shared instruments | `engine/tools/instruments.def`, `docs/api.md` | Names and bytes of each instrument |
| Board file | `boards/README.md`, `docs/boards.md` | Keys in all three sections (`limits`, `chip`, `hardware`), their types and meaning, button names, panel types in `boards/panels.json` and chip file keys |
| Chip model semantics | `engine/core/board.h`, `boards/chips/*.json` | Meaning of the nine `ns` cost coefficients in a chip file (`engine/core/board.h`). A frame costs the time it takes on the chip, with the second core counted as specified by the board |
| Page address parameters | `docs/play.md` | `?cart=<key>`, `?board=<id or address>`, `?embed=1`, `?debug=1` and the share link `#cart=...`. Testing parameters such as `?shell=`, `?native=`, `?run=` and `?src=` aren't frozen |

## How the engine grows

Functions, header records and so on can be added, while existing entries keep their names and meaning.

New features are declared in the cart header, and older engines reject such carts with `TOO_NEW`.

### The engine version

The engine version of Tiny9 1.0 is 1. It is a separate counter, `TC_ENGINE_VERSION` in `engine/core/cart.h`, for the additions a cart can depend on.

Read it with `engine()` in Lua or the `engine_version()` import in WASM.

Run `tiny9 check` to find the engine version a cart needs. At installation and launch, the loader (`tc_cart_parse`) checks the header's `min_engine_version` and rejects carts that need a newer engine.

The packers (`engine/tools/pack.py` and `tiny9 pack`) set `min_engine_version` to the highest applicable value:

| Reason | Value |
|---|---|
| Any cart | 1 |
| Each `api.def` name the program uses | Its `@N` |
| Each shared instrument that a Lua program names (`@guitar` in its text, in a tracker grid or in an XM song of its blobs) | Its `@N` in `engine/tools/instruments.def` |
| `--min-engine N` | N |

All names of 1.0 are `@1`.

In a WASM program the names are its `env` imports. In a Lua program they are the global names in the program and all its `.lua` parts. A local variable or table key named after an engine function counts too, so the version can be higher than needed.

The packer doesn't look for instrument names in a WASM module. Pack a WASM cart that uses instruments added after 1.0 with `--min-engine N`.

### Board requirements

A compatible engine version isn't enough, because the launcher also checks the `needs` record (tag 0x02) against the board's screen size, Lua heap and code pool (`TC_LAUNCH_NO_SCREEN`, `NO_MEMORY`, `NO_RUNTIME`).

## Extending the specification

### Lua functions and WASM imports

Add entries at the end of `api.def`, just before `group sys`. Their order determines the host table layout for machine-code carts.

Document each function or import and assign the introducing engine version as `@N`. A missing `@N` rejects the line and fails `engine/tests/run.sh`. Raise `TC_ENGINE_VERSION` to N if needed.

A cart's machine code calls the engine through this table (`TC_AOT_API_COUNT` functions in `engine/aot/api_host.h`). It runs on every engine whose table is at least as long as the one it was built for, so machine code built for 1.0 keeps running on later engines. On an engine with a shorter table the program runs on wasm3. See [`engine/aot/README.md`](../engine/aot/README.md).

### Hand-written Lua globals

Most Lua globals are defined in `engine/tools/api.def`. Hand-written functions such as `hints` and `engine`, along with the PICO-8 layer, use `engine/tools/lua_names.def`. Assign each new global the `TC_ENGINE_VERSION` of its introducing release.

`pack.py`, `tiny9 pack` and `tiny9 check` use both lists. `engine/tests/check_api_names.py` fails when a global function is in neither, except for Lua base library functions.

### Shared instruments

To add an instrument, put its file in `engine/instruments` and its line at the end of `engine/tools/instruments.def`, with the introducing engine version as `@N` and the CRC-32 of the file. Raise `TC_ENGINE_VERSION` to N if needed. All 50 instruments of 1.0 are `@1`.

A released instrument keeps its name and its bytes, so a changed sound gets a new name. `engine/tests/test_instruments.py` compares the files with the list.

The set is in the `carts` partition of a device and not in the firmware. Update both when an engine version adds instruments.

### Cartridge format

Each new header record needs its own tag. A record required for correct execution gets a tag from 0x40 to 0x7F, and every engine from 1.0 on rejects a cart with an unknown tag of that range with `TOO_NEW`. Other records get a tag from 0x00 to 0x3F, which older engines skip. See "Critical records" in [`cart.md`](cart.md).

Increment the cartridge format version only for a format older engines can't read at all. The `version` byte is checked first.

### Board files

Keep existing keys. New keys must be optional, with old board files retaining their behavior.

## What the version checks do not cover

- Lua constants can be checked against `@N`. In WASM, the compiler embeds values from `tc_api.h` directly in the module. The packer cannot raise `min_engine_version` for constants added after 1.0. Introduce such a constant with a function required to use it, or pack with `--min-engine N`.
- `has(name)` answers only for the parts listed under `has` in [`api.md`](api.md). It doesn't check individual functions, and the list isn't extended with every release.
- Board files have no version field. The generator (`boards/tools/board_gen.py`) rejects unknown keys, so it must be at least as recent as the newest key in the file.
- `tiny9 --version` prints the version of the command-line tool. It is the version of the Tiny9 release, for example 1.0, and says nothing about `min_engine_version`.

## What can change

Anything outside the table can change: the internals of `engine/core`, the hooks a host implements (browser, firmware or a new port), firmware, build scripts and so on. This includes the page's default board and board file status (`verified`, `documented`, `unverified`).

Repeated measurements may change chip file numbers or prices in the cost functions (`engine/core/gfx_cost.h`), provided their meaning stays the same. A cart close to its budget may change from "fits" to "does not fit" in `tiny9 check` or the launcher.

Engine speed improvements are allowed. A slowdown that puts a previously fitting cart over budget breaks compatibility.
