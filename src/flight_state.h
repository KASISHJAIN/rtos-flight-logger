#pragma once
#include "platform.h"
#include "config.h"
#include "flight_logic.h"

// ---------------------------------------------------------------------------
// The one piece of genuinely shared state: the sensor task writes the latest
// sample into it, the state task reads it and advances the state machine.
// Guarded by a MUTEX, not a binary semaphore, specifically for priority
// inheritance: if the low-priority state task holds the lock when the
// high-priority sensor task wants it, the holder is temporarily boosted so it
// finishes and releases instead of being preempted by mid-priority work.
// That is unbounded priority inversion, and it is why the type matters.
// ---------------------------------------------------------------------------

typedef struct {
    uint64_t    t_us;
    float       altitude_m;
    FlightPhase phase;
} StateSnapshot;

bool fs_init();

// Called by the sensor task. Never blocks indefinitely: the task that must
// hit its deadline does not get to wait on a lock forever. Returns false if
// the lock was not available in time (counted, not ignored).
bool fs_publish(uint64_t t_us, float altitude_m);

// Called by the state task: copy out, then do the arithmetic outside the lock.
bool fs_snapshot(StateSnapshot* out);

// Cheap read for stamping records. Phase is a single byte and only ever
// written under the lock, so this read does not need one.
FlightPhase fs_phase();
void        fs_set_phase(FlightPhase p);

uint32_t fs_lock_timeouts();

#if FAULT_INJECT == FAULT_DEADLOCK
// Experiment only: takes the mutex and never gives it back, so the sampler's
// 2 ms timeout and the watchdog can both be observed doing their jobs.
bool fs_debug_take_lock_forever();
#endif
