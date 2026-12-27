"""Usage: patch_c.py PROG.c

Speeds up wasm2c output: no load/store bounds checks (the cart is trusted), cheaper float to int,
and one read of the memory base."""
import sys

path = sys.argv[1]
s = open(path).read()
k = "#define DEFINE_LOAD("
if s.count(k) != 1:
    sys.exit("patch_c.py: wasm2c output without the DEFINE_LOAD macro: the WABT version changed")
s = s.replace(k, "#undef MEMCHECK_DEFAULT32\n#define MEMCHECK_DEFAULT32(mem, lms, a, t)\n" + k, 1)

# Xtensa trunc.s saturates, so a float to int cast needs only a NaN test. No calls on the fast path: GCC saves float registers around calls.
OUT = """#ifdef __XTENSA__
WASM_RT_NO_RETURN W2C_COLD_FUNC static void trunc_s_trap(f32 x) { wasm_rt_trap(x != x ? WASM_RT_TRAP_INVALID_CONVERSION : WASM_RT_TRAP_INT_OVERFLOW); }
static inline u32 trunc_s_fast(f32 x) {
  s32 r = (s32)x, high;
  __asm__("nsa %0, %1" : "=a"(high) : "a"(r));
  if (UNLIKELY(!high) && !(x >= -2147483648.f && x < 2147483648.f)) trunc_s_trap(x);
  return (u32)r;
}
static inline u32 trunc_sat_s_fast(f32 x) {
  u32 r;
  __asm__("oeq.s b0, %1, %1\\n\\ttrunc.s %0, %1, 0\\n\\tmovf %0, %2, b0" : "=&a"(r) : "f"(x), "a"(0) : "b0");
  return r;
}
#undef I32_TRUNC_S_F32
#undef I32_TRUNC_SAT_S_F32
#define I32_TRUNC_S_F32(x) trunc_s_fast(x)
#define I32_TRUNC_SAT_S_F32(x) trunc_sat_s_fast(x)
#endif
"""
k = "#define I64_TRUNC_SAT_S_F32(x)"
if s.count(k) != 1 or s.count("#define I32_TRUNC_S_F32(x)") != 1 or s.count("#define I32_TRUNC_SAT_S_F32(x)") != 1:
    sys.exit("patch_c.py: wasm2c output without the TRUNC macros: the WABT version changed")
s = s.replace(k, OUT + k, 1)

# Only memory.grow can move the memory base. In a module without memory.grow, each function can read the base once.
k = "#if WASM_RT_USE_LOCAL_MEMORY_BASE_SIZE && WASM_RT_USE_MMAP && \\"
if s.count(k) != 1:
    sys.exit("patch_c.py: wasm2c output without the local memory base: the WABT version changed")
if "wasm_rt_grow_memory" not in s:
    s = s.replace(k, "#if WASM_RT_USE_LOCAL_MEMORY_BASE_SIZE && \\", 1)
open(path, "w").write(s)
