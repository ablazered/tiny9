# third_party

| Directory | Contents | Version | Source | License |
|---|---|---|---|---|
| `lua/` | Lua (only `src/*.c` and `src/*.h`, with `lua.c` and `luac.c` removed) | 5.4.8 | https://www.lua.org/ftp/lua-5.4.8.tar.gz, sha256 `4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae` | MIT, `lua/LICENSE` |
| `wasm3/` | wasm3, the entire `source/` directory | v0.5.0 (tag, 2021-06-02) | https://github.com/wasm3/wasm3/archive/refs/tags/v0.5.0.tar.gz, sha256 `b778dd72ee2251f4fe9e2666ee3fe1c26f06f517c3ffce572416db067546536c` | MIT, `wasm3/LICENSE` |
| `ibxm/` | MOD, XM and S3M player (`ibxm.c`, `ibxm.h`; `ibxm_tc.c`, `stdlib.h` and `string.h` are ours) | 20260303 (`IBXM_VERSION`) | https://github.com/martincameron/micromod | BSD-3, `ibxm/LICENCE` |

## Patches

Changes from upstream are marked `tiny9 patch` in the code. The main ones are listed here.
| File | Change | Reason |
|---|---|---|
| `lua/luaconf.h` | Wrap `LUA_32BITS` in `#ifndef` | Build with `-DLUA_32BITS=1` (int32 and float, since the ESP32-S3 FPU supports only float) |
| `lua/lstrlib.c` | Decrement `--tc_lua_fuel` at the `init:` label in `match()`, call `luaL_error` when the budget is exhausted | Pattern matching runs in C and bypasses the instruction hook |
| `lua/ltablib.c` | `spend()`: `table.move`, `table.insert` and `table.remove` decrement `tc_lua_fuel` once an element and call `luaL_error` when the budget is exhausted | `table.move({}, 1, 2000000000, 2)` runs in one C call without an instruction or an allocation |
| `lua/llex.h`, `llex.c` | Add the `tc_lua_p8` flag, tokens `+= -= *= /= %= ^= ..= \=`, `!=` as `~=`, `\` as `//`, and binary numbers `0b1010`. Enabled only when `tc_lua_p8 != 0` | PICO-8 syntax |
| `lua/lparser.c` | Add `compoundstat` (`a op= e` as `a = a op e`, with keys evaluated once), `printstat` (`?e1, e2` as `print(e1, e2)`), and single-line `if (c) statement ...` in `test_then_block`. Extract `singlevarnamed` from `singlevar` | PICO-8 syntax |
| `lua/llex.h`, `llex.c` (syntax tolerance) | Add tokens `&&` and `\|\|` as `and` and `or`, the `tc_lua_parse_note` hook (the parser reports its syntax adjustment to the host), and fields `p8_loopfs`, `p8_continue` in `LexState` | Code written by language models often has `&&` and `\|\|` |
| `lua/lparser.c` (syntax tolerance) | Support `!x` as `not x` (`getunopr`), `x++` as `x += 1` (`compoundstat`, `exprstat`), and `continue` as a jump to the `(continue)` label at the end of a `while`/`for` body (`loopblock`, `iscontinue`, `continuestat`). Allow indexing and field access after table literals, `{...}[i]`, `{...}.x` (`suffixtail`, calls after literals are not accepted) | Same as above |
| `lua/llex.h`, `llex.c`, `lparser.c` (all PICO-8 operators) | Add tokens `^^ <<> >>< \|= &= ^^= <<= >>= >>>= <<>= >><=`, `^^` as `~`, `<<>` and `>><` as calls to `rotl` and `rotr` (`p8_callargs` in lparser), and `@a %a $a` as `peek(a) peek2(a) peek4(a)`. Support `0b101.1`, string escapes `\* \# \- \| \+ \^` as characters 1..6, and single-line `while (c) statement ...` and `if (c) a else b`. Enabled only when `tc_lua_p8 != 0` | PICO-8 syntax |
| `lua/lobject.c` | When `tc_lua_p8` is enabled, format floating-point values that are whole numbers without `.0` | `print(6/2)` produces `3`, as in PICO-8 |
| `lua/ldo.c`, `ldebug.c` | `tryfuncTM`: allow calls to `nil` to continue (the `tc_lua_nilcall` hook logs the name and permits the call, which invokes a no-op function). `tc_lua_callname` returns the call type and name | Calling an undefined global function does not raise an error |
| `wasm3/m3_exec.h`, `wasm3/m3_exec_defs.h` | Add `extern int32_t m3_fuel` and `m3SpendFuel()` in `ContinueLoop`, `ContinueLoopIf`, `Entry`, with a `m3Err_trapAbort` trap at zero. Add `extern uint32_t m3_ops`: `nextOpDirect` and `jumpOpDirect` increment it for each executed operation | Time limit. The operation count is the unit of the chip cost model |
| `wasm3/m3_exec_defs.h`, `m3_exec.h`, `m3_exec.c`, `wasm3.h` | Bounded native stack. Add `uintptr_t m3_stack_floor` (0 by default), `m3_chain_budget` (2048) and `m3_call_budget` (256), and the `m3Err_trapNativeStack` error. A run of chained operations longer than the budget unwinds to `op_Entry` or `op_Loop` and continues from there (`m3ChainEnter`, `m3ChainRun`). Below `m3_stack_floor` an operation and `CompileBlock` (`m3_compile.c`) trap. The firmware sets the floor (`firmware/t9/main/main.c`) | The Xtensa windowed ABI has no tail calls, so every chained operation kept a native frame (48 bytes) |
| `wasm3/m3_env.c` (`EvaluateExpression`), `m3_parse.c` (`Parse_InitExpr`) | Allocate the temporary `M3Runtime` and `M3Compilation` on the heap | Each is 10.9 KB on a 32-bit target, too much for a 16 KB engine stack |
| `wasm3/m3_compile.c`, `m3_config.h` | `CompileBlock`: report "blocks nested too deeply" when nesting exceeds `d_m3MaxBlockNesting` (256) | The compiler is recursive, and thousands of nested `block` instructions overflowed the host stack |
| `wasm3/m3_compile.c` (`ResolveBlockResults`) | Upstream #491: a floating-point result is in the register, so no value is copied to its slot | A branch with a value below a float result wrote outside the stack |
| `wasm3/m3_compile.c` (`CompileCallArgsAndReturn`) | The arguments of a call count for the stack the function needs, and more slots than `d_m3MaxFunctionSlots` are an error | A call at the end of the stack wrote up to 4 KB of arguments behind it |
| `wasm3/m3_compile.c` (`Push`, `CompileBlock`) | Upstream e485482: a push on a full stack changes nothing, and `CompileBlock` stops on it | Nested blocks with results wrote behind `wasmStack` and `typeStack` (CVE-2021-45929, CVE-2021-45946) |
| `wasm3/m3_exec.h` (`op_Compile`) | The operation becomes `op_Call` after the function is compiled | After a function that does not compile, a second call jumped to the bytes of its `M3Function` |
| `wasm3/m3_exec.h` (`op_MemGrow`) | Upstream #498: more than 65536 pages give -1 | The sum wrapped, and the memory shrank |
| `wasm3/m3_exec.c` (`m3_SetChainFloors`) | `m3_call_floor` is not below `m3_stack_floor` | A loop that starts with a loop had no check of the native stack (upstream #479) |
| `wasm3/m3_code.c` (`NewCodePage`) | Upstream #301: a size that wraps is an error | A branch table with 2^32 labels got a page that was too small (CVE-2022-28966) |
| `ibxm/ibxm.c` (`data_skip`, `data_*`) | An offset below 0 reads as the end of the file, and offsets that add a length from the file stop at 0x40000000 | A length of 2 GB or more made the offset negative: reads before the file, and a name copied past its 32 bytes |
| `ibxm/ibxm.c` (samples) | A sample length below 0 or above 0x3FFFFFFF is an error. A loop that starts below 0 or ends past the sample is cut (S3M) or dropped (XM) without adding the two numbers | The sum overflowed, and the sample was read and written outside its data |
| `ibxm/ibxm.c` (`replay_set_sequence_pos`) | A first tempo outside 32..255 becomes 125, a first global volume above 64 becomes 64 | The mix buffer holds a tick at tempo 32: a file with tempo 1 wrote past it |
| `ibxm/ibxm.c` (channels, envelopes) | More than 32 channels is an error. Envelope values above 64 become 64 | The mute mask has 32 bits, and the products overflowed |
| `ibxm/ibxm.c` (orders, `envelope_calculate_ampl`) | More than 256 orders is an error. Before its first point an envelope has the value of that point | The number of rows and the interpolation overflowed |
| `ibxm/ibxm.c` (`channel_waveform`) | The random sequence is computed in `unsigned` | Signed overflow, the values are the same |
| `ibxm/ibxm.c` (`module_load_xm`, `xm_plays_instrument`) | An instrument without samples whose name is `@NAME` is read from the engine's shared set after the rest of the file, when a note uses it | Songs share one copy of their instruments (`docs/api.md`, "Shared instruments") |
| `ibxm/ibxm.h` | `key_to_sample` is `unsigned char` | Where `char` is signed (computers, the page) the samples 128 to 255 of an instrument were read before its sample table |

Build flags are in `tools/sources.sh`. Lua uses `-DLUA_32BITS=1 "-Dluai_makeseed(L)=0u"` (the fixed hash seed makes the order of `pairs` repeatable), wasm3 uses `-Dd_m3MaxLinearMemoryPages=1024` and `-fwrapv`.

Excluded from compilation: `liolib.c loslib.c loadlib.c ldblib.c` (Lua), `m3_api_*.c extra/ extensions/` (wasm3).

wasm3 v0.5.0 does not validate a module. `core/wasm_check.c` validates it before `m3_ParseModule`, by the algorithm of the WebAssembly 1.0 specification.

The engine is tested with the versions in the table. When you update one, reapply its patches and run `./t9 test`.
