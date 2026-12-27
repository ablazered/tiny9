
FACE_KIND = {Jebediah = "jeb", Bill = "bill", Bob = "bob", Valentina = "val"}
function face_kind(name)
  local n = string.match(name or "", "^%S+") or ""
  local k = FACE_KIND[n]
  if not k then
    local s = 0
    for i = 1, #n do s += string.byte(n, i) end
    k = ({"bald", "curls", "bowl"})[s % 3 + 1]
    FACE_KIND[n] = k
  end
  return k
end
function face_layer(l, x, y) spr(l[3], x + l[1], y + l[2]) end
-- eyes: open, worry, brave, wide, shut or dead. gx, gy: pupil offset from the middle in pixels.
function draw_face(x, y, kind, eyes, mouth, gx, gy)
  face_layer(FACE.base, x, y)
  face_layer(FACE.eyes[eyes], x, y)
  gx, gy = gx or 0, gy or 0
  if eyes == "wide" then pset(x + 12, y + 12, 7) pset(x + 23, y + 12, 7)
  elseif eyes ~= "shut" and eyes ~= "dead" then
    rectfill(x + 12 + gx, y + 12 + gy, x + 13 + gx, y + 13 + gy, 7) rectfill(x + 22 + gx, y + 12 + gy, x + 23 + gx, y + 13 + gy, 7)
  end
  face_layer(FACE.hair[kind], x, y)
  face_layer(FACE.mouth[mouth], x, y)
end
FACE_REST = {jeb = "smirk", bob = "flat"}
function face_sky_key()
  local b = BODY[act.body]
  return flr(mid(0, SKY_D, 1) * 16 + 0.5) + (SKY_D > 0.03 and 32 or 0) + (DARK and 64 or 0) + (b.nosurf and 0 or act_alt < 3000 + b.amp and 128 or SKY_FULL and act_alt < b.R and 256 or 512)
end
function face_sky(x0, y0, x1, y1)
  local b = BODY[act.body]
  local w = x1 - x0 + 1
  if SKY_D > 0.03 then dither(min(1, flr(SKY_D * 16 + 0.5) / 16)) rectfill(x0, y0, x1, y1, 7) dither() end
  if DARK then for i = 1, flr(w / 5) do pset(x0 + (i * 23 + 4) % w, y0 + (i * 7) % (y1 - y0 - 3), 0) end end
  if b.nosurf then return end
  if act_alt < 3000 + b.amp then
    rectfill(x0, y1 - 4, x1, y1, 0)
    if not DARK then line(x0, y1 - 4, x1, y1 - 4, 7) end
    dither(0.25) rectfill(x0, y1 - 2, x1, y1, 7) dither()
  elseif SKY_FULL and act_alt < b.R then clip(x0 - CAMOX, y0 - CAMOY, w, y1 - y0 + 1) circfill(x0 + w - 2, y1 + 41, 46, 0) clip() end
end
function face_mood(v, kind)
  if v.dead then return "dead", "dead" end
  local g, heat = (v.acc or 0) / G0, v.heat or 0
  local _, alt = vgeo(v)
  local fall = v.landed and 0 or -((v.vx * v.x + v.vy * v.y) / (alt + BODY[v.body].R))
  local t = flight_t + #kind * 31
  local quake = g > 2.8 and t % 75 < 16
  local fear = (g > 4.2 or heat > 1.2 or (fall > 60 and alt < 3000 + BODY[v.body].amp)) and 2 or (g > (kind == "bob" and 2.7 or 3.2) or heat > 0.8) and 1 or 0
  if fear > 0 then
    if kind == "jeb" or kind == "val" then
      if fear == 2 or t % 160 < 70 then return "brave", "grin", quake end
      fear = 0
    end
    if fear == 2 then return "wide", "scream", true end
    if fear == 1 then return "worry", "wavy", quake end
  end
  local eyes = t % 110 < 4 and "shut" or "open"
  if (v.T or 0) > 0 or g > 1.3 then
    return eyes, act_patm > 0.05 and (v.T or 0) > 0 and t % 90 < 60 and "roar" or "grin", quake
  end
  return eyes, FACE_REST[kind] or "smile", quake
end
GAZE = {{0, 0}, {-2, 0}, {0, 0}, {0, 1}, {2, 0}, {0, 0}, {-2, 0}, {1, 1}, {0, 0}, {0, -1}, {2, 1}}
function face_gaze(kind, eyes)
  local q = GAZE[(flight_t // 45 * 7 + #kind) % #GAZE + 1]
  if eyes ~= "open" then return q[1], 1 end
  return q[1], q[2]
end
function draw_crew_box(x, y, name, outside, more, eyes, mouth, gx, gy, dx)
  local kind = face_kind(name)
  box(x, y, x + 59, y + 40)
  if outside then face_sky(x + 1, y + 1, x + 58, y + 26)
  else face_sky(x + 3, y + 3, x + 14, y + 15) spr(FACE.cabin, x + 1, y + 1) end
  local fx = x + (outside and 12 or 19) + dx
  draw_face(fx, y + 1, kind, eyes, mouth, gx, gy)
  line(x + 1, y + 27, x + 58, y + 27, 7)
  local short = string.match(name, "^%S+")
  print(short, x + 30, y + 29, 7, "center")
  if more then rectfill(x + 1, y + 19, x + 14, y + 26, 0) print("+" .. more, x + 3, y + 19, 7) end
end
