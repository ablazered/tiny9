/* A frame costs max(CPU, transfer) time with DMA (panel_dma), else CPU + transfer. The first frame after a board is set is not charged. */
static const tc_board *panel_prev_of;
static uint32_t panel_prev_gen;

static uint32_t panel_us(const uint8_t *phys) {
    const tc_board *b = tc_board_now();
    const int stride = tc_phys_stride(), h = tc_phys_h();
    int rows = 0;
    if (!b->bus_hz) return 0;
    uint8_t *const panel_prev = tc_arena_blocks()->panel_prev;
    const int first = panel_prev_of != b || panel_prev_gen != tc_arena_blocks()->gen;
    for (int y = 0; y < h; y++) {
        uint8_t *p = &panel_prev[(size_t)y * (size_t)stride];
        if (first || memcmp(p, phys + (size_t)y * (size_t)stride, (size_t)stride)) { rows++; memcpy(p, phys + (size_t)y * (size_t)stride, (size_t)stride); }
    }
    panel_prev_of = b; panel_prev_gen = tc_arena_blocks()->gen;
    if (first || !rows) return 0;
    uint64_t bytes = b->panel_frame_bytes;
    if (b->panel_row_bytes) bytes = (uint64_t)rows * b->panel_row_bytes + (b->panel_frame_bytes - (uint64_t)h * b->panel_row_bytes);
    return (uint32_t)((bytes * b->bus_bits * 1000000u + b->bus_hz - 1) / b->bus_hz);
}
