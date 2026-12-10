#include "tasks.h"
#include "config.h"
#include "flight_state.h"
#include "flight_logic.h"
#include "watchdog.h"
#include "log.h"
#include "fmt.h"

void stateTask(void* arg) {
    (void)arg;
    // Static, not automatic: FlightLogic carries a 64-entry altitude history
    // and is close to a kilobyte. Putting it in .bss instead of on the task
    // stack keeps STACK_STATE_B honest -- and keeps the stack high water
    // mark meaningful as a measure of call depth rather than of one struct.
    static FlightLogic logic;
    fl_init(&logic, PHASE_ARMED);

    FlightPhase prev = PHASE_ARMED;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
#if FAULT_INJECT == FAULT_HANG_STATE || FAULT_INJECT == FAULT_DEADLOCK
        if (plat_micros64() > (uint64_t)FAULT_AFTER_MS * 1000ULL) {
#if FAULT_INJECT == FAULT_DEADLOCK
            LOGF("[FAULT] state task taking the mutex and keeping it");
            fs_debug_take_lock_forever();
#else
            LOGF("[FAULT] state task going quiet");
#endif
            // Sleep forever without checking in. Note this task does NOT
            // hog the CPU -- the watchdog still runs because it outranks
            // this one, which is the point of giving it the top priority.
            for (;;) vTaskDelay(pdMS_TO_TICKS(1000));
        }
#endif
        StateSnapshot s;
        if (fs_snapshot(&s)) {
            // All the arithmetic happens here, outside the lock.
            FlightPhase now = fl_update(&logic, s.t_us, s.altitude_m);
            if (now != prev) {
                fs_set_phase(now);
                char alt[16], rate[16], t[24];
                *fmt_fixed2(alt, logic.alt_m)     = 0;
                *fmt_fixed2(rate, logic.rate_mps) = 0;
                *fmt_u64(t, s.t_us / 1000)        = 0;
                LOGF("[STATE] %s -> %s  alt=%s m  rate=%s m/s  t=%s ms",
                     phase_name(prev), phase_name(now), alt, rate, t);
                if (now == PHASE_LANDED) {
                    char sp[16];
                    *fmt_fixed2(sp, logic.last_spread_m) = 0;
                    LOGF("[STATE] landed: window spread %s m", sp);
                }
                prev = now;
            }
            if (now == PHASE_APOGEE) {
                char mx[16], t[24];
                *fmt_fixed2(mx, logic.max_alt_m)        = 0;
                *fmt_u64(t, logic.t_apogee_us / 1000)   = 0;
                LOGF("[STATE] apogee %s m at t=%s ms", mx, t);
            }
        }
        wdog_heartbeat(WD_STATE);
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(STATE_PERIOD_MS));
    }
}
