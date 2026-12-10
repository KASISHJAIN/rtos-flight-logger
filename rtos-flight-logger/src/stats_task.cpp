#include "tasks.h"
#include "config.h"
#include "flight_state.h"
#include "watchdog.h"
#include "log.h"

// Lowest priority on purpose: diagnostics are the first thing you give up
// when the CPU is tight. If this task is starved, nothing about the flight is
// lost. All output is integer-formatted -- see the note in log.h.
void statsTask(void* arg) {
    (void)arg;
    TaskHandle_t watched[]       = { h_sensor, h_logger, h_state, h_wdog };
    const char*  watched_names[] = { "sensor", "logger", "state", "wdog" };
    const uint32_t configured[]  = { STACK_SENSOR_B, STACK_LOGGER_B,
                                     STACK_STATE_B,  STACK_WDOG_B };

    TickType_t last_wake = xTaskGetTickCount();
    for (;;) {
        LOGF("---- diagnostics ----");
        LOGF("interval us: n=%lu mean=%ld sd=%ld min=%ld max=%ld",
             (unsigned long)g_jitter.n,
             (long)g_jitter.mean_us,
             (long)jit_stddev_us(&g_jitter),
             (long)g_jitter.min_us, (long)g_jitter.max_us);
        LOGF("|err| ms <1=%lu <2=%lu <5=%lu <10=%lu <20=%lu <50=%lu <100=%lu >=100=%lu",
             (unsigned long)g_jitter.hist[0], (unsigned long)g_jitter.hist[1],
             (unsigned long)g_jitter.hist[2], (unsigned long)g_jitter.hist[3],
             (unsigned long)g_jitter.hist[4], (unsigned long)g_jitter.hist[5],
             (unsigned long)g_jitter.hist[6], (unsigned long)g_jitter.hist[7]);
        LOGF("queue depth=%lu high=%lu drops=%lu lock_timeouts=%lu",
             (unsigned long)uxQueueMessagesWaiting(g_sampleQueue),
             (unsigned long)g_queueHighWater,
             (unsigned long)g_queueDrops,
             (unsigned long)fs_lock_timeouts());

#if INCLUDE_uxTaskGetStackHighWaterMark
        // uxTaskGetStackHighWaterMark reports the SMALLEST amount of free
        // stack that task has ever had. Near zero means it is about to
        // overflow silently and corrupt memory; a large number means the
        // stack is oversized and RAM is being wasted. This is how you size
        // stacks with evidence instead of guessing.
        for (size_t i = 0; i < sizeof(watched) / sizeof(watched[0]); i++) {
            if (!watched[i]) continue;
            UBaseType_t free_units = uxTaskGetStackHighWaterMark(watched[i]);
#if defined(ESP32)
            uint32_t free_bytes = (uint32_t)free_units;            // reports bytes
#else
            uint32_t free_bytes = (uint32_t)free_units * sizeof(StackType_t);
#endif
            LOGF("stack %-7s free_min=%lu B of %lu B (%lu%% used)",
                 watched_names[i], (unsigned long)free_bytes,
                 (unsigned long)configured[i],
                 (unsigned long)(100UL * (configured[i] - free_bytes) / configured[i]));
        }
#else
        LOGF("stack high water marks unavailable: set "
             "INCLUDE_uxTaskGetStackHighWaterMark to 1 in FreeRTOSConfig.h");
        (void)watched; (void)watched_names; (void)configured;
#endif
        wdog_heartbeat(WD_STATS);
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(STATS_PERIOD_MS));
    }
}
