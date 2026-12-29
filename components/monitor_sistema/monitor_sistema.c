#include "monitor_sistema.h"

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "esp_flash.h"
#include "esp_partition.h"
#include "esp_ota_ops.h"
#include "esp_image_format.h"
#include "esp_wifi.h"
#include "nvs.h"
#include "mqtt.h"

static const char *TAG = "MONITOR";

#define PERIODO_MS       10000
#define MAX_TAREAS       40
#define TOPIC_ESTADO     "proyecto/sistema/estado"
#define MOSTRAR_TAREAS   1        // 1 = tabla de tareas por el monitor serie

typedef configRUN_TIME_COUNTER_TYPE contador_t;

static TaskStatus_t estado[MAX_TAREAS];
static struct { TaskHandle_t h; contador_t t; } previas[MAX_TAREAS];
static int        n_previas    = 0;
static contador_t total_previo = 0;

static uint32_t flash_chip_bytes = 0;   // tamaño de flash que usa el sistema
static uint32_t app_part_bytes   = 0;   // tamaño de la partición de la app
static uint32_t app_img_bytes    = 0;   // tamaño real de la imagen

// Carga de CPU en décimas de % (0-1000) desde la medida anterior; -1 si falla
static int medir_cpu(int imprimir)
{
    contador_t total_ahora = 0;
    UBaseType_t n = uxTaskGetSystemState(estado, MAX_TAREAS, &total_ahora);
    if (n == 0) {
        ESP_LOGW(TAG, "Hay mas tareas que MAX_TAREAS");
        return -1;
    }

    contador_t d_total = total_ahora - total_previo;
    uint32_t idle_dec = 0;

    if (imprimir) {
        ESP_LOGI(TAG, "%-16s %6s %12s %5s", "tarea", "CPU", "pila libre", "prio");
    }

    for (UBaseType_t i = 0; i < n; i++) {
        contador_t previo = 0;
        for (int j = 0; j < n_previas; j++) {
            if (previas[j].h == estado[i].xHandle) { previo = previas[j].t; break; }
        }
        contador_t d = estado[i].ulRunTimeCounter - previo;
        uint32_t dec = d_total ? (uint32_t)(((uint64_t)d * 1000) / d_total) : 0;

        if (strncmp(estado[i].pcTaskName, "IDLE", 4) == 0) idle_dec += dec;

        if (imprimir) {
            ESP_LOGI(TAG, "%-16s %3u.%u%% %10u B %5u", estado[i].pcTaskName,
                     (unsigned)(dec / 10), (unsigned)(dec % 10),
                     (unsigned)estado[i].usStackHighWaterMark,
                     (unsigned)estado[i].uxCurrentPriority);
        }
    }

    n_previas = 0;
    for (UBaseType_t i = 0; i < n; i++) {
        previas[n_previas].h = estado[i].xHandle;
        previas[n_previas].t = estado[i].ulRunTimeCounter;
        n_previas++;
    }
    total_previo = total_ahora;

    return (idle_dec > 1000) ? 0 : (int)(1000 - idle_dec);
}

// Datos de flash que no cambian: se leen una sola vez
static void leer_info_flash(void)
{
    esp_flash_get_size(NULL, &flash_chip_bytes);

    const esp_partition_t *app = esp_ota_get_running_partition();
    if (app != NULL) {
        app_part_bytes = app->size;
        esp_partition_pos_t pos = { .offset = app->address, .size = app->size };
        esp_image_metadata_t meta;
        if (esp_image_get_metadata(&pos, &meta) == ESP_OK) {
            app_img_bytes = meta.image_len;
        }
    }
}

static void informar(void)
{
    int cpu = medir_cpu(MOSTRAR_TAREAS);
    if (cpu < 0) cpu = 0;

    size_t heap_libre = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    size_t heap_min   = esp_get_minimum_free_heap_size();
    size_t heap_bloq  = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
    size_t heap_total = heap_caps_get_total_size(MALLOC_CAP_INTERNAL);

    nvs_stats_t nvs = {0};
    nvs_get_stats(NULL, &nvs);

    int rssi = 0;
    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) rssi = ap.rssi;

    uint32_t uptime = (uint32_t)(esp_timer_get_time() / 1000000);
    unsigned tareas = (unsigned)uxTaskGetNumberOfTasks();

    ESP_LOGI(TAG, "CPU %d.%d%% | heap libre %u B (minimo %u, bloque max %u) de %u | tareas %u",
             cpu / 10, cpu % 10, (unsigned)heap_libre, (unsigned)heap_min,
             (unsigned)heap_bloq, (unsigned)heap_total, tareas);
    ESP_LOGI(TAG, "Flash chip %u B | app %u de %u B | NVS %u usadas de %u | uptime %u s",
             (unsigned)flash_chip_bytes, (unsigned)app_img_bytes, (unsigned)app_part_bytes,
             (unsigned)nvs.used_entries, (unsigned)nvs.total_entries, (unsigned)uptime);

    char json[512];
    snprintf(json, sizeof(json),
             "{\"uptime_s\":%u,\"cpu_pct\":%d.%d,"
             "\"heap_libre\":%u,\"heap_min\":%u,\"heap_bloque_max\":%u,\"heap_total\":%u,"
             "\"tareas\":%u,"
             "\"flash_chip\":%u,\"app_part\":%u,\"app_img\":%u,"
             "\"nvs_usadas\":%u,\"nvs_total\":%u,\"rssi\":%d}",
             (unsigned)uptime, cpu / 10, cpu % 10,
             (unsigned)heap_libre, (unsigned)heap_min, (unsigned)heap_bloq, (unsigned)heap_total,
             tareas,
             (unsigned)flash_chip_bytes, (unsigned)app_part_bytes, (unsigned)app_img_bytes,
             (unsigned)nvs.used_entries, (unsigned)nvs.total_entries, rssi);

    mqtt_publicar(TOPIC_ESTADO, json, 0, 0);   // si no hay conexión, se ignora
}

static void tarea_monitor(void *arg)
{
    leer_info_flash();
    ESP_LOGI(TAG, "Motivo del ultimo reinicio: %d (1=encendido, 4=panico, 6=watchdog, 9=brownout)",
             (int)esp_reset_reason());
    medir_cpu(0);                              // medida de referencia

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(PERIODO_MS));
        informar();
    }
}

esp_err_t monitor_sistema_init(void)
{
    if (xTaskCreate(tarea_monitor, "monitor", 6144, NULL, 1, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}