# Parts that several emulators share

| Files | What | Used by |
|---|---|---|
| `z80.h`, `z80_int.h`, `z80_main.c`, `z80_cb.c`, `z80_ed.c` | The Z80. The machine supplies memory and ports (`zx_rd`, `zx_wr`, `zx_fetch`, `zx_in`, `zx_out`). Tests: `../zxspectrum/test_z80.sh` | zxspectrum, sega, ngp, megadrive |
| `z80_fast.h` | The common instructions of the Z80 with the registers in local variables, for a machine that defines `RD`, `WR`, `Z_IRQ` and `Z_FIXED` | sega, megadrive |
| `sn76489.c`, `sn76489.h` | The sound chip SN76489 | sega, megadrive |
| `notes.c`, `notes.h`, `notes.py` | The notices pages before a game, and the line wrapping of their text | nes, sega, ngp, megadrive |
| `plat.h` | The calls of the engine, for the WASM build and for native tests | nes, sega, ngp |
| `shim/` | The memory functions needed by the compiler, because a WASM program has no C library | nes, sega, ngp, megadrive |
| `host_stubs.c`, `wasm_smoke.c` | The host side of native tests, and a run of a program and a cart in wasm3 | nes, sega, ngp |

All of it is our own code (MIT). The CHIP-8, ZX Spectrum, Game Boy, Mega Drive, Master System and Neo Geo Pocket programs have a `plat.h` of their own.
