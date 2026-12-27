
-- Units: dry mass and fuel in t, cost in funds, vacuum thrust in kN, Isp in s.
CATS = {"Pods", "Fuel Tanks", "Engines", "Control", "Structural", "Coupling", "Aerodynamics", "Utility", "Science"}
PART = {}
local function P(t) add(PART, t) t.i = #PART t.fuel = t.fuel or 0 t.crash = t.crash or 8 t.heat = t.heat or 2.5 t.drag = t.drag or 0.25 return t end
P{n = "Mk1 Command Pod", cat = 1, k = "pod", sz = 2, m = 0.84, c = 600, crew = 1, tq = 5, crash = 14, heat = 5, drag = 0.4, tech = "start"}
P{n = "Mk1 Lander Can", cat = 1, k = "can", sz = 2, m = 0.6, c = 1500, crew = 1, tq = 3, crash = 8, heat = 1.2, tech = "advex"}
P{n = "Mk1-3 Command Pod", cat = 1, k = "pod", sz = 3, m = 2.72, c = 3800, crew = 3, tq = 15, crash = 45, heat = 5, drag = 0.9, tech = "cmdmod"}
P{n = "Mk2 Lander Can", cat = 1, k = "can", sz = 3, m = 1.515, c = 3250, crew = 2, tq = 15, crash = 10, heat = 1.2, tech = "comp"}
P{n = "Probodobodyne Stayputnik", cat = 1, k = "probe", sz = 2, m = 0.05, c = 300, tq = 0, shape = "ball", tech = "basci"}
P{n = "Probodobodyne OKTO", cat = 1, k = "probe", sz = 1, m = 0.1, c = 450, tq = 0.3, shape = "okto", tech = "flctl"}
P{n = "Probodobodyne QBE", cat = 1, k = "probe", sz = 1, m = 0.07, c = 360, tq = 0.2, shape = "box", tech = "mini"}
P{n = "Probodobodyne HECS", cat = 1, k = "probe", sz = 1, m = 0.1, c = 650, tq = 0.5, shape = "hecs", tech = "unman"}
P{n = "RC-001S Remote Guidance Unit", cat = 1, k = "probe", sz = 3, m = 0.5, c = 2250, tq = 15, shape = "ring", tech = "unman"}
P{n = "Oscar-B Fuel Tank", cat = 2, k = "tank", sz = 1, m = 0.025, fuel = 0.2, c = 70, h = 8, tech = "mini"}
P{n = "FL-T100 Fuel Tank", cat = 2, k = "tank", sz = 2, m = 0.0625, fuel = 0.5, c = 150, h = 8, tech = "basroc"}
P{n = "FL-T200 Fuel Tank", cat = 2, k = "tank", sz = 2, m = 0.125, fuel = 1, c = 275, h = 14, tech = "basroc"}
P{n = "FL-T400 Fuel Tank", cat = 2, k = "tank", sz = 2, m = 0.25, fuel = 2, c = 500, h = 26, tech = "genroc"}
P{n = "FL-T800 Fuel Tank", cat = 2, k = "tank", sz = 2, m = 0.5, fuel = 4, c = 800, h = 48, tech = "advroc"}
P{n = "Rockomax X200-8 Fuel Tank", cat = 2, k = "tank", sz = 3, m = 0.5, fuel = 4, c = 800, h = 14, orange = true, tech = "fuelsys"}
P{n = "Rockomax X200-16 Fuel Tank", cat = 2, k = "tank", sz = 3, m = 1, fuel = 8, c = 1550, h = 26, orange = true, tech = "fuelsys"}
P{n = "Rockomax X200-32 Fuel Tank", cat = 2, k = "tank", sz = 3, m = 2, fuel = 16, c = 3000, h = 48, orange = true, tech = "fuelsys"}
P{n = "Rockomax Jumbo-64 Fuel Tank", cat = 2, k = "tank", sz = 3, m = 4, fuel = 32, c = 5750, h = 90, orange = true, tech = "advfuel"}
P{n = "Kerbodyne S3-3600 Tank", cat = 2, k = "tank", sz = 4, m = 2.25, fuel = 18, c = 3250, h = 26, tech = "vheavy"}
P{n = "Kerbodyne S3-7200 Tank", cat = 2, k = "tank", sz = 4, m = 4.5, fuel = 36, c = 6500, h = 48, tech = "vheavy"}
P{n = "LV-1 \"Ant\" Liquid Fuel Engine", cat = 3, k = "eng", sz = 1, m = 0.02, c = 110, thr = 2, isp0 = 80, ispv = 315, gim = 0, bell = 1, tech = "prop"}
P{n = "48-7S \"Spark\" Liquid Fuel Engine", cat = 3, k = "eng", sz = 1, m = 0.13, c = 240, thr = 20, isp0 = 270, ispv = 320, gim = 3, bell = 2, tech = "prop"}
P{n = "LV-909 \"Terrier\" Liquid Fuel Engine", cat = 3, k = "eng", sz = 2, m = 0.5, c = 390, thr = 60, isp0 = 85, ispv = 345, gim = 4, bell = 3, tech = "advroc"}
P{n = "LV-T30 \"Reliant\" Liquid Fuel Engine", cat = 3, k = "eng", sz = 2, m = 1.25, c = 1100, thr = 240, isp0 = 265, ispv = 310, gim = 0, bell = 4, tech = "basroc"}
P{n = "LV-T45 \"Swivel\" Liquid Fuel Engine", cat = 3, k = "eng", sz = 2, m = 1.5, c = 1200, thr = 215, isp0 = 250, ispv = 320, gim = 3, bell = 5, tech = "genroc"}
P{n = "LV-N \"Nerv\" Atomic Rocket Motor", cat = 3, k = "eng", sz = 2, m = 3, c = 10000, thr = 60, isp0 = 185, ispv = 800, gim = 0, bell = 6, tech = "nuke"}
P{n = "KS-25 \"Vector\" Liquid Fuel Engine", cat = 3, k = "eng", sz = 2, m = 4, c = 18000, thr = 1000, isp0 = 295, ispv = 315, gim = 10, bell = 7, tech = "vheavy"}
P{n = "RE-L10 \"Poodle\" Liquid Fuel Engine", cat = 3, k = "eng", sz = 3, m = 1.75, c = 1300, thr = 250, isp0 = 90, ispv = 350, gim = 4.5, bell = 8, tech = "heavy"}
P{n = "RE-I5 \"Skipper\" Liquid Fuel Engine", cat = 3, k = "eng", sz = 3, m = 3, c = 5300, thr = 650, isp0 = 280, ispv = 320, gim = 2, bell = 9, tech = "heavy"}
P{n = "RE-M3 \"Mainsail\" Liquid Fuel Engine", cat = 3, k = "eng", sz = 3, m = 6, c = 13000, thr = 1500, isp0 = 285, ispv = 310, gim = 2, bell = 10, tech = "heavier"}
P{n = "KR-2L+ \"Rhino\" Liquid Fuel Engine", cat = 3, k = "eng", sz = 4, m = 9, c = 25000, thr = 2000, isp0 = 255, ispv = 340, gim = 4, bell = 11, tech = "vheavy"}
P{n = "RT-5 \"Flea\" Solid Fuel Booster", cat = 3, k = "srb", sz = 2, m = 0.45, fuel = 1.05, c = 116, thr = 192, isp0 = 140, ispv = 165, h = 18, tech = "start"}
P{n = "RT-10 \"Hammer\" Solid Fuel Booster", cat = 3, k = "srb", sz = 2, m = 0.75, fuel = 2.81, c = 400, thr = 227, isp0 = 170, ispv = 195, h = 34, tech = "start"}
P{n = "BACC \"Thumper\" Solid Fuel Booster", cat = 3, k = "srb", sz = 2, m = 1.5, fuel = 6.15, c = 850, thr = 300, isp0 = 175, ispv = 210, h = 56, tech = "genroc"}
P{n = "S1 SRB-KD25k \"Kickback\" Solid Fuel Booster", cat = 3, k = "srb", sz = 2, m = 4.5, fuel = 19.5, c = 2700, thr = 670, isp0 = 195, ispv = 220, h = 96, tech = "heavier"}
P{n = "Small Inline Reaction Wheel", cat = 4, k = "wheel", sz = 1, m = 0.05, c = 600, tq = 0.5, tech = "flctl"}
P{n = "Advanced Inline Stabilizer", cat = 4, k = "wheel", sz = 2, m = 0.1, c = 1100, tq = 15, tech = "flctl"}
P{n = "Advanced Reaction Wheel Module, Large", cat = 4, k = "wheel", sz = 3, m = 0.2, c = 2100, tq = 30, tech = "advfc"}
P{n = "FL-A10 Adapter", cat = 5, k = "adapt", sz = 2, sz2 = 1, m = 0.05, c = 150, tech = "mini"}
P{n = "Rockomax Brand Adapter", cat = 5, k = "adapt", sz = 3, sz2 = 2, m = 0.08, c = 500, tech = "genconst"}
P{n = "Kerbodyne ADTP-2-3", cat = 5, k = "adapt", sz = 4, sz2 = 3, m = 0.6, c = 1000, tech = "vheavy"}
P{n = "Modular Girder Segment", cat = 5, k = "girder", sz = 1, m = 0.125, c = 25, h = 22, tech = "genconst"}
P{n = "TD-06 Decoupler", cat = 6, k = "dec", sz = 1, m = 0.01, c = 150, tech = "mini"}
P{n = "TD-12 Decoupler", cat = 6, k = "dec", sz = 2, m = 0.04, c = 200, tech = "eng101"}
P{n = "TD-25 Decoupler", cat = 6, k = "dec", sz = 3, m = 0.16, c = 600, tech = "advconst"}
P{n = "TD-37 Decoupler", cat = 6, k = "dec", sz = 4, m = 0.36, c = 1200, tech = "vheavy"}
P{n = "TR-18A Stack Separator", cat = 6, k = "sep", sz = 2, m = 0.05, c = 400, tech = "stab"}
P{n = "TT-38K Radial Decoupler", cat = 6, k = "rdec", sz = 0, m = 0.025, c = 600, tech = "genconst", radial = true}
P{n = "TT-70 Radial Decoupler", cat = 6, k = "rdec", sz = 0, m = 0.05, c = 700, tech = "advconst", radial = true}
P{n = "Aerodynamic Nose Cone", cat = 7, k = "cone", sz = 2, m = 0.03, c = 20, drag = 0.05, tech = "stab"}
P{n = "Protective Rocket Nose Cone Mk7", cat = 7, k = "cone", sz = 3, m = 0.2, c = 450, drag = 0.1, tech = "heavy"}
P{n = "Basic Fin", cat = 7, k = "fin", m = 0.01, c = 25, fin = 1, tech = "stab", radial = true}
P{n = "AV-T1 Winglet", cat = 7, k = "fin", m = 0.025, c = 500, fin = 1.6, tech = "aero", radial = true}
P{n = "AV-R8 Winglet", cat = 7, k = "fin", m = 0.1, c = 640, fin = 1.2, tq = 6, tech = "aero", radial = true}
P{n = "Mk16 Parachute", cat = 8, k = "chute", sz = 2, m = 0.1, c = 422, area = 500, semi = 0.04, full = 1000, tech = "start"}
P{n = "Mk16-XL Parachute", cat = 8, k = "chute", sz = 3, m = 0.3, c = 850, area = 1500, semi = 0.04, full = 1000, tech = "landing"}
P{n = "Mk25 Parachute", cat = 8, k = "chute", sz = 2, m = 0.2, c = 400, area = 50, semi = 0.007, full = 2500, drogue = true, tech = "advex"}
P{n = "Mk2-R Radial-Mount Parachute", cat = 8, k = "rchute", m = 0.1, c = 400, area = 500, semi = 0.04, full = 1000, tech = "surv", radial = true}
P{n = "LT-05 Micro Landing Strut", cat = 8, k = "leg", m = 0.015, c = 200, crash = 10, tech = "landing", radial = true}
P{n = "LT-1 Landing Struts", cat = 8, k = "leg", m = 0.05, c = 440, crash = 12, tech = "landing", radial = true}
P{n = "LT-2 Landing Strut", cat = 8, k = "leg", m = 0.1, c = 640, crash = 20, tech = "advland", radial = true}
P{n = "Heat Shield (1.25m)", cat = 8, k = "shield", sz = 2, m = 0.1, fuel = 0.2, c = 300, heat = 30, crash = 9, tech = "surv"}
P{n = "Heat Shield (2.5m)", cat = 8, k = "shield", sz = 3, m = 0.4, fuel = 0.8, c = 700, heat = 30, crash = 9, tech = "advsci"}
P{n = "Communotron 16", cat = 8, k = "ant", m = 0.005, c = 300, tech = "eng101", radial = true}
P{n = "Communotron 88-88", cat = 8, k = "ant", m = 0.025, c = 1100, big = true, tech = "elec", radial = true}
P{n = "Mystery Goo™ Containment Unit", cat = 9, k = "sci", exp = "goo", m = 0.05, c = 800, tech = "start", radial = true}
P{n = "SC-9001 Science Jr.", cat = 9, k = "scibay", exp = "mat", sz = 2, m = 0.2, c = 1000, tech = "eng101"}
P{n = "2HOT Thermometer", cat = 9, k = "sci", exp = "temp", m = 0.005, c = 900, tech = "basci", radial = true}
P{n = "PresMat Barometer", cat = 9, k = "sci", exp = "pres", m = 0.005, c = 880, tech = "spexp", radial = true}
P{n = "Double-C Seismic Accelerometer", cat = 9, k = "sci", exp = "seis", m = 0.005, c = 6000, tech = "spexp", radial = true}
P{n = "GRAVMAX Negative Gravioli Detector", cat = 9, k = "sci", exp = "grav", m = 0.005, c = 8000, tech = "advex", radial = true}
P{n = "Atmospheric Fluid Spectro-Variometer", cat = 9, k = "sci", exp = "atmo", m = 0.05, c = 2200, tech = "fieldsci", radial = true}
PID = {}
for p in all(PART) do PID[p.n] = p.i end
SZW = {[0] = 6, 8, 14, 26, 38}

-- Fields: base value, transmit share, place (any / landed / space / atm / eva), use of the biome below spaceLow
EXP = {
  crew = {n = "Crew Report", v = 5, tx = 1},
  eva = {n = "EVA Report", v = 8, tx = 1},
  soil = {n = "Surface Sample", v = 30, tx = 0.25, only = "landed"},
  goo = {n = "Mystery Goo™ Observation", v = 10, tx = 0.3, once = true},
  mat = {n = "Materials Study", v = 25, tx = 0.35, once = true},
  temp = {n = "Temperature Scan", v = 8, tx = 0.5},
  pres = {n = "Atmospheric Pressure Scan", v = 12, tx = 0.5, noSpaceHigh = true},
  seis = {n = "Seismic Scan", v = 20, tx = 0.45, only = "landed"},
  grav = {n = "Gravity Scan", v = 20, tx = 0.4, only = "space"},
  atmo = {n = "Atmosphere Analysis", v = 20, tx = 0.4, only = "atm"},
}
SIT = {"Landed", "Splashed", "Flying Low", "Flying High", "In Space Low", "In Space High"}

TECH = {}
local function T(t) add(TECH, t) t.i = #TECH return t end
T{id = "start", n = "Start", c = 0, x = 0, y = 2, req = {}}
T{id = "basroc", n = "Basic Rocketry", c = 5, x = 1, y = 1, req = {"start"}}
T{id = "eng101", n = "Engineering 101", c = 5, x = 1, y = 3, req = {"start"}}
T{id = "genroc", n = "General Rocketry", c = 18, x = 2, y = 0, req = {"basroc"}}
T{id = "stab", n = "Stability", c = 18, x = 2, y = 2, req = {"basroc", "eng101"}}
T{id = "surv", n = "Survivability", c = 15, x = 2, y = 4, req = {"eng101"}}
T{id = "advroc", n = "Advanced Rocketry", c = 45, x = 3, y = 0, req = {"genroc"}}
T{id = "genconst", n = "General Construction", c = 45, x = 3, y = 1, req = {"genroc", "stab"}}
T{id = "flctl", n = "Flight Control", c = 45, x = 3, y = 2, req = {"stab"}}
T{id = "basci", n = "Basic Science", c = 45, x = 3, y = 4, req = {"surv"}}
T{id = "heavy", n = "Heavy Rocketry", c = 90, x = 4, y = 0, req = {"advroc"}}
T{id = "fuelsys", n = "Fuel Systems", c = 90, x = 4, y = 1, req = {"advroc", "genconst"}}
T{id = "advconst", n = "Advanced Construction", c = 90, x = 4, y = 2, req = {"genconst"}}
T{id = "aero", n = "Aerodynamics", c = 90, x = 4, y = 3, req = {"genconst"}}
T{id = "landing", n = "Landing", c = 90, x = 4, y = 4, req = {"flctl", "basci"}}
T{id = "spexp", n = "Space Exploration", c = 90, x = 4, y = 5, req = {"basci"}}
T{id = "heavier", n = "Heavier Rocketry", c = 160, x = 5, y = 0, req = {"heavy"}}
T{id = "prop", n = "Propulsion Systems", c = 160, x = 5, y = 1, req = {"fuelsys"}}
T{id = "mini", n = "Miniaturization", c = 160, x = 5, y = 2, req = {"advconst"}}
T{id = "advfc", n = "Advanced Flight Control", c = 160, x = 5, y = 3, req = {"aero"}}
T{id = "advex", n = "Advanced Exploration", c = 160, x = 5, y = 4, req = {"landing", "spexp"}}
T{id = "cmdmod", n = "Command Modules", c = 160, x = 5, y = 5, req = {"spexp"}}
T{id = "advfuel", n = "Advanced Fuel Systems", c = 300, x = 6, y = 1, req = {"prop"}}
T{id = "elec", n = "Electrics", c = 300, x = 6, y = 2, req = {"mini"}}
T{id = "unman", n = "Unmanned Tech", c = 300, x = 6, y = 3, req = {"advfc"}}
T{id = "advsci", n = "Advanced Science Tech", c = 300, x = 6, y = 4, req = {"advex"}}
T{id = "comp", n = "Composites", c = 300, x = 6, y = 5, req = {"cmdmod"}}
T{id = "nuke", n = "Nuclear Propulsion", c = 550, x = 7, y = 1, req = {"advfuel", "heavier"}}
T{id = "vheavy", n = "Very Heavy Rocketry", c = 550, x = 7, y = 0, req = {"heavier"}}
T{id = "advland", n = "Advanced Landing", c = 160, x = 5, y = 6, req = {"landing"}}
T{id = "fieldsci", n = "Field Science", c = 300, x = 6, y = 6, req = {"advland", "advex"}}
TID = {}
for t in all(TECH) do TID[t.id] = t end

FAC = {
  {id = "vab", n = "Vehicle Assembly Building", up = {75000, 187000}, eff = {"30 parts", "255 parts", "unlimited"}},
  {id = "pad", n = "Launch Pad", up = {35000, 300000}, eff = {"18 t", "140 t", "unlimited"}},
  {id = "trk", n = "Tracking Station", up = {150000, 562000}, eff = {"no nodes", "patched conics", "all"}},
  {id = "rnd", n = "Research & Development", up = {116000, 451000}, eff = {"90 sci nodes", "500 sci nodes", "all nodes"}},
  {id = "mc", n = "Mission Control", up = {112000, 450000}, eff = {"2 contracts", "7 contracts", "unlimited"}},
  {id = "ac", n = "Astronaut Complex", up = {52000, 245000}, eff = {"5 crew, EVA Kerbin", "8 crew, EVA all", "unlimited"}},
  {id = "adm", n = "Administration", up = {56000, 375000}, eff = {"", "", ""}},
}
LIM = {vab = {30, 255, 9999}, pad = {18, 140, 1e9}, rnd = {90, 500, 1e9}, mc = {2, 7, 99}, ac = {5, 8, 99}}
