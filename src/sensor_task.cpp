#include "tasks.h"
#include "config.h"
#include "sensor.h"
#include "flight_state.h"
#include "watchdog.h"
#include "record.h"
#include "log.h"
#include <math.h>

void sensorTask(void* arg) {
    (void)arg;
    uint32_t seq = 0;
    uint64_t prev_us = 0;

    // The anchor for vTaskDelayUntil. Taken once, before the loop: from here
    // on every wake is measured against this fixed origin, so the work done
    // inside the loop cannot push the schedule later.
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        uint64_t now = plat_micros64();
#if FAULT_INJECT == FAULT_HANG_SENSOR
        if (now > (uint64_t)FAULT_AFTER_MS * 1000ULL) {
            LOGF("[FAULT] sensor task going quiet");
            for (;;) vTaskDelay(pdMS_TO_TICKS(1000));
        }
#endif

        SampleRecord r;
        r.seq    = seq++;
        r.t_us   = now;
        r.dt_us  = prev_us ? (int32_t)(now - prev_us) : 0;
        prev_us  = now;

        sensor_read(&r.pressure_pa, &r.temp_c);
        r.altitude_m = pressure_to_altitude_m(r.pressure_pa, g_ground_pa);
        r.phase      = (uint8_t)fs_phase();

        fs_publish(r.t_us, r.altitude_m);

        // Non-blocking send. A full queue must never stall the sampler --
        // that would be the original bug wearing a different hat. Drop,
        // count, and keep the cadence.
        if (xQueueSend(g_sampleQueue, &r, 0) != pdTRUE) {
            g_queueDrops = g_queueDrops + 1;     // ++ on volatile is deprecated in C++20
        } else {
            uint32_t waiting = (uint32_t)uxQueueMessagesWaiting(g_sampleQueue);
            if (waiting > g_queueHighWater) g_queueHighWater = waiting;
        }

        jit_add(&g_jitter, r.dt_us, SAMPLE_PERIOD_MS * 1000);
        wdog_heartbeat(WD_SENSOR);

        // Absolute, not relative: "wake me at the next 50 ms boundary", so
        // the time spent above is absorbed instead of accumulated. This one
        // line is the difference between 50 ms nominal and 50 ms actual.
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
    }
}
