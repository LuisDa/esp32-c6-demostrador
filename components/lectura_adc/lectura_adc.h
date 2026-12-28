#pragma once

#include "esp_err.h"

// Lee un potenciómetro en GPIO2 (ADC1, canal 2) y publica su valor por MQTT
esp_err_t lectura_adc_init(void);