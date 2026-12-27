-- Hint solver: best-first search, a few positions per frame. Queue entry: parent * 4096 + move, move = (a - 1) * 256 + (b - 1) * 16 + k
SOLVE_MAX = 6000
do
  local Z, x = {}, 12345                           -- Z[card * 56 + what is under the card] (54: column bottom, 55: cell). The hash is a sum, so column or cell order does not change the hash.
  for i = 0, 52 * 56 do
    x = x * 1664525 + 1013904223
    Z[i] = x ~ x >> 15
  end
  local S, PM, DP, seen, Q, QN, low, W, solved

  local function enc(P)
    local t, n = {}, 0
    for p = 1, 16 do
      local A = P[p]
      n = n + 1
      t[n] = #A
      if p < 5 or p > 8 then for i = 1, #A do t[n + i] = A[i] end n = n + #A end
    end
    return string.char(table.unpack(t, 1, n))
  end
  local HOME = {}
  for s = 0, 3 do HOME[s] = {} for r = 0, 12 do HOME[s][r + 1] = r * 4 + s end end
  local function dec(s)
    local b, k, P = {string.byte(s, 1, -1)}, 1, {}
    for p = 1, 16 do
      local n, A = b[k], {}
      if p < 5 or p > 8 then
        for i = 1, n do A[i] = b[k + i] end
        k = k + n
      else
        local H = HOME[p - 5]
        for i = 1, n do A[i] = H[i] end
      end
      k = k + 1
      P[p] = A
    end
    return P
  end

  local function push(f, pm)
    f = f < 0 and 0 or f > 999 and 999 or f
    local q = Q[f]
    if not q then q = {} Q[f] = q QN[f] = 0 end
    local n = QN[f] + 1
    q[n] = pm
    QN[f] = n
    if f < low then low = f end
  end

  local function visit(pm)
    local par = pm >> 12
    local P = dec(S[par])
    if par > 0 then
      transfer(P, (pm >> 8 & 15) + 1, (pm >> 4 & 15) + 1, pm & 15)
      repeat
        local a, b = auto_from(P)
        if a then transfer(P, a, b, 1) end
      until not a
    end
    local h, h2, home = 0, 0, #P[5] + #P[6] + #P[7] + #P[8]
    -- order: cards above a lower card. breaks: neighbors that are not a run. block: cards above the next card of each home.
    local order, breaks, block, cells, empty = 0, 0, 0, 0, 0
    local low_of, runs, cnt, bad = {}, {}, {}, {}
    local n0, n1, n2, n3 = #P[5] * 4, #P[6] * 4 + 1, #P[7] * 4 + 2, #P[8] * 4 + 3
    for p = 1, 4 do
      local v = P[p][1]
      if v then cells = cells + 1 h = h + Z[v * 56 + 55] h2 = h2 + Z[v * 56 + 56] end
    end
    for p = 9, 16 do
      local A = P[p]
      local n = #A
      if n == 0 then
        empty = empty + 1
        low_of[p], runs[p], cnt[p] = 99, 0, 0
      else
        local m, r, c, u = 99, 1, 0, A[1]
        h = h + Z[u * 56 + 54]
        h2 = h2 + Z[u * 56 + 55]
        m = u >> 2
        bad[u] = false
        if u == n0 or u == n1 or u == n2 or u == n3 then c = 1 block = block + n - 1 end
        for i = 2, n do
          local v = A[i]
          local z = v * 56 + u
          h = h + Z[z]
          h2 = h2 + Z[z + 1]
          local k = v >> 2
          if k > m then order = order + 1 bad[v] = true else m = k bad[v] = false end
          if u >> 2 == k + 1 and (u ~ v) & 1 == 1 then r = r + 1 else r = 1 breaks = breaks + 1 end
          if v == n0 or v == n1 or v == n2 or v == n3 then c = c + 1 block = block + n - i end
          u = v
        end
        low_of[p], runs[p], cnt[p] = m, r, c
      end
    end
    if seen[h] == h2 then return end
    seen[h] = h2
    local me = #S + 1
    PM[me], DP[me] = pm, par > 0 and DP[par] + 1 or 0
    if home == 52 then solved = me return end
    S[me] = enc(P)
    local base = W_HOME * (52 - home) + W_ORDER * order + W_BREAK * breaks + W_BLOCK * block + W_CELL * cells - W_EMPTY * empty + W_DEPTH * (DP[me] + 1)
    local free, fc = 5 - cells, nil
    for p = 4, 1, -1 do if not P[p][1] then fc = p end end
    local e1
    for p = 16, 9, -1 do if #P[p] == 0 then e1 = p end end
    local cap = free << empty
    me = me << 12
    for a = 1, 16 do
      local A = P[a]
      local n = #A
      if n > 0 and (a < 5 or a > 8) then
        local v = A[n]
        local r, col = v >> 2, a > 8
        local run, from = 1, 0                     -- from: the decrease of the estimate when the top card leaves pile a
        local under = col and A[n - 1]
        local isnext = v == n0 or v == n1 or v == n2 or v == n3
        local sa = (a - 1) << 8
        if col then
          run = runs[a]
          if bad[v] then from = from - W_ORDER end
          if n == 1 then from = from - W_EMPTY elseif run == 1 then from = from - W_BREAK end
          from = from - W_BLOCK * (cnt[a] - (isnext and 1 or 0))
        else
          from = -W_CELL
        end
        if isnext then push(base + from - W_HOME, me | sa | (4 + (v & 3)) << 4 | 1) end
        if col and fc then push(base + from + W_CELL, me | sa | (fc - 1) << 4 | 1) end
        for b = 9, 16 do
          local B = P[b]
          local m = #B
          if b == a then
          elseif m > 0 then
            local u = B[m]
            local k = (u >> 2) - r
            if k > 0 and k <= run and k <= cap then
              local w = A[n - k + 1]
              if (w ~ u) & 1 == 1 then
                local d = 0
                if col then
                  if k == n then d = W_EMPTY * -1 elseif k == run then d = -W_BREAK end
                  local c = cnt[a]
                  for i = n - k + 1, n do
                    local z = A[i]
                    if bad[z] then d = d - W_ORDER end
                    if z == n0 or z == n1 or z == n2 or z == n3 then c = c - 1 end
                    if z >> 2 > low_of[b] then d = d + W_ORDER end
                  end
                  d = d - W_BLOCK * k * c
                else
                  d = -W_CELL
                  if r > low_of[b] then d = d + W_ORDER end
                end
                push(base + d + W_BLOCK * k * cnt[b], me | sa | (b - 1) << 4 | k)
              end
            end
          elseif b == e1 and (not col or n > 1) then
            -- A column emptied during the move counts half, because the column is not empty when the run lands there.
            push(base + from + W_EMPTY, me | sa | (b - 1) << 4 | 1)
            local k = min(run, cap >> 1)
            if k > 1 and k < n then
              local d, c = W_EMPTY - (k == run and W_BREAK or 0), cnt[a]
              for i = n - k + 1, n do
                local z = A[i]
                if bad[z] then d = d - W_ORDER end
                if z == n0 or z == n1 or z == n2 or z == n3 then c = c - 1 end
              end
              push(base + d - W_BLOCK * k * c, me | sa | (b - 1) << 4 | k)
            end
          end
        end
      end
    end
  end

  function solve_start(P)
    S, PM, DP, seen, Q, QN, low, solved = {[0] = enc(P)}, {}, {}, {}, {}, {}, 1000, nil
    visit(0)
  end

  -- Searches n more positions. Returns the move list of a solution, false if there is none, "?" after giving up, nil while searching.
  function solve_step(n)
    for _ = 1, n do
      if solved then
        local t, m, i = {}, DP[solved], solved
        while i > 1 do
          t[m] = PM[i] & 4095
          m = m - 1
          i = PM[i] >> 12
        end
        solve_stop()
        return t
      end
      if #S >= SOLVE_MAX then solve_stop() return "?" end
      while low < 1000 and (QN[low] or 0) == 0 do low = low + 1 end
      if low >= 1000 then solve_stop() return false end
      local c = QN[low]
      local q = Q[low]
      local pm = q[c]
      q[c] = nil
      QN[low] = c - 1
      visit(pm)
    end
  end

  function solve_stop() S, PM, DP, seen, Q, QN = nil end
  function solve_count() return S and #S or 0 end
end
