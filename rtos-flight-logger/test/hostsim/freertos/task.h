#pragma once
#include "FreeRTOS.h"
typedef void* TaskHandle_t;
typedef void (*TaskFunction_t)(void*);
BaseType_t xTaskCreatePinnedToCore(TaskFunction_t, const char*, uint32_t, void*,
                                   UBaseType_t, TaskHandle_t*, int);
BaseType_t xTaskCreate(TaskFunction_t, const char*, uint32_t, void*,
                       UBaseType_t, TaskHandle_t*);
TickType_t xTaskGetTickCount();
void       vTaskDelay(TickType_t);
void       vTaskDelayUntil(TickType_t*, TickType_t);
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t);
#define RTC_DATA_ATTR
