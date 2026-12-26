#include <string.h>

#include "nvs.h"

#include "app_nvs.h"

#define NS_WIFI "wifi"
#define NS_MQTT "mqtt"
#define NS_WEB  "web"

static bool get_str(nvs_handle_t h, const char *key, char *out, size_t size)
{
    return nvs_get_str(h, key, out, &size) == ESP_OK;
}

bool app_nvs_load_sta_creds(char ssid[APP_SSID_SIZE], char pass[APP_WIFI_PASS_SIZE])
{
    nvs_handle_t h;
    if (nvs_open(NS_WIFI, NVS_READONLY, &h) != ESP_OK) return false;

    bool ok = get_str(h, "ssid", ssid, APP_SSID_SIZE) &&
              get_str(h, "pass", pass, APP_WIFI_PASS_SIZE);
    nvs_close(h);
    return ok && ssid[0] != '\0';
}

esp_err_t app_nvs_save_sta_creds(const char *ssid, const char *pass)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS_WIFI, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;

    err = nvs_set_str(h, "ssid", ssid);
    if (err == ESP_OK) err = nvs_set_str(h, "pass", pass);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err;
}

esp_err_t app_nvs_clear_sta_creds(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS_WIFI, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;

    err = nvs_erase_all(h);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err;
}

void app_nvs_load_mqtt(app_mqtt_config_t *cfg)
{
    nvs_handle_t h;
    size_t size = sizeof(*cfg);
    bool ok = false;

    if (nvs_open(NS_MQTT, NVS_READONLY, &h) == ESP_OK) {
        /* Ukuran beda = struct berubah antar firmware, pakai default. */
        ok = nvs_get_blob(h, "cfg", cfg, &size) == ESP_OK && size == sizeof(*cfg);
        nvs_close(h);
    }
    if (!ok) {
        memset(cfg, 0, sizeof(*cfg));
        cfg->port = 8883;
        cfg->tls_mode = APP_TLS_MUTUAL;
    }
}

esp_err_t app_nvs_save_mqtt(const app_mqtt_config_t *cfg)
{
    if (cfg->sub_count > APP_TOPIC_MAX || cfg->pub_count > APP_TOPIC_MAX) {
        return ESP_ERR_INVALID_ARG;
    }
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS_MQTT, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;

    err = nvs_set_blob(h, "cfg", cfg, sizeof(*cfg));
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err;
}

void app_nvs_load_web_password(char out[APP_NAME_SIZE])
{
    nvs_handle_t h;
    bool ok = false;

    if (nvs_open(NS_WEB, NVS_READONLY, &h) == ESP_OK) {
        ok = get_str(h, "pass", out, APP_NAME_SIZE);
        nvs_close(h);
    }
    if (!ok) strcpy(out, APP_WEB_PASS_DEFAULT);
}

esp_err_t app_nvs_save_web_password(const char *password)
{
    size_t len = strlen(password);
    if (len < 8 || len >= APP_NAME_SIZE) return ESP_ERR_INVALID_ARG;

    nvs_handle_t h;
    esp_err_t err = nvs_open(NS_WEB, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;

    err = nvs_set_str(h, "pass", password);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err;
}