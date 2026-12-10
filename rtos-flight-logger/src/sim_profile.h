#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------------
// Synthetic flight trajectory. Shared by two callers on purpose:
//   - the host test, which runs the state machine against known truth;
//   - the simulated sensor in the firmware, so the board can fly a repeatable
//     profile with no BMP280 attached.
// One definition of the trajectory means the thing tested and the thing flown
// cannot drift apart.
// ---------------------------------------------------------------------------

typedef struct {
    double pad_s;        // seconds sitting armed on the pad
    double burn_s;       // motor burn time
    double accel_mps2;   // net upward acceleration during burn
    double coast_decel;  // gravity + drag during coast
    double chute_mps;    // steady descent rate under the chute
} SimProfile;

typedef struct {
    double t_launch_s;
    double t_apogee_s;
    double t_land_s;
    double apogee_m;
} SimTruth;

void   sp_default(SimProfile* p);
void   sp_truth(const SimProfile* p, SimTruth* t);
double sp_alt_m(const SimProfile* p, double t_s);   // true altitude AGL
