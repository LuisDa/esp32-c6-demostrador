#ifndef _BLUETOOTH_H_
#define _BLUETOOTH_H_

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

void bluetooth_init(QueueHandle_t queue); 

#endif