idf_component_register(SRCS "app_orientation.c" "app_orientation_logic.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES esp-mosaico-bsp freertos log esp_timer)
