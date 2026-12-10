#include "watchdog.h"
#include "config.h"
#include "log.h"

static volatile uint64_t s_last_beat_us[WD_COUNT];
static const uint32_t    s_timeout_ms[WD_COUNT] = {
    WDOG_TMO_SENSOR_MS, WDOG_TMO_LOGGER_MS, WDOG_TMO_STATE_MS, WDOG_TMO_STATS_MS
};
static const char* const s_names[WD_COUNT] = { "sensor", "logger", "state", "stats" };

// Survives a software reset on ESP32 (plain globals elsewhere).
static PLAT_PERSIST uint32_t s_reset_magic;
static PLAT_PERSIST uint8_t  s_reset_culprit;
static PLAT_PERSIST uint32_t s_reset_silent_ms;
static const uint32_t WD_MAGIC = 0x57443031;   // "WD01"

const char* wdog_name(WdogClient who) {
    return (who < WD_COUNT) ? s_names[who] : "?";
}

void wdog_init() {
    uint64_t now = plat_micros64();
    for (int i = 0; i < WD_COUNT; i++) s_last_beat_us[i] = now;
}

void wdog_heartbeat(WdogClient who) {
    s_last_beat_us[who] = plat_micros64();
}

bool wdog_last_reset_reason(const char** who_out, uint32_t* silent_ms_out) {
    if (s_reset_magic != WD_MAGIC) return false;
    s_reset_magic = 0;                             // one-shot
    if (who_out)       *who_out = wdog_name((WdogClient)s_reset_culprit);
    if (silent_ms_out) *silent_ms_out = s_reset_silent_ms;
    return true;
}

void wdogTask(void* arg) {
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();
    for (;;) {
        uint64_t now = plat_micros64();
        for (int i = 0; i < WD_COUNT; i++) {
            uint32_t silent_ms = (uint32_t)((now - s_last_beat_us[i]) / 1000ULL);
            if (silent_ms > s_timeout_ms[i]) {
                // Record the culprit before resetting: "the watchdog fired"
                // is not a useful postmortem, "the logger stopped checking in
                // for 3.1 s" is.
                s_reset_magic     = WD_MAGIC;
                s_reset_culprit   = (uint8_t)i;
                s_reset_silent_ms = silent_ms;
                LOGF("[WDOG] %s silent %lu ms (limit %lu) -- rebooting",
                     s_names[i], (unsigned long)silent_ms,
                     (unsigned long)s_timeout_ms[i]);
                log_flush();
                plat_reboot();
            }
        }
        // Note: the sweeper cannot watch itself. If this task dies the board
        // runs unguarded, which is why it is the highest-priority task and
        // does nothing but compare timestamps -- the less code here, the less
        // there is to hang.
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(WDOG_PERIOD_MS));
    }
}
