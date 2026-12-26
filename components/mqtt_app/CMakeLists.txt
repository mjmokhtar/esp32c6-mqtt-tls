idf_component_register(
    SRCS "mqtt_app.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES mqtt app_nvs cert_store esp_hw_support
)