#pragma once
#include "platform.h"

// ---------------------------------------------------------------------------
// Software watchdog. Each monitored task checks in every cycle; a
// high-priority sweeper task notices when one stops checking in and reboots
// the board, recording WHICH task went quiet in RTC memory so the reason
// survives the reset and gets written to the log on the next boot.
//
// Per-task timeouts, not one global timeout: the logger is allowed to be slow
// (an SD card doing housekeeping is not a fault), the sensor task is not.
// ---------------------------------------------------------------------------

typedef enum {
    WD_SENSOR = 0,
    WD_LOGGER,
    WD_STATE,
    WD_STATS,
    WD_COUNT
} WdogClient;

void        wdog_init();
void        wdog_heartbeat(WdogClient who);
const char* wdog_name(WdogClient who);

// Non-zero on the boot that follows a watchdog reset: which task hung, and
// how long it had been silent. Cleared once read.
bool wdog_last_reset_reason(const char** who_out, uint32_t* silent_ms_out);

void wdogTask(void* arg);
