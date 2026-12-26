#include <stdlib.h>
#include <string.h>

#include "esp_log.h"

#include "http_internal.h"
#include "http_server.h"

static const char TAG[] = "http_server";

#define EMBED(name) \
    extern const char name##_start[] asm("_binary_" #name "_start"); \
    extern const char name##_end[]   asm("_binary_" #name "_end")

EMBED(index_html);
EMBED(wifi_html);
EMBED(mqtt_html);
EMBED(cert_html);
EMBED(update_html);
EMBED(style_css);
EMBED(app_js);

#define FILE_ENTRY(uri, type, name) { uri, type, name##_start, name##_end }

static const struct {
    const char *uri, *type, *start, *end;
} FILES[] = {
    FILE_ENTRY("/",            "text/html; charset=utf-8", index_html),
    FILE_ENTRY("/index.html",  "text/html; charset=utf-8", index_html),
    FILE_ENTRY("/wifi.html",   "text/html; charset=utf-8", wifi_html),
    FILE_ENTRY("/mqtt.html",   "text/html; charset=utf-8", mqtt_html),
    FILE_ENTRY("/cert.html",   "text/html; charset=utf-8", cert_html),
    FILE_ENTRY("/update.html", "text/html; charset=utf-8", update_html),
    FILE_ENTRY("/style.css",   "text/css",                 style_css),
    FILE_ENTRY("/app.js",      "application/javascript; charset=utf-8", app_js),
};

static esp_err_t static_handler(httpd_req_t *req)
{
    size_t len = strcspn(req->uri, "?");
    for (size_t i = 0; i < sizeof(FILES) / sizeof(FILES[0]); i++) {
        if (strlen(FILES[i].uri) == len && memcmp(FILES[i].uri, req->uri, len) == 0) {
            httpd_resp_set_type(req, FILES[i].type);
            return httpd_resp_send(req, FILES[i].start, FILES[i].end - FILES[i].start);
        }
    }
    return httpd_resp_send_404(req);
}

static esp_err_t dispatch(httpd_req_t *req)
{
    if (!web_auth_check(req)) return ESP_OK;
    api_fn_t fn = (api_fn_t)req->user_ctx;
    return fn(req);
}

void http_register(httpd_handle_t server, const char *uri, httpd_method_t method, api_fn_t fn)
{
    const httpd_uri_t cfg = { .uri = uri, .method = method, .handler = dispatch, .user_ctx = (void *)fn };
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &cfg));
}

esp_err_t http_send_json(httpd_req_t *req, cJSON *json)
{
    char *text = json ? cJSON_PrintUnformatted(json) : NULL;
    cJSON_Delete(json);
    if (!text) return http_send_error(req, "500 Internal Server Error", "Memori habis");

    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t err = httpd_resp_sendstr(req, text);
    free(text);
    return err;
}

esp_err_t http_send_ok(httpd_req_t *req)
{
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"status\":\"ok\"}");
}

esp_err_t http_send_error(httpd_req_t *req, const char *status, const char *message)
{
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    httpd_resp_sendstr(req, message);
    return ESP_FAIL;          /* tutup koneksi: body mungkin belum terbaca */
}

char *http_recv_body(httpd_req_t *req, size_t max)
{
    size_t total = req->content_len, got = 0;
    if (total == 0 || total > max) return NULL;

    char *buf = malloc(total + 1);
    if (!buf) return NULL;

    int timeouts = 0;
    while (got < total) {
        int n = httpd_req_recv(req, buf + got, total - got);
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 3) continue;
        if (n <= 0) {
            free(buf);
            return NULL;
        }
        got += n;
    }
    buf[got] = '\0';
    return buf;
}

cJSON *http_recv_json(httpd_req_t *req, size_t max)
{
    char *body = http_recv_body(req, max);
    cJSON *json = body ? cJSON_Parse(body) : NULL;
    free(body);
    return json;
}

void http_server_start(void)
{
    httpd_handle_t server = NULL;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 8192;
    config.max_uri_handlers = 24;
    config.lru_purge_enable = true;
    config.uri_match_fn = httpd_uri_match_wildcard;
    ESP_ERROR_CHECK(httpd_start(&server, &config));

    api_wifi_register(server);
    api_mqtt_register(server);
    api_cert_register(server);
    api_system_register(server);
    http_register(server, "/*", HTTP_GET, static_handler);   /* harus terakhir */

    ESP_LOGI(TAG, "Web aktif di port %d", config.server_port);
}