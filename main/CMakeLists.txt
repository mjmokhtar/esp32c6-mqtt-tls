idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES nvs_flash app_nvs wifi_app wifi_reset_btn mqtt_app http_server
)