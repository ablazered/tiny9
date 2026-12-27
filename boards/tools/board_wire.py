LS027B7DH01_ROW_EXTRA = 2
LS027B7DH01_FRAME_EXTRA = 2
AXS_BAND_ROWS = 16           # Same as T9_AXS15231B_BAND_ROWS in engine/panels/panels.h. Each band of native rows is one transaction.
AXS_BAND_CLOCKS = 32         # Command (8 clocks) and address (24 clocks) phases of each QSPI color transaction, on one data line. A data byte takes 2 clocks.
ST7305_WINDOW_EXTRA = 7


def wire(spec, v, w, h):
    """bus_hz 0: no bus. bus_bits: wire bits per byte. panel_dma 1: the transfer overlaps CPU work.
panel_row_bytes > 0: only changed rows are sent. max_refresh_hz 0: no cap."""
    stride = (w + 7) // 8
    bus, enc = spec["bus"], spec["encoder"]
    if bus == "none":
        return {"bus_hz": 0, "bus_bits": 8, "panel_dma": 1, "panel_row_bytes": 0, "panel_frame_bytes": 0, "max_refresh_hz": 0}
    hz = v["bus"].get("hz", spec["defaults"].get("hz", 0))
    refresh = v["bus"].get("max_refresh_hz", spec["defaults"].get("max_refresh_hz", 0))
    if enc == "panel_ls027b7dh01":
        row, frame = stride + LS027B7DH01_ROW_EXTRA, h * (stride + LS027B7DH01_ROW_EXTRA) + LS027B7DH01_FRAME_EXTRA
    elif enc == "panel_st7305":
        row, frame = 0, (w // 2) * (h // 4) + ST7305_WINDOW_EXTRA      # The model counts a window of changed rows as the whole frame.
    elif enc == "panel_axs15231b":
        bands = (w + AXS_BAND_ROWS - 1) // AXS_BAND_ROWS      # RGB565. The whole frame is sent each time (partial writes are unreliable on this controller). Cost is in byte times on the 4-line link.
        row, frame = 0, w * h * 2 + (bands + 1) * AXS_BAND_CLOCKS // 2
    elif enc == "panel_ssd1306":
        row, frame = 0, w * ((h + 7) // 8)
    else:
        row, frame = 0, stride * h
    return {"bus_hz": hz, "bus_bits": {"i2c": 9, "qspi": 2}.get(bus, 8), "panel_dma": int(bus in ("spi", "qspi")), "panel_row_bytes": row, "panel_frame_bytes": frame, "max_refresh_hz": refresh}
