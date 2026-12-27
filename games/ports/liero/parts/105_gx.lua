-- A sprite is a paper mask, then ink bits. Indexes: worm = worm * 42 + dir * 21 + frame, fire cone = dir * 7 + frame, char = code - 2.
local Gx = {}
do
  local G = TCD.G
  local function split(s, n) local t = {}; for i = 0, #s // n - 1 do t[i] = s:sub(i * n + 1, (i + 1) * n) end; return t end
  Gx.LI, Gx.LM, Gx.SI, Gx.SM = split(G.LI, 32), split(G.LM, 32), split(G.SI, 7), split(G.SM, 7)
  Gx.WI, Gx.WM, Gx.CI, Gx.CM = split(G.WI, 32), split(G.WM, 32), split(G.CI, 32), split(G.CM, 32)
  Gx.FG, Gx.T4, Gx.FW = split(G.FONT, 8), split(G.TEXT4, 4), { G.FONTW:byte(1, -1) }
end

function Gx.spr(ink, mask, w, h, x, y)
  color(0); blit(mask, w, h, x, y, 0)
  color(7); blit(ink, w, h, x, y, 0)
end
function Gx.large(i, x, y) Gx.spr(Gx.LI[i], Gx.LM[i], 16, 16, x, y) end
function Gx.small(i, x, y) Gx.spr(Gx.SI[i], Gx.SM[i], 7, 7, x, y) end

function Gx.text_w(s)
  local n = 0
  for i = 1, #s do local c = s:byte(i); if c >= 2 and c < 252 then n = n + Gx.FW[c - 1] end end
  return n
end

function Gx.text(s, x, y, ink)
  local fg, sh = ink or 1, 1 - (ink or 1)
  for i = 1, #s do
    local c = s:byte(i)
    if c >= 2 and c < 252 then
      local g = Gx.FG[c - 2]
      color(7 * sh); blit(g, 7, 8, x + 1, y + 1, 0)
      color(7 * fg); blit(g, 7, 8, x, y, 0)
      x = x + Gx.FW[c - 1]
    end
  end
  color(7)
end

function Gx.text_c(s, cx, y, ink) Gx.text(s, cx - Gx.text_w(s) // 2, y, ink) end

function Gx.text4(s, x, y)
  for i = 1, #s do
    local c = s:byte(i) - 65
    if c >= 0 and c < 26 then color(7); blit(Gx.T4[c], 4, 4, x, y, 0) end
    x = x + 4
  end
end
