release = "5.4.4"
EXIT = {}                                                -- Error value that unwinds the game coroutine.
function my_exit(st) error(EXIT, 0) end
function endit(sig) fatal("Okay, bye bye!\n") end
function fatal(s)
  mvaddstr(LINES - 2, 0, s)
  refresh()
  my_exit(0)
end
function quit(sig)
  if not q_comm then mpos = 0 end
  local oy, ox = getyx(stdscr)
  msg("really quit?")
  if readchar("yn") == 121 then
    clear()
    mvprintw(LINES - 2, 0, "You quit with %d gold pieces", purse)
    move(LINES - 1, 0)
    refresh()
    score(purse, 1, 0)
    my_exit(0)
  else
    move(0, 0)
    clrtoeol()
    status()
    move(oy, ox)
    refresh()
    mpos = 0
    count = 0
    to_death = false
  end
end
function leave(sig) my_exit(0) end
function shell()
  after = false
  msg("there is no shell on this console")
end
function playit()
  inv_type = INV_CLEAR
  setc(oldpos, hero)
  oldrp = roomin(hero)
  while playing do command() end
  endit(0)
end
function new_game_setup()
  reload_info()
  init_probs()
  init_player()
  init_names()
  init_colors()
  init_stones()
  init_materials()
  init_p_actions()
  hw = newwin(LINES, COLS, 0, 0)
  new_level()
  start_daemon(runners, 0, AFTER)
  start_daemon(doctor, 0, AFTER)
  fuse(swander, 0, spread(70), AFTER)
  start_daemon(stomach, 0, AFTER)
end
function new_game_setup_from_fresh()                      -- Test hook: second half of new_game_setup. The items must already be initialized by fresh_game.
  hw = newwin(LINES, COLS, 0, 0)
  new_level()
  start_daemon(runners, 0, AFTER)
  start_daemon(doctor, 0, AFTER)
  fuse(swander, 0, spread(70), AFTER)
  start_daemon(stomach, 0, AFTER)
  setc(oldpos, hero)
  oldrp = roomin(hero)
end
function start_game()
  new_game_setup()
  playit()
end
function rogue_main()
  whoami = whoami ~= "" and whoami or "Rogue"
  file_name = "rogue.save"
  init_p_actions()
  if FIXED_SEED then dnum = FIXED_SEED else dnum = ENGINE_RND(46341) * 46341 + ENGINE_RND(46341) end
  seed = dnum
  if saved_game_exists() then
    msg("restore the saved game? (A: yes, B: new game)")
    local c = readchar("yn")
    mpos = 0
    msg("")
    if c == 121 then restore(); playit(); return end
  end
  start_game()
end
function _init()
  term_layout()
  cls(0)
  term_surround()
  color(7)
  GAME = coroutine.create(rogue_main)
end
function _update()
  ui_frame()
  if GAME ~= nil then
    local ok, err = coroutine.resume(GAME)
    if not ok then
      if err == EXIT then GAME = nil; exit() else error(err, 0) end
    elseif coroutine.status(GAME) == "dead" then GAME = nil; exit() end
  end
end
function _draw() term_draw() end
