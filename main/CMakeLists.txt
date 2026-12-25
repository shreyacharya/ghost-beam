idf_component_register(SRCS "app_main.c" "node_a.c" "node_b.c" "led.c" "gb_radio.c" "csi_rx.c" "test_hooks.c" "button.c" "store.c" "config.c" "net.c" "notify.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES gb_core esp_driver_gpio esp_driver_uart esp_wifi esp_netif esp_event esp_timer nvs_flash log freertos esp_http_client mbedtls)
