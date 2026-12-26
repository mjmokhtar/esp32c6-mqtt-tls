#include <stdlib.h>
#include <string.h>
#include <sys/param.h>

#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"

#include "app_nvs.h"
#include "cert_store.h"
#include "mqtt_app.h"
#include "wifi_app.h"
#include "http_internal.h"

#define OTA_BUF_SIZE 2048

static const char TAG[] = "api_system";

static void restart_cb(void *arg)
{
    esp_restart();
}

/* Beri waktu 1,5 detik agar balasan HTTP sampai dulu. */
void http_restart_soon(void)
{
    static esp_timer_handle_t timer;
    const esp_timer_create_args_t args = { .callback = restart_cb, .name = "restart" };
    if (!timer) ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
    esp_timer_stop(timer);
    ESP_ERROR_CHECK(esp_timer_start_once(timer, 1500000));
}

static esp_err_t status_get(httpd_req_t *req)
{
    char client_id[APP_NAME_SIZE];
    mqtt_app_client_id(client_id, sizeof(client_id));
    wifi_info_t info;
    bool up = wifi_app_get_info(&info) == ESP_OK;

    cJSON *j = cJSON_CreateObject();
    cJSON_AddStringToObject(j, "device", client_id);

    cJSON *wifi = cJSON_AddObjectToObject(j, "wifi");
    cJSON_AddBoolToObject(wifi, "connected", up);
    cJSON_AddStringToObject(wifi, "ssid", info.ssid);
    cJSON_AddStringToObject(wifi, "ip", info.ip);
    cJSON_AddNumberToObject(wifi, "rssi", info.rssi);

    cJSON *mqtt = cJSON_AddObjectToObject(j, "mqtt");
    cJSON_AddBoolToObject(mqtt, "connected", mqtt_app_is_connected());
    cJSON_AddStringToObject(mqtt, "info", mqtt_app_status_text());

    cJSON *cert = cJSON_AddObjectToObject(j, "cert");
    cJSON_AddBoolToObject(cert, "ca", cert_store_has(CERT_CA));
    cJSON_AddBoolToObject(cert, "cert", cert_store_has(CERT_CLIENT));
    cJSON_AddBoolToObject(cert, "key", cert_store_has(CERT_KEY));

    cJSON_AddNumberToObject(j, "uptime", (double)(esp_timer_get_time() / 1000000));
    cJSON_AddNumberToObject(j, "heap", esp_get_free_heap_size());
    cJSON_AddStringToObject(j, "fw", esp_app_get_description()->version);
    return http_send_json(req, j);
}

/* Body = isi file .bin apa adanya (bukan multipart). */
static esp_err_t ota_post(httpd_req_t *req)
{
    const esp_partition_t *part = esp_ota_get_next_update_partition(NULL);
    if (!part || req->content_len == 0 || req->content_len > part->size) {
        return http_send_error(req, "400 Bad Request", "Ukuran file tidak sesuai");
    }
    char *buf = malloc(OTA_BUF_SIZE);
    if (!buf) return http_send_error(req, "500 Internal Server Error", "Memori habis");

    esp_ota_handle_t ota;
    if (esp_ota_begin(part, req->content_len, &ota) != ESP_OK) {
        free(buf);
        return http_send_error(req, "500 Internal Server Error", "OTA tidak bisa dimulai");
    }

    size_t left = req->content_len;
    int timeouts = 0;
    esp_err_t err = ESP_OK;
    while (left > 0 && err == ESP_OK) {
        int n = httpd_req_recv(req, buf, MIN(left, OTA_BUF_SIZE));
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 5) continue;
        if (n <= 0) {
            err = ESP_FAIL;
        } else {
            err = esp_ota_write(ota, buf, n);
            left -= n;
            timeouts = 0;
        }
    }
    free(buf);

    if (err != ESP_OK) {
        esp_ota_abort(ota);
    } else {
        err = esp_ota_end(ota);                        /* memeriksa image */
        if (err == ESP_OK) err = esp_ota_set_boot_partition(part);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "OTA gagal: %s", esp_err_to_name(err));
        return http_send_error(req, "400 Bad Request", "Firmware tidak valid atau upload terputus");
    }
    http_restart_soon();
    return http_send_ok(req);
}

static esp_err_t restart_post(httpd_req_t *req)
{
    http_restart_soon();
    return http_send_ok(req);
}

static esp_err_t password_post(httpd_req_t *req)
{
    cJSON *j = http_recv_json(req, 256);
    const char *pass = cJSON_GetStringValue(cJSON_GetObjectItem(j, "password"));
    esp_err_t err = pass ? app_nvs_save_web_password(pass) : ESP_ERR_INVALID_ARG;
    cJSON_Delete(j);

    if (err != ESP_OK) return http_send_error(req, "400 Bad Request", "Password 8 sampai 63 karakter");
    return http_send_ok(req);
}

void api_system_register(httpd_handle_t server)
{
    http_register(server, "/api/status",          HTTP_GET,  status_get);
    http_register(server, "/OTAupdate",           HTTP_POST, ota_post);
    http_register(server, "/api/system/restart",  HTTP_POST, restart_post);
    http_register(server, "/api/system/password", HTTP_POST, password_post);
}