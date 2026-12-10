#pragma once
#include <stdint.h>

// One sample, as it travels from the sensor task to the logger task.
// POD and small: the queue copies these by value.
//
// Field order is deliberate. The 8-byte timestamp goes first so the struct
// needs no interior padding: declared seq-first it comes out 40 bytes, and at
// 64 queue slots that is 512 bytes of nothing on a part with 20 KB of RAM.
typedef struct {
    uint64_t t_us;         // wake timestamp (microseconds since boot)
    uint32_t seq;          // monotonic sample counter
    int32_t  dt_us;        // measured interval since the previous wake  <-- the deliverable
    float    pressure_pa;
    float    temp_c;
    float    altitude_m;   // AGL, relative to pad calibration
    uint8_t  phase;        // FlightPhase at the moment of sampling
} SampleRecord;
