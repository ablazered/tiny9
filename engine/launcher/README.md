# Launcher

Tiny9's console shell is a Lua cart with the id `launcher`. Only this program can call the `sys_*` functions.

## Main screen

Groups are on the left, with the selected group's games beside them. The right pane shows the group description or the game's card.

Press Right or A to browse a group's games, Left or B to return to the groups, and A to play. Press X for "Details", where you can read about the game, check installed versions, roll back to an earlier version or delete it.

Press MENU for the system menu, to which the launcher adds "Shortcuts" (on a device with a MENU button), "Storage" and "About this console".

## Groups

Groups come from the catalog in this order. Empty groups are skipped.

1. Recent: up to 8 games from your history.
2. My games: games you installed yourself (layer 0).
3. Featured: cart ids in `FEATURED`, in their listed order, followed by carts from the shelves in `FEATURED_SHELVES`, sorted by name.
4. Shelves (one per tag, TLV 0x06) and platforms (one group per platform) in the order of `SHELF_ORDER`: the names before `*`, every other group by name, built-in programs without a tag ("Other"), the names after `*`.
5. Add a game: a file, Wi-Fi, sound. Only the ways that the device has (`sys_add_can`) are listed, and the group is left out when there are none.

A platform is a WASM program that opens files or that data carts refer to by name. The platform itself is hidden from the game list. Data carts read by a Lua program with `data()` appear only on the "Storage" screen.

A cart's layer determines where it appears and whether it can be deleted (see `SYS_BUILTIN` and "Layers" in `docs/cart.md`).

- Layer 0: carts you installed yourself.
- Layer 1: system carts, which can't be deleted.
- Layer 2: carts supplied with the device image. These can be deleted and appear on shelves, but not in "My games".

## Game cards and icons

A 16x16 cart cover is used as the game's icon. Otherwise, the platform's icon is shown. Data carts and the games on the Arduboy and Playdate shelves always have their platform's icon. The icon of a game in `games/` is the `icon.png` next to its `pack.sh`. To pack a cover at this size, use `tools/pack.py --cover-size 16x16 --cover-method thresh`.

Group descriptions are under `group_desc` in `04_pane.lua`.

## Where to open the file?

You get this list when a file is supplied without a program to open it. See "User files" in `docs/cart.md` and [docs/play.md](../../docs/play.md).

Only installed programs with an `opens` record, a group of their own and support for your board are in the list. Programs whose `opens` record has the file's extension are first, and your choice for each extension is saved. The file is installed as a data cart of the chosen program.

## Added games

After you add a game or a new version of one, you get the question "Start it now?". After several, "My games" is opened. Games of the page and of the device's image are not announced.

## Source files

Files in `parts/*.lua` are joined in filename order into a single Lua source file.

| Files | Purpose |
| --- | --- |
| `00_data` | The catalog and groups |
| `01_save` | The save: history, program choices for file extensions and which of your games were already seen |
| `02_*` and `03_rows` | Drawing routines and rows |
| `04_pane` | The right pane |
| `05_*` | Main screen |
| `06_*` to `10_open` | "Details", "Shortcuts", "About this console", "Storage", "Receive by sound", the rows of the system menu and "Where to open the file?" |
| `11_new` | "Start it now?" for the games you add |

`web/build.sh` appends the `FEATURED`, `FEATURED_SHELVES` and `SHELF_ORDER` tables to the Lua source and embeds the cart in the web page.

## Languages

Launcher strings are written in Russian inside `tr("...")` (`sys_tr`). The English text is in `core/lang_shell.inc`. Add translations to `core/lang_shell*.inc`.

Run `tests/check_lang_shell.py` to check for missing or extra translation rows.

## Memory and tests

Boards with less than 224 KB of Lua heap (`LUA_LAUNCHER_HEAP_KB` in `boards/tools/board_emit.py`) use the C shell in `core/shell_c*.inc`. Both shells have the same group order, buttons and save data. The C shell is text only, without icons or the right pane.

Run the tests with `engine/tests/run.sh`. Those of the Lua launcher are in `engine/tests/test_shell.c` and those of the C shell in `engine/tests/test_shell_c.c`.
