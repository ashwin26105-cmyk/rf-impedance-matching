#include <math.h>
#include "rf_meas.h"

float rf_detector_dbm(float vout_mV, float slope_mV_dB, float intercept_dBm)
{
    return vout_mV / slope_mV_dB + intercept_dBm;
}

float rf_rl_to_gamma(float rl_db)
{
    return powf(10.0f, -rl_db / 20.0f);
}

float rf_gamma_to_vswr(float gamma)
{
    if (gamma >= 0.999f) {
        return 999.0f;
    }
    return (1.0f + gamma) / (1.0f - gamma);
}

void rf_compute(rf_meas_t *m, float rl_max_db)
{
    float rl = m->fwd_dbm - m->ref_dbm;

    if (rl < 0.0f)      { rl = 0.0f; }
    if (rl > rl_max_db) { rl = rl_max_db; }

    m->rl_db = rl;
    m->gamma = rf_rl_to_gamma(rl);
    m->vswr  = rf_gamma_to_vswr(m->gamma);
}
