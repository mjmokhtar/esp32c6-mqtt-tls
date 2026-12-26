#include <stdbool.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"

#include "wifi_reset_btn.h"

#define POLL_MS       50
#define TASK_STACK    3072
#define TASK_PRIORITY 6

static const char TAG[] = "wifi_reset_btn";
static wifi_reset_btn_cb_t s_on_reset;

/* Polling, tanpa ISR: tombol harus ditahan, jadi noise dan bounce tersaring. */
static void button_task(void *arg)
{
    int held_ms = 0;
    bool armed = false;          /* aktif setelah tombol pernah terlihat dilepas */

    for (;;) {
        if (gpio_get_level(WIFI_RESET_BTN_GPIO) != 0) {
            held_ms = 0;
            armed = true;
        } else if (armed) {
            held_ms += POLL_MS;
            if (held_ms >= WIFI_RESET_BTN_HOLD_MS) {
                armed = false;   /* sekali per tekan */
                ESP_LOGW(TAG, "Reset WiFi diminta");
                s_on_reset();
            }
        }
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}

void wifi_reset_btn_init(wifi_reset_btn_cb_t on_reset)
{
    s_on_reset = on_reset;

    const gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << WIFI_RESET_BTN_GPIO,
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&cfg));

    xTaskCreate(button_task, "wifi_reset_btn", TASK_STACK, NULL, TASK_PRIORITY, NULL);
    ESP_LOGI(TAG, "Tahan tombol GPIO%d %d ms untuk reset WiFi",
             WIFI_RESET_BTN_GPIO, WIFI_RESET_BTN_HOLD_MS);
}