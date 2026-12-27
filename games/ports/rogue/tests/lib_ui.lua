FAKE = { held = 0, prev = 0 }
function ui_test_start(sd)
  UI_MODE = true
  UI.mcol, UI.mrow, UI.icur, UI.runmode = 1, 1, nil, 0
  ovl_clear()
  cls(0)
  for i = 0, COLS * LINES - 1 do shown_ch[i] = -1 end
  FIXED_SEED = sd
  BOT_HOOK = nil
  KQ = {}
  for i = 0, 25 do pack_used[i] = false end
  FAKE.held, FAKE.prev = 0, 0
  btn = function(b) b = 1 << b; return FAKE.held & b ~= 0 end
  btnp = function(b) b = 1 << b; return FAKE.held & b ~= 0 and FAKE.prev & b == 0 end
  btnr = function(b) b = 1 << b; return FAKE.prev & b ~= 0 and FAKE.held & b == 0 end
  KEYLOG = {}
  local real = ui_getkey
  if not UI_LOGGED then
    UI_LOGGED = true
    local orig = ui_getkey
    ui_getkey = function(ctx) local k = orig(ctx); KEYLOG[#KEYLOG + 1] = { ctx, k }; return k end
  end
  GAME = coroutine.create(rogue_main)
end
function frame_with(mask)
  FAKE.prev = FAKE.held
  FAKE.held = mask
  GAME_UPDATE()
  coroutine.yield()
end
function press(mask, frames, gap)
  for _ = 1, frames or 3 do frame_with(mask) end
  for _ = 1, gap or 3 do frame_with(0) end
end
function last_key() local e = KEYLOG[#KEYLOG]; return e and e[2], e and e[1] end
