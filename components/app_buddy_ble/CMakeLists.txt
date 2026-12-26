idf_component_register(SRCS "app_buddy_ble.c"
    INCLUDE_DIRS "include"
    REQUIRES app_buddy esp_desktop_buddy esp_desktop_buddy_transport_ble esp_timer
    PRIV_REQUIRES app_feedback freertos log)
