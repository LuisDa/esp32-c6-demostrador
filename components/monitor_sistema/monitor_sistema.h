#pragma once

#include "esp_err.h"

// Informa periódicamente (monitor serie y MQTT) del uso de recursos
esp_err_t monitor_sistema_init(void);