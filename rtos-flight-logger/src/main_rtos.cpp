// ---------------------------------------------------------------------------
// RTOS flight logger -- FreeRTOS rebuild of a single-loop avionics logger.
//
// Five tasks, one queue, one mutex, one watchdog. The job of the architecture
// is that the sampling interval holds while the log sink stalls.
// ---------------------------------------------------------------------------
#include "config.h"
#if !BUILD_BASELINE

#include "platform.h"
#include "tasks.h"
#include "sensor.h"
#include "sink.h"
#include "flight_state.h"
#include "flight_logic.h"
#include "watchdog.h"
#include "timebase.h"
#include "log.h"
#include "fmt.h"

QueueHandle_t     g_sampleQueue    = nullptr;
volatile uint32_t g_queueDrops     = 0;
volatile uint32_t g_queueHighWater = 0;
float             g_ground_pa      = 101325.0f;
JitterStats       g_jitter;

TaskHandle_t h_sensor = nullptr, h_logger = nullptr, h_state = nullptr,
             h_stats  = nullptr, h_wdog   = nullptr;

static void fatal(const char* msg) {
    for (;;) { LOGF("[FATAL] %s", msg); delay(2000); }
}

// Average the pad pressure before the tasks start. Done here,
// single-threaded, because there is nothing to schedule yet and the
// reference has to exist before the first altitude is computed.
static void calibrate_pad() {
    const int N = 40;
    double sum = 0.0;
    for (int i = 0; i < N; i++) {
        float p, t;
        sensor_read(&p, &t);
        sum += p;
        delay(5);
    }
    g_ground_pa = (float)(sum / N);
    char buf[16];
    *fmt_fixed2(buf, g_ground_pa) = 0;
    LOGF("[INIT] pad pressure %s Pa", buf);
}

void setup() {
    log_init(SERIAL_BAUD);
    tb_init();
    LOGF("=== RTOS flight logger (%s build) ===", BUILD_TAG);

    // If the previous boot ended in a watchdog reset, say so loudly: this is
    // the line that answers "what did your watchdog actually catch".
    const char* culprit; uint32_t silent_ms;
    if (wdog_last_reset_reason(&culprit, &silent_ms)) {
        LOGF("[WDOG] recovered: '%s' task was silent %lu ms before reset",
             culprit, (unsigned long)silent_ms);
    }

    if (!sensor_begin()) fatal("sensor init failed");
    LOGF("[INIT] sensor: %s", sensor_name());
    if (!sink_begin())   fatal("log sink init failed");
    LOGF("[INIT] sink: %s", sink_name());

    calibrate_pad();
    jit_reset(&g_jitter);

    g_sampleQueue = xQueueCreate(SAMPLE_QUEUE_LEN, sizeof(SampleRecord));
    if (!g_sampleQueue) fatal("queue allocation failed");
    if (!fs_init())     fatal("mutex allocation failed");
    fs_set_phase(PHASE_ARMED);
    wdog_init();

    // Created highest-priority-first so the sweeper is live before anything
    // it watches.
    if (TASK_CREATE(wdogTask,   "wdog",   STACK_WDOG_B,   PRIO_WDOG,   &h_wdog)   != pdPASS) fatal("wdog task");
    if (TASK_CREATE(sensorTask, "sensor", STACK_SENSOR_B, PRIO_SENSOR, &h_sensor) != pdPASS) fatal("sensor task");
    if (TASK_CREATE(stateTask,  "state",  STACK_STATE_B,  PRIO_STATE,  &h_state)  != pdPASS) fatal("state task");
    if (TASK_CREATE(loggerTask, "logger", STACK_LOGGER_B, PRIO_LOGGER, &h_logger) != pdPASS) fatal("logger task");
    if (TASK_CREATE(statsTask,  "stats",  STACK_STATS_B,  PRIO_STATS,  &h_stats)  != pdPASS) fatal("stats task");

    LOGF("[INIT] tasks created");

#if !defined(ESP32)
    // On ESP32 the scheduler is already running under the Arduino core. On
    // STM32 nothing runs until this is called, and it never returns.
    vTaskStartScheduler();
    fatal("scheduler returned: out of FreeRTOS heap");
#endif
}

void loop() {
    // Nothing lives here any more -- that is the entire point of the rebuild.
    // On ESP32 this is itself a FreeRTOS task; park it so it stops competing
    // for the core. On STM32 it is never reached.
    vTaskDelay(pdMS_TO_TICKS(1000));
}

#endif  // !BUILD_BASELINE
