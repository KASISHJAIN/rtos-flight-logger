#include "sim_profile.h"

void sp_default(SimProfile* p) {
    p->pad_s       = 3.0;
    p->burn_s      = 1.2;
    p->accel_mps2  = 80.0;
    p->coast_decel = 12.0;
    p->chute_mps   = 6.0;
}

void sp_truth(const SimProfile* p, SimTruth* t) {
    double v_burnout = p->accel_mps2 * p->burn_s;
    double h_burnout = 0.5 * p->accel_mps2 * p->burn_s * p->burn_s;
    double coast_s   = v_burnout / p->coast_decel;
    t->apogee_m      = h_burnout + v_burnout * coast_s
                     - 0.5 * p->coast_decel * coast_s * coast_s;
    t->t_launch_s    = p->pad_s;
    t->t_apogee_s    = p->pad_s + p->burn_s + coast_s;
    t->t_land_s      = t->t_apogee_s + t->apogee_m / p->chute_mps;
}

double sp_alt_m(const SimProfile* p, double t_s) {
    SimTruth tr;
    sp_truth(p, &tr);
    double v_burnout = p->accel_mps2 * p->burn_s;
    double h_burnout = 0.5 * p->accel_mps2 * p->burn_s * p->burn_s;
    double coast_s   = v_burnout / p->coast_decel;

    if (t_s < p->pad_s) return 0.0;
    double td = t_s - p->pad_s;
    if (td < p->burn_s) return 0.5 * p->accel_mps2 * td * td;
    double tc = td - p->burn_s;
    if (tc < coast_s)
        return h_burnout + v_burnout * tc - 0.5 * p->coast_decel * tc * tc;
    double tf = t_s - tr.t_apogee_s;
    if (tf < tr.apogee_m / p->chute_mps) return tr.apogee_m - p->chute_mps * tf;
    return 0.0;
}
