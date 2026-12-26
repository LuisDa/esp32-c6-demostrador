#ifndef MQTT_H
#define MQTT_H

#include "esp_err.h"

void mqtt_init(void);

void mqtt_publicar_prueba(void);

// Publica un mensaje de texto sin bloquear. Devuelve ESP_OK si queda encolado.
esp_err_t mqtt_publicar(const char *topic, const char *mensaje, int qos, int retain);

#endif