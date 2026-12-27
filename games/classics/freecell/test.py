"""FreeCell tests with button presses through tiny9 -c. Screenshots: out/t-*.png."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "tools"))
from lib import *

START = SNAP + "; run 1; press b 1; run 5"
# Deal generator check: deals 1 and 617 are the two examples from https://rosettacode.org/wiki/Deal_cards_for_FreeCell
play("deal1", START + "; peek " + FN("start(1) return true") + "; run 90",
     [ROW("JD 2D 9H JC 5D 7H 7C 5H", "KD KC 9S 5S AD QC KH 3H", "2S KS 9D QD JS AS AH 3C", "4C 5C TS QH 4H AC 4D 7S", "3S TD 4S TH 8H 2C JH 7D",
          "6D 8S 8D QS 6C 3D 8C TC", "6S 9C 2H 6H"), "deal_no == 1", "state == 'play'"])
play("deal617", START + "; peek " + FN("start(617) return true") + "; run 90",
     [ROW("7D AD 5C 3S 5S 8C 2D AH", "TD 7S QD AC 6D 8H AS KH", "TH QC 3H 9D 6S 8D 3D TC", "KD 5H 9S 3C 8S 7H 4D JS", "4C QS 9C 9H 7C 6H 2C 2S",
          "4S TS 2H 5D JC 6C JH QH", "JD KS KC 4H")])
for no in (3879, 1, 617, 7728, 31465):
    w = solution(no)
    n = len(w.split())
    play(f"win{no}", START + f"; peek " + FN(f"start({no}) return true") + "; " + keys(w) + "; run 200",
         ["state == 'won'", "won()", "wins == 1", f"#hist == {n}", "#P[5] == 13 and #P[6] == 13 and #P[7] == 13 and #P[8] == 13"])
w = solution(1)
half = " ".join(w.split()[:20])
play("half", START + "; peek " + FN("start(1) return true") + "; " + keys(half) + "; run 60", ["#hist == 20", ALL52, "plans[20] ~= nil or thinking"])
play("undo", START + "; peek " + FN("start(1) S0 = SNAP() return true") + "; " + keys(half) + "; " + keys("y" * 20) + "; run 40",
     ["#hist == 0", "SNAP() == S0", "not moving"])
play("again", START + "; peek " + FN("start(1) return true") + "; " + keys(half) + "; peek " + FN("S1 = SNAP() _init() return true") + "; run 3",
     ["SNAP() == S1", "#hist == 20 and deal_no == 1", "state == 'play'"])
play("again-undo", START + "; peek " + FN("start(1) S0 = SNAP() return true") + "; " + keys(half) + "; peek " + FN("_init() return true") + "; run 3; " + keys("y" * 20),
     ["SNAP() == S0 and #hist == 0"])
play("damaged", START + "; peek " + FN("start(1) return true") + "; " + keys(half) + "; peek " + FN("save_put(20, string.rep('\\255', 30)) _init() return true") + "; run 3",
     ["#hist < 20", ALL52, "state == 'play'"])
play("hints", START + "; peek " + FN("start(7675) return true") + "; run 400; " + keys("xa" * 60, 2) + "; run 200", ["state == 'won'", "wins == 1"])
play("rehint", START + "; peek " + FN("start(617) return true") + "; run 300; " + keys("aaraa") + "; run 700; press x 1; run 20",
     ["held ~= nil", "plans[#hist] ~= nil"])
play("safe", START + "; " + table(["9S"], [2, 2, 1, 1], ["KS 2C 3H", "KH 5C", "KC 2D"]) + "; press right 1; run 1; " + keys("aa") + "; run 60",
     ["#P[6] == 2", "#P[8] == 2"])
play("safe2", START + "; " + table([], [2, 2, 2, 1], ["KS 3H", "KH 5C", "KC 2D"]) + "; press right 1; run 1; " + keys("aa") + "; run 60", ["#P[6] == 3"])
play("run", START + "; " + RUN5 + "; press a 1; run 20",
     ["held.to[held.i].b == 10 and held.to[held.i].k == 5", "#VIEW[10] == 7"])
play("norun", START + "; " + table(["4H"], [0, 0, 0, 0], ["2S JH TS 9H 8S 7H", "3C QS", "4C AH AS", "5C KD", "6C KH", "7C KC", "8C KS", "9C QC"]) + "; press a 1; run 20",
     ["held.to[held.i].b < 5"])
play("part", START + "; " + table(["4H", "4D"], [0, 0, 0, 0], ["2S JH TS 9H 8S 7H", "3C 4S", "4C AH AS", "5C KD", "6C KH", "7C KC", "8C KS"]) + "; press a 1; run 1; press left 1; run 9",
     ["held.to[held.i].b == 16 and held.to[held.i].k == 3", "held.to[held.i].most == 3"])
play("part2", START + "; " + table(["4H", "4D"], [0, 0, 0, 0], ["2S JH TS 9H 8S 7H", "3C 4S", "4C AH AS", "5C KD", "6C KH", "7C KC", "8C KS"])
     + "; press a 1; run 1; press left 1; run 1; press up 1; run 1; press a 1; run 20", ["#P[16] == 2 and P[16][1] == 7 * 4", "#hist == 1"])
play("stuck", START + "; " + table(["KS", "KC", "QS", "QC"], [0, 0, 0, 0], ["AS 9S", "AC 9C", "AH 7S", "AD 7C", "2H 5S", "2D 5C", "2S 3S", "2C 3C"]) + "; run 5",
     ["sad == true", "say[1] == 'No moves left'", "dead[0] == true"])
play("lost", START + "; peek " + FN("start(1) return true") + "; run 90; peek " + FN("for m in all({" + LOST + "}) do do_move(m) end return true") + "; run 300; press x 1; run 5",
     ["sad == true", "say[1] == 'No way to win'", "any_move()", "#hist == 27"])
LONG = table([], [0, 0, 0, 0], ["2S 4S 6S 8S TS QS KH QC JH TC 9H 8C 7H 6C 5H 4C 3H 2C AH", "3C", "KS"])
for b, n in (("esp32s3-ls027b7dh01-400x240", ""), ("esp32s3-st7305-384x168", "-384")):
    play("long" + n, START + "; " + LONG + "; run 3", ["#P[9] == 19", "TY_[P[9][19]] + HS[P[9][19]] <= SH",
         FN("for i = 1, 18 do if TY_[P[9][i + 1]] - TY_[P[9][i]] < LV[#LV][1] - 1 then return false end end return true")], b)
play("wins", START + "; " + keys(solution(3879)) + "; run 200; " + keys("ss") + "; run 60; peek " + FN("_init() return true") + "; run 60", ["wins == 1", "state == 'won'"])
play("giveup", START + "; peek " + FN("start(11982) return true") + "; run 90; press x 1; run 9000", ["not asked", "say ~= nil or dead[0] == true"])
play("asked", START + "; peek " + FN("start(617) return true") + "; run 90; press x 1; run 2; press a 1; run 1200", ["held.a == 9", "not asked"])
for n in (50, 40000, 65535):
    play(f"count{n}", START + "; " + keys("aa") + f"; peek " + FN(f"save_put(6, string.pack('<I2', {n})) _init() return true") + "; run 30", ["#hist == 1", ALL52, "state == 'play'"])
play("lost-again", START + "; peek " + FN("start(1) return true") + "; run 90; peek " + FN("for m in all({" + LOST + "}) do do_move(m) end _init() return true") + "; run 300; press x 1; run 5",
     ["say[2] == 'from here. Ⓨ undo'"])
play("kbd0", START + "; " + keys("aasddda") + "; run 5; press start 1; run 10", ["#hist == 1 and deal_no == FIRST_DEAL"])
play("menu", START + "; " + keys("aasda") + "; run 2", ["state == 'menu' and sure", "#hist == 1"])
play("menu2", START + "; " + keys("aasdaa") + "; run 90", ["state == 'play' and #hist == 0 and deal_no ~= FIRST_DEAL"])
print("FreeCell:", len(bad), "failures")
for f in bad:
    print("FAIL", f)
sys.exit(1 if bad else 0)
