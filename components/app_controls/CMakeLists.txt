idf_component_register(SRCS "app_controls.c"
    INCLUDE_DIRS "include"
    REQUIRES app_buddy esp-gsp
    PRIV_REQUIRES esp-mosaico-bsp esp_driver_gpio esp_timer log)
