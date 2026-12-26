#include "esp_log.h"
#include "esp_system.h"
#include "nvs_flash.h"

#include "app_nvs.h"
#include "wifi_app.h"
#include "mqtt_app.h"
#include "http_server.h"
#include "wifi_reset_btn.h"

static const char TAG[] = "main";

static void on_wifi_reset(void)
{
    app_nvs_clear_sta_creds();
    esp_restart();
}

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    wifi_reset_btn_init(on_wifi_reset);
    wifi_app_start();
    mqtt_app_start();
    http_server_start();

    ESP_LOGI(TAG, "Siap");
}