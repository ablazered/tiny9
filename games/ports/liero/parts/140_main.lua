function _init()
  collectgarbage("incremental", 130, 300)             -- Start a new collection after 30 % heap growth. With the default 200 %, the garbage of a busy frame reaches the 2 MB cap.
  Gm.to_title()
end

function _update() Gm.update() end
function _draw() Gm.draw() end
