#include "jitter.h"
#include <math.h>

void jit_reset(JitterStats* j) {
    j->n = 0; j->mean_us = 0.0; j->m2 = 0.0;
    j->min_us = 0x7FFFFFFF; j->max_us = 0;
    for (int i = 0; i < JIT_BUCKETS; i++) j->hist[i] = 0;
}

void jit_add(JitterStats* j, int32_t dt_us, int32_t nominal_us) {
    if (dt_us <= 0) return;                       // first sample has no interval

    j->n++;
    double d = (double)dt_us - j->mean_us;
    j->mean_us += d / (double)j->n;
    j->m2 += d * ((double)dt_us - j->mean_us);

    if (dt_us < j->min_us) j->min_us = dt_us;
    if (dt_us > j->max_us) j->max_us = dt_us;

    int32_t err_ms = (dt_us > nominal_us ? dt_us - nominal_us : nominal_us - dt_us) / 1000;
    int b = err_ms <   1 ? 0 : err_ms <  2 ? 1 : err_ms <  5 ? 2 : err_ms < 10 ? 3
          : err_ms <  20 ? 4 : err_ms < 50 ? 5 : err_ms < 100 ? 6 : 7;
    j->hist[b]++;
}

double jit_stddev_us(const JitterStats* j) {
    if (j->n < 2) return 0.0;
    return sqrt(j->m2 / (double)(j->n - 1));
}
