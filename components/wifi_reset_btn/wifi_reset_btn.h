#pragma once

/* Push button antara GPIO2 dan GND (pull-up internal).
 * Hindari GPIO 4, 5, 8, 9, 15 (strapping) dan 12, 13 (USB). */
#define WIFI_RESET_BTN_GPIO      2
#define WIFI_RESET_BTN_HOLD_MS   3000

typedef void (*wifi_reset_btn_cb_t)(void);

/* on_reset dipanggil sekali setiap tombol ditahan selama HOLD_MS. */
void wifi_reset_btn_init(wifi_reset_btn_cb_t on_reset);