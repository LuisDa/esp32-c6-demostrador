#pragma once

#include "redes_privado.h"

// Redes disponibles
#define RED_FIBRA  1
#define RED_MOVIL  2

// >>>>>> ELIGE AQUÍ LA RED ACTIVA <<<<<<
#define RED_ACTIVA  RED_MOVIL

#if RED_ACTIVA == RED_FIBRA
    #define WIFI_SSID        FIBRA_SSID
    #define WIFI_PASSWORD    FIBRA_PASS
    #define MQTT_BROKER_IP   FIBRA_BROKER_IP
#elif RED_ACTIVA == RED_MOVIL
    #define WIFI_SSID        MOVIL_SSID
    #define WIFI_PASSWORD    MOVIL_PASS
    #define MQTT_BROKER_IP   MOVIL_BROKER_IP
#else
    #error "RED_ACTIVA no válida: revisa app_config.h"
#endif

#define MQTT_BROKER_URI  "mqtt://" MQTT_BROKER_IP ":1883"