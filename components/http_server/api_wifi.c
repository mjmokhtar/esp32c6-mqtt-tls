#include "wifi_app.h"
#include "http_internal.h"

static esp_err_t status_get(httpd_req_t *req)
{
    cJSON *j = cJSON_CreateObject();
    cJSON_AddNumberToObject(j, "wifi_connect_status", wifi_app_get_status());
    return http_send_json(req, j);
}

static esp_err_t info_get(httpd_req_t *req)
{
    cJSON *j = cJSON_CreateObject();
    wifi_info_t info;
    if (wifi_app_get_info(&info) == ESP_OK) {
        cJSON_AddStringToObject(j, "ap", info.ssid);
        cJSON_AddStringToObject(j, "ip", info.ip);
        cJSON_AddStringToObject(j, "gw", info.gateway);
        cJSON_AddNumberToObject(j, "rssi", info.rssi);
    }
    return http_send_json(req, j);
}

static esp_err_t connect_post(httpd_req_t *req)
{
    cJSON *j = http_recv_json(req, 256);
    const char *ssid = cJSON_GetStringValue(cJSON_GetObjectItem(j, "ssid"));
    const char *pass = cJSON_GetStringValue(cJSON_GetObjectItem(j, "password"));
    esp_err_t err = (ssid && pass) ? wifi_app_connect(ssid, pass) : ESP_ERR_INVALID_ARG;
    cJSON_Delete(j);

    if (err != ESP_OK) return http_send_error(req, "400 Bad Request", "SSID atau password tidak valid");
    return http_send_ok(req);
}

static esp_err_t forget_delete(httpd_req_t *req)
{
    esp_err_t err = http_send_ok(req);      /* balas dulu, koneksi bisa putus */
    wifi_app_forget();
    return err;
}

static esp_err_t scan_get(httpd_req_t *req)
{
    if (wifi_app_scan_start() != ESP_OK) {
        return http_send_error(req, "503 Service Unavailable", "Scan gagal, coba lagi");
    }
    return http_send_ok(req);
}

static esp_err_t scan_result_get(httpd_req_t *req)
{
    const wifi_ap_record_t *records = NULL;
    uint16_t count = 0;
    esp_err_t err = wifi_app_get_scan(&records, &count);

    cJSON *j = cJSON_CreateObject();
    cJSON_AddStringToObject(j, "status", err == ESP_OK ? "done" :
                            err == ESP_ERR_NOT_FINISHED ? "scanning" : "idle");
    if (err == ESP_OK) {
        cJSON *aps = cJSON_AddArrayToObject(j, "aps");
        int shown = 0;
        for (int i = 0; i < count; i++) {
            if (!records[i].ssid[0]) continue;
            cJSON *ap = cJSON_CreateObject();
            cJSON_AddStringToObject(ap, "ssid", (const char *)records[i].ssid);
            cJSON_AddNumberToObject(ap, "rssi", records[i].rssi);
            cJSON_AddNumberToObject(ap, "auth", records[i].authmode);
            cJSON_AddItemToArray(aps, ap);
            shown++;
        }
        cJSON_AddNumberToObject(j, "count", shown);
    }
    return http_send_json(req, j);
}

void api_wifi_register(httpd_handle_t server)
{
    http_register(server, "/wifiConnectStatus",    HTTP_GET,    status_get);
    http_register(server, "/wifiConnectInfo.json", HTTP_GET,    info_get);
    http_register(server, "/wifiConnect.json",     HTTP_POST,   connect_post);
    http_register(server, "/wifiDisconnect.json",  HTTP_DELETE, forget_delete);
    http_register(server, "/wifiScan.json",        HTTP_GET,    scan_get);
    http_register(server, "/wifiScanResult.json",  HTTP_GET,    scan_result_get);
}