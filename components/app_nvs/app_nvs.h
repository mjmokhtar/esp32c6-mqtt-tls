#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#define APP_SSID_SIZE        33   /* 32 karakter + '\0' */
#define APP_WIFI_PASS_SIZE   65
#define APP_HOST_SIZE        128
#define APP_NAME_SIZE        64   /* client ID, username, password */
#define APP_TOPIC_SIZE       128
#define APP_TOPIC_MAX        8
#define APP_WEB_PASS_DEFAULT "admin1234"   /* ganti sebelum dipakai di lapangan */

typedef enum {
    APP_TLS_MUTUAL = 0,           /* CA + sertifikat + private key */
    APP_TLS_SERVER = 1,           /* CA saja + username/password   */
} app_tls_mode_t;

/* Sekitar 2,5 KB: jangan ditaruh di stack task yang kecil. */
typedef struct {
    bool     enabled;
    uint8_t  tls_mode;            /* app_tls_mode_t */
    uint16_t port;
    char     host[APP_HOST_SIZE];
    char     client_id[APP_NAME_SIZE];
    char     user[APP_NAME_SIZE];
    char     password[APP_NAME_SIZE];
    uint8_t  sub_count;
    uint8_t  pub_count;
    char     sub[APP_TOPIC_MAX][APP_TOPIC_SIZE];
    char     pub[APP_TOPIC_MAX][APP_TOPIC_SIZE];
} app_mqtt_config_t;

/* WiFi station */
bool      app_nvs_load_sta_creds(char ssid[APP_SSID_SIZE], char pass[APP_WIFI_PASS_SIZE]);
esp_err_t app_nvs_save_sta_creds(const char *ssid, const char *pass);
esp_err_t app_nvs_clear_sta_creds(void);

/* MQTT. load selalu mengisi cfg: nilai default jika belum pernah disimpan. */
void      app_nvs_load_mqtt(app_mqtt_config_t *cfg);
esp_err_t app_nvs_save_mqtt(const app_mqtt_config_t *cfg);

/* Password web */
void      app_nvs_load_web_password(char out[APP_NAME_SIZE]);
esp_err_t app_nvs_save_web_password(const char *password);