idf_component_register(SRCS "xmc_tolerate.c" REQUIRES bootloader_support esp_rom)
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=bootloader_flash_xmc_startup" "-u __wrap_bootloader_flash_xmc_startup")
