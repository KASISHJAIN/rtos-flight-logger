#include "config.h"
#if SENSOR_SIM

#include "sensor.h"
#include "sim_profile.h"
#include "timebase.h"
#include <math.h>

// Simulated BMP280. Flies the shared synthetic profile against the real
// timebase and converts altitude back into a pressure, so everything
// downstream -- the altitude maths, the state machine, the CSV -- sees
// exactly what it would see with a sensor attached.
//
// It also costs real time: SIM_CONVERSION_US of busy-wait stands in for the
// sensor's conversion delay. Without it the sampling path would be
// unrealistically cheap and the A/B comparison would flatter both builds.

static SimProfile s_prof;
static uint64_t   s_t0_us = 0;
static uint32_t   s_rng   = 0x12345678u;

static float noise_m(float sigma) {
    // Cheap triangular noise from an LCG: no floats-heavy RNG, no libm calls,
    // deterministic across runs so two builds see the same disturbance.
    s_rng = s_rng * 1664525u + 1013904223u;
    float a = (float)((s_rng >> 16) & 0xFFFF) / 65535.0f;
    s_rng = s_rng * 1664525u + 1013904223u;
    float b = (float)((s_rng >> 16) & 0xFFFF) / 65535.0f;
    return (a + b - 1.0f) * 2.0f * sigma;
}

bool sensor_begin() {
    sp_default(&s_prof);
    s_t0_us = tb_micros64();
    return true;
}

void sensor_read(float* pressure_pa, float* temp_c) {
    tb_busy_wait_us(SIM_CONVERSION_US);

    double t_s = (double)(tb_micros64() - s_t0_us) * 1e-6;
    float  alt = (float)sp_alt_m(&s_prof, t_s) + noise_m(SIM_NOISE_M);

    // Inverse of the altitude formula used in sensor_task.cpp.
    *pressure_pa = SIM_SEA_LEVEL_PA * powf(1.0f - alt / 44330.0f, 5.255f);
    *temp_c      = 21.0f + noise_m(0.05f);
}

const char* sensor_name() { return "SIMULATED"; }

#endif
