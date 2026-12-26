idf_component_register(SRCS "app_feedback.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES app_settings esp-mosaico-bsp esp_codec_dev freertos log esp_timer)
