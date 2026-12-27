-- The game's _update runs inside _draw, so the fuel used in _draw is the cost of the update alone. Fuel is refilled for each callback.
local real_update = _update
function _update() end
function _draw() real_update() end
