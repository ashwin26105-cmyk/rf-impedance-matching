/*
 * Host tests: RF math, and the tuner run against a simulated L-network
 * and load.  make -C firmware/test
 */
#include <stdio.h>
#include <math.h>
#include <complex.h>
#include "rf_config.h"
#include "rf_meas.h"
#include "tuner.h"

#define Z0 50.0

static int fails;

#define CHECK(cond) do { \
    if (!(cond)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); fails++; } \
} while (0)

typedef struct {
    double complex zl;
    double          f;
    tuner_setting_t s;
} sim_t;

static double complex par(double complex a, double complex b)
{
    return a * b / (a + b);
}

static double sim_rl(const sim_t *sim)
{
    double w  = 2.0 * M_PI * sim->f;
    double l  = sim->s.l_code * L_LSB_UH * 1e-6;
    double c  = sim->s.c_code * C_LSB_PF * 1e-12;
    double complex zl_ser = I * w * l;
    double complex zc = (c > 0.0) ? 1.0 / (I * w * c) : 1e12;
    double complex zin;
    double g;

    if (sim->s.side == C_AT_LOAD) {
        zin = par(sim->zl, zc) + zl_ser;
    } else {
        zin = par(sim->zl + zl_ser, zc);
    }

    g = cabs((zin - Z0) / (zin + Z0));
    if (g < 1e-6) { g = 1e-6; }
    return -20.0 * log10(g);
}

static void sim_apply(const tuner_setting_t *s, void *ctx)
{
    ((sim_t *)ctx)->s = *s;
}

/* Goes through the same dBm path as the firmware, with directivity clamp */
static float sim_measure(void *ctx)
{
    rf_meas_t m;
    double rl = sim_rl((sim_t *)ctx);

    m.fwd_dbm = 40.0f;                     /* 10 W */
    m.ref_dbm = (float)(40.0 - rl);
    rf_compute(&m, RL_MAX_DB);
    return m.rl_db;
}

static void test_math(void)
{
    rf_meas_t m;

    CHECK(fabsf(rf_detector_dbm(1600.0f, 25.0f, -84.0f) - (-20.0f)) < 1e-4f);

    m.fwd_dbm = 40.0f;
    m.ref_dbm = 20.0f;
    rf_compute(&m, RL_MAX_DB);
    CHECK(fabsf(m.rl_db - 20.0f) < 1e-4f);
    CHECK(fabsf(m.gamma - 0.1f) < 1e-4f);
    CHECK(fabsf(m.vswr - 1.2222f) < 1e-3f);

    m.ref_dbm = 40.0f - 9.542f;            /* VSWR 2:1 */
    rf_compute(&m, RL_MAX_DB);
    CHECK(fabsf(m.vswr - 2.0f) < 1e-2f);

    m.ref_dbm = 45.0f;                     /* noise: ref > fwd */
    rf_compute(&m, RL_MAX_DB);
    CHECK(m.rl_db == 0.0f);

    m.ref_dbm = -10.0f;                    /* beyond directivity */
    rf_compute(&m, RL_MAX_DB);
    CHECK(m.rl_db == RL_MAX_DB);
}

static void test_relay_word(void)
{
    tuner_setting_t s = { 0x55, 0x2A, C_AT_SRC };
    CHECK(tuner_relay_word(&s) == (0x8000u | (0x2Au << 8) | 0x55u));
}

static void test_tune_loads(void)
{
    static const struct { double r, x; } loads[] = {
        { 50, 0 }, { 100, 0 }, { 200, 0 }, { 400, 0 },
        { 25, 0 }, { 12.5, 0 }, { 50, 50 }, { 30, -40 },
        { 150, 75 }, { 20, 30 }, { 75, -100 }, { 10, -10 },
    };
    const int n = (int)(sizeof loads / sizeof loads[0]);

    for (int k = 0; k < n; k++) {
        sim_t sim;
        tuner_io_t io = { sim_apply, sim_measure, &sim };
        tuner_setting_t start = { 0, 0, C_AT_LOAD };
        tuner_result_t res;
        tuner_setting_t s0 = { 0, 0, C_AT_LOAD };
        double rl0;

        sim.zl = loads[k].r + I * loads[k].x;
        sim.f  = RF_FREQ_HZ;
        sim.s  = s0;
        rl0    = sim_rl(&sim);                /* bypassed network */

        tuner_tune(&io, start, &res);

        printf("  load %6.1f %+7.1fj  RL %5.1f -> %5.1f dB  (VSWR %.2f)  L=%3d C=%3d %s  %3u tries\n",
               loads[k].r, loads[k].x, rl0, res.best_rl_db,
               rf_gamma_to_vswr(rf_rl_to_gamma(res.best_rl_db)),
               res.best.l_code, res.best.c_code,
               res.best.side == C_AT_LOAD ? "C@load" : "C@src ",
               (unsigned)res.moves);

        CHECK(res.best_rl_db >= MATCHED_RL_DB);
        CHECK(res.moves <= 2u * TUNE_MAX_MOVES);
        /* the setting left applied is the reported one */
        CHECK(sim.s.l_code == res.best.l_code && sim.s.c_code == res.best.c_code &&
              sim.s.side == res.best.side);
    }
}

int main(void)
{
    test_math();
    test_relay_word();
    test_tune_loads();

    if (fails == 0) {
        printf("all tests passed\n");
        return 0;
    }
    printf("%d failure(s)\n", fails);
    return 1;
}
