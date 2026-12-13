#include "flight_state.h"

static SemaphoreHandle_t   s_mutex = nullptr;
static StateSnapshot       s_shared = {0, 0.0f, PHASE_CALIBRATING};
static volatile FlightPhase s_phase = PHASE_CALIBRATING;
static volatile uint32_t   s_lock_timeouts = 0;

// Deliberately short: holding a lock for longer than a few microseconds in
// the sampling path is how you turn a timing bug into a mystery.
static const TickType_t LOCK_WAIT = pdMS_TO_TICKS(2);

bool fs_init() {
    s_mutex = xSemaphoreCreateMutex();
    return s_mutex != nullptr;
}

bool fs_publish(uint64_t t_us, float altitude_m) {
    if (xSemaphoreTake(s_mutex, LOCK_WAIT) != pdTRUE) {
        s_lock_timeouts = s_lock_timeouts + 1;   // ++ on volatile is deprecated in C++20
        return false;
    }
    s_shared.t_us       = t_us;
    s_shared.altitude_m = altitude_m;
    s_shared.phase      = s_phase;
    xSemaphoreGive(s_mutex);
    return true;
}

bool fs_snapshot(StateSnapshot* out) {
    if (xSemaphoreTake(s_mutex, pdMS_TO_TICKS(20)) != pdTRUE) return false;
    *out = s_shared;
    xSemaphoreGive(s_mutex);
    return true;
}

#if FAULT_INJECT == FAULT_DEADLOCK
bool fs_debug_take_lock_forever() {
    return xSemaphoreTake(s_mutex, pdMS_TO_TICKS(100)) == pdTRUE;
}
#endif

FlightPhase fs_phase()                { return s_phase; }
void        fs_set_phase(FlightPhase p) { s_phase = p; }
uint32_t    fs_lock_timeouts()        { return s_lock_timeouts; }
