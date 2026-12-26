#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

#define CERT_MAX_SIZE 4000

typedef enum {
    CERT_CA = 0,      /* root.pem            */
    CERT_CLIENT,      /* certificate.pem.crt */
    CERT_KEY,         /* private.pem.key     */
    CERT_COUNT
} cert_id_t;

/* pem harus diakhiri '\0'. ESP_ERR_INVALID_ARG jika isinya tidak bisa di-parse. */
esp_err_t cert_store_save(cert_id_t id, const char *pem);
esp_err_t cert_store_erase(cert_id_t id);
bool      cert_store_has(cert_id_t id);

/* Hasil malloc (diakhiri '\0'), dibebaskan pemanggil. NULL jika belum ada. */
char     *cert_store_load(cert_id_t id);