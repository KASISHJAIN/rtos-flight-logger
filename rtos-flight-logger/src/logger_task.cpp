#include "tasks.h"
#include "config.h"
#include "sink.h"
#include "timebase.h"
#include "watchdog.h"

void loggerTask(void* arg) {
    (void)arg;
    uint32_t written = 0;
    char line[96];

    for (;;) {
        SampleRecord r;
        // Block with a timeout rather than polling: the task burns no CPU
        // while the queue is empty, and still wakes often enough to check in
        // with the watchdog.
        if (xQueueReceive(g_sampleQueue, &r, pdMS_TO_TICKS(100)) == pdTRUE) {
            char* end = format_record(line, &r);
            sink_write(line, (uint32_t)(end - line));

            if (++written % FLUSH_EVERY_N == 0) sink_flush();

#if INJECT_SD_STALL
            // Deterministic stand-in for SD housekeeping: a busy-wait, NOT
            // vTaskDelay. A real stall is the driver waiting on a busy card,
            // so it has to hold the CPU rather than politely yielding it.
            // This is precisely what the sensor task preempts.
            if (written % STALL_EVERY_N_WRITES == 0) tb_busy_wait_us(STALL_US);
#endif
#if FAULT_INJECT == FAULT_SLOW_LOGGER
            // Not a stall but a permanent deficit: records arrive every
            // 50 ms and leave every 500 ms. The queue is supposed to absorb
            // a stall, not a deficit, so this is what running out of slack
            // looks like.
            tb_busy_wait_us(FAULT_SLOW_LOGGER_US);
#endif
        }
        wdog_heartbeat(WD_LOGGER);
    }
}
