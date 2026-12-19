#include "gpio_app.h"
#include "driver/gpio.h"
#include "esp_log.h"

static const char *TAG = "GPIO_APP";

#define LED_1_GPIO GPIO_NUM_4
#define LED_2_GPIO GPIO_NUM_5
#define LED_3_GPIO GPIO_NUM_6

static const gpio_num_t led_gpios[] = {
    LED_1_GPIO,
    LED_2_GPIO,
    LED_3_GPIO
};

esp_err_t gpio_app_init(void)
{
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << LED_1_GPIO) |
                        (1ULL << LED_2_GPIO) |
                        (1ULL << LED_3_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    esp_err_t ret = gpio_config(&io_conf);

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error configurando GPIO");
        return ret;
    }

    // Todos los LED comienzan apagados.
    for (int i = 0; i < 3; i++) {
        gpio_set_level(led_gpios[i], 0);
    }

    ESP_LOGI(TAG, "GPIO inicializados: 4, 5 y 6");

    return ESP_OK;
}

esp_err_t gpio_app_set_led(led_id_t led, bool state)
{
    if (led < LED_1 || led > LED_3) {
        return ESP_ERR_INVALID_ARG;
    }

    return gpio_set_level(led_gpios[led], state ? 1 : 0);
}