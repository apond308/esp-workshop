idf_component_register(SRCS "main.c" "board.c" "sensors.c" "wifi_scan.c" "ui.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES esp_lcd esp_driver_spi esp_driver_i2c esp_driver_ledc esp_driver_gpio
                                     esp_driver_tsens esp_wifi esp_netif esp_event nvs_flash esp_psram
                                     esp_timer esp_app_format spi_flash)
