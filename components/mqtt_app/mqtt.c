#include "mqtt.h"

#include "mqtt_client.h"
#include "esp_log.h"

#include "gpio_app.h"
#include <string.h>
#include <strings.h>

#include "app_config.h"

static const char *TAG = "MQTT";

static esp_mqtt_client_handle_t mqtt_client;

static void mqtt_event_handler(
    void *handler_args,
    esp_event_base_t base,
    int32_t event_id,
    void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;

    switch (event_id)
    {
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "MQTT conectado");

            //SUSCRIPCIÓN A LOS TOPICS MQTT
            esp_mqtt_client_subscribe(
                mqtt_client,
                "prueba/esp32",
                0
            );

            esp_mqtt_client_subscribe(
                event->client,
                "proyecto/led/+",
                0
            );

            mqtt_publicar_prueba();
            break;

        case MQTT_EVENT_DATA:
            ESP_LOGI(
                TAG,
                "MQTT recibido: topic=%.*s mensaje=%.*s",
                event->topic_len,
                event->topic,
                event->data_len,
                event->data
            );

            led_id_t led;

            //PROCESAMIENTO DE LOS TOPICS RECIBIDOS
            if (event->topic_len == 14 &&
                memcmp(event->topic, "proyecto/led/4", 14) == 0) 
            {
                led = LED_1;
            }
            else if (event->topic_len == 14 &&
                    memcmp(event->topic, "proyecto/led/5", 14) == 0) 
            {
                led = LED_2;
            }
            else if (event->topic_len == 14 &&
                    memcmp(event->topic, "proyecto/led/6", 14) == 0) 
            {
                led = LED_3;
            }
            else 
            {
                break;
            }

            ////////////////////////////////////////////////////////////
            bool encender;
            bool valido = true;

            if ((event->data_len == 1 && event->data[0] == '1') ||
                (event->data_len == 2 && strncasecmp(event->data, "ON", 2) == 0))
            {
                encender = true;
            }
            else if ((event->data_len == 1 && event->data[0] == '0') ||
                    (event->data_len == 3 && strncasecmp(event->data, "OFF", 3) == 0))
            {
                encender = false;
            }
            else
            {
                valido = false;
            }

            if (valido)
            {
                gpio_app_set_led(led, encender);
                ESP_LOGI(TAG, "LED %s: %.*s",
                        encender ? "encendido" : "apagado",
                        event->topic_len, event->topic);
            }
            else
            {
                ESP_LOGW(TAG, "Comando MQTT desconocido: %.*s",
                        event->data_len, event->data);
            }
            
            break;

        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGI(TAG, "MQTT desconectado");
            break;

        case MQTT_EVENT_ERROR:
            ESP_LOGE(TAG, "Error MQTT");
            break;

        default:
            break;
    }
}

void mqtt_publicar_prueba(void)
{
    esp_mqtt_client_publish(
        mqtt_client,
        "prueba/esp32",
        "Hola desde ESP32",
        0,
        0,
        0
    );
}

void mqtt_init(void)
{
    ESP_LOGI(TAG, "Inicializando MQTT");

    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = MQTT_BROKER_URI,
    };

    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);

    if (mqtt_client == NULL)
    {
        ESP_LOGE(TAG, "Error inicializando MQTT");
        return;
    }

    ESP_ERROR_CHECK(
        esp_mqtt_client_register_event(
            mqtt_client,
            ESP_EVENT_ANY_ID,
            mqtt_event_handler,
            NULL
        )
    );

    esp_err_t err =
        esp_mqtt_client_start(mqtt_client);

    if (err != ESP_OK)
    {
        ESP_LOGE(
            TAG,
            "Error arrancando MQTT: %s",
            esp_err_to_name(err)
        );

        return;
    }

    ESP_LOGI(TAG, "Cliente MQTT iniciado");
}