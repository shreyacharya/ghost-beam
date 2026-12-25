idf_component_register(SRCS "app_main.c" "node_a.c" "node_b.c" "blink.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES esp_driver_gpio log freertos)
