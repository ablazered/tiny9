-- Piles: 1-4 cells, 5-8 homes, 9-16 columns. Card = rank*4+suit (ace is rank 0, suits: spades, hearts, clubs, diamonds).

-- Deal as in Microsoft FreeCell (Jim Horne, licenses/mshuffle.txt), with the rand() of Microsoft's C library from fc-solve (gen_ms_boards__rand.h, microsoft_rand_rand, licenses/fc-solve-COPYING.txt). MS suits: C, D, H, S.
SUIT_MS = {[0] = 2, 3, 1, 0}
function deal_piles(num)
  local P, deck, left = {}, {}, 52
  for p = 1, 16 do P[p] = {} end
  for i = 0, 51 do deck[i] = i end
  for i = 0, 51 do
    num = num * 214013 + 2531011
    local j = (num >> 16 & 0x7fff) % left
    left = left - 1
    local v, C = deck[j], P[9 + i % 8]
    C[#C + 1] = v // 4 * 4 + SUIT_MS[v % 4]
    deck[j] = deck[left]
  end
  return P
end

function capacity(P, b)
  local n, e = 1, 1
  for p = 1, 4 do if #P[p] == 0 then n = n + 1 end end
  for p = 9, 16 do if p ~= b and #P[p] == 0 then e = e * 2 end end
  return n * e
end

function run_len(P, p)
  local A = P[p]
  local n = #A
  if n == 0 then return 0 end
  local k = 1
  while k < n do
    local v, u = A[n - k + 1], A[n - k]
    if u >> 2 ~= (v >> 2) + 1 or (u ~ v) & 1 == 0 then break end
    k = k + 1
  end
  return k
end

-- Number of cards that can move from a to b, or 0. For an empty column, the largest number that can move.
function fits(P, a, b)
  local A, B = P[a], P[b]
  local v = A[#A]
  if not v or a == b or a > 4 and a < 9 then return 0 end
  if b < 5 then return #B == 0 and a > 8 and 1 or 0 end
  if b < 9 then return b == 5 + (v & 3) and #B == v >> 2 and 1 or 0 end
  local r = min(run_len(P, a), capacity(P, b))
  if #B == 0 then return r end
  local u = B[#B]
  local k = (u >> 2) - (v >> 2)
  if k < 1 or k > r or (A[#A - k + 1] ~ u) & 1 == 0 then return 0 end
  return k
end

function transfer(P, a, b, k)
  local A, B = P[a], P[b]
  local n, m = #A - k, #B
  for i = 1, k do B[m + i] = A[n + i] end
  for i = n + k, n + 1, -1 do A[i] = nil end
end

-- Auto-move home as in Microsoft FreeCell: http://www.solitairelaboratory.com/fcfaq.html
function auto_from(P)
  local h0, h1, h2, h3 = #P[5], #P[6], #P[7], #P[8]
  local black, red = min(h0, h2), min(h1, h3)
  for p = 1, 16 do
    if p < 5 or p > 8 then
      local A = P[p]
      local v = A[#A]
      if v then
        local s, r = v & 3, v >> 2
        if r == #P[5 + s] and (r < 2 or r <= (s & 1 == 1 and black or red)) then return p, 5 + s end
      end
    end
  end
end
