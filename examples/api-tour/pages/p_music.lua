-- Page: three ways to write music. The sequencer counts audio samples, not frames.
local P = {title = "Music: MML, tracker, events"}
function P.leave() music() end
function P.draw(x, y, w, h, t)
-- >>
  if btnp(BTN_A) then music("t140 o4 l8 cdefgfedc", true) end
  if btnp(BTN_B) then
    music("tracker\ntempo 120\ninst 1 wave=tri\nC-4 01 ... ...\n" ..
          "E-4 01 ... ...\nG-4 01 ... ...\n=== .. ... ...", true)
  end
  if btnp(BTN_X) then
    music{tracks = {{wave = "sq50"}}, loop = true, events = {
      {at = 0, track = 1, hz = 440, ms = 200},
      {at = 250, track = 1, hz = 660, ms = 200}}}
  end
-- <<
  if btnp(BTN_Y) then music() end
  legend(x, y, "Ⓐ MML", "Ⓑ tracker", "Ⓧ events", "Ⓨ stop")
  print("music_pos(): " .. music_pos() .. " ms", x, y + 14, 7)
  legend(x, y + 34, "also tracks:", "voices", "one clock")
end
return P
