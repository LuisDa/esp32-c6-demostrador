#pragma once

#include "esp_err.h"

// GPIO del pulsador (cámbialo según tu cableado)
#define INTERR_EXTERNA_GPIO   18

esp_err_t interr_externa_init(void);