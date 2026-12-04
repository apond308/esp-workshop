idf_component_register(SRCS "main.c" "ap33772s.c" "supply.c" "net.c" "settings.c" "improv.c" "mqtt_ha.c"
                       INCLUDE_DIRS "."
                       EMBED_TXTFILES "index.html" "setup.html"
                       PRIV_REQUIRES esp_driver_i2c esp_driver_gpio esp_wifi esp_netif esp_event
                                     esp_http_server app_update nvs_flash esp_timer
                                     esp_driver_usb_serial_jtag bt)
