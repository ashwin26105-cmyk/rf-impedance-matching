/*
 * Closed-loop RF impedance matcher, TM4C123GH6PM.
 *
 * Monitors forward and reflected power. When return loss drops below
 * RETUNE_RL_DB (or SW1 is pressed) and the transmit power is in the
 * tuning window, the L-network is re-tuned by hill climbing.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "rf_config.h"
#include "rf_meas.h"
#include "tuner.h"
#include "hal.h"

static rf_meas_t       g_meas;
static tuner_setting_t g_setting = { 0, 0, C_AT_LOAD };

static void measure(rf_meas_t *m)
{
    float vf, vr;

    hal_read_detectors(&vf, &vr);
    m->fwd_dbm = rf_detector_dbm(vf, FWD_SLOPE_MV_DB, FWD_INTERCEPT_DBM) + FWD_COUPLING_DB;
    m->ref_dbm = rf_detector_dbm(vr, REF_SLOPE_MV_DB, REF_INTERCEPT_DBM) + REF_COUPLING_DB;
    rf_compute(m, RL_MAX_DB);
}

/* tuner callbacks */
static void io_apply(const tuner_setting_t *s, void *ctx)
{
    (void)ctx;
    hal_set_relays(tuner_relay_word(s));
    hal_delay_ms(RELAY_SETTLE_MS);
}

static float io_measure(void *ctx)
{
    (void)ctx;
    measure(&g_meas);
    return g_meas.rl_db;
}

static void print_status(const char *tag)
{
    char line[128];

    snprintf(line, sizeof line,
             "%s FWD %5.1f dBm  REF %5.1f dBm  RL %4.1f dB  VSWR %5.2f  L=%3d C=%3d %s\r\n",
             tag, (double)g_meas.fwd_dbm, (double)g_meas.ref_dbm,
             (double)g_meas.rl_db, (double)g_meas.vswr,
             g_setting.l_code, g_setting.c_code,
             (g_setting.side == C_AT_LOAD) ? "C@load" : "C@src");
    hal_uart_write(line);
}

static bool power_ok_for_tuning(void)
{
    /* Enough power to measure, but not so much that relays hot-switch it */
    return g_meas.fwd_dbm >= MIN_FWD_DBM && g_meas.fwd_dbm <= MAX_TUNE_FWD_DBM;
}

static void do_tune(void)
{
    const tuner_io_t io = { io_apply, io_measure, 0 };
    tuner_result_t res;
    char line[64];
    uint32_t t0 = hal_millis();

    hal_leds(false, true);
    tuner_tune(&io, g_setting, &res);
    g_setting = res.best;
    measure(&g_meas);

    snprintf(line, sizeof line, "tuned in %lu ms, %lu settings tried\r\n",
             (unsigned long)(hal_millis() - t0), (unsigned long)res.moves);
    hal_uart_write(line);
    print_status("TUNE");
}

int main(void)
{
    uint32_t next_mon;
    uint32_t next_print;

    hal_init();
    hal_uart_write("\r\nRF matcher ready\r\n");

    next_mon   = hal_millis();
    next_print = next_mon;

    for (;;) {
        if ((int32_t)(hal_millis() - next_mon) >= 0) {
            next_mon += MONITOR_PERIOD_MS;
            measure(&g_meas);

            bool rf_on = g_meas.fwd_dbm >= MIN_FWD_DBM;
            bool want  = hal_tune_button() || (rf_on && g_meas.rl_db < RETUNE_RL_DB);

            if (want && power_ok_for_tuning()) {
                do_tune();
                next_mon = hal_millis() + MONITOR_PERIOD_MS;
            }

            hal_leds(rf_on && g_meas.rl_db >= MATCHED_RL_DB,
                     rf_on && g_meas.rl_db <  MATCHED_RL_DB);
        }

        if ((int32_t)(hal_millis() - next_print) >= 0) {
            next_print += 1000u;
            if (g_meas.fwd_dbm >= MIN_FWD_DBM) {
                print_status("MON ");
            }
        }
    }
}
