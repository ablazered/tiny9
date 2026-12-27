"""Checks that a board's engine memory block and the program's heap_kb budget fit the RAM of its chip."""
from board_model_base import BoardError

KIB, MIB = 1024, 1024 * 1024
DEPTH_COL_BYTES, EDGE_STRIPE_BYTES, PLANET_ROW_BYTES = 266, 780, 12     # engine/core/arena.h
PARTICLE_BYTES, PARTICLES_MAX, PARTICLES_SMALL = 36, 1024, 64            # engine/core/fx.h. PARTICLES_SMALL is the particle limit of a board with a heap under 1 MB.
SETTINGS_BYTES = 8 * KIB
HINTS_ZONE_H = 12
HIB_SAVE_IMAGE = 64 * KIB
ENGINE_KEEPS = 16 * KIB                                                  # Engine data in the area while a program runs, apart from the hibernation buffers
HEAP_SLACK = 16 * KIB
AREA_ALIGN = 4 * KIB
SAVES_AHEAD, SAVES_TASK, SAVES_SMALL = 4 * KIB, 4 * KIB, 1280           # saves.c: erase-ahead sector, writer task stack, and the writer task record with two mutexes
LIST_HDR_BYTES = 1280 + 3 + 4 + 12000                                    # store.h TC_STORE_LIST_HDR_MAX: header buffer for one listing, allocated while the catalog is in memory and no program runs
CARTS_BYTES = 16384 + 1152                                               # store_flash.c: the cartridge directory (cartdir.h T9_CARTDIR_BYTES), the mutex and the partition
CATALOG_BYTES = 64 * 300                                                 # engine/core/store.c: first 64 rows of the shell's catalog, 300 bytes each on a 32-bit chip. More than 64 cartridges double the size.
COLS_WORKER = 8 * KIB + 512                                              # par_core.c: stack, task record and semaphores of the column worker. Needs two cores and a heap of at least COLS_MIN_HEAP_KB.
COLS_MIN_HEAP_KB = 1024
DRIVERS = 4 * KIB                                                        # Panel and button drivers, allocated after the engine memory block
HEAP_OVERHEAD_PM = 20                                                    # IDF heap overhead beyond the engine's count of the program's blocks, in thousandths of heap_kb
RESERVE = 8 * KIB                                                        # IDF and driver allocations while a program runs, and growth of the firmware image's static data


def align16(n):
    return (n + 15) & ~15


def screen_need(w, h):
    return 5 * align16((w + 7) // 8 * h) + align16((w + 7) // 8 * HINTS_ZONE_H) + 2 * align16(w * 2) + align16(w * 4)


def lease_screen(w):
    return align16(w * DEPTH_COL_BYTES) + align16((w // 8 + 1) * EDGE_STRIPE_BYTES)


def arena_need(lim, w):
    """Size of the core's memory block in bytes, without the screen_need buffers. Same sum as tc_arena_need in engine/core/blocks.inc."""
    body = lim["body_kb"] * KIB
    return sum(align16(p) for p in (lim["pool_kb"] * KIB, lim["file_max_kb"] * KIB, body, body, lim["save_kb"] * KIB))


def leases(lim, w):
    planet_rows = 4096 if lim["heap_kb"] * KIB >= MIB else 512
    particles = PARTICLES_MAX if lim["heap_kb"] * KIB >= MIB else PARTICLES_SMALL
    return {"gridview": lease_screen(w), "planet": align16(planet_rows * PLANET_ROW_BYTES), "particles": align16(particles * PARTICLE_BYTES)}


def psram_reserve(lim, chip):
    return 2 * lim["save_kb"] * KIB + SETTINGS_BYTES + chip["psram_after_kb"] * KIB


def psram_heap_max(board, chip, w):
    lim, ps = board["limits"], board["hardware"]["psram"]
    area = ps["mb"] * MIB - (chip["xip_psram_kb"] + chip["psram_boot_kb"]) * KIB - arena_need(lim, w) - psram_reserve(lim, chip)
    area -= area % AREA_ALIGN
    return area, area - HIB_SAVE_IMAGE - ENGINE_KEEPS - HEAP_SLACK


def saves_need(lim):
    return 2 * lim["save_kb"] * KIB + SETTINGS_BYTES + SAVES_AHEAD + SAVES_TASK + SAVES_SMALL


def free_at_block(lim, chip):
    return chip["free_kb"] * KIB - saves_need(lim) - CARTS_BYTES


def after_block(lim, chip):
    return (COLS_WORKER if chip["cores"] > 1 and lim["heap_kb"] >= COLS_MIN_HEAP_KB else 0) + DRIVERS


def internal_heap_max(lim, chip, w):
    left = free_at_block(lim, chip) - arena_need(lim, w) - after_block(lim, chip) - RESERVE
    return left * 1000 // (1000 + HEAP_OVERHEAD_PM)


def check_memory(board, chip, widths, where):
    lim, ps = board["limits"], board["hardware"].get("psram")
    heap = lim["heap_kb"] * KIB
    for w in sorted(set(widths)):
        arena = arena_need(lim, w)
        for what_, n in leases(lim, w).items():
            if n >= heap:
                raise BoardError(f"{where}: {what_} leases {n} B on a display {w} wide, which leaves no room in heap_kb ({heap} B)")
        if ps:
            area, most = psram_heap_max(board, chip, w)
            if heap > most:
                raise BoardError(f"{where}: the memory does not fit {ps['mb']} MB of PSRAM: heap_kb {lim['heap_kb']} is over what a program can get, {most // KIB} KB (the engine's area is {area // KIB} KB after the windows of {arena} B (display {w} wide), "
                                 f"the {psram_reserve(lim, chip) // KIB} KB reserve, firmware in PSRAM {chip['xip_psram_kb']} KB + {chip['psram_boot_kb']} KB; hibernation, the engine's own memory and slack take the rest: lower heap_kb, file_max_kb, pool_kb or save_kb)")
            continue
        most = internal_heap_max(lim, chip, w)
        if heap > most:
            raise BoardError(f"{where}: the memory does not fit {chip['free_kb']} KB of free internal heap of {chip['id']}: heap_kb {lim['heap_kb']} is over what a program can get, {most // KIB} KB "
                             f"(saves {saves_need(lim)} B and cartridge directory {CARTS_BYTES} B leave {free_at_block(lim, chip)} B for the block of {arena_need(lim, w)} B (display {w} wide), "
                             f"the column worker and drivers {after_block(lim, chip)} B, the reserve {RESERVE} B and the heap's own {HEAP_OVERHEAD_PM / 10:g} %: lower heap_kb, file_max_kb, pool_kb or save_kb)")
        if CATALOG_BYTES + LIST_HDR_BYTES > most:
            raise BoardError(f"{where}: a listing of the store needs the shell's catalog {CATALOG_BYTES} B and the header scratch {LIST_HDR_BYTES} B at once, more than the {most} B a program gets on this board")
