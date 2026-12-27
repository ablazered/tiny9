# Machine code in a cart (ESP32-S3)

The Game Boy, NES, ZX Spectrum, CHIP-8 and Arduboy programs exceed the frame budget on wasm3 (see `tiny9 check`). On the ESP32-S3 they can be compiled ahead of time (AOT) to Xtensa machine code and run natively.

The same cart works in the browser and on other hosts, which skip the machine code and run the WASM module. The format is in `docs/cart.md`, "Machine code".

## Installing a cart with machine code

**Only install carts from sources you trust. Machine code can read and erase your saves and flash and can crash the chip.**

Tiny9 doesn't use signatures or keys. When installing a cart with machine code, press A at the launcher's prompt to accept or B to refuse. This also applies to carts received by sound.

Carts built into the firmware run without a prompt. They're selected when building the image (`firmware/t9/carts.py`).

Machine code is not used on the page or in the `tiny9` command.

## Building a cart

You'll need node and a compiler for the ESP32-S3:

- node on your `PATH`, or Docker with a node image: `docker pull node:22-slim` once. Set `AOT_NODE_IMAGE` to use another image.
- `xtensa-esp32s3-elf-gcc` and cmake on your `PATH`, or Docker with the ESP-IDF image (default `espressif/idf:v5.5.6`). Set `AOT_IMAGE` to change the image or `DOCKER` to change the Docker command.

With both Docker images pulled, run `./t9 build` in the repository root to build the machine code of the device carts (`engine/build/device-carts/`). Set `AOT_JOBS` to the number of carts built at once (default 4).

To add machine code to an existing WASM program cart:

```sh
python3 engine/tools/pack.py --add-aot esp32s3 IN.t9 OUT.t9
```

Carts for the page have no machine code. Without the toolchain you get a warning, and the build continues without machine code.

### Building the ELF image

To compile the WASM module separately:

```sh
sh engine/aot/build_elf.sh IN.wasm OUT.elf
```

The output is `OUT.elf` and `OUT.meta`. Results are cached in `engine/build/aot-cache`.

For compilation on another machine, set `TINY9_AOT_BUILD=/path/to/script` to replace `build_elf.sh` with your own script.

| Exit code | Meaning |
|-----------|---------|
| 1 | Build failed. |
| 2 | Unsupported module. It imports memory, has a start function or uses an import outside the API. |
| 3 | Missing toolchain. |

## Running on the device

The chip and loader ABI must match. A mismatch, a failed CRC-32 or a rejected image falls back to WASM. So does an image larger than the code pool (`pool_kb`, 768 KB on the ESP32-S3 boards) or an initial memory over `heap_kb`. `memory.grow` works up to the same limit as under wasm3 and gives -1 past it. While it loads, the loader takes a 128 KB work buffer from the heap.

Reads and writes to linear memory are unchecked. Engine calls check every pointer and size.

Each call starts with a budget of 1,000,000 iterations, shared by all loops in that call. Exhausting it stops the program with a time-budget error.

Checks for `call_indirect`, division, bulk memory operations and call depth remain enabled. A trap stops the program and displays an error screen, as with wasm3.

From `engine/`, run `sh tests/aot_host_check.sh` to compile the C code that `wasm2c` generates for your computer and compare its output with wasm3.

## Licenses

Carts with machine code include the license notice for WABT's `wasm2c` (Apache-2.0, commit `d3752ad25fc31abde55a8a2615954179e3a65481`). The machine code is built from its output and the runtime header `wasm-rt.h`.

`firmware/t9/components/elf_loader` is the unmodified `elf_loader` component v2.1.0 from `esp-iot-solution` (Apache-2.0). See `license.txt` beside it.
