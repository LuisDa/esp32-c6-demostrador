#include "interr_timer.h"

#include <stdio.h>
#include "freertos/task.h"
#include "esp_log.h"
#include "mqtt.h"

static const char *TAG_TIMER = "TIMER";

#define TIMER_PERIODO_MS   1000
#define TIMER_ID           1

#define MQTT_TOPIC_CONTADOR_TIMER  "proyecto/timer/contador"

static TimerHandle_t timerHandle = NULL;
static TaskHandle_t  tareaHandle = NULL;
static volatile uint32_t contador_timer = 0;

// Duerme hasta que el callback del timer le avisa
static void tarea_timer(void *arg)
{
    bool avisado = false;

    while (1)
    {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        char payload[16];
        snprintf(payload, sizeof(payload), "%lu", (unsigned long)contador_timer);

        if (mqtt_publicar(MQTT_TOPIC_CONTADOR_TIMER, payload, 0, 0) == ESP_OK) {
            avisado = false;
        } else if (!avisado) {
            avisado = true;       // solo un aviso por cada corte de conexión
            ESP_LOGW(TAG_TIMER, "No se pudo publicar el contador (MQTT no conectado)");
        }
    }
}

// Se ejecuta en la tarea de servicio de timers: corta y sin bloquear
void interr_timer_callback(TimerHandle_t timer)
{
    contador_timer++;
    if (tareaHandle != NULL) {
        xTaskNotifyGive(tareaHandle);
    }
}

uint32_t timer_get_contador(void)
{
    return contador_timer;
}

esp_err_t set_timer(void)
{
    ESP_LOGI(TAG_TIMER, "Inicializamos configuración del TIMER");

    // Primero la tarea, para que exista cuando salte el timer
    if (xTaskCreate(tarea_timer, "tarea_timer", 4096, NULL, 3, &tareaHandle) != pdPASS) {
        ESP_LOGE(TAG_TIMER, "No se pudo crear la tarea del timer");
        return ESP_ERR_NO_MEM;
    }

    timerHandle = xTimerCreate("Timer",
                               pdMS_TO_TICKS(TIMER_PERIODO_MS),
                               pdTRUE,
                               (void *)(intptr_t)TIMER_ID,
                               interr_timer_callback);

    if (timerHandle == NULL) {
        ESP_LOGE(TAG_TIMER, "El TIMER no se ha creado");
        return ESP_ERR_NO_MEM;
    }

    if (xTimerStart(timerHandle, 0) != pdPASS) {
        ESP_LOGE(TAG_TIMER, "El TIMER no se ha podido activar");
        return ESP_FAIL;
    }

    return ESP_OK;
}