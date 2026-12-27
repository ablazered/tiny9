/* tprof.h - hooks of the per-call-family timers of a firmware debug build. Without T9_PROF (every other build) the macros are empty. */
#ifndef T9_TPROF_H
#define T9_TPROF_H
#ifdef T9_PROF
extern volatile int t9_prof_on;
void t9_prof_enter(void *L, const void *id);
void t9_prof_leave(const void *id);
void t9_prof_sample(void *L, void *ar);       /* a count hook of the program: the time since the last one goes to the Lua function running (prof.c) */
void t9_prof_lua_begin(void);                  /* a call of the program starts: the first sample counts from here */
#define T9_PROF_ENTER(L, id) do { if (t9_prof_on) t9_prof_enter((L), (id)); } while (0)
#define T9_PROF_LEAVE(id) do { if (t9_prof_on) t9_prof_leave((id)); } while (0)
#define T9_PROF_SAMPLE(L, ar) do { if (t9_prof_on) t9_prof_sample((L), (ar)); } while (0)
#define T9_PROF_LUA_BEGIN() do { if (t9_prof_on) t9_prof_lua_begin(); } while (0)
#else
#define T9_PROF_ENTER(L, id) ((void)0)
#define T9_PROF_LEAVE(id) ((void)0)
#define T9_PROF_SAMPLE(L, ar) ((void)0)
#define T9_PROF_LUA_BEGIN() ((void)0)
#endif
/* the ids of the families that are not a C function */
#define T9_PROF_ID_GC ((const void *)1)
#define T9_PROF_ID_TOSTR ((const void *)2)
#define T9_PROF_ID_FULLGC ((const void *)4)
#endif
