#ifndef RF_MEAS_H
#define RF_MEAS_H

typedef struct {
    float fwd_dbm;      /* forward power on the line */
    float ref_dbm;      /* reflected power on the line */
    float rl_db;        /* return loss, fwd - ref */
    float gamma;        /* |reflection coefficient| */
    float vswr;
} rf_meas_t;

/* AD8307 output (mV) -> power at the detector (dBm) */
float rf_detector_dbm(float vout_mV, float slope_mV_dB, float intercept_dBm);

/* Fills rl/gamma/vswr from fwd_dbm and ref_dbm */
void  rf_compute(rf_meas_t *m, float rl_max_db);

float rf_rl_to_gamma(float rl_db);
float rf_gamma_to_vswr(float gamma);

#endif
