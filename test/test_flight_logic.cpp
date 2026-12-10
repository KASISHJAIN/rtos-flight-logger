// ---------------------------------------------------------------------------
// Host-side test for the flight state machine.
//
// flight_logic.cpp has no FreeRTOS and no Arduino in it, which means the
// decisions that matter can be exercised on a laptop against synthetic
// trajectories instead of being debugged on a rocket. Deterministic seed, so
// a failure is reproducible.
//
//   make -C test && ./test/test_flight_logic
// ---------------------------------------------------------------------------
#include "../src/flight_logic.h"
#include "../src/sim_profile.h"
#include <cstdio>
#include <cstdint>
#include <cmath>
#include <random>
#include <vector>
#include <string>

static int g_fail = 0, g_pass = 0;

static void check(bool ok, const std::string& what) {
    if (ok) { g_pass++; printf("  PASS  %s\n", what.c_str()); }
    else    { g_fail++; printf("  FAIL  %s\n", what.c_str()); }
}

// ---- synthetic trajectory --------------------------------------------------
// The trajectory itself lives in src/sim_profile.cpp, shared with the
// firmware's simulated sensor, so the profile under test and the profile
// flown on the board cannot drift apart.
static const float NOISE_M = 0.6f;     // roughly what a BMP280 actually does

struct Run {
    std::vector<FlightPhase> order;             // phases in the order first seen
    double t_first[PHASE_LANDED + 1];
    FlightLogic logic;
    Run() { for (int i = 0; i <= PHASE_LANDED; i++) t_first[i] = -1.0; }
};

static Run fly(const SimProfile& p, double duration_s, double dt_s, uint32_t seed,
               bool flight = true, double noise_sigma = NOISE_M) {
    std::mt19937 rng(seed);
    std::normal_distribution<double> noise(0.0, noise_sigma);

    Run r;
    fl_init(&r.logic, PHASE_ARMED);
    r.order.push_back(PHASE_ARMED);
    r.t_first[PHASE_ARMED] = 0.0;

    FlightPhase prev = PHASE_ARMED;
    for (double t = 0.0; t < duration_s; t += dt_s) {
        double alt = (flight ? sp_alt_m(&p, t) : 0.0) + noise(rng);
        uint64_t t_us = (uint64_t)llround(t * 1e6);
        FlightPhase ph = fl_update(&r.logic, t_us, (float)alt);
        if (ph != prev) {
            r.order.push_back(ph);
            if (r.t_first[ph] < 0.0) r.t_first[ph] = t;
            prev = ph;
        }
    }
    return r;
}

int main() {
    const double DT = 0.050;                   // same 50 ms the firmware samples at
    SimProfile p;
    sp_default(&p);
    SimTruth truth{};
    sp_truth(&p, &truth);

    printf("synthetic flight: launch t=%.2f s, apogee %.1f m at t=%.2f s, land t=%.2f s\n",
           truth.t_launch_s, truth.apogee_m, truth.t_apogee_s, truth.t_land_s);

    printf("\n[1] nominal flight\n");
    Run r = fly(p, truth.t_land_s + 10.0, DT, 12345);

    std::string seq;
    for (auto ph : r.order) { seq += phase_name(ph); seq += " "; }
    printf("  phase sequence: %s\n", seq.c_str());

    const FlightPhase want[] = { PHASE_ARMED, PHASE_BOOST, PHASE_COAST,
                                 PHASE_APOGEE, PHASE_DESCENT, PHASE_LANDED };
    bool order_ok = (r.order.size() == 6);
    for (size_t i = 0; order_ok && i < 6; i++) order_ok = (r.order[i] == want[i]);
    check(order_ok, "phases advance ARMED->BOOST->COAST->APOGEE->DESCENT->LANDED, once each");

    check(r.t_first[PHASE_BOOST] > truth.t_launch_s &&
          r.logic.t_launch_us / 1e6 < truth.t_launch_s + 0.7,
          "launch detected within 0.7 s of ignition (recorded t_launch " +
          std::to_string(r.logic.t_launch_us / 1e6) + " s, confirmed at " +
          std::to_string(r.t_first[PHASE_BOOST]) + " s)");

    check(std::fabs(r.t_first[PHASE_APOGEE] - truth.t_apogee_s) < 2.0,
          "apogee detected within 2.0 s of true apogee (got " +
          std::to_string(r.t_first[PHASE_APOGEE]) + " s vs " +
          std::to_string(truth.t_apogee_s) + " s)");

    double alt_err = std::fabs(r.logic.max_alt_m - truth.apogee_m) / truth.apogee_m;
    check(alt_err < 0.05, "recorded max altitude within 5% of truth (got " +
          std::to_string(r.logic.max_alt_m) + " m vs " +
          std::to_string(truth.apogee_m) + " m)");

    check(r.t_first[PHASE_LANDED] > truth.t_land_s &&
          r.t_first[PHASE_LANDED] < truth.t_land_s + 7.0,
          "landing detected within 7 s of touchdown (got " +
          std::to_string(r.t_first[PHASE_LANDED]) + " s)");

    // The failure that actually matters on the pad: noise must never look
    // like a launch. A false BOOST would arm recovery logic on the ground.
    printf("\n[2] sitting on the pad, noise only, 120 s\n");
    Run idle = fly(p, 120.0, DT, 999, /*flight=*/false);
    check(idle.order.size() == 1 && idle.order[0] == PHASE_ARMED,
          "no phase change from sensor noise alone");

    // Three times the noise: still no launch.
    printf("\n[3] pad with 3x noise, 120 s\n");
    Run loud_idle = fly(p, 120.0, DT, 4242, false, 3 * NOISE_M);
    check(loud_idle.order.size() == 1,
          "no false launch at 3x sensor noise");

    // Slow lift (a weak motor) should still be caught, not missed.
    printf("\n[4] weak motor (half thrust)\n");
    SimProfile weak = p; weak.accel_mps2 = 35.0; weak.burn_s = 1.6;
    SimTruth wt{}; sp_truth(&weak, &wt);
    Run wr = fly(weak, wt.t_land_s + 10.0, DT, 777);
    check(wr.t_first[PHASE_BOOST] > 0.0, "launch still detected on a weak motor");
    check(wr.t_first[PHASE_APOGEE] > 0.0 &&
          std::fabs(wr.t_first[PHASE_APOGEE] - wt.t_apogee_s) < 2.0,
          "apogee detected on a weak motor (got " +
          std::to_string(wr.t_first[PHASE_APOGEE]) + " s vs " +
          std::to_string(wt.t_apogee_s) + " s)");

    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
