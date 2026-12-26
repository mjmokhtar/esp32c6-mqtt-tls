#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

#define MQTT_MSG_KEEP         10    /* pesan masuk terakhir yang disimpan */
#define MQTT_MSG_TOPIC_SIZE   128
#define MQTT_MSG_PAYLOAD_SIZE 513   /* lebih panjang dipotong */

typedef struct {
    char topic[MQTT_MSG_TOPIC_SIZE];
    char payload[MQTT_MSG_PAYLOAD_SIZE];
} mqtt_message_t;

/* Panggil sekali, setelah wifi_app_start(). */
void mqtt_app_start(void);

/* Baca ulang setting dan sertifikat, lalu sambung ulang. */
void mqtt_app_reload(void);

bool        mqtt_app_is_connected(void);
const char *mqtt_app_status_text(void);
void        mqtt_app_client_id(char *out, size_t size);

esp_err_t mqtt_app_publish(const char *topic, const char *payload);

/* index 0 = paling baru. false jika tidak ada. */
bool mqtt_app_get_message(int index, mqtt_message_t *out);