local STAGE_NAMES = { "1/64 ФИНАЛА", "1/32 ФИНАЛА", "1/16 ФИНАЛА", "1/8 ФИНАЛА", "1/4 ФИНАЛА", "ПОЛУФИНАЛ", "ФИНАЛ", "СУПЕРФИНАЛ" }
local PLAYER_NAMES = { "Первый игрок", "Второй игрок", "Третий игрок" }
local MONEY_VALUES = { "МИЛЛИОН", "СТО ТЫЩ", "ТЫЩА", "СТО" }
local PRIZES = { "ЗУБНУЮ ЩЕТКУ", "Порошок ARIEL", "Расчестку для усов", "Зубочистку", "Круг для унитаза", "Рулон мягкой бумаги",
  "Шнурки для калош", "Подтяжки для носков", "Беруши для ушей", "Пивную открывашку" }
local SECTOR_VALUES = { [0] = 0, 5, 0, 20, 0, 10, 0, 15, 25, 10, 0, 5, 0, 20, 0, 15 }
local ICONS = { "x2", "i15", "death", "i20", "plus", "i5", "zero", "i10", "i25", "i15", "prize", "i10", "zero", "i20", "x4", "i5" }
local DECISION_ANIM = { [0] = "p_choose_l", "p_left", "player", "p_right", "p_choose_r" }
local CHARS0 = { { "c_ia", "ИА-ИА" }, { "c_carlsen", "КАРЛСОН" }, { "c_rabbit", "КРОЛИК" }, { "c_owl", "СОВА" },
  { "c_pyat", "ПЯТАЧОК" }, { "c_vinny", "ВИННИ-ПУХ" }, { "c_freken", "ФРЕКЕН БОК" }, { "c_bagira", "БАГИРА" } }
-- Seats: sprite, label, money pile and speech bubble anchors on the 640x350 screen
local SEAT = {
  { sx = 208, sy = 118, lx = 290, ly = 120, mx = 120, my = 118, bx = 240, by = 90, cap = "1-ый ИГРОК" },
  { sx = 8, sy = 219, lx = 4, ly = 303, mx = 24, my = 193, bx = 40, by = 191, cap = "2-ой ИГРОК" },
  { sx = 360, sy = 219, lx = 356, ly = 303, mx = 376, my = 193, bx = 392, by = 191, cap = "3-ий ИГРОК" },
}
-- Offsets of the 32 icon places around the wheel rim, as x + y*640
local WHEEL_OFS = { 0x1AEE5, 0x1B175, 0x1BB85, 0x1CA94, 0x1DC20, 0x1F52B, 0x210B3, 0x22EB7, 0x24CB9, 0x26AB7, 0x288B3, 0x2A42B,
  0x2BD20, 0x2CE94, 0x2DD85, 0x2E775, 0x2E9E5, 0x2E755, 0x2DD45, 0x2CE36, 0x2BCAA, 0x2A39F, 0x28817, 0x26A13, 0x24C11,
  0x22E13, 0x21017, 0x1F49F, 0x1DBAA, 0x1CA36, 0x1BB45, 0x1B155 }
local ALPHABET = {}
for i = 0, 31 do ALPHABET[i] = utf8.char(0x410 + i) end
local QUESTIONS = {}
for _, tab in ipairs({ Q, Q2, Q3 }) do
  for _, s in ipairs(tab) do
    local w, t = s:match("^(.-)|(.*)$")
    QUESTIONS[#QUESTIONS + 1] = { w, t }
  end
end
local function typed_letters(s, max)
  local l = {}
  for _, c in utf8.codes(s) do
    if c >= 0x430 and c <= 0x44F then c = c - 0x20 elseif c == 0x451 or c == 0x401 then c = 0x415 end
    if c >= 0x410 and c <= 0x42F and #l < max then l[#l + 1] = utf8.char(c) end
  end
  return l
end
local function letters_of(w)
  local l = {}
  for _, c in utf8.codes(w) do l[#l + 1] = utf8.char(c) end
  return l
end
