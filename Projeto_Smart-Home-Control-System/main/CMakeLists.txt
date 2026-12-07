idf_component_register(SRCS "app_driver.c" "app_main.c"
                       INCLUDE_DIRS "."
                       REQUIRES board_peripherals oled_display espressif__button dht nvs_flash esp_event esp_rainmaker rmaker_app_network rmaker_app_reset rmaker_app_insights)
