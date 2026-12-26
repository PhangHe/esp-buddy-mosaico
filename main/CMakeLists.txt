idf_component_register(SRCS "main.c"
    PRIV_REQUIRES app_buddy app_buddy_ble app_controls app_display app_feedback app_orientation app_settings esp_iris esp_mosaico_app_recovery
        esp_mosaico_gsp_bundle esp_mosaico_gsp_iris nvs_flash log)
