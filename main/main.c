#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "nvs_flash.h"

#include "esp_log.h"
#include "esp_err.h"

#include "driver/gpio.h"

#include "bluetooth.h"
#include "mqtt.h"
#include "wifi.h"
#include "gpio_app.h"
#include "interr_externa.h"
#include "lectura_adc.h"
#include "interr_timer.h"
#include "monitor_sistema.h"

static const char* TAG = "MAIN";

/* ============================================================
 * FREE RTOS
 * ============================================================ */

#define MESSAGE_SIZE 64

static QueueHandle_t message_queue;


/* ============================================================
 * TAREA FREERTOS
 * ============================================================ */

static void application_task(void *pvParameters)
{
    char message[MESSAGE_SIZE];

    while (1)
    {
        /*
         * Esperamos hasta recibir un mensaje.
         */

        if (xQueueReceive(
                message_queue,
                message,
                portMAX_DELAY) == pdTRUE)
        {
            ESP_LOGI(
                TAG,
                "Mensaje recibido: %s",
                message
            );
        }
    }
}


/* ============================================================
 * MAIN
 * ============================================================ */

void app_main(void)
{
    ESP_LOGI(
        TAG,
        "ESP32-C6 BLE + FreeRTOS"
    );


    /* --------------------------------------------------------
     * NVS
     * -------------------------------------------------------- */

    esp_err_t ret =
        nvs_flash_init();

    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(
            nvs_flash_erase()
        );

        ret =
            nvs_flash_init();
    }

    ESP_ERROR_CHECK(ret);


    /* --------------------------------------------------------
     * COLA FREERTOS
     * -------------------------------------------------------- */

    message_queue =
        xQueueCreate(
            5,
            MESSAGE_SIZE
        );

    if (message_queue == NULL)
    {
        ESP_LOGE(
            TAG,
            "Error creando cola"
        );

        return;
    }


    /* --------------------------------------------------------
     * TAREA DE APLICACIÓN
     * -------------------------------------------------------- */

    xTaskCreate(
        application_task,
        "application_task",
        4096,
        NULL,
        5,
        NULL
    );

    ESP_ERROR_CHECK(gpio_app_init());

    ESP_ERROR_CHECK(interr_externa_init());
    ESP_ERROR_CHECK(lectura_adc_init());
    ESP_ERROR_CHECK(set_timer());
    ESP_ERROR_CHECK(monitor_sistema_init());

    bluetooth_init(message_queue);
    wifi_init();  
    

}
