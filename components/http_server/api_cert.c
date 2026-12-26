/* Hanya status, upload, dan hapus. Isi sertifikat/key tidak pernah dikirim balik. */
#include <stdlib.h>
#include <string.h>

#include "cert_store.h"
#include "mqtt_app.h"
#include "http_internal.h"

static cert_id_t id_from_uri(const char *uri)
{
    const char *name = strrchr(uri, '/') + 1;
    if (strcmp(name, "ca") == 0)   return CERT_CA;
    if (strcmp(name, "cert") == 0) return CERT_CLIENT;
    if (strcmp(name, "key") == 0)  return CERT_KEY;
    return CERT_COUNT;
}

static esp_err_t status_get(httpd_req_t *req)
{
    cJSON *j = cJSON_CreateObject();
    cJSON_AddBoolToObject(j, "ca", cert_store_has(CERT_CA));
    cJSON_AddBoolToObject(j, "cert", cert_store_has(CERT_CLIENT));
    cJSON_AddBoolToObject(j, "key", cert_store_has(CERT_KEY));
    return http_send_json(req, j);
}

static esp_err_t upload_post(httpd_req_t *req)
{
    cert_id_t id = id_from_uri(req->uri);
    if (id == CERT_COUNT) return http_send_error(req, "404 Not Found", "Jenis tidak dikenal");

    char *pem = http_recv_body(req, CERT_MAX_SIZE);
    if (!pem) return http_send_error(req, "400 Bad Request", "File kosong atau terlalu besar");

    esp_err_t err = cert_store_save(id, pem);
    memset(pem, 0, strlen(pem));
    free(pem);
    if (err != ESP_OK) return http_send_error(req, "400 Bad Request", "File PEM tidak valid atau gagal disimpan");

    mqtt_app_reload();
    return http_send_ok(req);
}

static esp_err_t erase_delete(httpd_req_t *req)
{
    cert_id_t id = id_from_uri(req->uri);
    if (id == CERT_COUNT || cert_store_erase(id) != ESP_OK) {
        return http_send_error(req, "400 Bad Request", "Gagal menghapus");
    }
    mqtt_app_reload();
    return http_send_ok(req);
}

void api_cert_register(httpd_handle_t server)
{
    http_register(server, "/api/cert",   HTTP_GET,    status_get);
    http_register(server, "/api/cert/*", HTTP_POST,   upload_post);
    http_register(server, "/api/cert/*", HTTP_DELETE, erase_delete);
}