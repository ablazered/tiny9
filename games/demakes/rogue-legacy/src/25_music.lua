-- music: pieces written for this port in the manner of the original's score (the source release has no music); started on each state change
-- Songs are blobs/NAME.xm and use the engine's shared instruments (docs/api.md, "Shared instruments").
local playing
function play_music(name)
  if playing == name and music_playing() then return end
  playing = name
  music(data(name .. ".xm"), name ~= "over")
end
