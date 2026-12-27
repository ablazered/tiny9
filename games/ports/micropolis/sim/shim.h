/* shim.h - what the simulation core needs in place of libc, and the calls it makes into the front end (src/main.cpp). Written by tools/port.py. */
#ifndef SHIM_H
#define SHIM_H
#undef NULL
#define NULL 0
#define assert(x) ((void)0)
extern "C" void *memset(void *, int, __SIZE_TYPE__);
extern "C" void *memcpy(void *, const void *, __SIZE_TYPE__);
static int workLeft = 0x7fffffff;        // the work left in this frame (RESUMABLE in simulate.cpp)
static bool initOpen, tickOpen, phaseOpen;
static int workRound;                    // see dropWork()
static void dropWork() { workRound++; initOpen = tickOpen = phaseOpen = false; }
static short tickSpeed;                  // the speed when the tick began
static int firstSeed = 1;
static void ui_message(int number, int x, int y, bool picture, bool important);
static void ui_sound(const char *name, int x, int y);
static void ui_quake(int strength);
static void ui_lose();
static void ui_budget();
static void ui_status(int category, int density, int value, int crime, int pollution, int growth, int x, int y);
#endif
