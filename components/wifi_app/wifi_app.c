/* AP + STA. Tanpa task sendiri: semua digerakkan event WiFi dan satu timer.
 * Kredensial tersimpan tidak pernah dihapus otomatis; reconnect terus dicoba. */
#include <stdbool.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"

#include "app_nvs.h"
#include "wifi_app.h"

#define NEW_CREDS_MAX_TRY  5
#define RETRY_MAX_DELAY_S  30

static const char TAG[] = "wifi_app";

static SemaphoreHandle_t  s_lock;
static esp_netif_t       *s_netif_sta;
static esp_timer_handle_t s_retry_timer;
static wifi_status_t      s_status = WIFI_STATUS_NONE;
static bool               s_has_creds;      /* ada kredensial untuk dicoba      */
static bool               s_trying_new;     /* kredensial dari web, belum teruji */
static bool               s_expect_leave;   /* disconnect yang kita minta sendiri */
static bool               s_scanning;
static bool               s_scan_done;
static int                s_retry;
static wifi_ap_record_t   s_scan[WIFI_SCAN_MAX_AP];
static uint16_t           s_scan_count;

#define LOCK()   xSemaphoreTake(s_lock, portMAX_DELAY)
#define UNLOCK() xSemaphoreGive(s_lock)

static void apply_and_connect(const char *ssid, const char *password)
{
    wifi_config_t cfg = { 0 };
    memcpy(cfg.sta.ssid, ssid, strnlen(ssid, sizeof(cfg.sta.ssid)));
    memcpy(cfg.sta.password, password, strnlen(password, sizeof(cfg.sta.password)));

    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &cfg);
    if (err == ESP_OK) err = esp_wifi_connect();
    if (err != ESP_OK) ESP_LOGE(TAG, "connect: %s", esp_err_to_name(err));
}

/* Putus koneksi/percobaan yang sedang jalan sebelum ganti setting atau scan. */
static void leave(void)
{
    if (s_status == WIFI_STATUS_CONNECTING || s_status == WIFI_STATUS_CONNECTED) {
        s_expect_leave = true;
    }
    esp_timer_stop(s_retry_timer);
    esp_wifi_disconnect();
}

static void connect_saved(void)
{
    char ssid[APP_SSID_SIZE], pass[APP_WIFI_PASS_SIZE];

    s_has_creds = app_nvs_load_sta_creds(ssid, pass);
    if (s_has_creds) {
        s_status = WIFI_STATUS_CONNECTING;
        apply_and_connect(ssid, pass);
    }
}

/* Jeda naik 2, 4, 8, 16, lalu 30 detik, supaya AP tidak terus terganggu. */
static void schedule_retry(void)
{
    int delay_s = s_retry < 4 ? (2 << s_retry) : RETRY_MAX_DELAY_S;
    s_retry++;
    esp_timer_stop(s_retry_timer);
    esp_timer_start_once(s_retry_timer, delay_s * 1000000ULL);
}

static void on_retry_timer(void *arg)
{
    LOCK();
    if (s_has_creds && !s_scanning && s_status != WIFI_STATUS_CONNECTED) {
        s_status = WIFI_STATUS_CONNECTING;
        esp_wifi_connect();
    }
    UNLOCK();
}

static void on_disconnected(const wifi_event_sta_disconnected_t *ev)
{
    if (s_expect_leave && ev->reason == WIFI_REASON_ASSOC_LEAVE) {
        s_expect_leave = false;
        return;
    }
    ESP_LOGW(TAG, "Terputus, reason %d", ev->reason);

    if (s_trying_new) {
        if (++s_retry < NEW_CREDS_MAX_TRY) {
            esp_wifi_connect();
            return;
        }
        s_trying_new = false;
        s_retry = 0;
        s_status = WIFI_STATUS_FAILED;
        char ssid[APP_SSID_SIZE], pass[APP_WIFI_PASS_SIZE];
        s_has_creds = app_nvs_load_sta_creds(ssid, pass);
        if (s_has_creds) {             /* kembali ke jaringan lama lewat timer */
            wifi_config_t cfg = { 0 };
            memcpy(cfg.sta.ssid, ssid, strlen(ssid));
            memcpy(cfg.sta.password, pass, strlen(pass));
            esp_wifi_set_config(WIFI_IF_STA, &cfg);
            schedule_retry();
        }
        return;
    }

    if (s_has_creds) {
        s_status = WIFI_STATUS_CONNECTING;
        if (!s_scanning) schedule_retry();
    }
}

static void on_connected(void)
{
    s_status = WIFI_STATUS_CONNECTED;
    s_retry = 0;
    s_expect_leave = false;

    if (s_trying_new) {
        s_trying_new = false;
        wifi_config_t cfg;
        if (esp_wifi_get_config(WIFI_IF_STA, &cfg) == ESP_OK) {
            char ssid[APP_SSID_SIZE] = { 0 }, pass[APP_WIFI_PASS_SIZE] = { 0 };
            memcpy(ssid, cfg.sta.ssid, sizeof(cfg.sta.ssid));
            memcpy(pass, cfg.sta.password, sizeof(cfg.sta.password));
            ESP_ERROR_CHECK_WITHOUT_ABORT(app_nvs_save_sta_creds(ssid, pass));
        }
    }
}

static void on_scan_done(void)
{
    s_scan_count = WIFI_SCAN_MAX_AP;
    if (esp_wifi_scan_get_ap_records(&s_scan_count, s_scan) != ESP_OK) s_scan_count = 0;
    s_scanning = false;
    s_scan_done = true;
    if (s_has_creds && s_status != WIFI_STATUS_CONNECTED) schedule_retry();
}

static void event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    LOCK();
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        on_connected();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        on_disconnected(data);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_SCAN_DONE) {
        on_scan_done();
    }
    UNLOCK();
}

void wifi_app_start(void)
{
    s_lock = xSemaphoreCreateMutex();
    configASSERT(s_lock);

    const esp_timer_create_args_t timer_args = { .callback = on_retry_timer, .name = "wifi_retry" };
    ESP_ERROR_CHECK(esp_timer_create(&timer_args, &s_retry_timer));

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    s_netif_sta = esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();           /* IP default 192.168.4.1 */

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, event_handler, NULL));

    wifi_config_t ap = {
        .ap = {
            .ssid           = WIFI_AP_SSID,
            .password       = WIFI_AP_PASSWORD,
            .channel        = 1,
            .authmode       = WIFI_AUTH_WPA2_PSK,
            .max_connection = 3,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));

    LOCK();
    connect_saved();
    UNLOCK();
    ESP_LOGI(TAG, "AP \"%s\" aktif di 192.168.4.1", WIFI_AP_SSID);
}

esp_err_t wifi_app_connect(const char *ssid, const char *password)
{
    size_t ssid_len = strlen(ssid), pass_len = strlen(password);
    if (ssid_len == 0 || ssid_len > 32 || pass_len > 63 || (pass_len > 0 && pass_len < 8)) {
        ESP_LOGW(TAG, "Ditolak: panjang SSID %u, password %u", (unsigned)ssid_len, (unsigned)pass_len);
        return ESP_ERR_INVALID_ARG;
    }
    ESP_LOGI(TAG, "Konek ke \"%s\" (password %u karakter)", ssid, (unsigned)pass_len);
    LOCK();
    leave();
    s_scanning = false;
    s_has_creds = true;
    s_trying_new = true;
    s_retry = 0;
    s_status = WIFI_STATUS_CONNECTING;
    apply_and_connect(ssid, password);
    UNLOCK();
    return ESP_OK;
}

void wifi_app_forget(void)
{
    LOCK();
    leave();
    s_has_creds = false;
    s_trying_new = false;
    s_status = WIFI_STATUS_DISCONNECTED;
    ESP_ERROR_CHECK_WITHOUT_ABORT(app_nvs_clear_sta_creds());
    UNLOCK();
}

wifi_status_t wifi_app_get_status(void)
{
    return s_status;
}

esp_err_t wifi_app_get_info(wifi_info_t *out)
{
    memset(out, 0, sizeof(*out));
    if (s_status != WIFI_STATUS_CONNECTED) return ESP_ERR_INVALID_STATE;

    wifi_ap_record_t ap;
    esp_netif_ip_info_t ip;
    esp_err_t err = esp_wifi_sta_get_ap_info(&ap);
    if (err == ESP_OK) err = esp_netif_get_ip_info(s_netif_sta, &ip);
    if (err != ESP_OK) return err;

    memcpy(out->ssid, ap.ssid, sizeof(out->ssid) - 1);
    esp_ip4addr_ntoa(&ip.ip, out->ip, sizeof(out->ip));
    esp_ip4addr_ntoa(&ip.gw, out->gateway, sizeof(out->gateway));
    out->rssi = ap.rssi;
    return ESP_OK;
}

esp_err_t wifi_app_scan_start(void)
{
    LOCK();
    if (s_scanning) {
        UNLOCK();
        return ESP_OK;
    }
    ESP_LOGI(TAG, "Scan dimulai");
    s_scanning = true;
    s_scan_done = false;
    if (s_status != WIFI_STATUS_CONNECTED) leave();   /* scan ditolak saat connecting */

    esp_err_t err = esp_wifi_scan_start(NULL, false);
    if (err != ESP_OK) {
        s_scanning = false;
        if (s_has_creds && s_status != WIFI_STATUS_CONNECTED) schedule_retry();
    }
    UNLOCK();
    return err;
}

esp_err_t wifi_app_get_scan(const wifi_ap_record_t **records, uint16_t *count)
{
    if (s_scanning) return ESP_ERR_NOT_FINISHED;
    if (!s_scan_done) return ESP_ERR_INVALID_STATE;
    *records = s_scan;
    *count = s_scan_count;
    return ESP_OK;
}