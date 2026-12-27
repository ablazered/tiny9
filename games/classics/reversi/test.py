import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import screens

LAYOUT = "BX >= 0 and BY >= 0 and BX + BW < SX and SX + SPW < SW and BY + BW <= SH"
PLAY = "press a 1; run 30; press up 1; run 2"
FULL = '(function() for i = 0, 63 do board[i] = i < 40 and 1 or 2 end end_turn() return true end)()'

screens.run(__file__, [
    ("title", "run 45", ['state == "title"']),
    ("flip", PLAY + "; press a 1; run 6", ["flip_timer > 0 and flip_who == 1", "score_p == 2"]),
    ("play", PLAY + "; press a 1; run 70", ['state == "play" and turn == 1', "score_p + score_c == 6", LAYOUT]),
    ("pass", PLAY + "; peek (function() msg_timer, passer = 30, \"CPU\" return true end)(); run 1", ["msg_timer > 0"]),
    ("over", PLAY + f"; peek {FULL}; run 65", ['state == "over" and score_p == 40 and score_c == 24']),
])
