# Cartridge format (.t9, version 1)

A cartridge is one file that holds a game or its data. Its name ends in `.t9`. A file is a cartridge when its first four bytes are `TCRT`, whatever its name. The loader is `engine/core/cart.h` and `engine/core/cart.c`. The packer is `engine/tools/pack.py`. The `tiny9` tool (`tiny9 pack`) and the web page write the same format.

All numbers are little-endian.

## Header

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0 | 4 | magic | `TCRT` |
| 4 | 1 | version | 1. Less than 1 is `BAD_FIELD`, more is `TOO_NEW`. Checked right after the magic, before anything else. |
| 5 | 1 | type | 1 = WASM program, 2 = Lua program (UTF-8 source), 3 = data for another program. 0 is `BAD_FIELD`, above 3 is `TOO_NEW`. |
| 6 | 1 | flags | Critical flags. Bit 0 (1): the body is raw deflate. Bit 1 (2): the body starts with a blob table (type 2 only, see Blobs). Bit 2 (4): deflate with the preset dictionary v1 (type 2 only, and only together with bit 0, see Preset dictionary). Bit 4 (16): the header holds a record the loader must know (see Critical records). Bit 5 (32): the body is a table of blobs, each compressed alone (type 3 only, no bit 0 or 1, see Data carts for a Lua program). Bit 6 (64): the body is read in ranges, never loaded whole, stored raw or, with bit 0, deflated in blocks (type 3 only, no bit 1, 2 or 5, see Ranged data carts and Blocks). Any other bit is `TOO_NEW`. |
| 7 | 1 | xflags | Optional flags. A loader ignores a bit it does not know. Bit 0: the program is too heavy for an interpreter, see Programs too heavy for an interpreter. Write 0 in the other bits. |
| 8 | 2 | min_engine_version | The lowest engine version that can run the cart. A value above `TC_ENGINE_VERSION` (1 in release 1.0) is `TOO_NEW`. `pack.py` and `tiny9 pack` write the largest of: 1, the engine version (`@N` in `engine/tools/api.def`) of every engine function and constant the program uses (Lua: the global names of its code and parts, WASM: the `env` imports), the engine version of every shared instrument its songs name (`engine/tools/instruments.def`), and `--min-engine N`, which can only raise it ([versioning.md](versioning.md)). |
| 10 | 2 | header_len | Bytes from the start of the file to the body: fixed part, strings and extension records. At least 27. |
| 12 | 4 | body_len | Size of the body in the file. |
| 16 | 4 | raw_len | Size of the body after inflating. Equal to body_len when the body is not compressed. |
| 20 | 4 | crc32 | CRC-32 (as in zlib) of the whole header (`header_len` bytes, this field counted as 0) followed by the inflated body (a cart with bit 6: the body as stored). |
| 24 | 1+N | name | Length (u8, at most 64) and UTF-8 text. |
| next | 1+N | target | Length (u8, at most 32) and ASCII `[a-z0-9_-]`. Type 3: the program that opens the data (`chip8`). Otherwise empty. |
| next | 1+N | program id | Length (u8, at most 32) and ASCII `[a-z0-9_-]`. Types 1 and 2: the id of the program (`breakout`). Type 3: empty. |
| next | to header_len | extensions | Records, see below. |
| header_len | body_len | body | The program or the data. |
| next | part length | machine code | Only in a WASM program with record 0x0D: the program as machine code of a chip, see Machine code. |

A program (type 1 or 2) needs a non-empty id and an empty target. Data (type 3) needs a non-empty target and an empty id. `pack.py` stores the body uncompressed when deflate does not make it smaller. `pack.py` and `tiny9 pack` take the id and the name of a Lua program from the lines `-- id:` and `-- name:` at the top of its source. The flags `pack.py --id` and `--name` override the lines.

Bytes after the cartridge (`header_len + body_len`, plus the part length of record 0x0D) are allowed. The loader does not read them. A caller that wants the file to be exactly one cartridge compares the length it has with `total_len` of `tc_cart_info`.

**Name.** Strict UTF-8: no overlong forms, no surrogates, nothing above U+10FFFF. These code points are refused: C0 controls (U+0000 to U+001F), DEL and C1 controls (U+007F to U+009F), the line and paragraph separators U+2028 and U+2029, the direction marks and overrides U+061C, U+200E, U+200F, U+202A to U+202E and U+2066 to U+2069, the byte order mark U+FEFF, and U+FFFE and U+FFFF.

## Extension records

Records follow each other until `header_len`. A record is `tag u8, len u16, data[len]`. A record that does not fit in `header_len`, or a rest shorter than 3 bytes, is `BAD_FIELD`. A loader skips a tag it does not know, except for tags 0x40 to 0x7F: those are critical, and the cart is `TOO_NEW` (see Critical records). The bytes of the extensions are part of the CRC.

| Tag | Record | Section |
|---|---|---|
| 0x01 | content version | Content version |
| 0x02 | needs of the program (screen, memory) | Storage |
| 0x04, 0x05 | help texts: how, controls | Help texts |
| 0x06 | shelf | Shelf |
| 0x07 | difficulty names | Difficulty |
| 0x08 | made with | Made with |
| 0x09, 0x0A | file extensions a program opens, extension of a user's file | User files |
| 0x0B | hint zone | Hint zone |
| 0x0C | cover picture | Cover |
| 0x0D | machine code of the program | Machine code |

Tag 0x03 is not defined. Tags 0x00 to 0x7F are given out by the project, one per value, in this file: 0x00 to 0x3F for records an older loader may skip, 0x40 to 0x7F for critical ones. Tags 0x80 to 0xFF are free for unofficial and experimental use. An extension must not change how the body is read: whatever a cart needs to run correctly goes through a critical flag (an unknown bit gives `TOO_NEW`), a critical record or a new format version.

### Content version

Tag 0x01. `len` 4, a u32 (`pack.py --version N`). No record means version 0. A record of another length, or a second record, is `BAD_FIELD`. The store compares versions (see Storage). Running a cart does not use it.

### Help texts

Tags 0x04 (how) and 0x05 (controls). Each holds `len` bytes of strict UTF-8, `len` at least 1. The line feed is allowed. Limits: how 480 bytes, controls 240 bytes. Each tag at most once. Breaking a rule is `BAD_FIELD`. A cart without the records has no help text and the "How to play" screen says so.

`how` is a list of short items, one per line, each at most 6 words. An item may start with a button glyph (`Ⓑ ring: dotted blocks turn solid`). The screen draws the lines as a list. `tiny9 check` warns about an item longer than 6 words.

The source is the leading comment lines of a Lua program: `-- how:` and `-- controls:` (rules in `ai/ai.md` and `ai/ai-advanced.md`). `pack.py` writes the records from them. `tiny9 pack` and the page do the same, byte for byte. `--how` and `--controls` of `pack.py` override the comment and are how a WASM cart gets its texts. Without a record in the header, a Lua program that starts with those comments gets them from its source when it runs. The header wins, field by field. A data cart (type 3) may carry its own texts, which the help screen then uses. Otherwise it uses the texts of its program.

The launcher shows the help of a cart without running it, reading only its header from the store. `TC_STORE_HDR_MAX`, the largest header, is 1280 bytes.

The grammar of `controls` is `BUTTONS=action`: buttons `left right up down a b x y start select dpad`, grouped with `/` or `+`.

### Shelf

Tag 0x06. The name of the shelf the cart stands on in the launcher, as plain text: strict UTF-8, one line, no control characters, 1 to 32 bytes (`Game Boy`, `DOS`, `Classics`). At most one record. Otherwise `BAD_FIELD`. No record means no shelf.

There is no identifier: the launcher groups by the text, trimmed, case-sensitive. The core does not use the shelf. The launcher reads it with `sys_text(i, SYS_SHELF)`, and the "About this game" window shows it.

The source is `pack.py --shelf "DOS"` or a line `-- shelf: DOS` in the leading comments of a Lua program (a continuation line has two or more spaces after `--` and is joined with a space). Text longer than 32 bytes is refused by `pack.py` and `tiny9 pack`. The page drops it and the core drops it and sets the `TC_HELP_SHELF` bit in `cut`. A record in the header wins over the comment.

### Difficulty

Tag 0x07. 2 to 5 level names, each 1 to 16 bytes of strict UTF-8 without control characters (no line feed, no tab), exactly one space between names, no space at either end, 64 bytes in all. At most one record. Otherwise `BAD_FIELD`. No record means the game has no difficulty setting.

The system menu shows a Difficulty line only if the header declares names and the program also uses `difficulty()` (the Lua source contains `difficulty(`, or the program has called it). Without names `difficulty()` returns 0. `tiny9 check` warns about a declared difficulty that is never read.

The source is the line `-- difficulty: easy normal hard` of a Lua program (names may be separated by spaces or commas, a continuation line has two spaces after `--`), or `pack.py --difficulty "easy normal hard"`. `pack.py` and `tiny9 pack` normalize the list and refuse a wrong one. The page drops it. The core drops it and sets `TC_HELP_DIFF` in `cut`. The header wins over the comment.

The host stores the player's choice under the key `diff:<id>`. The first run starts at the middle name, index `(n-1)/2`.

### Made with

Tag 0x08. One line of free text, 1 to 48 bytes of strict UTF-8 without control characters. At most one record. Otherwise `BAD_FIELD`. Example: `Example Model 1.0 (agent)`. No record means the "About this game" window has no "Made with" line.

The source is `-- made-with: Example Model 1.0 (agent)` in the leading comments of a Lua program (continuation lines are joined with a space), or `pack.py --made-with "..."`. Text over 48 bytes is refused by `pack.py` and `tiny9 pack`, dropped by the page, and dropped by the core with `TC_HELP_MADE` set in `cut`. The header wins over the comment.

### User files

Tags 0x09 and 0x0A make a program an emulator or interpreter for files that users own.

- **0x09 opens**, in a program cart (type 1): the file extensions the program opens, 1 to 8 names of 1 to 8 characters of `[a-z0-9]`, separated by one space, 64 bytes at most, at most one record. Otherwise `BAD_FIELD`. This is the only table from extension to program. The page, `tiny9` and the launcher of a device look in it, so a new program adds its extensions without any change to the engine. `pack.py --opens "gb gbc"`.
- **0x0A file**, in a data cart (type 3, otherwise `BAD_FIELD`): the one extension of the file, same shape as one name above, at most once. The body of the cart is the user's file as it is, not the body format of the program. `pack.py --type data --file-ext gb`.

**A file opens in the program the player chose, whatever its extension.** The `opens` list is a hint and a filter: a host lists the programs that declare the file's extension first and may offer every installed program that has an `opens` record. The launcher's row "Choose a file" asks the host for a file of any kind (`tc_host_pick_file()`, on a host whose `tc_host_can_pick_file()` is 1). A file given without a program that is not a cart (a dropped file, "Choose a file") goes to the launcher: the host keeps the bytes and calls `tc_file_offer(name)` (the page: the export `file_offer`, the name in the `pick_id` buffer), which ends the running program and starts the launcher. The launcher reads the name with `sys_file()` and answers with `sys_file_open(program_id)`: the host installs the file as a data cart of that program and the launcher launches it, or `sys_file_open(nil)` drops it (host hook `tc_host_file_open`, `engine/core/store.h`). The page's `tc.offerFile(bytes, name, programId)` takes the program when it is known, and the device assigns an uploaded file to the program that declares its extension (`docs/device.md`). A target program without an `opens` record opens no files (`TC_LAUNCH_DATA_REFUSED`, "the program opens no user's files").

When a data cart with a file record starts, `kind` is the place of its extension in the `opens` list of the target program counting from 0, or 0 when the extension is not listed. Before `cart_buffer` the host calls the export `cart_file(kind) -> i32` of the program. 0 accepts the file, anything else refuses it, and a program that does not recognize the bytes refuses them in `cart_start`. `tiny9 pack FILE` and `tiny9 run FILE` take `--for PROGRAM`, which names any program id without checking its `opens` list (the file name still needs an extension of 1 to 8 characters of `[a-z0-9]`). Without it the program is the one that declares the extension, and when several do (among the built-in programs and the one given with `--target PROGRAM.t9`) the command stops with code 2 and the list of their ids.

The name of a data cart is the file name without the extension. The store key is `d/<target>/<name>`. The save key is `<target>/<name>`.

### Hint zone

Tag 0x0B, in a program (types 1 and 2). `len` 1, the value 1, at most once. Anything else, or a record in a data cart, is `BAD_FIELD`.

A program with the record declares the zone for button hints. Its screen is the display without the lowest `TC_HINTS_ZONE_H` (12) rows from the first `_init` call (`width()`, `height()`, `screen(w, h)` and the whole-number scale are computed inside those rows). After each frame the core draws the button labels of the program (`hints{}`) in the zone, and the battery level in the right corner. The program cannot reach the zone. A program without the record gets the whole display, and its `hints{}` draws nothing.

`--screen` of such a program is counted from the display minus 12 rows (`400x228` for a 400x240 display). A Lua program declares the zone with the line `-- hints: yes` in its leading comments, and `pack.py`, `tiny9 pack` and the page write the record. `pack.py --hints` does it for WASM. A data cart takes the zone of the program that opens it.

### Cover

Tag 0x0C, any type, at most once. A picture the launcher shows for the cart. The record is `u16 w, u16 h`, then `h` rows of `(w+7)/8` bytes. 1 is ink, the left pixel is the top bit (the same as the ink plane of a sheet, `sheet(i, bytes, w, h)`). There is no transparency. `w` is 1 to 400, `h` is 1 to 240, the record is exactly `4 + h*((w+7)/8)` bytes (at most 12 007 for 400x240). Anything else is `BAD_FIELD`. Unused bits at the end of a row are ignored.

The record is not compressed. `TC_STORE_HDR_MAX` (1280) is counted without the cover, and a host that gives the core the headers of its catalog needs a buffer of `TC_STORE_LIST_HDR_MAX` = 1280 + 12 007 bytes. An install counts the header without the cover record.

The source is `pack.py --cover FILE.png [--cover-size WxH] [--cover-method fs|bayer|thresh|outline]`. The picture is converted to 1 bit by the same code as `tiny9 image`, and the default size is 200x120. `tiny9 pack --cover` gives the same result. `pack.py --cover-crop X,Y,W,H` uses only that part of the picture, and `pack.py --add-cover --cover FILE.png IN.t9 OUT.t9` puts a cover into a cart that is packed already (the body stays as it is). On the page, `TCCart.rewrite(bytes, { cover: { w, h, bits } })` writes it and `TCCart.readCover` reads it (`web/cartfmt.js`).

**On the launcher.** Each game row has a 16x16 icon: a cover of at most 16x16 (`pack.py --cover-size 16x16 --cover-method thresh`) is the game's own icon, and a game with a larger cover or none shows the icon of its platform. The launcher gets a cart's cover with `sys_cover(i, slot, [w, h])`: the cover, or `nil`.

### Critical records

Tag 0x02 (needs: screen and memory) and tag 0x0B (hint zone) change what it means to start the program correctly. Tag 0x0D (machine code) changes the length of the file. So a header with any of these records has the critical flag, `flags` bit 16 (`TC_CART_FLAG_CRITICAL_TLV`). `pack.py` and `tiny9 pack` set it themselves.

A loader that does not know the bit answers `TOO_NEW` by the general rule for unknown bits. A loader that knows the bit reads the records as usual. Record 0x02, 0x0B or 0x0D without the bit is `BAD_FIELD`. The bit without a record is allowed.

A critical record added after 1.0 gets a tag from 0x40 to 0x7F. The number alone makes it critical: a loader that does not know the tag answers `TOO_NEW`, with or without the bit. None is given out in 1.0.

## Preset dictionary

A Lua cart can be compressed with raw deflate and a preset dictionary. The dictionary sits in the LZ77 history before the first byte of the body, and the stream may point into it by distance. This is the zlib `FDICT` idea without the zlib header and without Adler-32, as the CRC of the cart checks the data. Bit 2 of `flags` (value 4, critical) says which dictionary: "v1" means exactly the bytes built into the engine. A later dictionary gets another bit (v2: bit 3, value 8), and an older engine refuses it with `TOO_NEW`.

- **What it is.** 32 768 bytes (the full deflate window) of Lua from open source projects (LÖVE and PICO-8 games, libraries, editor plugins and other scripts), under the MIT, Apache-2.0, BSD, zlib, Unlicense, CC0 and ISC licenses. Each source with its URL, commit and license is in `engine/third_party/lua-dict/SOURCES.md`. The dictionary is `engine/third_party/lua-dict/lua-dict-v1.bin`.
- **Identity.** 32 768 bytes, CRC-32 `0x71146dba`, SHA-256 `ee4dcdb5e9bf2af0ac41ab846f999c86bbf2642ba28ecfa1ef84b1d1f3018f80` (printed by `gen.py` in the same folder). The same bytes are in `core/dict_v1.inc` (array `tc_dict_v1`, linked from `core/cart.c`) and in `web/dict_v1.js`. `tests/run.sh` checks both with `gen.py --check`.
- **Loader.** `tc_inflate_dict` (`core/inflate.c`) reads the dictionary in place without copying it. A distance that reaches back beyond the bytes written takes its byte from the end of the dictionary. No extra memory is used.
- **Gain.** Small Lua games get a body 4 to 5 % smaller, large games about 0.2 %. It does not apply to data carts and WASM.
- **Packer.** `pack.py` compresses a Lua cart both ways and keeps the smaller body. It sets the bit only when the dictionary made the body strictly smaller. `--no-dict` turns it off. The browser cannot use a dictionary when it compresses (`CompressionStream` has none), so the page packs without it and inflates with it: it puts the dictionary in front of the stream as a stored deflate block (`web/cartfmt.js`).
- **Blobs.** The dictionary acts on the whole body stream, blob table and data included. It helps code only, and the bit is set on a cart with data only if the body came out smaller anyway.

## Blobs

A Lua cart (type 2) with `flags` bit 1 carries named read-only data. The program reads it with `data("name")`. The body after inflating (`raw_len` bytes, the CRC and deflate cover the whole body as usual) is:

```
u8  table_version   = 1 (anything else is BAD_FIELD)
u8  count           1..255 
u32 code_len        length of the program text, greater than 0
count times:        u8 name_len (1..255),
                    name[name_len] from [A-Za-z0-9_.-], u32 offset, u32 length
code[code_len]      the Lua program text, the part the loader runs
blob data           after that, in any order
```

`offset` counts from the start of the body, not from the start of the data. `tc_cart_blobs` (`core/cart.c`) checks the table once, when the cart is installed and when it starts, and so does `pack.py --info`. Names are unique, each `length` is above 0, each blob lies entirely after the code and inside `raw_len`, and blobs do not overlap. Any break is `BAD_FIELD` (`TC_INSTALL_BAD_CART` at install). An older loader refuses such a cart as `TOO_NEW`.

`pack.py --blob name=FILE` (repeatable) and `--blob-dir DIR` (every file of the folder, the file name is the blob name) make such a body. The program is the usual input.

**Sizes** come from the board profile (`core/board.h`). The cart file in the store may be up to the board's `file_max` (on the example ESP32-S3 board 448 KB, see `boards/esp32s3-ls027b7dh01.json`). The inflated body of a cart with blobs, and of a data cart, is limited by `body_max` (`body_kb`, 1216 KB there). The program text (`code_len`) must fit in the code pool `pool`. A cart without blobs is no larger than the pool, in file and inflated. Beyond that the install fails with `TC_INSTALL_TOO_BIG`. Data (type 3) is not code: its inflated body goes to the data window of the arena and is limited by `body_max`, not by the pool. The program receives it as a copy in `cart_buffer`, so the memory of the program limits it further (`TC_DATA_TOO_BIG`). A body above `file_max` is `TC_LAUNCH_NO_ROOM`, except in a ranged data cart, which gets `TC_LAUNCH_NO_ROOM` only when the file is larger than the store allowance of the board (`store_kb`).

**Start.** The whole body is inflated once into the data window of the arena (`tc_arena_data`). Only the code is copied into the code pool. Blobs are read where they are and are not copied into the Lua heap.

**Installing over sound.** The sound modem carries 551 bytes a second, so a 450 KB cart takes about 14 minutes. The core does not limit the size of a received cart.

## Data carts for a Lua program

A data cart (type 3) with `flags` bit 5 (32, `TC_CART_FLAG_PACKS`) carries named files for a Lua program, the one whose id is its `target`. The program reads them with `data("name")`, the call that reads its own blobs: `data()` lists the names of its own blobs and then those of all such carts, and `data("name")` finds a name in the program's own blobs first, then in the carts, ordered by cart name (a name in two carts goes to the first). The body is stored (neither bit 0 nor bit 1 is set), and the CRC of the cart covers all of it. Its layout:

```
u8  table_version   = 1
u8  count           1..255
count times:        u8 name_len (1..255, [A-Za-z0-9_.-]), name, u8 method (0 stored, 1 raw deflate),
                    u32 offset (from the start of the body), u32 stored_len, u32 raw_len (above 0), u32 crc32 of the raw bytes
streams             after the table, in any order, not overlapping; a stored stream is raw_len long
```

Each blob is compressed alone, so `data(name)` reads and inflates only that one (through `tc_host_store_read_at` in `core/store.h`). A blob needs `raw_len + stored_len <= body_kb`, not the whole file. A cart with a blob that does not fit is refused at install (`TC_INSTALL_TOO_BIG`, with the blob's name), and a read of such a blob raises a Lua error that says so. The table (names and 17 bytes per entry) is at most 4096 bytes (`TC_PACK_TABLE_MAX`, checked by `pack.py`). A host without `tc_host_store_read_at` falls back to reading the whole file into the data window (the file is then at most `body_kb`). One blob of these carts is held at a time: reading another, or installing a cart, replaces it, and using the earlier one afterwards raises an error (copy what you need first, for example with `array(n, kind, blob)` or `blob:sub`). The blobs of the program's own cart are read in place and stay. A cart installed while the program runs is seen by the next call of `data`. A name that no blob has gives `nil` and one console line `[tiny9] data: no blob NAME (own cart, N expansion carts searched)`, once per name. The launcher shows such a cart as any data cart, under its program. Starting it starts the program. `pack.py --type data --target PROGRAM_ID --name NAME --blob-dir DIR OUT.t9` (or `--blob NAME=FILE`, repeatable, no input file) makes one. A WASM program does not read these carts. It gets its own data cart's body whole (`cart_start`), and reads the body of any other plain data cart (not of blobs) of its target with `data_read(name, off, dst)` (`docs/api.md`): a body stored raw (`pack.py --no-compress`) is read where it lies in the cart file, one ranged read per call, and a deflated one is inflated whole into the data window (`raw_len + file length <= body_kb`) and served from there. The integrity check (CRC-32 of the cart) is made at install, and again only when a deflated body is inflated.

The shared instruments of the engine ([api.md](api.md#shared-instruments)) are a cart of this kind with the target `instruments` and one blob `NAME.xmi` for each instrument. A host keeps it under the key `instruments`, which is not in its list of carts (`TC_STORE_INSTRUMENTS` in `core/store.h`).

## Ranged data carts

A data cart (type 3) with `flags` bit 6 (64, `TC_CART_FLAG_RANGED`) is read in parts. It is for a user's file that is larger than the cart file window (`file_max_kb`, 448 KB on the example ESP32-S3 board), such as the ROM of a game of an emulator: a Game Boy ROM of 1 MB, an NES ROM of 768 KB. The engine never holds its whole body in memory.

- **Format.** The body is stored raw (`body_len` equals `raw_len`, bits 0, 1, 2 and 5 are not set) or deflated in blocks (bit 0 is set, bits 1, 2 and 5 are not, see Blocks). The type is 3.
- **Packers.** `pack.py` and `tiny9 pack` set the bit themselves when the cart file (the header and the deflated body) would be larger than 448 KB, that is 458752 bytes (the cart file window of the smallest board that runs WASM): the body is then deflated in blocks, or stored raw when that does not make it shorter. They also set it for a file of more than 1216 KB, that is 1245184 bytes (`body_kb`, the data window of that board), however small it deflates, because the board has no room to inflate it. Any other file stays an ordinary deflated cart. `pack.py --ranged` sets it for any plain data cart, and `--no-compress` keeps the body raw. A cart with the bit that is smaller than the window is an ordinary cart in every other respect.
- **Install.** `tc_cart_install` does not apply `file_max` or `body_max` to such a cart: only the store allowance of the board (`store_kb`) and the free space of the host limit it. On the example ESP32-S3 board the allowance is 7168 KB. The packers refuse nothing by size. What the program copies into its memory counts against `heap_kb`. The CRC-32 of the cart (header with the crc field as 0, then the body as stored) is checked once, at install, reading the file in pieces of at most 64 KB (`tc_cart_crc_stream`). It is not checked again by later reads.
- **Host.** A host that cannot give the whole file to `tc_cart_install` calls `tc_cart_install_ranged(header, header_len, file_len, read, ctx)` with the first `header_len` bytes and a reader of its own storage, and implements `tc_host_store_put_from(key, len, read, ctx)`, which stores the bytes the reader gives (`core/store.h`). It also implements `tc_host_store_read_at` over its storage: the launcher reads only the header of a cart whose file is longer than the file window (`tc_host_store_read` answers -1 for it), and the program reads the body with ranged reads.
- **Launch.** The launcher reads the header of the cart. It does not copy the body into the data window, does not call `cart_buffer`, and calls `cart_start(len)` once with `len` = `raw_len`. If the cart has a file record (tag 0x0A), `cart_file(kind)` is called first, as for any file. The program needs the exports `init`, `update`, `draw` and `cart_start`.
- **Reading.** The program reads the body with `data_read("", off, dst, len)` (`docs/api.md`): the data cart it was started with, which has to be in the store of the host. A read of a raw body is one ranged read of the store. A read of a body of blocks inflates the blocks it covers (see Blocks). A program that supports both ways sees whether `cart_buffer` was called before `cart_start`: if it was not, the body is ranged.
- **Size.** An emulator reads the ROM once in pieces at start, or keeps a bank cache and reads a bank when the machine switches banks (`docs/platforms.md`).

## Blocks

A ranged data cart with bit 0 (`TC_CART_FLAG_DEFLATE`) has a body of independent deflate blocks, so that a read inflates only the blocks that cover the range. The body is:

```
u8   log2           block size is 2^log2 bytes, 12..16 (the packers write 16: 64 KB, `pack.py --block-kb` takes 4 to 64)
u32  offset[count + 1]   count = ceil(raw_len / 2^log2); offsets from the start of the body, little endian
blocks              block i is the bytes from offset[i] to offset[i + 1]
```

`offset[0]` is the end of the table (`1 + 4 * (count + 1)`) and `offset[count]` is `body_len`. Block `i` holds raw bytes `i * 2^log2` on, `2^log2` of them, the last block the remaining `raw_len mod 2^log2` (or all of them when that is 0). A block whose stored length equals its raw length is stored as it is. A shorter one is a raw deflate stream that gives exactly the raw length and uses exactly its stored bytes. A longer one, an empty one, offsets out of order or out of the body, a size outside 12..16 and `raw_len` 0 are `BAD_FIELD`. A body has no per-block CRC: the CRC-32 of the cart covers the body as stored (see Ranged data carts).

**Install.** `tc_cart_blocks_check` checks the whole table. The window a block needs, its raw bytes and its stored bytes together (at most 2 * 64 KB = 128 KB), must fit the board's `body_max`, otherwise `TC_INSTALL_TOO_BIG`. The deflate streams are not inflated at install: a damaged stream makes the read that reaches it fail (`data_read` returns -1).

**Reading.** `data_read(name, off, dst, len)` inflates the blocks that the range covers, one at a time, in the board's data window (`body_max`), and needs at most 128 KB of it. The last inflated block is kept, so further reads in it make no read of the store. A block stored uncompressed is read straight into the program's buffer and uses no window. A read that does not fit the window returns -1 and changes nothing.

**Packers.** For a ranged cart (a file whose deflated cart would exceed 448 KB, a file of more than 1216 KB, or `pack.py --ranged`) `pack.py` and `tiny9 pack` deflate each 64 KB of the file alone at level 9. A block that does not get shorter is stored. Smaller blocks compress worse.

The machine-code part of a WASM program (see Machine code) has the same layout, with the image length of record 0x0D as `raw_len` and the part length as `body_len`.

## Program parts

Several Lua files in one cart need no new format. A part is a blob named `NAME.lua`: `pack.py --module NAME=FILE` and `--module-dir DIR` (NAME up to 251 characters of `[A-Za-z0-9_.-]`, at most 255 blobs in all). The code of the cart (`code_len`) is the main file.

`require("name")` in a Lua program finds the blob `name.lua`, compiles it once, calls it with the name as `...`, and keeps the result (`true` when the part returns nothing). A second `require` returns the same value. A part that requires itself, and a part that failed on its first load, give an error. Without a blob of that name, `require` tries the standard names (`math`, `string`, and so on), and otherwise returns an empty table and writes one line to the console.

There is no file system: only the cart is read. An error inside a part shows the name `name.lua` and the line. The text of the parts is not in the code pool, which holds the main file only. Parts stay in blobs, in a file up to the board's `file_max`. A part must not call `flip()`: the `flip()` loop belongs to the main file.

## Where a program's code lives

A Lua program is compiled when it starts. The arrays of each compiled function (instructions, constants, line information, upvalue descriptors, the list of nested functions) go to the board's code pool (`pool_kb`), which is not part of `heap_kb`. The function records and the strings stay in the Lua heap, so `heap_kb` pays for a program's data and about a third of its code.

- A program whose arrays do not fit in the pool keeps the rest in the heap. When the arrays also overwrite the program text, the source line of a logged error is not shown (the error text and its `prog:LINE` are).
- Names of local variables and upvalues are dropped when a program loads (line information stays). A Lua error shows `upvalue '?'` for a local, and the note for calling a nil local says the line instead of the name. A line `-- debug: names` in the leading comments keeps them. Names of globals and fields are always kept.
- A part (`require`) is compiled when the program first requires it, and its arrays go into what is left of the pool.
- The arrays live until the program ends.
- `tiny9 check` reports `memory` in the bytes of the device: `heap_peak_kb` against the board's `heap_kb`, `pool_used_kb` against `pool_kb`, and `code_in_heap_kb`, the code that did not fit the pool. A program fails the check only when its heap peak is over `heap_kb`. The heap figure is a sampled estimate and runs up to 8% above a 32-bit build.
- The launcher keeps its code in the heap.

## Loading

```c
tc_cart_info ci;
int e = tc_cart_parse(buf, len, &ci);           // header, lengths, strings; needs the whole body
if (!e) e = tc_cart_body(&ci, dst, ci.raw_len); // inflate + CRC32; no malloc
```

`tc_cart_parse_header` accepts a buffer that holds at least `header_len` bytes (the body may be missing): `ci.body` is `NULL`, but `body_len`, `raw_len`, `total_len` and `load_len` are filled in, and `tc_cart_body` on such a `ci` returns `TC_CART_TRUNCATED`. `load_len` is what a launch reads: `header_len + body_len`, or `header_len` for a ranged cart. `tc_cart_parse` needs `load_len` bytes and leaves `ci.part` `NULL` when the machine-code part is not in the buffer.

Codes: `TC_CART_OK, BAD_MAGIC, TRUNCATED, TOO_NEW, BAD_FIELD, CRC, INFLATE, NO_ROOM`. `tc_cart_err_name(e)` gives the name.

Rules for the caller:

- After any error of `tc_cart_body` the content of `dst` is undefined (it may be partly written): do not run it and do not read it.
- `ci.body` and `ci.header` point into the buffer given to parse. It must live until `tc_cart_body` returns and must not overlap `dst`.
- Type 3 is opaque to this code. The caller limits the nesting of carts in carts.
- The deflate stream must take exactly `body_len` bytes and give exactly `raw_len` bytes, otherwise `TC_CART_INFLATE`.

## Example 1: `print("hi")\n` (12 bytes), 43 bytes in all

`pack.py --type lua --id hi --name Hi`. The body did not get smaller, so it is stored. These bytes are a format example, fixed in `engine/tests/test_cart.c`: `pack.py` may use the preset dictionary, so its bytes can differ.

```
00000000: 5443 5254 0102 0000 0100 1f00 0c00 0000  TCRT............
00000010: 0c00 0000 a07b 4d9f 0248 6900 0268 6970  .....{M..Hi..hip
00000020: 7269 6e74 2822 6869 2229 0a              rint("hi").
```

`54435254` magic, `01` version, `02` type Lua, `00` flags, `00` xflags, `0100` min_engine 1, `1f00` header_len 31, `0c000000` body_len 12, `0c000000` raw_len 12, `a07b4d9f` crc32, `02 4869` name "Hi", `00` empty target, `02 6869` id "hi", then the body. The CRC is CRC-32 over the first 31 bytes with zeros in bytes 20 to 23, then over the 12 body bytes: `0x9f4d7ba0`.

## Example 2: the same line 8 times (96 bytes), compressed, 48 bytes in all

```
00000000: 5443 5254 0102 0100 0100 1f00 1100 0000  TCRT............
00000010: 6000 0000 5c04 234c 0248 6900 0268 692b  `...\.#L.Hi..hi+
00000020: 28ca cc2b d150 cac8 54d2 e42a a001 1b00  (..+.P..T..*....
```

`flags` is `01`, `body_len` is 17, `raw_len` is 96, `crc32` is `5c04234c`, and after the id come 17 bytes of deflate. Both examples are in `engine/tests/test_cart.c` as bytes, independent of `pack.py`.

`python3 engine/tools/pack.py --info FILE.t9` prints the header and the extension records and checks the CRC. A problem in the file is printed as one line.

## Storage

The core checks and decides, the host only keeps bytes (`engine/core/store.h`, `engine/core/store.c`). `tc_cart_install(buf, len)` parses a cart, checks the CRC of the header and the body (inflating into the scratch window of the arena, up to the board's `body_max`, not into the launch pool, so it can run while a program runs, except for a ranged cart, which is read in pieces: see Ranged data carts), applies the rules below, and writes the file (exactly `total_len` bytes) to the user layer through `tc_host_store_put`.

Host hooks: `tc_host_store_list(cb)` (key, layer, header without body, file size, both layers), `tc_host_store_read(key, buf, cap)`, `tc_host_store_read_at(key, off, buf, len)` (a range of the file, the weak default reads the whole file), `tc_host_store_put(key, buf, len)` (atomic: on an error the old content of the key is intact), `tc_host_store_put_from(key, len, read, ctx)` (the same for a ranged cart that the host keeps in its own storage), `tc_host_store_delete(key)`, `tc_host_store_free()`. There are two layers: built-in carts (read-only, from the firmware or the page) and the user layer.

- **Identity.** A program (Lua or WASM) is its `id`. Data is the pair (`target`, `name`). Keys of the user layer: `p/<id>` and `d/<target>/<name>`. The catalog (`tc_store_scan`, `tc_store_entry_at`) has one entry per identity: the layer with the highest version, and the user layer on a tie. The number of carts is not limited: catalog rows (284 bytes each) are in the heap. Only bytes limit an install (`NO_SPACE`): the store size of the board profile minus the user layer, or the free space of the host. `NO_SPACE` also comes when the heap cannot give a row for a new identity. A header longer than `TC_STORE_HDR_MAX` (1280) is refused.
- **Needs** (tag 0x02, at most one record, 8 bytes, or 9 for a minimum screen: 4 x u16, the width and height of the logical screen, the smallest Lua heap in KB, the smallest code pool in KB, 0 means no requirement, width and height come together or not at all). `pack.py --screen 128x128 --min-heap 300 --min-pool 64` writes it. Install accepts the record. Launch (`tc_cart_launch`) and the launcher list (`sys_fit(i)`) compare it with the board profile (`core/board.h`): a screen that does not fit whole gives `TC_LAUNCH_NO_SCREEN` ("this game needs a 400x240 screen, the device has 240x240", no shrinking). A heap or pool above the profile gives `TC_LAUNCH_NO_MEMORY`. A WASM program on a board without wasm3 gives `TC_LAUNCH_NO_RUNTIME`. **The screen of the record is the program's screen from its first line.** Before `_init` (Lua) or the start function (WASM) the core applies `screen(w, h)` for it, so `width()`, `height()`, `SCREEN_W` and `SCREEN_H` are the declared size, and the picture is shown at the largest whole scale that fits (`tc_fit_scale`), centered: a program that declares 400x240 on a 400x300 display has 30 blank rows above and below. A program that declares the hint zone gets the rows below the zone, as usual. The program may still call `screen(w, h)` itself. **A minimum screen** is the same record with a ninth byte, 1 (the byte 0 is not written: that is the 8-byte form): the width and height are the smallest screen the program runs on, not its own. The program gets the device screen as it is (`width()`, `height()`, `SCREEN_W`, `SCREEN_H` are the display, less the hint zone rows if it declares the zone) and lays itself out from them, and launch refuses a device with a smaller display (`TC_LAUNCH_NO_SCREEN`, "This game needs a screen of at least 400x240, but the device has ...", the hint zone rows are counted against the program). The width and height of a minimum record are not zero. A Lua program declares it with `-- screen: min 400x240` (the same rule as the fixed line: `min`, one space, two numbers of 1..65535), `pack.py --screen-min 400x240` writes it, `tiny9 pack` and the page do the same from the comment. The fixed form `-- screen: 400x240` keeps its meaning: that size, centered. `tiny9 check --sizes` runs the cart on a series of screens from this minimum up (`tiny9 --help`, `cli/README.md`). A program without the record keeps the screen of the device as it is and is run by `tiny9 check --sizes` from 400x240. A Lua program declares the size with the line `-- screen: 400x240` in its leading comments (two numbers of 1..65535, any other text is no declaration, `--screen` wins), and `pack.py`, `tiny9 pack` and the page write the record. The shell (`launcher`) needs no record.
- **Version** (tag 0x01) against what the catalog holds: a larger version replaces (`REPLACED`, a new identity is `NEW`). The same version and the same CRC writes nothing (`SAME`). The same version with another CRC is `CONFLICT`. A smaller version is `OLDER`. The built-in layer takes part in the comparison.
- **Refusals** (nothing is written): `BAD_CART` (parse, CRC, inflate, the CRC-32 or the block table of a machine-code part), `TOO_NEW` (format, type, flag, `min_engine`), `RESERVED` (the program id `launcher`), `TOO_BIG` (the file without its machine-code part is larger than `file_max`, or the inflated body is larger than the pool, or than `body_max` for blobs and data carts: a ranged cart has neither limit), `NO_SPACE`, `PUT_FAILED`. The text of the last result is `tc_store_message()`.
- **Layers.** The `builtin` value a host passes to the `tc_store_item_fn` of `tc_host_store_list` is the cart's layer, and the catalog entry and the launcher's `SYS_BUILTIN` keep it: 0 (`TC_STORE_USER`) a cart the user installed, 1 (`TC_STORE_BUILTIN`) the read-only system layer, 2 (`TC_STORE_WITH_IMAGE`) a cart that came with the device's image into the user volume. A cart of layer 2 is a user cart for versions, the choice of the shown copy and delete, and the launcher shows it on its shelves and "Featured" but not on "My games". The page and the `tiny9` CLI give only 0 and 1.
- **Delete.** `tc_store_delete(key)` works on layers 0 and 2 only. The result is the number of data carts left without a program (0 when the program is still in the built-in layer). The data stays. A built-in cart gives `TC_DELETE_BUILTIN`.
- Starting a type 3 cart looks for its program with `tc_store_program(id, &len, &key)`, which reads the file without its machine-code part into the same scratch window (`tc_store_read_loaded`).

## Programs too heavy for an interpreter

`pack.py --type wasm --compiled` sets bit 0 of `xflags`. It is for a WASM program that needs its machine code on the board, for example a 3D game that is too slow in wasm3. The page runs such a program with the browser's own WebAssembly engine. A program that carries machine code (record 0x0D) and a program that declares `opens` or exports `cart_buffer` are run this way without the flag.

On the page such a program has no chip cost: the chip speed setting does not slow it down, and `has("fast")` is 1. Check its speed on the board. The flag does not add machine code for the board, use `pack.py --add-aot` for that. `--add-aot` keeps the flag. On a board the flag changes nothing.

## Machine code

A WASM program (type 1) can carry the same program as machine code of a chip, for a device with that chip to run instead of wasm3. The module (at most 512 KB) stays in the cart, and the browser and wasm3 run it. The build of the machine code is in `engine/aot/README.md`.

**Record.** Tag 0x0D, in a WASM program, at most once, with the critical flag. `len` is 19:

| Size | Field |
|---|---|
| u8 | chip (1 = ESP32-S3) |
| u16 | loader ABI (`TC_AOT_ABI` in `core/aot.h`) |
| u32 | memory: the bytes of linear memory the program starts with (its declared initial size) |
| u32 | image length: the bytes of the ELF image |
| u32 | part length: the bytes of the part after the body |
| u32 | CRC-32 of the part as stored |

An image or a part length of 0, a second record, or the record in a Lua program or a data cart is `BAD_FIELD`.

**Part.** The part follows the body, so the file is `header_len + body_len + part length` bytes (`total_len`). It is a body of blocks (see Blocks) that gives the image: `pack.py --add-aot` deflates each 64 KB alone. The CRC-32 of the cart covers the header, so it covers the record and with it the CRC-32 of the part. A launch reads `load_len` bytes (the header and the body) and, on a host that runs machine code of this chip, offers the program to the host before it unpacks anything: the host's loader reads the image through `tc_aot_read` (`core/aot.h`), one block at a time, from the cart in memory or from the store (`tc_host_store_read_at`), and relocates it into the code pool. The loader needs a work buffer of 128 KB (`TC_AOT_WORK`) while it loads. wasm3 runs the module when the host does not run the machine code (another chip, a damaged part, an image larger than the pool).

**Limits.** The loaded image (its text, read-only data and data, about the image length) goes to the code pool (`pool_kb`, 768 KB on the ESP32-S3 boards). The program's memory is the same as on wasm3: it starts at its initial size and `memory.grow` adds to it, up to `heap_kb` (2624 KB on the ESP32-S3 boards) less what the program's leases and music hold, and a grow past that gives -1. The module has the limits of any program (it must fit the pool, for wasm3), and the header and the body count against `file_max` (448 KB). The part is limited by the store allowance only. A program whose image does not fit the pool, or whose initial memory is over `heap_kb`, runs on wasm3.

**Checks.** `tc_cart_install` checks the CRC-32 and the block table of the part (`tc_cart_aot_check`), and refuses a damaged part with `BAD_CART`. The device checks them again when it loads the code. A part that fails there, or a chip or ABI that does not match, leaves the program to wasm3. A host that runs no machine code (the page, the `tiny9` tool) never reads the part.

The code is not isolated from the device. So a cart with machine code that a user installs on a device asks for consent at install ("Ⓐ yes, Ⓑ no", `sys_rx_code`, `tc_cart_system_code`). Carts of the built-in layer run without the question. There are no signatures and no keys.
