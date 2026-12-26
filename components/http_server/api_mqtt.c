#include <stdlib.h>
#include <string.h>

#include "app_nvs.h"
#include "mqtt_app.h"
#include "http_internal.h"

static cJSON *topic_array(const char (*topics)[APP_TOPIC_SIZE], int count)
{
    cJSON *a = cJSON_CreateArray();
    for (int i = 0; i < count; i++) cJSON_AddItemToArray(a, cJSON_CreateString(topics[i]));
    return a;
}

static esp_err_t config_get(httpd_req_t *req)
{
    app_mqtt_config_t *cfg = malloc(sizeof(*cfg));
    if (!cfg) return http_send_error(req, "500 Internal Server Error", "Memori habis");
    app_nvs_load_mqtt(cfg);

    char client_id[APP_NAME_SIZE];
    mqtt_app_client_id(client_id, sizeof(client_id));

    cJSON *j = cJSON_CreateObject();
    cJSON_AddStringToObject(j, "host", cfg->host);
    cJSON_AddNumberToObject(j, "port", cfg->port);
    cJSON_AddStringToObject(j, "client_id", client_id);
    cJSON_AddStringToObject(j, "tls", cfg->tls_mode == APP_TLS_SERVER ? "server" : "mutual");
    cJSON_AddStringToObject(j, "user", cfg->user);          /* password tidak dikirim */
    cJSON_AddBoolToObject(j, "enabled", cfg->enabled);
    cJSON_AddItemToObject(j, "sub", topic_array(cfg->sub, cfg->sub_count));
    cJSON_AddItemToObject(j, "pub", topic_array(cfg->pub, cfg->pub_count));
    free(cfg);
    return http_send_json(req, j);
}

static bool copy_field(const cJSON *j, const char *name, char *dst, size_t size)
{
    const char *s = cJSON_GetStringValue(cJSON_GetObjectItem(j, name));
    if (!s || strlen(s) >= size) return false;
    strcpy(dst, s);
    return true;
}

/* Topik publish tidak boleh memakai wildcard. */
static bool copy_topics(const cJSON *j, const char *name, char (*dst)[APP_TOPIC_SIZE],
                        uint8_t *count, bool allow_wildcard)
{
    const cJSON *a = cJSON_GetObjectItem(j, name), *item;
    if (!cJSON_IsArray(a) || cJSON_GetArraySize(a) > APP_TOPIC_MAX) return false;

    *count = 0;
    memset(dst, 0, APP_TOPIC_MAX * APP_TOPIC_SIZE);
    cJSON_ArrayForEach(item, a) {
        const char *s = cJSON_GetStringValue(item);
        if (!s || !s[0] || strlen(s) >= APP_TOPIC_SIZE) return false;
        if (!allow_wildcard && strpbrk(s, "+#")) return false;
        strcpy(dst[(*count)++], s);
    }
    return true;
}

static esp_err_t config_post(httpd_req_t *req)
{
    cJSON *j = http_recv_json(req, 4096);
    app_mqtt_config_t *cfg = malloc(sizeof(*cfg));
    const char *error = NULL;

    if (!j || !cfg) {
        error = "Data tidak terbaca";
    } else {
        app_nvs_load_mqtt(cfg);             /* password lama dipertahankan */
        const cJSON *port = cJSON_GetObjectItem(j, "port");
        const char *tls = cJSON_GetStringValue(cJSON_GetObjectItem(j, "tls"));
        const char *password = cJSON_GetStringValue(cJSON_GetObjectItem(j, "password"));

        if (!cJSON_IsNumber(port) || port->valueint < 1 || port->valueint > 65535) {
            error = "Port tidak valid";
        } else if (!copy_field(j, "host", cfg->host, sizeof(cfg->host)) ||
                   !copy_field(j, "client_id", cfg->client_id, sizeof(cfg->client_id)) ||
                   !copy_field(j, "user", cfg->user, sizeof(cfg->user))) {
            error = "Host, client ID, atau username terlalu panjang";
        } else if (password && password[0] && !copy_field(j, "password", cfg->password, sizeof(cfg->password))) {
            error = "Password terlalu panjang";
        } else if (!copy_topics(j, "sub", cfg->sub, &cfg->sub_count, true) ||
                   !copy_topics(j, "pub", cfg->pub, &cfg->pub_count, false)) {
            error = "Topik tidak valid (maksimal 8, publish tanpa + atau #)";
        } else {
            cfg->port = port->valueint;
            cfg->tls_mode = (tls && strcmp(tls, "server") == 0) ? APP_TLS_SERVER : APP_TLS_MUTUAL;
            cfg->enabled = cJSON_IsTrue(cJSON_GetObjectItem(j, "enabled"));
            if (!cfg->user[0]) cfg->password[0] = '\0';
            if (app_nvs_save_mqtt(cfg) != ESP_OK) error = "Gagal menyimpan";
        }
    }
    cJSON_Delete(j);
    free(cfg);
    if (error) return http_send_error(req, "400 Bad Request", error);

    mqtt_app_reload();
    return http_send_ok(req);
}

static esp_err_t publish_post(httpd_req_t *req)
{
    cJSON *j = http_recv_json(req, 2048);
    const char *topic = cJSON_GetStringValue(cJSON_GetObjectItem(j, "topic"));
    const char *payload = cJSON_GetStringValue(cJSON_GetObjectItem(j, "payload"));
    esp_err_t err = ESP_ERR_INVALID_ARG;
    if (topic && topic[0] && payload && !strpbrk(topic, "+#")) err = mqtt_app_publish(topic, payload);
    cJSON_Delete(j);

    if (err == ESP_ERR_INVALID_STATE) return http_send_error(req, "409 Conflict", "MQTT belum terhubung");
    if (err != ESP_OK) return http_send_error(req, "400 Bad Request", "Publish gagal");
    return http_send_ok(req);
}

static esp_err_t messages_get(httpd_req_t *req)
{
    mqtt_message_t *m = malloc(sizeof(*m));
    if (!m) return http_send_error(req, "500 Internal Server Error", "Memori habis");

    cJSON *a = cJSON_CreateArray();
    for (int i = 0; mqtt_app_get_message(i, m); i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "topic", m->topic);
        cJSON_AddStringToObject(o, "payload", m->payload);
        cJSON_AddItemToArray(a, o);
    }
    free(m);
    return http_send_json(req, a);
}

void api_mqtt_register(httpd_handle_t server)
{
    http_register(server, "/api/mqtt",          HTTP_GET,  config_get);
    http_register(server, "/api/mqtt",          HTTP_POST, config_post);
    http_register(server, "/api/mqtt/publish",  HTTP_POST, publish_post);
    http_register(server, "/api/mqtt/messages", HTTP_GET,  messages_get);
}