#include <stdlib.h>
#include <string.h>

#include "nvs.h"
#include "esp_random.h"
#include "mbedtls/pk.h"
#include "mbedtls/x509_crt.h"

#include "cert_store.h"

#define NS "certs"
static const char *const KEYS[CERT_COUNT] = { "ca", "cert", "key" };

static int rng(void *ctx, unsigned char *buf, size_t len)
{
    esp_fill_random(buf, len);
    return 0;
}

static bool pem_valid(cert_id_t id, const char *pem)
{
    const unsigned char *data = (const unsigned char *)pem;
    size_t len = strlen(pem) + 1;       /* parser PEM butuh '\0' ikut dihitung */
    int rc;

    if (id == CERT_KEY) {
        mbedtls_pk_context pk;
        mbedtls_pk_init(&pk);
        rc = mbedtls_pk_parse_key(&pk, data, len, NULL, 0, rng, NULL);
        mbedtls_pk_free(&pk);
    } else {
        mbedtls_x509_crt crt;
        mbedtls_x509_crt_init(&crt);
        rc = mbedtls_x509_crt_parse(&crt, data, len);
        mbedtls_x509_crt_free(&crt);
    }
    return rc == 0;
}

esp_err_t cert_store_save(cert_id_t id, const char *pem)
{
    size_t len = strlen(pem);
    if (id >= CERT_COUNT || len == 0 || len > CERT_MAX_SIZE || !pem_valid(id, pem)) {
        return ESP_ERR_INVALID_ARG;
    }
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;

    err = nvs_set_blob(h, KEYS[id], pem, len);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err;
}

esp_err_t cert_store_erase(cert_id_t id)
{
    if (id >= CERT_COUNT) return ESP_ERR_INVALID_ARG;
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;

    err = nvs_erase_key(h, KEYS[id]);
    if (err == ESP_ERR_NVS_NOT_FOUND) err = ESP_OK;
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err;
}

bool cert_store_has(cert_id_t id)
{
    nvs_handle_t h;
    size_t len = 0;
    if (id >= CERT_COUNT || nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return false;
    bool found = nvs_get_blob(h, KEYS[id], NULL, &len) == ESP_OK && len > 0;
    nvs_close(h);
    return found;
}

char *cert_store_load(cert_id_t id)
{
    nvs_handle_t h;
    size_t len = 0;
    char *pem = NULL;
    if (id >= CERT_COUNT || nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return NULL;

    if (nvs_get_blob(h, KEYS[id], NULL, &len) == ESP_OK && len > 0) {
        pem = calloc(1, len + 1);
        if (pem && nvs_get_blob(h, KEYS[id], pem, &len) != ESP_OK) {
            free(pem);
            pem = NULL;
        }
    }
    nvs_close(h);
    return pem;
}