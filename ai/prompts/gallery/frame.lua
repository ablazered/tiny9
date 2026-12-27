-- name: 1-bit gallery
-- id: gallery-1bit
-- goal: Reference sheets of 1-bit drawing techniques made with the Tiny9 API. Not a game.
-- how: A turns to the next of three sheets. Each panel shows one technique and its name.
-- controls: A=next sheet
-- request: show the drawing techniques of prompts/art.md on three sheets

-- BLOCKS (the code blocks of art.md go here)

local panels = {gal_ring, gal_chunky, gal_frames, gal_sil, gal_vector, gal_shadow,
                gal_hatch, gal_dither, gal_world, gal_night, gal_ui, gal_title,
                gal_tiles, gal_scene, gal_faces, gal_type, gal_portrait, gal_boom}
local names = {"1 paper ring", "2 chunky 2x2", "3 four frames", "4 silhouettes", "5 vector line art", "6 shadow, rspr",
               "7 hatching", "8 dither band", "9 big shapes", "10 night", "11 interface", "12 title band",
               "13 line textures", "14 composition", "15 four moods", "16 type", "17 portrait", "18 explosion"}
page, tick = 1, 0

function _update()
  tick += 1
  if btnp(4) then page = page % 3 + 1 end
end

function _draw()
  cls(0)
  for i = 1, 6 do
    local n = (page - 1) * 6 + i
    local ox, oy = ((i - 1) % 2) * 200, flr((i - 1) / 2) * 80
    camera(-ox, -oy) clip(ox, oy, 200, 80)
    if panels[n] then
      panels[n]()
      line(0, 69, 199, 69, 7) print(names[n], 4, 70, 7)
      rect(0, 0, 199, 79, 7)
    end
    camera() clip()
  end
end
