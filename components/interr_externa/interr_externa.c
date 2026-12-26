#include "interr_externa.h"

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_attr.h"
#include "esp_log.h"

#define HABILITAR_DIAGNOSIS_PULSADOR_SOLTADO false

static const char *TAG = "INTERR_EXT";

static const gpio_num_t pin_isr_boton = INTERR_EXTERNA_GPIO;
static QueueHandle_t cola_eventos = NULL;

static volatile uint32_t isr_total = 0;   // interrupciones brutas, para diagnóstico

#define ANTIREBOTE_MS  50

// Rutina de atención a la interrupción: solo avisa, no imprime nada
static void IRAM_ATTR isr_handler(void *arg)
{
    uint32_t pin = (uint32_t)arg;
    BaseType_t despertar = pdFALSE;

    isr_total++;
    xQueueOverwriteFromISR(cola_eventos, &pin, &despertar);  // cola de 1 elemento
    portYIELD_FROM_ISR(despertar);
}

// Tarea que recoge los eventos y los muestra
static void tarea_interr(void *arg)
{
    uint32_t aviso;
    unsigned long contador = 0, previo = 0;

    while (1)
    {
        xQueueReceive(cola_eventos, &aviso, portMAX_DELAY);

        vTaskDelay(pdMS_TO_TICKS(ANTIREBOTE_MS));
        if (gpio_get_level(pin_isr_boton) != 0) {
            continue;                       // rebote: ya no está pulsado
        }

        unsigned long total = isr_total;
        contador++;
        ESP_LOGI(TAG, "PULSADO n.%lu (interrupciones desde la anterior: %lu)",
                 contador, total - previo);
        previo = total;

        // Esperar a que se suelte (máx. 3 s) y quede estable ANTIREBOTE_MS en alto
        int estable_ms = 0, espera_ms = 0;
        while (estable_ms < ANTIREBOTE_MS && espera_ms < 3000) {
            vTaskDelay(pdMS_TO_TICKS(10));
            espera_ms += 10;
            estable_ms = gpio_get_level(pin_isr_boton) ? estable_ms + 10 : 0;
        }
#if HABILITAR_DIAGNOSIS_PULSADOR_SOLTADO
        if (estable_ms < ANTIREBOTE_MS) {
            ESP_LOGW(TAG, "El pin sigue en bajo tras 3 s (pulsador mantenido o pin a 0 V)");
        } else {
            ESP_LOGI(TAG, "SOLTADO tras %d ms", espera_ms);
        }
#endif

        xQueueReset(cola_eventos);
    }
}

esp_err_t interr_externa_init(void)
{
    cola_eventos = xQueueCreate(1, sizeof(uint32_t));

    if (cola_eventos == NULL) {
        ESP_LOGE(TAG, "No se pudo crear la cola");
        return ESP_ERR_NO_MEM;
    }

    // Configuración del pin 18: entrada con pull-up, flanco de bajada
    gpio_config_t pGPIOConfig = {
        .pin_bit_mask = (1ULL << pin_isr_boton),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_NEGEDGE,
    };
    esp_err_t err = gpio_config(&pGPIOConfig);
    if (err != ESP_OK) return err;

    // Servicio de ISR de GPIO (si otro módulo ya lo instaló, no pasa nada)
    err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;

    // Manejador: pin, rutina y argumento (le pasamos el número de pin)
    err = gpio_isr_handler_add(pin_isr_boton, isr_handler, (void *)pin_isr_boton);
    if (err != ESP_OK) return err;

    xTaskCreate(tarea_interr, "tarea_interr", 3072, NULL, 5, NULL);

    ESP_LOGI(TAG, "Interrupcion externa lista en GPIO%d", (int)pin_isr_boton);
    return ESP_OK;
}