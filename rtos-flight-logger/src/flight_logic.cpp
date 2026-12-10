#include "flight_logic.h"
#include "config.h"
#include <math.h>

// Vertical rate from a noisy barometer needs smoothing or every sample looks
// like a reversal. Single-pole IIR: cheap, no history buffer, no allocation.
static const float RATE_ALPHA = 0.25f;

const char* phase_name(FlightPhase p) {
    switch (p) {
        case PHASE_CALIBRATING: return "CALIBRATING";
        case PHASE_ARMED:       return "ARMED";
        case PHASE_BOOST:       return "BOOST";
        case PHASE_COAST:       return "COAST";
        case PHASE_APOGEE:      return "APOGEE";
        case PHASE_DESCENT:     return "DESCENT";
        case PHASE_LANDED:      return "LANDED";
    }
    return "?";
}

void fl_init(FlightLogic* f, FlightPhase start_phase) {
    f->launch_alt_m      = LAUNCH_ALT_M;
    f->launch_rate_mps   = LAUNCH_RATE_MPS;
    f->burnout_rate_frac = BURNOUT_RATE_FRAC;
    f->apogee_consec     = APOGEE_CONSEC;
    f->land_spread_m     = LAND_SPREAD_M;
    f->land_alt_m        = LAND_ALT_M;
    f->land_window_ms    = LAND_WINDOW_MS;
    f->land_hold_ms      = LAND_HOLD_MS;

    f->phase        = start_phase;
    f->alt_m        = 0.0f;
    f->rate_mps     = 0.0f;
    f->peak_rate_mps= 0.0f;
    f->max_alt_m    = 0.0f;
    f->t_launch_us  = 0;
    f->t_apogee_us  = 0;
    f->t_land_us    = 0;
    f->last_t_us    = 0;
    f->descend_count= 0;
    f->launch_count = 0;
    f->land_candidate_us = 0;
    f->launch_candidate_us = 0;
    f->have_prev    = false;
    f->hist_idx     = 0;
    f->hist_count   = 0;
    f->last_spread_m= 0.0f;
}

// Peak-to-peak altitude over the trailing land_window_ms. Returns false until
// the window is actually covered -- a half-filled window would read as "very
// steady" and could declare a landing in mid-descent.
static bool window_spread(const FlightLogic* f, uint64_t now_us, float* out) {
    uint64_t span = (uint64_t)f->land_window_ms * 1000ULL;
    float lo = 1e9f, hi = -1e9f;
    uint64_t oldest = now_us;
    int used = 0;
    for (int i = 0; i < f->hist_count; i++) {
        int idx = (f->hist_idx - 1 - i + 2 * FL_HIST_LEN) % FL_HIST_LEN;
        if (now_us - f->hist_t_us[idx] > span) break;
        if (f->hist_alt[idx] < lo) lo = f->hist_alt[idx];
        if (f->hist_alt[idx] > hi) hi = f->hist_alt[idx];
        oldest = f->hist_t_us[idx];
        used++;
    }
    *out = (used > 1) ? (hi - lo) : 1e9f;
    // Require the window to be genuinely covered, not merely non-empty.
    return used > 1 && (now_us - oldest) >= (span * 8) / 10;
}

FlightPhase fl_update(FlightLogic* f, uint64_t t_us, float alt_m) {
    // ---- derive vertical rate -------------------------------------------
    if (f->have_prev && t_us > f->last_t_us) {
        float dt_s = (float)(t_us - f->last_t_us) * 1e-6f;
        float inst = (alt_m - f->alt_m) / dt_s;
        f->rate_mps += RATE_ALPHA * (inst - f->rate_mps);
    }
    f->alt_m     = alt_m;
    f->last_t_us = t_us;
    f->have_prev = true;

    f->hist_alt[f->hist_idx]   = alt_m;
    f->hist_t_us[f->hist_idx]  = t_us;
    f->hist_idx = (uint8_t)((f->hist_idx + 1) % FL_HIST_LEN);
    if (f->hist_count < FL_HIST_LEN) f->hist_count++;

    if (alt_m > f->max_alt_m) f->max_alt_m = alt_m;
    if (f->rate_mps > f->peak_rate_mps) f->peak_rate_mps = f->rate_mps;

    // ---- phase transitions ----------------------------------------------
    switch (f->phase) {
        case PHASE_CALIBRATING:
            break;                                  // main() arms us when the pad average is in

        case PHASE_ARMED:
            // Require both altitude and rate, for several samples running:
            // a single noisy sample must never trigger a launch.
            if (alt_m > f->launch_alt_m && f->rate_mps > f->launch_rate_mps) {
                // Backdate to the first qualifying sample: the three-sample
                // confirmation is there to reject noise, and it should not
                // show up as 150 ms of launch-detection latency in the log.
                if (f->launch_count == 0) f->launch_candidate_us = t_us;
                if (++f->launch_count >= 3) {
                    f->phase       = PHASE_BOOST;
                    f->t_launch_us = f->launch_candidate_us;
                }
            } else {
                f->launch_count = 0;
            }
            break;

        case PHASE_BOOST:
            // Baro-only burnout detection: the rate stops climbing and falls
            // back off its peak. An accelerometer would do this better; this
            // is honest about what one pressure sensor can see.
            if (f->peak_rate_mps > f->launch_rate_mps &&
                f->rate_mps < f->burnout_rate_frac * f->peak_rate_mps) {
                f->phase = PHASE_COAST;
            }
            break;

        case PHASE_COAST:
            if (f->rate_mps < 0.0f) {
                if (++f->descend_count >= f->apogee_consec) {
                    f->phase       = PHASE_APOGEE;
                    f->t_apogee_us = t_us;
                }
            } else {
                f->descend_count = 0;
            }
            break;

        case PHASE_APOGEE:
            f->phase = PHASE_DESCENT;                // one-sample marker phase
            break;

        case PHASE_DESCENT: {
            // Landing is NOT detected from vertical rate. Differentiating a
            // barometer this noisy at 20 Hz leaves several m/s of noise on
            // the rate even after filtering, so a sub-1 m/s rate threshold
            // can never be satisfied -- the host test caught exactly that.
            // Peak-to-peak altitude over a 2 s window is the right statistic:
            // averaging kills the noise instead of amplifying it.
            bool covered = window_spread(f, t_us, &f->last_spread_m);
            if (covered && f->last_spread_m < f->land_spread_m && alt_m < f->land_alt_m) {
                if (f->land_candidate_us == 0) f->land_candidate_us = t_us;
                if ((t_us - f->land_candidate_us) >= (uint64_t)f->land_hold_ms * 1000ULL) {
                    f->phase     = PHASE_LANDED;
                    f->t_land_us = t_us;
                }
            } else {
                f->land_candidate_us = 0;            // movement resets the hold timer
            }
            break;
        }

        case PHASE_LANDED:
            break;
    }
    return f->phase;
}
