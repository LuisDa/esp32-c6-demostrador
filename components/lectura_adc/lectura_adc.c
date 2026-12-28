#include "lectura_adc.h"

#include <stdio.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "mqtt.h"

static const char *TAG = "LECTURA_ADC";

#define ADC_CANAL        ADC_CHANNEL_2        // GPIO2 en el ESP32-C6
#define ADC_ATENUACION   ADC_ATTEN_DB_12      // rango útil hasta ~3,1 V
#define MUESTRAS         16                   // lecturas que se promedian
#define PERIODO_MS       100                  // cada cuánto se mide
#define UMBRAL_MV        20                   // cambio mínimo para publicar
#define REFRESCO_MS      5000                 // publicar aunque no cambie
#define MQTT_TOPIC_POT   "proyecto/pot/mv"

static adc_oneshot_unit_handle_t adc_handle  = NULL;
static adc_cali_handle_t         cali_handle = NULL;

static bool crear_calibracion(void)
{
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    adc_cali_curve_fitting_config_t cfg = {
        .unit_id  = ADC_UNIT_1,
        .chan     = ADC_CANAL,
        .atten    = ADC_ATENUACION,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    return adc_cali_create_scheme_curve_fitting(&cfg, &cali_handle) == ESP_OK;
#else
    return false;
#endif
}

static void tarea_adc(void *arg)
{
    int ultimo_mv = -10000;               // fuerza la primera publicación
    int ms_desde_publicacion = 0;

    while (1)
    {
        // Promedio de varias lecturas para reducir el ruido
        int suma = 0, validas = 0;
        for (int i = 0; i < MUESTRAS; i++) {
            int raw;
            if (adc_oneshot_read(adc_handle, ADC_CANAL, &raw) == ESP_OK) {
                suma += raw;
                validas++;
            }
        }
        if (validas == 0) {
            vTaskDelay(pdMS_TO_TICKS(PERIODO_MS));
            continue;
        }
        int raw_medio = suma / validas;

        // Conversión a milivoltios (calibrada si es posible)
        int mv;
        if (cali_handle == NULL ||
            adc_cali_raw_to_voltage(cali_handle, raw_medio, &mv) != ESP_OK) {
            mv = raw_medio * 3100 / 4095;     // aproximación sin calibrar
        }

        // Publicar si cambia lo suficiente, o cada REFRESCO_MS
        ms_desde_publicacion += PERIODO_MS;
        if (abs(mv - ultimo_mv) >= UMBRAL_MV || ms_desde_publicacion >= REFRESCO_MS)
        {
            char payload[16];
            snprintf(payload, sizeof(payload), "%d", mv);

            if (mqtt_publicar(MQTT_TOPIC_POT, payload, 0, 0) == ESP_OK) {
                ESP_LOGI(TAG, "raw=%d  %d mV publicado", raw_medio, mv);
                ultimo_mv = mv;
                ms_desde_publicacion = 0;
            }
            // si falla (MQTT sin conexión), se reintenta en la siguiente medida
        }

        vTaskDelay(pdMS_TO_TICKS(PERIODO_MS));
    }
}

esp_err_t lectura_adc_init(void)
{
    adc_oneshot_unit_init_cfg_t unit_cfg = { .unit_id = ADC_UNIT_1 };
    esp_err_t err = adc_oneshot_new_unit(&unit_cfg, &adc_handle);
    if (err != ESP_OK) return err;

    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten    = ADC_ATENUACION,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    err = adc_oneshot_config_channel(adc_handle, ADC_CANAL, &chan_cfg);
    if (err != ESP_OK) return err;

    if (!crear_calibracion()) {
        ESP_LOGW(TAG, "Sin calibracion: los mV seran aproximados");
    }

    xTaskCreate(tarea_adc, "tarea_adc", 4096, NULL, 4, NULL);
    ESP_LOGI(TAG, "Lectura ADC lista en GPIO2");
    return ESP_OK;
}