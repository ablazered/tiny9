import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import screens

FIELD = "OX0 >= 0 and OY0 >= 0 and OX0 + VW * P <= SW and OY0 + VH * P <= SH and (VW == W or tiny)"
HUD = "side and PX + (tiny and 36 or 48) <= SW or not side and (OY0 - 12) // 2 + 10 <= OY0 - G"
MINE = "(function() for i = 0, W * H - 1 do if bit(i, 1) then cx, cy = i % W, i // W return true end end end)()"
SAFE = '(function() for i = 0, W * H - 1 do if not bit(i, 1) and state == "play" then act_open(i % W, i // W) end end return true end)()'
PLAY = "press a 1; run 20; press right 1; run 2; press a 1; run 40"

screens.run(__file__, [
    ("title", "run 45", ['state == "title"']),
    ("play", PLAY + "; press up 1; run 2; press b 1; run 2; press left 1; run 4",
     ['state == "play"', "started and opened > 0", FIELD, HUD]),
    ("boom", PLAY + f"; peek {MINE}; press a 1; run 20", ['state == "end" and not won']),
    ("lose", PLAY + f"; peek {MINE}; press a 1; run 70", ['state == "end" and not won', "wait > 14"]),
    ("win", PLAY + f"; peek {SAFE}; run 75", ['state == "end" and won', "opened == W * H - LEVELS[level].mines"]),
])
