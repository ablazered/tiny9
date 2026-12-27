import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import screens

RINK = "FX - 8 * K >= 0 and FX + FW + 8 * K < SW and FY >= 0 and FY + FH < SH"
HUD = "tiny and FX >= 10 or not tiny and FY >= 18 and (FY + FH + SH) // 2 + 5 * K < SH"
def shot(side):
    x, v = ("FX + FW - PUCK_R - 1", "4 * K") if side == "right" else ("FX + PUCK_R + 1", "-4 * K")
    return f"peek (function() bx, by, bvx, bvy = {x}, FY + FH / 2, {v}, 0 return true end)()"
PLAY = "press a 1; run 5; press right+up 12; run 3"

screens.run(__file__, [
    ("title", "run 45", ['state == "title"']),
    ("play", PLAY, ['state == "play"', RINK, HUD, "px > FX and px < FX + FW / 2 and py > FY and py < FY + FH"]),
    ("goal", PLAY + "; " + shot("right") + "; run 12", ['just_scored == "player" and pscore == 1 and ascore == 0']),
    ("concede", PLAY + "; " + shot("left") + "; run 12", ['just_scored == "ai" and ascore == 1 and pscore == 0']),
    ("win", PLAY + "; poke pscore 6; " + shot("right") + "; run 90", ['state == "win" and pscore == 7']),
])
