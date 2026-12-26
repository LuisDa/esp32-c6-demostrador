#include "interr_externa.h"

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_attr.h"
#include "esp_log.h"

#include <stdio.h>
#include "mqtt.h"

#define HABILITAR_DIAGNOSIS_PULSADOR_SOLTADO false

#define MQTT_TOPIC_PULSACIONES  "proyecto/boton/pulsaciones"

static const char *TAG = "INTERR_EXT";

static const gpio_num_t pin_isr_boton = INTERR_EXTERNA_GPIO;
static QueueHandle_t cola_eventos = NULL;

static volatile uint32_t isr_total = 0;   // interrupciones brutas, para diagnóstico

//#define ANTIREBOTE_MS  50

#define ANTIREBOTE_MS   30    // un nivel debe permanecer estable este tiempo para validarse
#define MUESTREO_MS     10    // periodo de muestreo del pin (1 tick con CONFIG_FREERTOS_HZ=100)
#define REPOSO_MS       100   // con el botón suelto y sin cambios este tiempo, la tarea vuelve a dormir

#define MUESTRAS_ESTABLE  (ANTIREBOTE_MS / MUESTREO_MS)
#define MUESTRAS_REPOSO   (REPOSO_MS / MUESTREO_MS)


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
        // Dormir hasta que la ISR avise de actividad en el pin
        xQueueReceive(cola_eventos, &aviso, portMAX_DELAY);
        xQueueReset(cola_eventos);

        int validado  = 1;    // nivel ya filtrado: 1 = suelto, 0 = pulsado
        int distintas = 0;    // muestras seguidas distintas del nivel validado
        int reposo    = 0;    // muestras seguidas con el botón suelto y sin cambios
#if HABILITAR_DIAGNOSIS_PULSADOR_SOLTADO
        int pulsado_ms = 0;
#endif

        while (reposo < MUESTRAS_REPOSO)
        {
            vTaskDelay(pdMS_TO_TICKS(MUESTREO_MS));
            int lectura = gpio_get_level(pin_isr_boton);

            if (lectura == validado) {
                distintas = 0;
            } else if (++distintas >= MUESTRAS_ESTABLE) {
                validado  = lectura;                    // cambio confirmado
                distintas = 0;

                if (validado == 0) {
                    unsigned long total = isr_total;
                    contador++;
                    ESP_LOGI(TAG, "PULSADO n.%lu (interrupciones desde la anterior: %lu)",
                             contador, total - previo);
                    previo = total;

                    char payload[16];

                    snprintf(payload, sizeof(payload), "%lu", contador);
                    
                    if (mqtt_publicar(MQTT_TOPIC_PULSACIONES, payload, 0, 0) != ESP_OK) {
                        ESP_LOGW(TAG, "No se pudo publicar el contador (MQTT no conectado)");
                    }

#if HABILITAR_DIAGNOSIS_PULSADOR_SOLTADO
                    pulsado_ms = 0;
#endif
                }
#if HABILITAR_DIAGNOSIS_PULSADOR_SOLTADO
                else {
                    ESP_LOGI(TAG, "SOLTADO tras %d ms", pulsado_ms);
                }
#endif
            }

            if (validado == 0) {
                reposo = 0;
#if HABILITAR_DIAGNOSIS_PULSADOR_SOLTADO
                pulsado_ms += MUESTREO_MS;
                if (pulsado_ms == 3000) {      // se avisa una sola vez
                    ESP_LOGW(TAG, "Pulsador mantenido mas de 3 s (o pin a 0 V)");
                }
#endif
            } else {
                reposo = (distintas == 0) ? reposo + 1 : 0;
            }
        }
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