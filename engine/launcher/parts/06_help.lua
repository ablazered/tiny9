-- The core draws the help text from the cart header. A user file has no help text, so X opens the file info directly.
local help = { cart = nil, scroll = 0, max = 0 }

function open_help(cart)
  if cart.type == 3 and cart.mine then return open_info(cart, "shelf") end
  help = { cart = cart, scroll = 0, max = 0 }
  go("help")
end

screens.help = {
  update = function()
    local move = (btnp(BTN_DOWN, 12, 4) and 1 or 0) - (btnp(BTN_UP, 12, 4) and 1 or 0)
      + (btnp(BTN_RIGHT, -1) and 4 or 0) - (btnp(BTN_LEFT, -1) and 4 or 0)
    help.scroll = mid(0, help.scroll + move, help.max)
    if btnp(BTN_B, -1) or confirm() then go("shelf") end
    if btnp(BTN_X, -1) then open_info(help.cart, "help") end
    keys({ b = tr("назад"), x = tr("об игре") })
  end,
  draw = function()
    help.max = sys_help(help.cart.idx, help.scroll)
    help.scroll = mid(0, help.scroll, help.max)
  end,
}
