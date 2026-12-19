#ifndef GPIO_APP_H
#define GPIO_APP_H

#include <stdbool.h>
#include "esp_err.h"

typedef enum {
    LED_1 = 0,
    LED_2,
    LED_3
} led_id_t;

esp_err_t gpio_app_init(void);
esp_err_t gpio_app_set_led(led_id_t led, bool state);

#endif