/* HTTP Basic Auth, user "admin". Request selain GET wajib membawa header
 * X-Requested-With, supaya situs lain tidak bisa memakai login yang
 * tersimpan di browser (CSRF). */
#include <stdio.h>
#include <string.h>

#include "mbedtls/base64.h"

#include "app_nvs.h"
#include "http_internal.h"

#define WEB_USER "admin"

static bool password_ok(httpd_req_t *req)
{
    char given[160] = { 0 };
    if (httpd_req_get_hdr_value_str(req, "Authorization", given, sizeof(given)) != ESP_OK) {
        return false;
    }
    char pass[APP_NAME_SIZE], plain[APP_NAME_SIZE + 8], expected[160] = "Basic ";
    app_nvs_load_web_password(pass);
    int n = snprintf(plain, sizeof(plain), WEB_USER ":%s", pass);

    size_t written = 0;
    if (mbedtls_base64_encode((unsigned char *)expected + 6, sizeof(expected) - 7, &written,
                              (const unsigned char *)plain, n) != 0) {
        return false;
    }
    /* Bandingkan seluruh buffer agar lamanya tidak bergantung pada isi. */
    unsigned diff = 0;
    for (size_t i = 0; i < sizeof(expected); i++) diff |= (unsigned char)(given[i] ^ expected[i]);
    return diff == 0;
}

bool web_auth_check(httpd_req_t *req)
{
    if (!password_ok(req)) {
        httpd_resp_set_hdr(req, "WWW-Authenticate", "Basic realm=\"ESP32 MQTT TLS\"");
        http_send_error(req, "401 Unauthorized", "Login diperlukan");
        return false;
    }
    if (req->method != HTTP_GET && httpd_req_get_hdr_value_len(req, "X-Requested-With") == 0) {
        http_send_error(req, "403 Forbidden", "Request ditolak");
        return false;
    }
    return true;
}