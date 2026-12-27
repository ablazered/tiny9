local TCK = TCD.K
local Opt = { mode = 1, reload = 100, level = 0, bonuses = 4, tag = 600, blood = 100, zone = 30, wtab = {} }   -- Settings: mode is 1 Kill'em all, 2 Game of Tag, 3 Hold a Zone or 4 Scales of Justice.
-- tag: time to lose (s). zone: zone timeout (s). blood: percent. wtab[menu index]: 0 available, 1 only in bonuses, 2 banned.
local Ob, Cam, Bn, Mn = {}, {}, {}, {}
local WP, NO, SO, WI, WPTC = {}, {}, {}, {}, {}
local WMT, NMT, SMT = { __index = TCD.WDEF }, { __index = TCD.NDEF }, { __index = TCD.SDEF }
for i, r in ipairs(TCD.WRAW) do WP[i] = setmetatable(r, WMT); WI[r.name] = i; WPTC[r.tc + 1] = i; Opt.wtab[i] = 0 end
for _, r in ipairs(TCD.NRAW) do NO[r.name] = setmetatable(r, NMT) end
for _, r in ipairs(TCD.SRAW) do
  SO[r.name] = setmetatable(r, SMT)
end
local function snd_name(i) return i >= 0 and TCD.SNDNAMES[i + 1] or nil end
for _, w in ipairs(WP) do
  w.expl, w.otrail, w.spl, w.ptrail = SO[w.createOnExp], SO[w.objTrailType], NO[w.splinterType], NO[w.partTrailObj]
  w.lsnd, w.esnd = snd_name(w.launchSound), snd_name(w.exploSound)
  w.laser = w.shotType == 4
  w.beam = w.tc == TCK.LaserWeapon - 1                 -- LaserWeapon repeats its step until it hits. The other shotType 4 weapons repeat the step 8 times.
  w.sight = w.laserSight or w.beam
  w.reload = w.loadingTime
end
for _, n in pairs(NO) do n.expl, n.spl, n.leave = SO[n.createOnExp], NO[n.splinterType], SO[n.leaveObj] end
local NO_BLOOD, NO_DEBRIS, NO_SHELL, NO_GIB = NO.blood, NO.particle__disappearing, NO.shells, { NO.worm_1_parts, NO.worm_2_parts }
local function reload_ticks(w) local n = Opt.reload * w.loadingTime // 100; return n > 0 and n or 1 end
