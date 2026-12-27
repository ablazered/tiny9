local WALK_STEP_SPEED   = 0.125
local WALK_RUN_SPEED    = 1.375
local JUMP_AIR_SPEED    = 1.3125
local JUMP_INIT_VY      = 4.871
local GRAVITY           = 0.25
local WATER_GRAVITY     = 0x1E / 256
local WATER_JUMP_VY     = 5.5
local FALL_MAX          = 12
local JUMP_CUT_THRESHOLD= 2.0
local JUMP_CUT_TO       = 1.0
local SLIDE_STOP_SPEED  = 0.5
local STOP_FRAMES       = 8
local KNOCK_VY          = 1.25
local KNOCK_VX          = 0.5625
local IFRAMES           = 111
local WALK_STEP_FRAMES  = 7

local TW, TH = 16, 16
local MAP_W   = 176
PLAN_W, PLAN_H = 400, 240
local MAP_H   = 15

local ST_STAND = 0
local ST_STEP  = 1
local ST_RUN   = 2
local ST_JUMP  = 3
local ST_LAND  = 4
local ST_HIT   = 5
local ST_LADDER= 6
local ST_DEAD  = 7

local WPN_BUSTER  = 0
local WPN_METAL   = 1
local WPN_AIR     = 2
local WPN_BUBBLE  = 3
local WPN_QUICK   = 4
local WPN_CRASH   = 5
local WPN_TIME    = 6
local WPN_ATOMIC  = 7
local WPN_LEAF    = 8
local ITEM1       = 9
local ITEM2       = 10
local ITEM3       = 11

local GS_TITLE    = "title"
local GS_SELECT   = "select"
local GS_PLAY     = "play"
local GS_PAUSE    = "pause"
local GS_WPNGET   = "weapon_get"
local GS_WILY_MAP = "wily_map"
local GS_GAMEOVER = "gameover"
local GS_ENDING   = "ending"
local GS_PASSWORD = "password"

-- Sprites are based on bank0A_sprites.asm (plasticsmoke/megaman2-disassembly-ca65).


local STAGE_DATA = {
  {name="METAL MAN",  bits=1<<6, music=nil, rows=nil, wpn_name="METAL BLADE"},
  {name="AIR MAN",    bits=1<<1, music=nil, rows=nil, wpn_name="AIR SHOOTER"},
  {name="BUBBLE MAN", bits=1<<3, music=nil, rows=nil, wpn_name="BUBBLE LEAD"},
  {name="QUICK MAN",  bits=1<<4, music=nil, rows=nil, wpn_name="QUICK BOOMERANG"},
  {name="CRASH MAN",  bits=1<<7, music=nil, rows=nil, wpn_name="CRASH BOMBER"},
  {name="FLASH MAN",  bits=1<<5, music=nil, rows=nil, wpn_name="TIME STOPPER"},
  {name="HEAT MAN",   bits=1<<0, music=nil, rows=nil, wpn_name="ATOMIC FIRE"},
  {name="WOOD MAN",   bits=1<<2, music=nil, rows=nil, wpn_name="LEAF SHIELD"},
}

local ORIG_BOSS_ID = {[0]=6, 1, 3, 4, 7, 5, 0, 2}
local WDMG_BLOB = {[WPN_BUSTER]="wdmg_base", [WPN_METAL]="wdmg_metal_blade", [WPN_AIR]="wdmg_air_shooter",
  [WPN_BUBBLE]="wdmg_bubble_lead", [WPN_QUICK]="wdmg_quick_boomerang", [WPN_CRASH]="wdmg_crash_bomber",
  [WPN_ATOMIC]="wdmg_atomic_fire", [WPN_LEAF]="wdmg_leaf_shield"}
local level
local function game_level() return level or difficulty() end
local function boss_weapon_damage(wpn, stage)
  local name = WDMG_BLOB[wpn]
  if not name then return 0 end
  local d = data(name):byte(ORIG_BOSS_ID[stage] + 1)
  if d == 255 then return 255 end
  if game_level() == 0 then d = d * 2 end
  return d
end

-- Stage maps from blobs/ are extracted from the disassembly (screen_layouts -> metatile_defs -> collision). Cell codes: 0 empty, 1 solid, 2 ladder, 3 spike, 4 water, 5 conveyor left, 6 conveyor right, 7 ice, 8 outside every screen (solid)
local cam_x = 0
local cam_y = 0
local stage_map = nil
local stage_num = 0    -- 0 = Metal, 1 = Air, 8 = Wily 1

local init_player, enter_stage, enter_arena
local RX0, RX1, RY0, RY1 = 0, 256, 0, 240
local BGPIC = {}
local reached_end = false
local BR = {x0 = 0, x1 = 256, y0 = 0, floor = 192}

local DARK_STAGE = {[0] = true, [3] = true, [5] = true, [6] = true, [8] = true, [9] = true, [11] = true, [12] = true, [13] = true}
local PHASES = {}
local BAYER = {[0] = 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5}
local function phase_sheet(k)
  if not PHASES[k] then
    local n = PHASES.h * 8
    local a = array(PHASES.dark and n * 2 or n, "i32")
    for i, c in ipairs(PHASES.level) do
      local m = PHASES.plane[i]
      for y = 0, 3 do
        local nib = 0
        for x = 0, 3 do if BAYER[(y + (k >> 2) & 3) * 4 + (x + k & 3)] < c then nib = nib | 8 >> x end end
        nib = nib * 0x11111111
        for row = y * 8, n - 1, 32 do
          for w = row, row + 7 do
            local v = m[w]
            if v ~= 0 then a[w] = a[w] | v & nib end
          end
        end
      end
    end
    if PHASES.dark then
      for w = 0, n - 1 do a[w] = ~a[w] end
      a:fill(-1, n)
    end
    PHASES[k] = a
  end
  return PHASES[k]
end
local function invert_bytes(str)       -- Flips every bit. The loop works in chunks because string.gsub does not see the bytes of a data() blob.
  local out = {}
  for i = 1, #str, 200 do
    local c = {str:byte(i, min(i + 199, #str))}
    for k = 1, #c do c[k] = 255 - c[k] end
    out[#out + 1] = string.char(table.unpack(c))
  end
  return table.concat(out)
end
local STAGE_BLOB = {"metal", "air", "bubble", "quick", "crash", "flash", "heat", "wood",
                    "wily1", "wily2", "wily3", "wily4", "wily5", "wily6"}
local stage_ckpt = {}
local _loaded_stage = -1
local _stage_map_cache, _stage_w, _stage_h
local function get_stage_map(n)
  if n ~= _loaded_stage then
    local name = STAGE_BLOB[mid(1, n + 1, 14)]
    -- NAME.mt: sheet tile and collision of the 4 quadrants of each metatile (order TL, BL, TR, BR). NAME.scr: the screens of the stage.
    local mt, scr = data(name .. ".mt"), data(name .. ".scr")
    mt, scr = array(#mt, "u8", mt), array(#scr, "u8", scr)
    local ns, nx, ny = scr[0], scr[1], scr[2]
    local w, h = nx * 16, ny * 15
    local col, gm = array(w * h, "u8"), array(w * h, "u16")
    col:fill(8)
    for k = 0, ns - 1 do
      local o = 3 + k * 66
      local x0, y0 = scr[o] * 16, scr[o + 1] * 15
      for mc = 0, 7 do
        for mr = 0, 7 do
          local d = scr[o + 2 + mc * 8 + mr] * 8
          local i = (y0 + mr * 2) * w + x0 + mc * 2
          gm[i] = mt[d] col[i] = mt[d + 1]
          gm[i + 1] = mt[d + 4] col[i + 1] = mt[d + 5]
          if mr < 7 then
            gm[i + w] = mt[d + 2] col[i + w] = mt[d + 3]
            gm[i + w + 1] = mt[d + 6] col[i + w + 1] = mt[d + 7]
          end
        end
      end
    end
    _stage_map_cache = col
    _stage_w, _stage_h = w, h
    World.load(name)
    local bs = data(name .. ".bgsheet")
    if DARK_STAGE[n] then bs = invert_bytes(bs) .. string.rep("\255", #bs) end
    sheet(1, bs, 256, #data(name .. ".bgsheet") // 32, 16, 16)
    local lv = data(name .. ".bglv")
    PHASES = {now = 0, h = #data(name .. ".bgsheet") // 32, dark = DARK_STAGE[n], level = {}, plane = {}}
    local len = PHASES.h * 32
    for i = 1, lv:byte(1) do
      local o = 1 + lv:byte(1) + (i - 1) * len
      PHASES.level[i], PHASES.plane[i] = lv:byte(1 + i), array(len // 4, "i32", lv:sub(o + 1, o + len))
    end
    mapsel(0) mapload(0, gm, w, h)
    BGPIC = {}
    local dark = DARK_STAGE[n]
    local function bgpics(keys, files)
      local ink, mask, h = {}, {}, 0
      for i, file in ipairs(keys) do
        local dp = data(files[i])
        local w, ph = dp:byte(1), dp:byte(2)
        local n = ((w + 7) // 8) * ph
        BGPIC[keys[i]] = {w = w, h = ph, c0 = dp:byte(3), r0 = dp:byte(4), sy = h}
        ink[#ink + 1], mask[#mask + 1] = dark and invert_bytes(dp:sub(5, 4 + n)) or dp:sub(5, 4 + n), dp:sub(5 + n, 4 + 2 * n)
        h = h + ph
      end
      sheet(0, table.concat(ink) .. table.concat(mask), BGPIC[keys[1]].w, h, BGPIC[keys[1]].w, h)
    end
    if name == "wily3" then bgpics({"guts"}, {"gutsdozer.bgpic"}) end
    if name == "wily1" then bgpics({"dragon"}, {"dragon.bgpic"}) end
    if name == "wily5" then bgpics({"wm1", "wm2"}, {"wilym1.bgpic", "wilym2.bgpic"}) end
    sheet(0)
    local c = data(name .. ".ckpt")
    for i = 0, 2 do
      local o = i * 6
      stage_ckpt[i + 1] = {x = c:byte(o + 1) + c:byte(o + 2) * 256, y = c:byte(o + 3) + c:byte(o + 4) * 256}
    end
    _loaded_stage = n
  end
  return _stage_map_cache, _stage_w, _stage_h
end

local function load_stage(n, k)
  local m, mw, mh = get_stage_map(n)
  stage_map = m MAP_W = mw MAP_H = mh
  local c = stage_ckpt[k or 1]
  return c.x, c.y
end

local function sync_room() RX0, RX1, RY0, RY1 = World.band() end

local wily_stage = 0
local wily_boss_rush_idx = 0
local wily_map_timer = 0
local wpnget_timer = 0
local GS_WILY    = "wily"
local GS_BOSS_RUSH = "boss_rush"

local start_wily_castle

local rush_boss
local function enter_boss_rush()
  wily_boss_rush_idx = 0
  rush_boss(0)
end

local p = {}
local bullets = {}
local boss_bullets = {}

local boss = nil

local GS_BOSS     = "boss"



-- Global game progress
local progress = {
  beaten  = 0,       -- bitmask: bits 0 to 7 = Heat, Air, Wood, Bubble, Quick, Flash, Metal, Crash
  weapons = 0,
  items   = 0,
  etanks  = 0,
  lives   = 3,
  difficulty = 0,    -- 0=Normal, 1=Difficult
}

local game_state = GS_TITLE

local tick = 0

local function tile_at(tx, ty)
  local wx, wy = tx * TW, ty * TH
  if wx < RX0 or wx >= RX1 then return 1 end
  if wy >= RY1 then return 0 end
  if wy < RY0 then ty = RY0 // TH end
  return stage_map[ty * MAP_W + tx]
end

local function tile_p(tx, ty)
  local c = E.cached_tile(tx * TW + 8, ty * TH + 8)
  if c then return c end
  return tile_at(tx, ty)
end

local function solid(t)
  return t == 1 or t == 5 or t == 6 or t == 7 or t == 8
end

local function px_to_tx(wx) return flr(wx / TW) end
local function py_to_ty(wy) return flr(wy / TH) end

function init_player(sx, sy)
  p.x    = sx
  p.y    = sy
  p.vx   = 0
  p.vy   = 0
  p.w    = 16
  p.h    = 19
  p.dir  = 1
  p.state= ST_STAND
  p.step_timer = 0
  p.anim = 0
  p.iframes= 0
  p.hp   = 28
  p.weapon = WPN_BUSTER
  p.on_ground = false
  p.on_ladder = false
  p.shoot_timer = 0
  p.knock_timer = 0
  p.dead = false
  p.intro, p.dead_t, p.dead_fx, p.dead_pit, p.stop_t, p.land_t = nil, nil, nil, nil, nil, nil
  p.anim_frame = 0
  p.anim_tick = 0
  E.wpn.reset()
end

local function arena_floor(r)
  local cx = flr((r.x0 + 40) / TW)
  for ty = flr(r.y0 / TH) + 2, flr(r.y1 / TH) - 1 do
    if solid(tile_at(cx, ty)) then return ty * TH end
  end
  return r.y1
end

function enter_stage(n, k)
  RNGS.s, E.frame = 0x2B42F, 0
  local sx, sy = load_stage(n, k)
  init_player(sx, sy)
  E.ent = {}
  World.set(World.room_at(sx + 8, p.y + 9), p)
  sync_room()
  for _ = 1, 24 do
    if solid(tile_p(px_to_tx(p.x + 8), py_to_ty(p.y + p.h - 1))) then p.y = p.y - 1 else break end
  end
  World.set(World.room_at(sx + 8, p.y + 9), p)
  E.conveyor_type, p.tele = 0, nil
  E.cam_reset()
  if E.boss then E.boss.phase = 0 end
  boss = nil
  E.stage = n < 8 and ORIG_BOSS_ID[n] or n
  E.beams, p.scrolling = {}, nil
  E.bg_reset()
  World.on_leave = function() p.plat = nil E.reset() end
  World.on_arrive = function(i)
    sync_room()
    E.beams = {}
    if i == #World.rooms and n ~= 8 then reached_end = true end   -- Wily 1 has no boss door: entities $63 and $64 start the dragon
  end
  reached_end = false
  sync_room()
  cam_x, cam_y = World.cx, World.cy
end

function enter_arena(n)
  load_stage(n, 1)
  local r = World.rooms[#World.rooms]
  World.cur = #World.rooms
  sync_room()
  BR.x0, BR.x1, BR.y0 = r.x0, r.x1, r.y0
  BR.floor = arena_floor(r)
  init_player(r.x0 + 32, BR.floor - 19)
  E.conveyor_type, p.tele = 0, nil
  World.set(World.cur, p)
  cam_x, cam_y = World.cx, World.cy
end

local function player_on_ladder_tile()
  local cx = p.x + p.w / 2
  local ty_top = py_to_ty(p.y)
  local ty_bot = py_to_ty(p.y + p.h - 1)
  for ty = ty_top, ty_bot do
    local t = tile_p(px_to_tx(cx), ty)
    if t == 2 then return true, px_to_tx(cx), ty end
  end
  return false
end

local function player_tile_check()
  local x0 = p.x + 2
  local x1 = p.x + p.w - 3
  local y0 = p.y
  local y1 = p.y + p.h

  local on_ground   = solid(tile_p(px_to_tx(x0), py_to_ty(y1))) or
                      solid(tile_p(px_to_tx(x1), py_to_ty(y1)))
  p.plat = nil
  if not on_ground and p.vy <= 0 then
    p.plat = E.platform(p.x + p.w / 2, y1)
    on_ground = p.plat ~= nil
  end
  if not on_ground and p.vy <= 0 and not p.plat and not btn(BTN_DOWN) then
    local tx, row = px_to_tx(p.x + p.w / 2), py_to_ty(y1)
    on_ground = tile_p(tx, row) == 2 and tile_p(tx, row - 1) ~= 2
  end
  local hit_ceiling = solid(tile_p(px_to_tx(x0), py_to_ty(y0))) or
                      solid(tile_p(px_to_tx(x1), py_to_ty(y0)))
  p.door = tile_p(px_to_tx(p.x + p.w), py_to_ty(p.y + p.h/2)) == 8
  local hit_wall_r  = solid(tile_p(px_to_tx(p.x + p.w), py_to_ty(p.y + p.h/2)))
  local hit_wall_l  = solid(tile_p(px_to_tx(p.x - 1),   py_to_ty(p.y + p.h/2)))
  return on_ground, hit_ceiling, hit_wall_r, hit_wall_l
end

local function player_snap_to_ground()
  if p.plat then p.y = p.plat.plat_y - p.h return end
  local ty = py_to_ty(p.y + p.h)
  p.y = ty * TH - p.h
end

local function update_player()
  if p.dead then return end
  if p.state == ST_DEAD then return end
  p.dead_pit = nil

  tick += 1
  if p.stop_t and p.stop_t > 0 then p.stop_t -= 1 end
  if p.land_t and p.land_t > 0 then p.land_t -= 1 end
  if p.tele then return end
  p.water = tile_p(px_to_tx(p.x + 8), py_to_ty(p.y + 5)) == 4
  if p.water and not p.was_water and p.vy < 0 and not (E.boss and E.boss.phase ~= 0 and E.boss.id == 3) then E.wpn.splash() end
  p.was_water = p.water
  local btn, btnp = btn, btnp
  if E.boss_lock and E.boss_lock() then btn = function() return false end btnp = btn end

  if World.busy() then
    World.update(p, false)
    cam_x, cam_y = World.cx, World.cy
    if not World.busy() then sync_room() end
    return
  end

  if p.iframes > 0 then p.iframes -= 1 end

  if p.shoot_timer > 0 then p.shoot_timer -= 1 end

  local foot_tile = tile_at(px_to_tx(p.x + p.w/2), py_to_ty(p.y + p.h))
  local conveyor_push = 0
  if foot_tile == 6 and p.on_ground then conveyor_push =  0.5 end
  if foot_tile == 5 and p.on_ground then conveyor_push = -0.5 end
  local body_tile = tile_at(px_to_tx(p.x + p.w/2), py_to_ty(p.y + p.h/2))
  if (body_tile == 3 or foot_tile == 3) and p.hp > 0 then
    p.hp = 0 p.state = ST_DEAD p.dead_t = 0 E.sfxn("death") return
  end

  if p.state == ST_HIT then
    p.x += p.vx
    p.y -= p.vy
    p.vy -= p.water and WATER_GRAVITY or GRAVITY
    local on_gnd, hit_ceil, hit_r, hit_l = player_tile_check()
    if (hit_r and p.vx > 0) or (hit_l and p.vx < 0) then p.x -= p.vx p.vx = 0 end
    if on_gnd and p.vy < 0 then player_snap_to_ground() p.vy = 0 end
    if hit_ceil and p.vy > 0 then p.vy = 0 end
    p.on_ground = on_gnd
    p.knock_timer -= 1
    if p.knock_timer <= 0 then
      p.vy = 0
      p.state = p.on_ground and ST_STAND or ST_JUMP
    end

  elseif p.state == ST_LADDER then
    local on_lad, lx, ly = player_on_ladder_tile()
    if not on_lad then
      p.state = ST_JUMP
      p.vy = 0
    else
      p.x = lx * TW + (TW - p.w) / 2
      local cy = p.y + 9
      local lt = tile_p(lx, py_to_ty(cy - 12)) == 2 or tile_p(lx, py_to_ty(cy - 4)) == 2
      if p.shoot_timer > 0 then
      elseif btn(BTN_UP) and not lt then
        p.y = flr(cy / 16) * 16 - 12 - 9
        p.state, p.vy = ST_STAND, 0
      elseif btn(BTN_UP) then
        p.y -= 0.75
      elseif btn(BTN_DOWN) then
        p.y += 0.75
      end
      if btn(BTN_B) and btn(BTN_LEFT) ~= btn(BTN_RIGHT) then p.dir = btn(BTN_LEFT) and -1 or 1 end
      if btnp(BTN_A) and not (btn(BTN_UP) or btn(BTN_DOWN)) then
        p.vy, p.state = 0, ST_JUMP
      end
    end

  else
    local moving = false
    if p.state ~= ST_HIT then
      if btn(BTN_LEFT) then
        p.dir = -1
        moving = true
        if p.state == ST_STAND then
          p.state = ST_STEP
          p.step_timer = WALK_STEP_FRAMES
        end
      elseif btn(BTN_RIGHT) then
        p.dir = 1
        moving = true
        if p.state == ST_STAND then
          p.state = ST_STEP
          p.step_timer = WALK_STEP_FRAMES
        end
      else
        if p.state == ST_RUN or p.state == ST_STEP then
          p.vx = p.dir * (p.state == ST_RUN and WALK_RUN_SPEED or WALK_STEP_SPEED)
          if p.state == ST_RUN then p.stop_t = STOP_FRAMES + 1 end
          p.state = ST_STAND
        else
          p.vx = p.stop_t and p.stop_t > 0 and p.dir * SLIDE_STOP_SPEED or 0
        end
      end
    end
    local slide = moving and p.stop_t and p.stop_t > 0
    if moving then p.stop_t = 0 end

    if p.state == ST_STEP then
      p.step_timer -= 1
      if p.step_timer <= 0 then p.state = ST_RUN end
      p.vx = p.dir * (slide and SLIDE_STOP_SPEED or WALK_STEP_SPEED)
    elseif p.state == ST_RUN then
      p.vx = p.dir * WALK_RUN_SPEED
    elseif p.state == ST_JUMP then
      if btn(BTN_LEFT) then
        p.dir = -1
        p.vx = -JUMP_AIR_SPEED
      elseif btn(BTN_RIGHT) then
        p.dir = 1
        p.vx = JUMP_AIR_SPEED
      else
        p.vx = 0
      end
    end

    p.x += conveyor_push

    if p.state == ST_JUMP then
      p.vy -= p.water and WATER_GRAVITY or GRAVITY
      if p.vy < -FALL_MAX then p.vy = -FALL_MAX end
      if not btn(BTN_A) and p.vy > JUMP_CUT_THRESHOLD then
        p.vy = JUMP_CUT_TO
      end
    end

    if (p.state == ST_STAND or p.state == ST_STEP or p.state == ST_RUN or p.state == ST_LAND) then
      if btnp(BTN_A) then
        p.vy = p.water and WATER_JUMP_VY or JUMP_INIT_VY
        p.state = ST_JUMP
        E.sfxn("jump")
      end
    end

    if p.on_ground or p.state == ST_JUMP then
      local on_lad, lx, ly = player_on_ladder_tile()
      if on_lad and (btn(BTN_UP) or btn(BTN_DOWN)) then
        p.state = ST_LADDER
        p.vy = 0
        p.vx = 0
      elseif p.on_ground and btn(BTN_DOWN) and tile_p(px_to_tx(p.x + p.w / 2), py_to_ty(p.y + p.h)) == 2 then
        p.state, p.vy, p.vx = ST_LADDER, 0, 0
        p.y += 12
      end
    end

    if p.shoot_timer > 0 and E.wpn.fire_dir == 3 and p.state ~= ST_LADDER then p.vx = 0 end

    p.x += p.vx
    p.y -= p.vy

    local on_gnd, hit_ceil, hit_r, hit_l = player_tile_check()
    if hit_r and p.vx > 0 then
      p.x = flr(p.x / TW) * TW + TW - p.w - 1
      p.vx = 0
    end
    if hit_l and p.vx < 0 then
      p.x = (flr(p.x / TW) + 1) * TW
      p.vx = 0
    end
    if on_gnd and p.vy < 0 then
      player_snap_to_ground()
      p.vy = 0
      if p.state == ST_JUMP then
        E.sfx(0x29)
        if btn(BTN_LEFT) or btn(BTN_RIGHT) then
          p.state = ST_RUN
        else
          p.state = ST_STAND
          p.land_t = 4
        end
      end
    end
    if hit_ceil and p.vy > 0 then
      p.vy = 0
    end
    p.on_ground = on_gnd
    if not on_gnd and p.state ~= ST_JUMP and p.state ~= ST_LADDER then
      p.state = ST_JUMP
      p.vy = 0
    end
  end

  if btn(BTN_B) then
    if p.state ~= ST_HIT then E.wpn.fire() end
  else
    E.wpn.release()
  end

  local pit = World.update(p, p.state == ST_LADDER)
  cam_x, cam_y = World.cx, World.cy
  if World.busy() then p.vx, p.scrolling = 0, true end                      -- Only vx is cleared, so the fall speed is kept through the scroll.
  if pit and p.hp > 0 then p.hp = 0 p.state = ST_DEAD p.dead_pit = true p.dead_t = 0 E.sfxn("death") end
end

local function update_bullets() E.wpn.update() end

local function hit_player(damage)
  if p.state == ST_DEAD then return end
  if p.iframes > 0 then return end
  if p.state == ST_HIT then return end
  p.hp -= damage
  if p.hp <= 0 then
    p.hp = 0
    p.state = ST_DEAD
    p.dead_t = 0
    E.sfxn("death")
    return
  end
  p.vx = -p.dir * KNOCK_VX
  p.vy = KNOCK_VY
  p.stop_t = 0
  p.spark = {x = p.x + 8, y = p.y + 9, anim = 0, frame = 0}
  p.state = ST_HIT
  p.knock_timer = 27
  E.player_set_sprite(2, 0) E.player_set_anim(1)
  p.iframes = IFRAMES
  E.sfxn("hurt")
end

E.hit_player = hit_player
local WPN_ENERGY = E.wpn.energy

local function drop_item(x, y)
  if boss then return end
  local r = flr(grnd(100))
  local t
  if game_level() == 0 then
    t = r < 28 and nil or r < 38 and 0x79 or r < 48 and 0x77 or r < 78 and 0x78 or r < 98 and 0x76 or r == 99 and 0x7B
  else
    t = r < 48 and nil or r < 73 and 0x79 or r < 88 and 0x77 or r < 93 and 0x78 or r < 97 and 0x76 or r == 98 and 0x7B
  end
  if t then local _, e = E.spawn(t, x, y) if e then e.flags = 0x84 end end
end

local function spawn_enemies_for_stage(n)
  E.load(STAGE_BLOB[n + 1])
  E.spr_load(STAGE_BLOB[n + 1])
  return {}
end

local function update_enemies()
  if game_state ~= GS_PLAY and game_state ~= GS_BOSS and game_state ~= GS_BOSS_RUSH then return end
  if p.scrolling then p.scrolling = World.busy() return end
  E.update()
  if E.wind ~= 0 then p.x = p.x + E.wind E.wind = 0 end
  if E.conveyor_type == 1 then
    local sp = (E.scroll_lock_lo or 0) / 256 + (E.scroll_lock_hi or 0)
    p.x = p.x + (E.platform_facing == 0x40 and sp or -sp)
  end
  if p.plat then p.x = p.x + p.plat.x - p.plat.ox p.y = p.y + p.plat.y - p.plat.oy end
end

local function update_enemy_bullet_hits() end

local function draw_enemies()
  if game_state ~= GS_PLAY and game_state ~= GS_BOSS and game_state ~= GS_BOSS_RUSH then return end
  E.draw(flr(cam_x))
end

local DX = {0, 0, -5, 5, -5, 8, -5, 5}
local DY = {-8, 8, -5, 5, 0, 0, 5, -5}
local RXS = {0, 0, 0, 0, 0x60, 0x60, 0x60, 0x60, 0, 0xC0, 0, 0xE0}
local RXW = {0, 2, 0, 2, 1, 1, 1, 1, 0, 0, 0, 0}
local RYS = {0, 0, 0, 0, 0x60, 0xA0, 0xA0, 0x60, 0xC0, 0, 0x40, 0}
local RYW = {2, 0, -2, 0, 1, -2, -2, 1, 0, 0, -1, 0}
local RFL = {0, 1, 0, 0, 1, 1, 0, 0, 0, 1, 0, 0}
local begin_intro
local function checkpoint()
  local k, sc = 1, World.screen_at(p.x + 8, mid(RY0, p.y + 9, RY1 - 1))
  for i = 2, 3 do
    if World.screen_at(stage_ckpt[i].x + 8, stage_ckpt[i].y + 9) <= sc then k = i end
  end
  return k
end
local function death_piece(x, y, vx, vy) return {x = x, y = y, vx = vx, vy = vy, anim = 1, frame = 0} end
local death_step
death_step = function()
  local t = p.dead_t or 0
  local pcs = p.dead_fx
  if t == 0 or not pcs then pcs = {} p.dead_fx = pcs end
  local cx, cy = p.x + 8, p.y + 9
  if not p.dead_pit and t < 16 then
    if t % 2 == 0 then
      local i = t % 8
      pcs.pair = {death_piece(cx + DX[i + 1], cy + DY[i + 1], 0, 0), death_piece(cx + DX[(i + 1) % 8 + 1], cy + DY[(i + 1) % 8 + 1], 0, 0)}
    end
  elseif not p.dead_pit and t == 16 then
    pcs.pair = nil
    pcs.ring = {}
    for i = 1, 12 do
      local vx = RXW[i] + RXS[i] / 256
      if RFL[i] == 1 then vx = -vx end
      pcs.ring[i] = death_piece(cx, cy, vx, RYW[i] + RYS[i] / 256)
    end
  end
  if pcs.ring then for _, c in ipairs(pcs.ring) do c.x += c.vx c.y -= c.vy end end
  p.dead_t = t + 1
  if NO_INTRO then
    if not transitioning() then
      progress.lives -= 1
      after(60, function()
        if progress.lives <= 0 then
          game_state = GS_GAMEOVER
          gameover_timer = 0
          E.mus(0x0F)
        else
          enter_stage(stage_num, checkpoint())
          p.hp = 28
          game_state = GS_PLAY
          play_stage_music(stage_num)
        end
      end)
    end
    return
  end
  if p.dead_t >= (p.dead_pit and 224 or 176) then
    p.dead_t, p.dead_fx = nil, nil
    progress.lives -= 1
    if progress.lives <= 0 then
      game_state = GS_GAMEOVER
      gameover_timer = 0
      E.mus(0x0F)
    else
      enter_stage(stage_num, checkpoint())
      E.reset()
      p.hp = 28
      game_state = GS_PLAY
      play_stage_music(stage_num)
      begin_intro()
    end
  end
end

local function draw_death()
  local pcs = p.dead_fx
  if not pcs then return end
  local function one(c)
    E.sprite_step(c, "S", 0x25)
    E.sprite_draw("S", 0x25, c.sa or c.anim, flr(c.x), flr(c.y), false, flr(cam_x))
  end
  for _, c in ipairs(pcs.pair or {}) do one(c) end
  for _, c in ipairs(pcs.ring or {}) do one(c) end
end

begin_intro = function()
  if NO_INTRO then return end
  p.intro = {t = 0, phase = 1}
end

local function intro_step()
  local it = p.intro
  it.t += 1
  if it.phase == 1 then
    if it.t >= 192 then
      it.phase, it.t = 2, 0
      local landy = p.y + 9 - flr(cam_y)
      it.ly = landy
      it.y = 0x14
      E.player_set_sprite(0x0B, 0) E.player_set_sprite(0, 0)
    end
  elseif it.phase == 2 then
    if it.y < it.ly then it.y = min(it.ly, it.y + 16) else it.phase, it.t = 3, 0 E.snd(0x30) end
  elseif it.phase == 3 then
    E.player_set_sprite(0, 0)
    E.player_step()
    if E.player_anim() >= 4 then p.intro = nil E.player_set_sprite(3, 0) end
  end
end

local function draw_intro()
  local it = p.intro
  if it.phase == 1 then
    if it.t % 16 < 8 then
      camera()
      E.scr.text("READY", (SCREEN_W - 40) // 2, flr(SCREEN_H * 0.4), not DARK_STAGE[_loaded_stage])
      camera(0, flr(cam_y))
    end
  elseif it.phase == 2 then
    E.player_set_sprite(0, 0)
    E.player_draw(flr(p.x + 8), flr(it.y + flr(cam_y)), p.dir > 0, flr(cam_x), false)
  else
    E.player_draw(flr(p.x + 8), flr(p.y + 9), p.dir > 0, flr(cam_x), false)
  end
end

function player_substate()
  local s = p.state
  if s == ST_HIT then return 2
  elseif s == ST_STEP then return 4
  elseif s == ST_RUN then return 5
  elseif s == ST_JUMP then return 6
  elseif s == ST_LADDER then
    local lx = px_to_tx(p.x + p.w / 2)
    local cy = p.y + 9
    return tile_p(lx, py_to_ty(cy - 12)) == 2 and 9 or 10
  elseif p.stop_t and p.stop_t > 0 then return 7
  elseif p.land_t and p.land_t > 0 then return 8 end
  return 3
end

local function draw_player()
  if p.dead then return end
  if p.state == ST_DEAD then draw_death() return end
  if p.intro then draw_intro() return end
  local flick = p.iframes > 0 and (p.iframes % 4) < 2
  if p.tele then E.player_set_sprite(0x0B, 0) E.player_draw(flr(p.x + 8), flr(p.y + 9), p.dir > 0, flr(cam_x), false) return end
  local hold = p.state == ST_LADDER and not (btn(BTN_UP) or btn(BTN_DOWN))
  if p.spark then
    if E.sprite_step(p.spark, "S", 0x24) then E.sprite_draw("S", 0x24, p.spark.sa, flr(p.spark.x), flr(p.spark.y), false, flr(cam_x)) else p.spark = nil end
  end
  E.player_frame(player_substate(), p.shoot_timer > 0 and E.wpn.fire_dir or 0, flr(p.x + 8), flr(p.y + 9), p.dir > 0, flr(cam_x), flick, hold)
end

local function draw_stage()
  local tx_start = flr(cam_x / TW)
  local tx_end   = tx_start + flr(SCREEN_W / TW) + 2
  local ty_start = flr(cam_y / TH)
  local ty_end   = min(MAP_H - 1, flr((cam_y + SCREEN_H - 1) / TH))
  camera()
  clip()
  local cx0 = flr(cam_x)
  local lx, rx = 0, SCREEN_W
  if not World.busy() then
    lx, rx = max(0, RX0 - cx0), min(SCREEN_W, RX1 - cx0)
    if lx > 0 then rectfill(0, 0, lx - 1, SCREEN_H, 7) end
    if rx < SCREEN_W then rectfill(rx, 0, SCREEN_W, SCREEN_H, 7) end
    clip(lx, 0, rx - lx, SCREEN_H)
  end
  camera(0, flr(cam_y))
  sheet(1) mapsel(0)
  local dy = E.cam_dy >= 128 and E.cam_dy - 256 or E.cam_dy
  local k = (-cx0 & 3) + 4 * (dy - flr(cam_y) & 3)
  if k ~= PHASES.now then PHASES.now = k sheet(1, phase_sheet(k), 256, PHASES.h, 16, 16) end
  local b = E.boss
  if b and E.cam_dx ~= 0 and b.phase ~= 0 then
    map(tx_start, ty_start, tx_start * TW - cx0, ty_start * TH + dy, tx_end - tx_start + 1, ty_end - ty_start + 1)
    local pg = flr(b.x / 256) * 256
    local cl, cr = max(lx, pg - cx0), min(rx, pg + 256 - cx0)
    clip(cl, 0, cr - cl, SCREEN_H)
    rectfill(cl, ty_start * TH + dy, cr - 1, ty_start * TH + dy + SCREEN_H, DARK_STAGE[_loaded_stage] and 7 or 0)
    local dm = E.cam_dx % 256
    for _, off in ipairs({dm, dm - 256}) do
      map(flr(pg / TW), ty_start, pg - cx0 + off, ty_start * TH + dy, 256 // TW, ty_end - ty_start + 1)
    end
    clip(lx, 0, rx - lx, SCREEN_H)
  else
    map(tx_start, ty_start, tx_start * TW - cx0, ty_start * TH + dy, tx_end - tx_start + 1, ty_end - ty_start + 1)
  end
  if SCREEN_H > PLAN_H and not World.busy() then
    local top = flr(cam_y)
    for _, r in ipairs({{top, RY0}, {RY1, top + SCREEN_H}}) do
      if r[2] > r[1] then
        color(0) rectfill(0, r[1], SCREEN_W - 1, r[2] - 1, 0)
        color(7) pattern(2) rectfill(0, r[1], SCREEN_W - 1, r[2] - 1, 7) pattern(0)
      end
    end
  end
  local key
  if b then
    if b.id == 8 and b.phase >= 3 and b.phase < 0xFE then key = "dragon"
    elseif b.id == 10 and b.phase >= 2 and b.phase < 0xFE then key = "guts"
    elseif b.id == 12 and b.phase >= 1 and not (b.phase == 7 and b.ai_state ~= 0) then
      local second = b.phase >= 5 or (b.phase == 4 and b.ai_state >= 2 and b.action_timer >= 0x16) or b.phase == 7
      if second then key = "wm2" elseif b.phase >= 2 or (b.phase == 1 and b.ai_state == 3 and b.action_timer >= 0x0E) or b.phase == 4 then key = "wm1" end
    end
  end
  local pic = key and BGPIC[key]
  if pic then
    local _, _, ry0 = World.band()
    local pg = flr(b.x / 256) * 256
    sheet(0)
    local cl, cr = max(lx, pg - cx0), min(rx, pg + 256 - cx0)
    clip(cl, 0, cr - cl, SCREEN_H)
    local px = (pic.c0 * 8 + E.cam_dx) % 256
    for _, off in ipairs({px, px - 256}) do
      sspr(0, pic.sy, pic.w, pic.h, pg - cx0 + off, ry0 + pic.r0 * 8 + dy)
    end
    clip(lx, 0, rx - lx, SCREEN_H)
  end
  if b and b.id == 13 and b.phase < 2 and b.phase ~= 0 then rectfill(lx, RY0, rx - 1, RY1 - 1, 7) end
  if b and b.id == 13 and b.phase >= 3 then
    if b.ai_state >= 4 then E.scr.lab(RX0 - cx0, RY0, b.ai_state >= 7)
    elseif E.boss_fc & 4 == 0 then rectfill(lx, RY0, rx - 1, RY1 - 1, 0) end
  end
  E.draw_bgparts(cx0)
  E.draw_dark(lx, rx - 1, flr(cam_y), flr(cam_y) + SCREEN_H)
  E.draw_beams(cx0)
  sheet(0)
end

local function draw_bullets() E.wpn.draw(flr(cam_x)) end

local HP_BAR_X = 4
local HP_BAR_Y = 2
local HP_MAX   = 28
local BAR_TICK = 3
local TICKS = string.rep("\0\xE0\xE0", HP_MAX)

local function draw_hp_bar(x, y, cur, max_val, label)
  rectfill(x - 2, y - 2, x + BAR_TICK + 5, y + max_val * BAR_TICK + 3, 0)
  rect(x, y, x + BAR_TICK + 3, y + max_val * BAR_TICK + 1, 7)
  local rows = cur * BAR_TICK
  if rows > 0 then color(7) blit(TICKS:sub(1, rows), 3, rows, x + 2, y + max_val * BAR_TICK + 1 - rows, 0) end
  print(label, x, y - 10, 7)
end

local function draw_hud()
  camera()
  clip()
  draw_hp_bar(HP_BAR_X, HP_BAR_Y, p.hp, HP_MAX, "")
  if p.weapon > 0 then draw_hp_bar(HP_BAR_X + 12, HP_BAR_Y, WPN_ENERGY[p.weapon + 1], HP_MAX, "") end
end

local STAGE_MUSIC = {[0] = 5, 4, 7, 6, 2, 0, 3, 1, 8, 8, 9, 9, 9, 9}
local function play_boss_battle() E.mus(0x0B) end
local function play_stage_select() E.mus(0x0C) end
local function play_wily_stage() E.mus(STAGE_MUSIC[stage_num] or 8) end
function play_stage_music(n) E.mus(STAGE_MUSIC[n] or 5) end

function start_wily_castle()
  wily_stage, stage_num, wily_map_timer = 1, 8, 0
  game_state = GS_WILY_MAP
  E.mus(0x12)
end

local title_tick, menu_row = 0, nil

local function update_title()
  title_tick += 1
  local up_down = btnp(BTN_UP) or btnp(BTN_DOWN)
  local go = btnp(BTN_A) or btnp(BTN_START)
  if up_down then
    if menu_row then menu_row = 1 - menu_row else level = 1 - game_level() end
    E.snd(0x2F)
  elseif menu_row and btnp(BTN_B) then
    menu_row = nil
  elseif go and not menu_row and not NO_INTRO then
    menu_row = 0
    E.sfxn("select")
  elseif go and menu_row ~= 1 then
    transition("iris", 20, function()
      menu_row = nil
      game_state = GS_SELECT
      play_stage_select()
    end)
    E.sfxn("select")
  elseif go or btnp(BTN_SELECT) then
    menu_row = nil
    init_password_screen()
    E.mus(0x10)
    game_state = GS_PASSWORD
    E.sfxn("select")
  end
end

local function draw_title()
  if menu_row then E.scr.menu(menu_row, title_tick) else E.scr.title(game_level(), title_tick) end
end

local select_col, select_row = 1, 1
local select_tick, select_note = 0, 0
local intro_t = nil

local function stage_beaten(n) return progress.beaten & STAGE_DATA[n + 1].bits ~= 0 end

local function start_stage(n, effect)
  stage_num = n
  enter_stage(n, 1)
  transition(effect, effect == "wipe" and 30 or 12, function()
    intro_t = nil
    game_state = GS_PLAY
    begin_intro()
    spawn_enemies_for_stage(n)
    play_stage_music(n)
  end)
end

local function update_select()
  select_tick += 1
  local go = btnp(BTN_A) or btnp(BTN_START)
  local n = E.scr.GRID[select_row + 1][select_col + 1]
  if intro_t then
    if intro_t >= E.scr.INTRO_NAME and transitioning() then return end
    intro_t += 1
    if intro_t == E.scr.INTRO_FLASH then E.mus(0x0A) end
    if intro_t >= E.scr.INTRO_END or (go and intro_t > E.scr.INTRO_NAME + 40) then start_stage(n, "fade") end
    return
  end
  if select_note > 0 then select_note -= 1 end
  local c, r = select_col, select_row
  if btnp(BTN_RIGHT) then c = min(2, c + 1) end
  if btnp(BTN_LEFT) then c = max(0, c - 1) end
  if btnp(BTN_DOWN) then r = min(2, r + 1) end
  if btnp(BTN_UP) then r = max(0, r - 1) end
  if btnp(BTN_RIGHT) or btnp(BTN_LEFT) or btnp(BTN_DOWN) or btnp(BTN_UP) then select_col, select_row, select_note = c, r, 0 E.snd(0x2F) end
  if not go then return end
  if n < 0 then
    if progress.beaten == 0xFF then start_wily_castle() else select_note = 120 end
  elseif stage_beaten(n) then
    return
  elseif NO_INTRO then
    E.sfxn("select")
    start_stage(n, "wipe")
  else
    E.snd(0x3A)
    intro_t = 0
  end
end

local function draw_select()
  if intro_t and intro_t >= E.scr.INTRO_FLASH then E.scr.intro(E.scr.GRID[select_row + 1][select_col + 1], intro_t - E.scr.INTRO_FLASH) return end
  local flash = intro_t and intro_t & 4 ~= 0
  E.scr.select(select_col, select_row, function(n) return stage_beaten(n) or (flash and n == E.scr.GRID[select_row + 1][select_col + 1]) end, select_tick,
               select_note > 0 and "BEAT 8 FIRST" or nil)
end

local function enter_boss_room()
  if E.boss and E.boss.phase ~= 0 then return end
  local r = World.rooms[World.cur]
  BR.x0, BR.x1, BR.y0 = r.x0, r.x1, r.y0
  BR.floor = arena_floor(r)
  E.boss_stage = E.stage
  local id = E.stage
  E.sync_win()
  E.boss_start(id)
  boss = E.boss
  game_state = GS_BOSS
  play_boss_battle()
end

local function wily_next(id)
  if id >= 13 then game_state = GS_ENDING tick = 0 E.mus(0x14) return end
  wily_stage = id - 6
  stage_num = id + 1
  wily_map_timer = 0
  transition("wipe", 20, function() game_state = GS_WILY_MAP E.mus(0x11) end)
end

function rush_boss(n)
  stage_num = n
  enter_arena(n)
  E.boss_stage, E.boss_mode_flag = 12, 0
  E.sync_win()
  E.boss_start(ORIG_BOSS_ID[n])
  boss = E.boss
  game_state = GS_BOSS_RUSH
  play_boss_battle()
end

E.boss_event.player_teleport_start = function() p.tele = true end
E.boss_event.player_teleport_ready = function()
  E.player_set_sprite(0x0B, 0)
  E.player_step()
  return E.player_anim() == 3
end
E.boss_event.on_defeat = function(id)
  boss = nil
  p.tele = nil
  E.conveyor_type = 0
  if id >= 8 then
    wily_next(id)
  else
    local sd = STAGE_DATA[stage_num + 1]
    if sd then
      progress.beaten = progress.beaten | sd.bits
      progress.weapons = progress.weapons | sd.bits
      if sd.bits & (1<<0) ~= 0 then progress.items = progress.items | 1 end
      if sd.bits & (1<<1) ~= 0 then progress.items = progress.items | 2 end
      if sd.bits & (1<<5) ~= 0 then progress.items = progress.items | 4 end
    end
    wpnget_timer = 0
    game_state = GS_WPNGET
    E.mus(0x15)
  end
end
E.boss_event.on_rush_defeat = function(id)
  boss = nil
  wily_boss_rush_idx = wily_boss_rush_idx + 1
  if wily_boss_rush_idx < 8 then
    rush_boss(wily_boss_rush_idx)
  else
    E.boss_mode_flag = 0xFF
    stage_num = 12
    enter_arena(12)
    E.boss_stage = 12
    E.sync_win()
    E.boss_start(12)
    boss = E.boss
    game_state = GS_BOSS
    play_wily_stage()
  end
end

local function update_boss_frame()
  update_bullets()
  update_enemies()
  E.boss_update()
  E.bg_update()
  boss = E.boss.phase ~= 0 and E.boss or nil
end

local WG_NAME = {[0] = {"H", "ATOMIC FIRE"}, {"A", "AIR SHOOTER"}, {"W", "LEAF SHIELD"}, {"B", "BUBBLE-LEAD"}, {"Q", "QUICK", " -BOOMERANG"}, {"F", "TIME-STOPPER"}, {"M", "METAL-BLADE"}, {"C", "CRASH BOMBER"}}
local WG_ITEM = {[0] = 1, [1] = 2, [5] = 3}
local wg_pages, wg_page
local function wpnget_open()
  local id = ORIG_BOSS_ID[stage_num]
  local n = WG_NAME[id]
  local page = {letter = n[1], " GET EQUIPPED", " WITH", " " .. n[2], n[3], help = "START - WEAPON MENU"}
  wg_pages, wg_page = {page}, 1
  local it = WG_ITEM[id]
  if it then
    add(wg_pages, {light = true, "MESSAGE FROM", "DR.LIGHT."})
    add(wg_pages, {light = true, "ITEM-" .. it, "COMPLETED!", "GET YOUR", "WEAPONS READY!"})
    add(wg_pages, {letter = tostring(it), " GET EQUIPPED", " WITH", " ITEM-" .. it, help = page.help})
  end
end

local function update_wpnget()
  if not wg_pages then wpnget_open() end
  wpnget_timer += 1
  if wpnget_timer == 330 and wg_page == 1 then E.mus(0x17) end   -- The stage clear music lasts 331 frames.
  local page, last = wg_pages[wg_page], wg_page == #wg_pages
  local done = E.scr.page_end(page)
  local go = btnp(BTN_A) or btnp(BTN_START)
  if go and wpnget_timer < done then wpnget_timer = done return end
  if not last then
    if (go and wpnget_timer > done) or wpnget_timer > done + 156 then
      wg_page += 1
      wpnget_timer = 0
    end
  elseif go then
    wpnget_timer, wg_pages = 0, nil
    if progress.beaten == 0xFF then start_wily_castle() return end
    game_state = GS_SELECT
    select_col, select_row = 1, 1
    play_stage_select()
  end
end

local function draw_boss()
  local b = E.boss
  if not b or b.phase == 0 then return end
  E.boss_draw(flr(cam_x))
  local hp = E.boss_bar()
  if hp then
    camera() clip()                                  -- draw_stage leaves the clip set to the room. The boss bar is outside the room.
    draw_hp_bar(HP_BAR_X + 24, HP_BAR_Y, hp, 28, "")
    camera(0, flr(cam_y))
  end
end

local function draw_wpnget()
  if not wg_pages then wpnget_open() end
  local page = wg_pages[wg_page]
  E.scr.weaponget(page, wpnget_timer, wg_page == #wg_pages and wpnget_timer >= E.scr.page_end(page))
end

local WPN_NAMES = {"BUSTER","METAL BLADE","AIR SHOOTER","BUBBLE LEAD",
                   "QUICK BOOMR","CRASH BOMB","TIME STOPR","ATOMIC FIRE","LEAF SHIELD","ITEM-1","ITEM-2","ITEM-3"}
local WPN_BOSS_BIT = {1<<6, 1<<1, 1<<3, 1<<4, 1<<7, 1<<5, 1<<0, 1<<2}

local function has_weapon(i)
  if i == 0 then return true end
  if i >= 9 then return (progress.items >> (i - 9)) & 1 ~= 0 end
  return progress.weapons & WPN_BOSS_BIT[i] ~= 0
end

local pause_from = GS_PLAY
local function update_pause()
  if btnp(BTN_START) or btnp(BTN_SELECT) then
    game_state = pause_from
    E.wpn.menu_closed()
    E.sfxn("select")
    return
  end
  for _, step in ipairs({BTN_UP, BTN_DOWN}) do
    if btnp(step) then
      local d = step == BTN_UP and -1 or 1
      repeat p.weapon = (p.weapon + d + 12) % 12 until has_weapon(p.weapon)
      E.sfxn("blip")
    end
  end
end

local function draw_pause()
  camera(0, flr(cam_y))
  draw_stage()
  draw_bullets()
  draw_player()
  camera()
  clip()                                        -- draw_stage leaves the clip at the room width. The menu panel is wider.
  local px = 60
  local py = 20
  rectfill(px - 4, py - 4, SCREEN_W - px + 4, SCREEN_H - py + 4, 0)
  rect(px - 4, py - 4, SCREEN_W - px + 4, SCREEN_H - py + 4, 7)
  local cell_w = (SCREEN_W - 2*px) // 3
  local cell_h = 22
  for i = 0, 11 do
    local col = i % 3
    local row = i // 3
    local bx = px + col * cell_w
    local by = py + row * cell_h
    if has_weapon(i) then
      if i == p.weapon then
        rectfill(bx, by, bx + cell_w - 2, by + cell_h - 2, 7)
        rectfill(bx + 1, by + 1, bx + cell_w - 3, by + cell_h - 3, 0)
      else
        rect(bx, by, bx + cell_w - 2, by + cell_h - 2, 7)
      end
      local nm = WPN_NAMES[i + 1] or "?"
      local c = (i == p.weapon) and 7 or 7
      print(nm, bx + 2, by + 6, c)
    end
  end
  local ex = px + 3 * cell_w + 8
  local ey = py
  print("HP", ex, ey - 10, 7)
  draw_hp_bar(ex, ey, p.hp, 28, "")
end

-- Password format from lsmmega/mm2 data/password/password.asm (MIT, frameadvance.net/claims/mega-man-2-save). 5x5 grid, 9 dots, row A = E-tanks.

local PWD_BOSS_ID = {6,0,6,4,2,5,3,4,3,7,3,1,2,6,0,6,7,1,5,6}
local PWD_BEATEN  = {1,1,1,1,0,1,1,0,0,1,1,0,1,1,0,0,0,1,0,1}

local function encode_password(beaten_bits, etanks)
  local dots = {}
  for i = 1, 25 do dots[i] = false end
  dots[etanks + 1] = true
  for i = 0, 19 do
    local cell = 5 + (etanks + i) % 20
    local boss = PWD_BOSS_ID[i + 1]
    local is_beaten = PWD_BEATEN[i + 1]
    local boss_beaten = ((beaten_bits >> boss) & 1) ~= 0
    if (is_beaten == 1) == boss_beaten then
      dots[cell + 1] = true
    end
  end
  return dots
end

local function decode_password(dots)
  local etanks = 4
  for i = 0, 4 do
    if dots[i + 1] then etanks = i break end
  end
  local beaten = 0
  local not_beaten = 0
  for i = 0, 19 do
    local cell = 5 + (etanks + i) % 20
    if dots[cell + 1] then
      local boss = PWD_BOSS_ID[i + 1]
      if PWD_BEATEN[i + 1] == 1 then
        beaten = beaten | (1 << boss)
      else
        not_beaten = not_beaten | (1 << boss)
      end
    end
  end
  if (beaten | not_beaten) == 0xFF then
    return beaten, etanks
  end
  return nil
end

local pwd_dots = {}
local pwd_cursor = 0
local pwd_dot_count = 0
local pwd_error_timer = 0

function init_password_screen()
  for i = 1, 25 do pwd_dots[i] = false end
  pwd_cursor = 0
  pwd_dot_count = 0
  pwd_error_timer = 0
end

local function update_password()
  if pwd_error_timer > 0 then
    pwd_error_timer -= 1
    return
  end
  if btnp(BTN_RIGHT) and pwd_cursor % 5 < 4 then
    pwd_cursor += 1
    E.sfxn("blip")
  end
  if btnp(BTN_LEFT) and pwd_cursor % 5 > 0 then
    pwd_cursor -= 1
    E.sfxn("blip")
  end
  if btnp(BTN_DOWN) and pwd_cursor < 20 then
    pwd_cursor += 5
    E.sfxn("blip")
  end
  if btnp(BTN_UP) and pwd_cursor >= 5 then
    pwd_cursor -= 5
    E.sfxn("blip")
  end
  if btnp(BTN_A) then
    if pwd_dots[pwd_cursor + 1] then
      pwd_dots[pwd_cursor + 1] = false
      pwd_dot_count -= 1
      E.sfxn("blip")
    elseif pwd_dot_count < 9 then
      pwd_dots[pwd_cursor + 1] = true
      pwd_dot_count += 1
      E.sfxn("blip")
      if pwd_dot_count == 9 then
        local beaten, etanks = decode_password(pwd_dots)
        if beaten then
          progress.beaten = beaten
          progress.weapons = beaten
          progress.etanks = etanks
          progress.items = 0
          if (beaten >> 0) & 1 ~= 0 then progress.items |= 1 end
          if (beaten >> 1) & 1 ~= 0 then progress.items |= 2 end
          if (beaten >> 5) & 1 ~= 0 then progress.items |= 4 end
          game_state = GS_SELECT
          play_stage_select()
        else
          pwd_error_timer = 125
          E.sfxn("hit")
        end
      end
    end
  end
  if btnp(BTN_B) then
    if pwd_dot_count > 0 and pwd_dots[pwd_cursor + 1] then
      pwd_dots[pwd_cursor + 1] = false
      pwd_dot_count -= 1
      E.sfxn("blip")
    elseif pwd_dot_count == 0 then
      game_state = GS_TITLE
      E.sfxn("select")
    end
  end
  if btnp(BTN_SELECT) then
    game_state = GS_TITLE
    E.sfxn("select")
  end
end

local function draw_password()
  cls(0)
  font(1)
  local short = SCREEN_H < PLAN_H
  print("PASSWORD", SCREEN_W // 2, short and 2 or 10, 7, "center")
  font(0)
  local cs = min(32, (SCREEN_H - (short and 46 or 70)) // 5)
  local gx = (SCREEN_W - 5*cs) // 2
  local gy = short and 26 or 40
  local hb = cs // 2 - 6
  local labels_col = "12345"
  local labels_row = "ABCDE"
  for c = 0, 4 do
    print(sub(labels_col, c+1, c+1), gx + c * cs + cs // 2 - 4, gy - 11, 7)
  end
  for r = 0, 4 do
    print(sub(labels_row, r+1, r+1), gx - 10, gy + r * cs + cs // 2 - 3, 7)
  end
  for r = 0, 4 do
    for c = 0, 4 do
      local i = r * 5 + c
      local cx = gx + c * cs + cs // 2
      local cy = gy + r * cs + cs // 2
      rect(cx - hb, cy - hb, cx + hb, cy + hb, 7)
      if pwd_dots[i + 1] then
        circfill(cx, cy, hb - 3, 7)
      end
      if i == pwd_cursor then
        rect(cx - hb - 2, cy - hb - 2, cx + hb + 2, cy + hb + 2, 7)
      end
    end
  end
  local ey = gy + 5 * cs + (short and 3 or 10)
  if pwd_error_timer > 0 and pwd_error_timer > 90 then
    print("PASSWORD", SCREEN_W // 2, ey, 7, "center")
  end
  if pwd_error_timer > 0 and pwd_error_timer <= 90 then
    print("ERROR !", SCREEN_W // 2, ey, 7, "center")
  end
  print(tostr(pwd_dot_count) .. "/9", gx + 5*cs + 8, gy + 2*cs, 7)
  print("B=erase", SCREEN_W // 2, SCREEN_H - (short and 10 or 20), 7, "center")
end

local function draw_gameover()
  cls(0)
  font(2)
  print("GAME OVER", SCREEN_W // 2, SCREEN_H/2 - 16, 7, "center")
  font(0)
  local nb = 0
  for i = 0, 7 do if (progress.beaten >> i) & 1 ~= 0 then nb = nb + 1 end end
  local line1 = (STAGE_DATA[stage_num + 1] and STAGE_DATA[stage_num + 1].name) or ("WILY " .. tostring(wily_stage))
  if stage_num >= 8 then line1 = "WILY STAGE " .. (stage_num - 7) end
  print(line1, SCREEN_W // 2, SCREEN_H / 2 + 6, 7, "center")
  local line2 = "ROBOT MASTERS " .. nb .. "/8"
  print(line2, SCREEN_W // 2, SCREEN_H / 2 + 20, 7, "center")
  print("PRESS A TO CONTINUE", SCREEN_W // 2, SCREEN_H / 2 + 38, 7, "center")
end

local gameover_timer = 0

local function update_gameover()
  gameover_timer += 1
  if gameover_timer > 60 and btnp(BTN_A) then
    gameover_timer = 0
    enter_stage(stage_num, 1)
    progress.lives = 3
    game_state = GS_SELECT
    play_stage_select()
  end
end

function _init()
  E.mus(0x0D)
  E.link{p = p, bullets = function() return bullets end, tile = tile_at, hurt = hit_player, diff = game_level,
         snd = E.play_snd, pickup = function(t) E.pickup(t) end, drop = drop_item}
  E.wind = 0
  E.game = {hp = function() return p.hp end, hp_add = function(n) p.hp = min(28, p.hp + n) end,
            weapon_energy = function() return p.weapon > 0 and WPN_ENERGY[p.weapon + 1] or nil end,
            weapon_energy_add = function(n) WPN_ENERGY[p.weapon + 1] = min(28, WPN_ENERGY[p.weapon + 1] + n) end,
            etank_add = function() progress.etanks = min(4, progress.etanks + 1) end,
            life_add = function() if progress.lives < 99 then progress.lives = progress.lives + 1 return true end end}
  enter_stage(0, 1)
  progress.lives = 3
  progress.beaten = 0
  progress.weapons = 0
  progress.items = 0
  progress.etanks = 0
  game_state = GS_TITLE
end

function _update60()
  E.frame = (E.frame or 0) + 1
  E.sfx_pump()
  if game_state == GS_TITLE then
    update_title()
  elseif game_state == GS_SELECT then
    update_select()
  elseif game_state == GS_PLAY then
    if E.refill and E.refill_step() then return end
    if p.intro then intro_step() return end
    update_player()
    update_bullets()
    update_enemies()
    update_enemy_bullet_hits()
    if p.state == ST_DEAD then death_step() end
    if btnp(BTN_START) then
      pause_from = game_state
      game_state = GS_PAUSE
      E.sfxn("select")
    end
    if E.boss and E.boss.phase ~= 0 and not boss then
      boss = E.boss
      game_state = GS_BOSS
      play_boss_battle()
    end
    if reached_end and not transitioning() then
      reached_end = false
      enter_boss_room()
    end
  elseif game_state == GS_BOSS or game_state == GS_BOSS_RUSH then
    update_player()
    update_boss_frame()
    if p.state == ST_DEAD then death_step() end
    if btnp(BTN_START) then
      pause_from = game_state
      game_state = GS_PAUSE
      E.sfxn("select")
    end
  elseif game_state == GS_WPNGET then
    update_wpnget()
  elseif game_state == GS_PAUSE then
    update_pause()
  elseif game_state == GS_PASSWORD then
    update_password()
  elseif game_state == GS_GAMEOVER then
    update_gameover()
  elseif game_state == GS_ENDING then
    tick += 1
    if tick > 300 and btnp(BTN_A) then
      progress.lives, progress.beaten, progress.weapons, progress.items, progress.etanks = 3, 0, 0, 0, 0
      E.mus(0x0D)
      game_state = GS_TITLE
    end
  elseif game_state == GS_WILY_MAP then
    wily_map_timer += 1
    if E.scr.castle_mark(wily_stage, wily_map_timer) then E.snd(0x28) end
    if wily_map_timer > 60 and (btnp(BTN_A) or btnp(BTN_START)) or wily_map_timer >= E.scr.castle_time(wily_stage) then
      wily_map_timer = 0
      enter_stage(stage_num, 1)
      spawn_enemies_for_stage(stage_num)
      game_state = GS_PLAY
      begin_intro()
      play_wily_stage()
      if stage_num == 12 then wily_boss_rush_idx = 0 enter_boss_rush() end
    end
  end
end

local function draw_boss_or_rush()
  camera(0, flr(cam_y))
  draw_stage()
  draw_bullets()
  draw_player()
  draw_enemies()
  draw_boss()
  particles()
  draw_hud()
end

local function draw_ending()
  cls(0)
  local short = SCREEN_H < 200
  local Y = short and {6, 34, 48, 76, 90, SCREEN_H - 20} or {60, 110, 126, 160, 176, 210}
  font(2)
  print("THE END", SCREEN_W // 2, Y[1], 7, "center")
  font(0)
  print("Dr. Wily has been defeated!", SCREEN_W // 2, Y[2], 7, "center")
  print("The world is safe again.", SCREEN_W // 2, Y[3], 7, "center")
  if tick > 120 then
    print("MEGA MAN 2", SCREEN_W // 2, Y[4], 7, "center")
    print("CAPCOM  NES  1988", SCREEN_W // 2, Y[5], 7, "center")
  end
  if tick > 240 then
    if (tick // 20) % 2 == 0 then
      print("PRESS A", SCREEN_W // 2, Y[6], 7, "center")
    end
  end
end


local function draw_wily_map() E.scr.castle(wily_stage, wily_map_timer) end

function _draw()
  local dark = (game_state == GS_PLAY or game_state == GS_BOSS or game_state == GS_BOSS_RUSH) and DARK_STAGE[_loaded_stage] and true or false
  cls(dark and 7 or 0)
  camera() clip()
  if game_state == GS_TITLE then
    draw_title()
  elseif game_state == GS_SELECT then
    draw_select()
  elseif game_state == GS_PLAY then
    camera(0, flr(cam_y))
    draw_stage()
    draw_bullets()
    draw_enemies()
    draw_player()
    particles()
    draw_hud()
  elseif game_state == GS_BOSS or game_state == GS_BOSS_RUSH then
    draw_boss_or_rush()
  elseif game_state == GS_WPNGET then
    draw_wpnget()
  elseif game_state == GS_PAUSE then
    draw_pause()
  elseif game_state == GS_PASSWORD then
    draw_password()
  elseif game_state == GS_GAMEOVER then
    draw_gameover()
  elseif game_state == GS_ENDING then
    draw_ending()
  elseif game_state == GS_WILY_MAP then
    draw_wily_map()
  end
end
