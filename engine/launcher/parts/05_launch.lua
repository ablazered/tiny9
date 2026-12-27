-- The core starts the cart between frames, not immediately during this call.
function start_launch(target, shelf)
  remember(target, shelf)
  sys_launch(target.key)
end
