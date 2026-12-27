
-- Kerbol system: KSP constants, 2D, circular coplanar orbits
BODY = {}
local function B(t) add(BODY, t) t.i = #BODY return t end
B{n = "Kerbol", R = 261600000.0, mu = 1.1723328e18, soi = 1e12, atm = 600000.0, p0 = 16, H = 40000.0, rot = 432000.0, amp = 0, sci = {1, 1, 1, 1, 11, 2}, fh = 18000.0, sh = 1e9, nosurf = true, star = true, bio = {"Surface"}}
B{n = "Moho", R = 250000.0, mu = 1.6860938e11, par = 1, a = 5263138304.0, soi = 9646663.0, rot = 1210000.0, amp = 4000, th = 1.1, sci = {10, 10, 1, 1, 8, 7}, fh = 0, sh = 80000.0, bio = {"Northern Sinkhole", "Highlands", "Midlands", "Minor Craters", "Central Lowlands", "Canyon", "South Western Lowlands"}}
B{n = "Eve", R = 700000.0, mu = 8.1717302e12, par = 1, a = 9832684544.0, soi = 85109365.0, atm = 90000.0, p0 = 5, H = 7200.0, rot = 80500.0, amp = 3000, th = 2.3, ocean = true, sci = {8, 8, 6, 6, 7, 5}, fh = 22000.0, sh = 400000.0, bio = {"Highlands", "Midlands", "Lowlands", "Peaks", "Impact Ejecta", "Explodium Sea", "Crescent Bay", "Shallows"}}
B{n = "Gilly", R = 13000.0, mu = 8289449.8, par = 3, a = 31500000.0, soi = 126123.27, rot = 28255.0, amp = 1500, th = 0.4, sci = {9, 9, 1, 1, 8, 6}, fh = 0, sh = 6000.0, bio = {"Highlands", "Midlands", "Lowlands"}}
B{n = "Kerbin", R = 600000.0, mu = 3.5316e12, par = 1, a = 13599840256.0, soi = 84159286.0, atm = 70000.0, p0 = 1, H = 5800.0, rot = 21549.425, amp = 2600, th = 3.1, ocean = true, sci = {0.3, 0.4, 0.7, 0.9, 1, 1.5}, fh = 18000.0, sh = 250000.0, bio = {"KSC", "Shores", "Grasslands", "Highlands", "Mountains", "Deserts", "Badlands", "Tundra", "Water", "Ice Caps"}}
B{n = "Mun", R = 200000.0, mu = 6.5138398e10, par = 5, a = 12000000.0, soi = 2429559.1, rot = 138984.38, amp = 3500, th = 1.7, sci = {4, 4, 1, 1, 3, 2}, fh = 0, sh = 60000.0, crater = true, bio = {"Midlands", "Highlands", "Lowlands", "Midland Craters", "Highland Craters", "Canyons", "East Crater", "Farside Crater", "Twin Craters", "Polar Lowlands"}}
B{n = "Minmus", R = 60000.0, mu = 1.7658e9, par = 5, a = 47000000.0, soi = 2247428.4, rot = 40400.0, amp = 2500, th = 0.9, sci = {5, 5, 1, 1, 4, 2.5}, fh = 0, sh = 30000.0, bio = {"Lowlands", "Midlands", "Highlands", "Slopes", "Flats", "Great Flats", "Greater Flats", "Lesser Flats"}}
B{n = "Duna", R = 320000.0, mu = 3.0136321e11, par = 1, a = 20726155264.0, soi = 47921949.0, atm = 50000.0, p0 = 0.067, H = 5700.0, rot = 65517.859, amp = 5000, th = 4.0, sci = {8, 8, 5, 5, 7, 5}, fh = 12000.0, sh = 140000.0, bio = {"Highlands", "Midlands", "Lowlands", "Craters", "Polar Craters", "Eastern Canyon", "Western Canyon", "Northern Shelf"}}
B{n = "Ike", R = 130000.0, mu = 1.8568369e10, par = 8, a = 3200000.0, soi = 1049598.9, rot = 65517.862, amp = 4000, th = 2.2, sci = {8, 8, 1, 1, 7, 5}, fh = 0, sh = 50000.0, bio = {"Lowlands", "Midlands", "Central Mountain Range", "Eastern Mountain Ridge", "Western Lowlands"}}
B{n = "Dres", R = 138000.0, mu = 2.1484489e10, par = 1, a = 40839348203.0, soi = 32832840.0, rot = 34800.0, amp = 3000, th = 5.0, sci = {8, 8, 1, 1, 7, 6}, fh = 0, sh = 25000.0, bio = {"Highlands", "Midlands", "Lowlands", "Ridges", "Impact Craters", "Canyons"}}
B{n = "Jool", R = 6000000.0, mu = 2.82528e14, par = 1, a = 68773560320.0, soi = 2.4559852e9, atm = 200000.0, p0 = 15, H = 30000.0, rot = 36000.0, amp = 0, th = 0.2, sci = {1, 1, 12, 9, 7, 6}, fh = 120000.0, sh = 4000000.0, nosurf = true, bio = {"Surface"}}
B{n = "Laythe", R = 500000.0, mu = 1.962e12, par = 11, a = 27184000.0, soi = 3723645.8, atm = 50000.0, p0 = 0.6, H = 4700.0, rot = 52980.879, amp = 2500, th = 0.3, ocean = true, sci = {14, 12, 11, 10, 9, 8}, fh = 10000.0, sh = 200000.0, bio = {"Shores", "Dunes", "Crescent Bay", "The Sagen Sea", "Peaks", "Shallows"}}
B{n = "Vall", R = 300000.0, mu = 2.074815e11, par = 11, a = 43152000.0, soi = 2406401.4, rot = 105962.09, amp = 4000, th = 1.9, sci = {12, 12, 1, 1, 9, 8}, fh = 0, sh = 90000.0, bio = {"Highlands", "Midlands", "Lowlands", "Mountains"}}
B{n = "Tylo", R = 600000.0, mu = 2.82528e12, par = 11, a = 68500000.0, soi = 10856518.0, rot = 211926.36, amp = 6000, th = 3.3, sci = {12, 12, 1, 1, 10, 8}, fh = 0, sh = 250000.0, bio = {"Highlands", "Midlands", "Lowlands", "Mara", "Major Crater", "Minor Craters"}}
B{n = "Bop", R = 65000.0, mu = 2.4868349e9, par = 11, a = 128500000.0, soi = 1221060.9, rot = 544507.43, amp = 3000, th = 5.5, sci = {12, 12, 1, 1, 9, 8}, fh = 0, sh = 25000.0, bio = {"Slopes", "Peaks", "Valley", "Ridges", "Poles"}}
B{n = "Pol", R = 44000.0, mu = 7.2170208e8, par = 11, a = 179890000.0, soi = 1042138.9, rot = 901902.62, amp = 4000, th = 0.7, sci = {12, 12, 1, 1, 9, 8}, fh = 0, sh = 22000.0, bio = {"Lowlands", "Midlands", "Highlands", "Poles"}}
B{n = "Eeloo", R = 210000.0, mu = 7.4410815e10, par = 1, a = 90118820000.0, soi = 1.1908294e8, rot = 19460.0, amp = 3000, th = 2.7, sci = {15, 15, 1, 1, 12, 10}, fh = 0, sh = 60000.0, bio = {"Ice Canyons", "Highlands", "Midlands", "Lowlands", "Craters", "Fragipan", "Babbage Patch"}}
KERBIN, MUN, MINMUS = 5, 6, 7
for b in all(BODY) do
  b.kids = {}
  b.th = b.th or 0
  b.rang = 0
  b.amp = b.amp or 0
  if b.par then b.n_ = msqrt(BODY[b.par].mu / (b.a * b.a * b.a)) end
end
for b in all(BODY) do if b.par then add(BODY[b.par].kids, b.i) end end

function biome(b, lon, alt, lat) return surf_bio(b, lat or 0, lon) end
-- Kerbin air as in KSP 1.x, from the Kerbin page of the KSP wiki: pressure in atm and density per atm at heights in km. Log-linear between points, the last 10 km are linear to 0.
AIR_KERBIN = {{0, 1.000, 1.225}, {2.5, 0.681, 1.319}, {5, 0.450, 1.427}, {7.5, 0.287, 1.554}, {10, 0.177, 1.627}, {15, 0.066, 1.636},
              {20, 0.0252, 1.59}, {25, 0.00981, 1.53}, {30, 0.00399, 1.50}, {40, 0.000787, 1.40}, {50, 0.0001536, 1.30}, {60, 0.00002356, 1.25}, {70, 0, 1.25}}
BODY[KERBIN].air = AIR_KERBIN
local AIR_T, AIR_ALT, AIR_P, AIR_D
local air_at
local function air(t, alt)
  if t ~= AIR_T or alt ~= AIR_ALT then AIR_P, AIR_D = air_at(t, alt) AIR_T, AIR_ALT = t, alt end
  return AIR_P, AIR_D
end
air_at = function(t, alt)
  local km = alt / 1000
  for i = 2, #t do
    local a, c = t[i - 1], t[i]
    if km <= c[1] then
      local f = (km - a[1]) / (c[1] - a[1])
      local p = c[2] > 0 and a[2] * (c[2] / a[2]) ^ f or a[2] * (1 - f)
      return p, a[3] + (c[3] - a[3]) * f
    end
  end
  return 0, 1.25
end
function pressure(b, alt)
  if not b.atm or alt >= b.atm then return 0 end
  if b.air then return (air(b.air, max(0, alt))) end
  return b.p0 * mexp(-alt / b.H) * (1 - alt / b.atm)
end
function air_rho(b, alt, patm)
  if b.air and patm > 0 then local _, k = air(b.air, max(0, alt)) return patm * k end
  return 1.2 * patm
end
