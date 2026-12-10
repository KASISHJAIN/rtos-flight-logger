#pragma once
#include "platform.h"
#include "sample_record.h"
#include "jitter.h"
#include "record.h"

// Shared objects, created in setup() before any task starts running.
extern QueueHandle_t     g_sampleQueue;
extern volatile uint32_t g_queueDrops;      // failed sends = logger permanently behind
extern volatile uint32_t g_queueHighWater;  // deepest the queue ever got
extern float             g_ground_pa;       // pad pressure, from boot calibration
extern JitterStats       g_jitter;

extern TaskHandle_t h_sensor, h_logger, h_state, h_stats, h_wdog;

void sensorTask(void* arg);
void loggerTask(void* arg);
void stateTask(void* arg);
void statsTask(void* arg);
