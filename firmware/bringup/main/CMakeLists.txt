idf_component_register(
    SRCS main.c frame.c buttons.c beep.c drv_ls027b7dh01.c drv_oled.c drv_st7305.c drv_axs15231b.c drv_none.c
         ${REPO}/engine/panels/panel_ls027b7dh01.c ${REPO}/engine/panels/panel_st7305.c ${REPO}/engine/panels/panel_ssd1306.c ${REPO}/engine/panels/panel_rgb565.c ${REPO}/engine/panels/panel_axs15231b.c
    INCLUDE_DIRS . ${REPO}/engine/panels ${T9_GEN} ${REPO}/boards/generated
    REQUIRES driver esp_lcd esp_timer)
