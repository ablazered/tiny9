static int tc_sys_add_can(int way) {
    return way == ADD_FILE ? tc_host_can_pick_file() : way == ADD_SOUND ? tc_board_now()->modem && tc_host_can_listen() : way == ADD_WIFI ? tc_host_can_receive() : 0;
}
static void tc_sys_add(int way) {
    if (way == ADD_FILE) tc_host_pick_file();
    else if (way == ADD_SOUND) tc_host_listen();
    else if (way == ADD_WIFI) tc_defer(tc_host_receive_open);
}
static int tc_sys_display(void) { return tc_phys_w() << 16 | tc_phys_h(); }

static int tc_sys_shortcuts(int scroll) {
    if (scroll < 0) return tc_board_now()->has_menu_button || tc_host_menu_key();
    char text[1024];
    int n = 0;
#define ROW(key, what) n += snprintf(text + n, sizeof text - (size_t)n, "%s\t%s\n", key, what)
    ROW("MENU+\xe2\x86\x95", tc_sys_tr("громче или тише"));
    ROW("MENU+\xe2\x92\xb7", tc_sys_tr("выключить или вернуть звук"));
    ROW("MENU+\xe2\x93\x8d", tc_sys_tr("поменять местами чёрное и белое"));
    ROW("MENU+\xe2\x86\x94", tc_sys_tr("другой вид картинки в цветных играх эмуляторов"));
    if (tc_host_backlight_steps() > 0) ROW("MENU+\xe2\x93\x8e", tc_sys_tr("другая яркость экрана"));
    if (tc_host_can_hibernate()) ROW("MENU", tc_sys_tr("держать 1,5 секунды: выключить приставку"));
#undef ROW
    snprintf(text + n, sizeof text - (size_t)n, "%s", tc_sys_tr("В играх они тоже работают."));
    return tc_text_window(tc_sys_tr("Быстрые клавиши"), text, scroll);
}
