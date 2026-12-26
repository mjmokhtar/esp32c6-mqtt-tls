idf_component_register(
    SRCS "wifi_reset_btn.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES esp_driver_gpio
)