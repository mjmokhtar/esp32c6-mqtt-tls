idf_component_register(
    SRCS "cert_store.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES nvs_flash mbedtls esp_hw_support
)