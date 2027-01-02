idf_component_register(SRCS "batmon5.cpp" "bms_settings.cpp" "display.cpp" "lvgl_mem.cpp"
                            "ui_app.cpp" "ui_battery.cpp" "ui_bms_select.cpp" "ui_common.cpp"
                            "ui_overview.cpp" "ui_solar.cpp"
                       INCLUDE_DIRS "."
                       REQUIRES esp_lcd esp_driver_gpio esp_driver_spi esp_driver_i2c nvs_flash jk_bms
                                epever_client)

# lvgl_mem.cpp provides LVGL's allocator (CONFIG_LV_USE_CUSTOM_MALLOC); nothing in main
# references it, so make the linker pull it in before it reaches the LVGL library
target_link_libraries(${COMPONENT_LIB} INTERFACE "-u lv_malloc_core")
