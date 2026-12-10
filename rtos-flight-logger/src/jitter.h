#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------------
// Online interval statistics. Welford's method, so mean and variance need no
// stored history and no second pass: this runs on the board during flight.
// The SD log is the source of truth; this is the live readout.
// ---------------------------------------------------------------------------

#define JIT_BUCKETS 8

typedef struct {
    uint32_t n;
    double   mean_us;
    double   m2;
    int32_t  min_us;
    int32_t  max_us;
    uint32_t hist[JIT_BUCKETS];   // |error| buckets: <1,<2,<5,<10,<20,<50,<100,>=100 ms
} JitterStats;

void   jit_reset(JitterStats* j);
void   jit_add(JitterStats* j, int32_t dt_us, int32_t nominal_us);
double jit_stddev_us(const JitterStats* j);
