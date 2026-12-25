idf_component_register(SRCS "app_main.c" "node_a.c" "node_b.c" "led.c" "gb_radio.c" "csi_rx.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES gb_core esp_driver_gpio esp_wifi esp_netif esp_event esp_timer nvs_flash log freertos)
