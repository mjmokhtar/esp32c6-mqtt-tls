#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "cJSON.h"
#include "esp_http_server.h"

typedef esp_err_t (*api_fn_t)(httpd_req_t *req);

/* Daftarkan endpoint yang dilindungi login. */
void http_register(httpd_handle_t server, const char *uri, httpd_method_t method, api_fn_t fn);

bool      web_auth_check(httpd_req_t *req);   /* sudah mengirim 401/403 kalau false */

esp_err_t http_send_json(httpd_req_t *req, cJSON *json);       /* sekaligus delete json */
esp_err_t http_send_ok(httpd_req_t *req);
esp_err_t http_send_error(httpd_req_t *req, const char *status, const char *message);
char     *http_recv_body(httpd_req_t *req, size_t max);        /* malloc, diakhiri '\0' */
cJSON    *http_recv_json(httpd_req_t *req, size_t max);
void      http_restart_soon(void);

void api_wifi_register(httpd_handle_t server);
void api_mqtt_register(httpd_handle_t server);
void api_cert_register(httpd_handle_t server);
void api_system_register(httpd_handle_t server);