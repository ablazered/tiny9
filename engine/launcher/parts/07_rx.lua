local rx = { step = 0 }                -- step: 0 listening, 1 asks to install, 2 result, 3 the received data is not a cart, 4 asks again because of machine code
local INSTALL_RESULT = {
  [0] = "Установлена", [1] = "Обновлена до новой версии", [2] = "Такая игра уже установлена",
  [-1] = "Не установлена: повреждена", [-2] = "Нужна более новая версия Tiny9.", [-3] = "Не установлена: имя занято системой",
  [-4] = "Не установлена: слишком большая", [-5] = "Не установлена: нет места",
  [-7] = "Не установлена: на устройстве версия новее", [-8] = "Не установлена: та же версия, но другое содержимое",
  [-9] = "Не установлена: браузер не смог записать",
}

function open_rx()
  sys_rx_begin()
  rx = { step = 0 }
  go("rx")
end

local function received_cart()
  return {
    name = sys_rx_text(SYS_NAME) or "", id = sys_rx_text(SYS_ID) or "", target = sys_rx_text(SYS_TARGET) or "",
    type = sys_rx_cart(SYS_TYPE), version = sys_rx_cart(SYS_VERSION), size = sys_rx_cart(SYS_SIZE),
  }
end

local function rx_leave(installed)
  sys_rx_end()
  local s, e = cur_shelf(), cur_item()
  reselect(s.key, e and e.key)
  if installed then take_arrivals(nil) end
  go("shelf")
end

local function listening()
  local st, segs = sys_rx_state(SYS_RX_STATE), sys_rx_state(SYS_RX_SEGS_OK) + sys_rx_state(SYS_RX_SEGS_BAD)
  local rank, k = sys_rx_state(SYS_RX_RANK), sys_rx_state(SYS_RX_K)
  if st ~= 1 and segs == 0 then return { tr("Включи звук игры рядом с устройством."), tr("поиск сигнала") }, 0, 0 end
  return { st == 1 and tr("идёт приём") or tr("жду продолжения звука"), k > 0 and tr("принято %d из %d"):format(rank, k) or "" }, rank, k
end

screens.rx = {
  update = function()
    if rx.step == 0 then
      if btnp(BTN_B, -1) then return rx_leave(false) end
      if sys_rx_state(SYS_RX_STATE) == 2 then
        local parse = sys_rx_state(SYS_RX_PARSE)
        rx.cart, rx.step = received_cart(), parse == 0 and 1 or 3
        rx.parse = parse
      end
      keys({ b = tr("отмена") })
    elseif rx.step == 1 then
      if btnp(BTN_B, -1) then return rx_leave(false) end
      if confirm() then
        if sys_rx_code() == 1 then rx.step = 4                  -- Machine code is not sandboxed, so the player must confirm the installation a second time.
        else rx.code, rx.step = sys_rx_install(), 2 end
      end
      keys({ a = tr("установить"), b = tr("нет") })
    elseif rx.step == 4 then
      if btnp(BTN_B, -1) then return rx_leave(false) end
      if confirm() then rx.code, rx.step = sys_rx_install(), 2 end
      keys({ a = tr("да"), b = tr("нет") })
    else
      if confirm() or btnp(BTN_B, -1) then return rx_leave(rx.step == 2 and rx.code >= 0) end
      keys({ a = tr("дальше") })
    end
  end,
  draw = function()
    cls(0); color(7)
    if rx.step == 0 then
      title_bar(tr("Принять звуком"))
      local rows, rank, k = listening()
      local bh = L.compact and 6 or 12
      local by = L.h - bh - 1
      body(lines_of(rows), rx, L.body_y, by - 1)
      if k > 0 then
        rect_wh(L.pad, by, L.w - 2 * L.pad, bh)
        rectfill_wh(L.pad + 2, by + 2, math.min(rank, k) * (L.w - 2 * L.pad - 4) // k, bh - 4)
      end
    elseif rx.step == 4 then
      title_bar(tr("Установить?"))
      body(lines_of(L.compact and { tr("Картридж с системным кодом может повредить устройство. Установить? Ⓐ да Ⓑ нет") }
        or { tr("Этот картридж содержит системный машинный код, он не изолирован и может повредить устройство или стереть данные."), "",
             tr("Точно установить?"), tr("Ⓐ — да, Ⓑ — нет") }), rx, L.body_y, L.h)
    elseif rx.step == 3 then
      title_bar(tr("Принять звуком"))
      body(lines_of({ tr("Принятые данные не игра"), tr("код проверки: ") .. rx.parse }), rx, L.body_y, L.h)
    else
      local c = rx.cart
      title_bar(tr("Принять звуком"))
      local what = (c.type == 3 and (tr("игра для ") .. c.target .. ", ") or "") .. (c.version > 0 and (tr("версия ") .. c.version .. ", ") or "") .. kb(c.size)
      local bottom
      if rx.step == 1 then bottom = question(tr("Установить?"), tr("A  да      B  нет"))
      else bottom = question(INSTALL_RESULT[rx.code] and tr(INSTALL_RESULT[rx.code]) or (tr("Код ") .. rx.code)) end
      body(lines_of({ c.name, what }), rx, L.body_y, bottom)
    end
  end,
}
