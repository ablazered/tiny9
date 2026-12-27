import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import screens

LAYOUT = "CY + CH < PY and PY + CH < LY and MY + 22 <= HY - 14 and HY + CH <= SH - 6 and BX + BW < SW"
PLAY = "run 25; press a 1; run 30"
EIGHT = '(function() hand[sel] = 16 + 8 return true end)()'

screens.run(__file__, [
    ("title", "run 45", ['state == "title"']),
    ("play", PLAY + "; press right 1; run 2", ['state == "play" and turn == "you"', "#hand == 7 and #cpu == 7", LAYOUT]),
    ("suit", PLAY + f"; peek {EIGHT}; press a 1; run 3", ['state == "suit"']),
    ("round", PLAY + '; peek (function() finish("you", 25) return true end)(); run 25', ['state == "round" and py == 25']),
    ("over", PLAY + '; poke py 90; peek (function() finish("you", 20) return true end)(); run 20', ['state == "over" and py == 110']),
], refused=("esp32c3-st7567-128x64", "../../../engine/build/carts/crazy-eights.t9", "5 down; 15 a; 30 a; 40 down; 45 down; 50 down; 55 down; 60 down"))
