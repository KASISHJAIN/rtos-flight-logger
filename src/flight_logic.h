#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------------
// Flight state machine, deliberately free of any FreeRTOS or Arduino
// dependency so it compiles and runs on a host machine under test.
// flight_state.* wraps this with the mutex; this file holds the decisions.
// ---------------------------------------------------------------------------

typedef enum {
    PHASE_CALIBRATING = 0,
    PHASE_ARMED       = 1,
    PHASE_BOOST       = 2,
    PHASE_COAST       = 3,
    PHASE_APOGEE      = 4,
    PHASE_DESCENT     = 5,
    PHASE_LANDED      = 6
} FlightPhase;

const char* phase_name(FlightPhase p);

// Altitude history, used for the landing test. Sized in samples; 64 covers
// 3.2 s at 20 Hz, and the window is selected by timestamp so changing
// SAMPLE_PERIOD_MS does not silently change the detector.
#define FL_HIST_LEN 64

typedef struct {
    // tunables, copied in at init so tests can vary them
    float    launch_alt_m;
    float    launch_rate_mps;
    float    burnout_rate_frac;
    uint8_t  apogee_consec;
    float    land_spread_m;
    float    land_alt_m;
    uint32_t land_window_ms;
    uint32_t land_hold_ms;

    // live state
    FlightPhase phase;
    float    alt_m;            // last altitude in
    float    rate_mps;         // low-passed vertical rate
    float    peak_rate_mps;
    float    max_alt_m;
    uint64_t t_launch_us;
    uint64_t t_apogee_us;
    uint64_t t_land_us;

    // internals
    uint64_t last_t_us;
    uint8_t  descend_count;
    uint8_t  launch_count;
    uint64_t land_candidate_us;
    uint64_t launch_candidate_us;
    bool     have_prev;

    // ring buffer of recent altitudes for the spread-based landing test
    float    hist_alt[FL_HIST_LEN];
    uint64_t hist_t_us[FL_HIST_LEN];
    uint8_t  hist_idx;
    uint8_t  hist_count;
    float    last_spread_m;     // exposed for logging/tests
} FlightLogic;

void        fl_init(FlightLogic* f, FlightPhase start_phase);
// Feed one sample. Returns the phase after this sample.
FlightPhase fl_update(FlightLogic* f, uint64_t t_us, float alt_m_agl);
