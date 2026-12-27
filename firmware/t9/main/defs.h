/* Build flags included into every file of the image. */
#include <string.h>
#include "sdkconfig.h"
#define LUA_32BITS 1
#define luai_makeseed(L) 0u
#define d_m3MaxLinearMemoryPages 1024
#define d_m3RecordBacktraces 1
#define TC_LEASE_HOST 1   /* Leases and music memory come from the program's heap through host.c, not from a static region. */
#ifdef T9_FIXED_MEM
#define TC_STATE __attribute__((section(".t9d")))   /* Puts initialized engine statics in a separate section inside the snapshot's statics region. */
#endif
#ifdef CONFIG_SPIRAM
#define TC_BIG_BSS __attribute__((section(".ext_ram.bss")))
#endif
#ifdef T9_RECEIVER_IMAGE
#define TC_SCREEN_HOST 1   /* Receiver image: the screen is in PSRAM because Wi-Fi needs the internal RAM. */
#endif
