/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _DEFAULT_SOURCE
/* x86 reference for the cart's frame hashes: ref WAD SCRIPT FRAMES. Run in an empty folder, as Doom looks there for its configuration. */
#include <stdint.h>
#include "script.h"
#include "doom_loop.h"
#include "i_video.h"

extern byte *I_VideoBuffer;

int main(int argc, char **argv)
{
    if (argc != 4) { fprintf(stderr, "usage: ref WAD SCRIPT FRAMES\n"); return 2; }
    int frames = atoi(argv[3]);
    unsigned *held = script_read(argv[2], frames);
    dl_iwad = argv[1];
    for (int k = 0; k < frames; k++) {
        dl_update(held[k]);
        dl_draw();
        if (!dl_started()) continue;
        printf("H %d %08x %08x\n", dl_updates(), dl_picture_hash(), dl_state_hash());
        if (getenv("REF_DUMP") && atoi(getenv("REF_DUMP")) == dl_updates()) { FILE *o = fopen("frame.bin", "wb"); fwrite(I_VideoBuffer, 1, 320 * 200, o); fclose(o); }
    }
    return 0;
}
