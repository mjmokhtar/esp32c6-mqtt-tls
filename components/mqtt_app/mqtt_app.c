#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "mqtt_client.h"

#include "app_nvs.h"
#include "cert_store.h"
#include "mqtt_app.h"

static const char TAG[] = "mqtt_app";

/* s_ctl: start/stop/publish. s_data: daftar pesan.
 * Dipisah karena event MQTT berjalan di task MQTT, dan stop() menunggu task itu. */
static SemaphoreHandle_t        s_ctl, s_data;
static esp_mqtt_client_handle_t s_client;
static app_mqtt_config_t        s_cfg;          /* hanya diubah saat client mati */
static char                    *s_pem[CERT_COUNT]; /* dipakai client, jangan free saat hidup */
static volatile bool            s_connected;
static const char *volatile     s_status = "Belum dimulai";
static mqtt_message_t           s_msg[MQTT_MSG_KEEP];
static int                      s_msg_head, s_msg_count;

static void copy_part(char *dst, size_t size, const char *src, int len)
{
    size_t n = (size_t)len < size - 1 ? (size_t)len : size - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static void store_message(const esp_mqtt_event_handle_t ev)
{
    if (ev->current_data_offset != 0) return;   /* potongan lanjutan diabaikan */

    xSemaphoreTake(s_data, portMAX_DELAY);
    mqtt_message_t *m = &s_msg[s_msg_head];
    copy_part(m->topic, sizeof(m->topic), ev->topic, ev->topic_len);
    copy_part(m->payload, sizeof(m->payload), ev->data, ev->data_len);
    s_msg_head = (s_msg_head + 1) % MQTT_MSG_KEEP;
    if (s_msg_count < MQTT_MSG_KEEP) s_msg_count++;
    xSemaphoreGive(s_data);
}

static void event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    esp_mqtt_event_handle_t ev = data;

    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
        s_connected = true;
        s_status = "Terhubung";
        for (int i = 0; i < s_cfg.sub_count; i++) {
            esp_mqtt_client_subscribe(ev->client, s_cfg.sub[i], 1);
        }
        break;
    case MQTT_EVENT_DISCONNECTED:
        if (s_connected) s_status = "Terputus, mencoba lagi";
        s_connected = false;
        break;
    case MQTT_EVENT_DATA:
        store_message(ev);
        break;
    case MQTT_EVENT_ERROR:
        if (ev->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
            s_status = "Ditolak broker (cek username, password, ACL)";
        } else {
            s_status = "Gagal konek (cek WiFi, host, port, sertifikat)";
            ESP_LOGE(TAG, "tls=0x%x stack=0x%x sock=%d",
                     ev->error_handle->esp_tls_last_esp_err,
                     ev->error_handle->esp_tls_stack_err,
                     ev->error_handle->esp_transport_sock_errno);
        }
        break;
    default:
        break;
    }
}

static void stop_locked(void)
{
    if (s_client) {
        esp_mqtt_client_stop(s_client);
        esp_mqtt_client_destroy(s_client);
        s_client = NULL;
    }
    s_connected = false;
    for (int i = 0; i < CERT_COUNT; i++) {
        free(s_pem[i]);
        s_pem[i] = NULL;
    }
}

void mqtt_app_client_id(char *out, size_t size)
{
    app_mqtt_config_t *cfg = malloc(sizeof(*cfg));
    if (cfg) app_nvs_load_mqtt(cfg);
    if (cfg && cfg->client_id[0]) {
        snprintf(out, size, "%s", cfg->client_id);
    } else {
        uint8_t mac[6] = { 0 };
        esp_read_mac(mac, ESP_MAC_WIFI_STA);
        snprintf(out, size, "esp32-%02x%02x%02x", mac[3], mac[4], mac[5]);
    }
    free(cfg);
}

static void start_locked(void)
{
    app_nvs_load_mqtt(&s_cfg);
    if (!s_cfg.enabled)  { s_status = "Dimatikan";      return; }
    if (!s_cfg.host[0])  { s_status = "Host belum diisi"; return; }

    bool mutual = s_cfg.tls_mode == APP_TLS_MUTUAL;
    s_pem[CERT_CA] = cert_store_load(CERT_CA);
    if (mutual) {
        s_pem[CERT_CLIENT] = cert_store_load(CERT_CLIENT);
        s_pem[CERT_KEY] = cert_store_load(CERT_KEY);
    }
    if (!s_pem[CERT_CA] || (mutual && (!s_pem[CERT_CLIENT] || !s_pem[CERT_KEY]))) {
        stop_locked();
        s_status = "Sertifikat belum lengkap";
        return;
    }

    char client_id[APP_NAME_SIZE];
    mqtt_app_client_id(client_id, sizeof(client_id));

    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address = {
            .hostname  = s_cfg.host,
            .port      = s_cfg.port,
            .transport = MQTT_TRANSPORT_OVER_SSL,
        },
        .broker.verification.certificate = s_pem[CERT_CA],
        .credentials = {
            .client_id = client_id,
            .username  = s_cfg.user[0] ? s_cfg.user : NULL,
            .authentication = {
                .password    = s_cfg.password[0] ? s_cfg.password : NULL,
                .certificate = s_pem[CERT_CLIENT],
                .key         = s_pem[CERT_KEY],
            },
        },
    };
    s_client = esp_mqtt_client_init(&mqtt_cfg);
    if (!s_client) {
        stop_locked();
        s_status = "Setting tidak valid";
        return;
    }
    esp_mqtt_client_register_event(s_client, MQTT_EVENT_ANY, event_handler, NULL);
    s_status = "Menghubungkan";
    if (esp_mqtt_client_start(s_client) != ESP_OK) {
        stop_locked();
        s_status = "Gagal memulai client";
    }
}

void mqtt_app_start(void)
{
    s_ctl = xSemaphoreCreateMutex();
    s_data = xSemaphoreCreateMutex();
    configASSERT(s_ctl && s_data);
    mqtt_app_reload();
}

void mqtt_app_reload(void)
{
    xSemaphoreTake(s_ctl, portMAX_DELAY);
    stop_locked();
    start_locked();
    xSemaphoreGive(s_ctl);
}

bool mqtt_app_is_connected(void)
{
    return s_connected;
}

const char *mqtt_app_status_text(void)
{
    return s_status;
}

esp_err_t mqtt_app_publish(const char *topic, const char *payload)
{
    esp_err_t err = ESP_ERR_INVALID_STATE;

    xSemaphoreTake(s_ctl, portMAX_DELAY);
    if (s_client && s_connected) {
        err = esp_mqtt_client_publish(s_client, topic, payload, 0, 1, 0) >= 0 ? ESP_OK : ESP_FAIL;
    }
    xSemaphoreGive(s_ctl);
    return err;
}

bool mqtt_app_get_message(int index, mqtt_message_t *out)
{
    bool found = false;

    xSemaphoreTake(s_data, portMAX_DELAY);
    if (index >= 0 && index < s_msg_count) {
        *out = s_msg[(s_msg_head - 1 - index + MQTT_MSG_KEEP) % MQTT_MSG_KEEP];
        found = true;
    }
    xSemaphoreGive(s_data);
    return found;
}