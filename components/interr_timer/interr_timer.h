#ifndef INTERR_TIMER_H
#define INTERR_TIMER_H

#include <stdint.h>
#include "freertos/FreeRTOS.h"      // siempre antes de timers.h
#include "freertos/timers.h"
#include "esp_err.h"

// Crea y arranca el timer periódico
esp_err_t set_timer(void);

// Callback del timer (se ejecuta en la tarea de servicio de timers)
void interr_timer_callback(TimerHandle_t timer);

// Número de veces que ha saltado el timer desde el arranque
uint32_t timer_get_contador(void);

#endif