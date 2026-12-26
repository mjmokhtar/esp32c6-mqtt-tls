#pragma once

#include <stdint.h>
#include "esp_err.h"
#include "esp_wifi_types.h"

#define WIFI_AP_SSID      "ESP32-MQTT-TLS"
#define WIFI_AP_PASSWORD  "esp32setup"    /* minimal 8 karakter, sebaiknya diganti */
#define WIFI_SCAN_MAX_AP  20

/* Angkanya dipakai web (/wifiConnectStatus), jangan diubah. */
typedef enum {
    WIFI_STATUS_NONE         = 0,
    WIFI_STATUS_CONNECTING   = 1,
    WIFI_STATUS_FAILED       = 2,
    WIFI_STATUS_CONNECTED    = 3,
    WIFI_STATUS_DISCONNECTED = 4,
} wifi_status_t;

typedef struct {
    char   ssid[33];
    char   ip[16];
    char   gateway[16];
    int8_t rssi;
} wifi_info_t;

/* Panggil sekali, setelah nvs_flash_init(). */
void wifi_app_start(void);

/* Coba kredensial baru. Disimpan hanya kalau berhasil. */
esp_err_t wifi_app_connect(const char *ssid, const char *password);

/* Putus dan hapus kredensial tersimpan. */
void wifi_app_forget(void);

wifi_status_t wifi_app_get_status(void);
esp_err_t     wifi_app_get_info(wifi_info_t *out);   /* gagal jika belum konek */

/* Scan tidak blocking. get_scan mengembalikan ESP_ERR_NOT_FINISHED selama berjalan. */
esp_err_t wifi_app_scan_start(void);
esp_err_t wifi_app_get_scan(const wifi_ap_record_t **records, uint16_t *count);