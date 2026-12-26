idf_component_register(
    SRCS "http_server.c" "web_auth.c" "api_wifi.c" "api_mqtt.c" "api_cert.c" "api_system.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES esp_http_server json mbedtls app_update esp_app_format esp_timer esp_wifi
                  app_nvs wifi_app mqtt_app cert_store
    EMBED_FILES
        "../../web/index.html"
        "../../web/wifi.html"
        "../../web/mqtt.html"
        "../../web/cert.html"
        "../../web/update.html"
        "../../web/style.css"
        "../../web/app.js"
)