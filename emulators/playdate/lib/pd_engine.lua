-- Engine functions saved before the game loads, so that game globals (`screen`, `sfx`, `print`, ...) do not break this layer.
local E = {}
for _, n in ipairs {
  "cls", "color", "pset", "pget", "line", "rect", "rectfill", "circ", "circfill", "oval", "ovalfill", "tri", "trifill",
  "poly", "polyfill", "rrect", "rrectfill", "camera", "clip", "fillp", "dither", "drawmode", "palt", "pal", "sheet", "sspr",
  "target", "grab", "sheetop", "sheetpack", "sfx", "tone", "tone_at", "snd_clear", "music", "print", "font", "text_width", "textstep",
  "btn", "btnp", "btnr", "menuitem", "save_get", "save_put", "srand", "data", "set_fps", "exit", "printh", "rspr",
  "has", "controls", "sget", "sset", "text_outline", "textbox_size",
} do E[n] = _G[n] end
E.floor, E.sqrt, E.sin, E.cos, E.atan2 = math.floor, math.sqrt, math.sin, math.cos, math.atan
return E
