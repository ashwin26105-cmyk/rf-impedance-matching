#ifndef RF_CONFIG_H
#define RF_CONFIG_H

/* Operating frequency (used by the PC tools; firmware is frequency-agnostic) */
#define RF_FREQ_HZ          14.2e6

/* AD8307: Vout = slope * (Pin - intercept). Two-point calibrated per channel. */
#define FWD_SLOPE_MV_DB     25.0f
#define FWD_INTERCEPT_DBM   (-84.0f)
#define REF_SLOPE_MV_DB     25.0f
#define REF_INTERCEPT_DBM   (-84.0f)

/* Directional coupler + pads between line and detector */
#define FWD_COUPLING_DB     20.0f
#define REF_COUPLING_DB     20.0f

/* Return loss read with a 50 ohm dummy load (coupler directivity limit).
   Readings at or above this are clamped. */
#define RL_MAX_DB           30.0f

/* L-network banks (binary weighted, relay switched) */
#define L_BITS              7
#define C_BITS              7
#define L_LSB_UH            0.05f   /* 0 .. 6.35 uH  */
#define C_LSB_PF            10.0f   /* 0 .. 1270 pF  */
#define L_MAX_CODE          ((1 << L_BITS) - 1)
#define C_MAX_CODE          ((1 << C_BITS) - 1)

/* Tuning */
#define RELAY_SETTLE_MS     10u
#define MEAS_AVG            8u          /* ADC reads per measurement */
#define TUNE_START_STEP     16          /* first step size in codes */
#define TUNE_MIN_GAIN_DB    0.2f        /* improvement needed to accept a move */
#define TUNE_GOOD_RL_DB     20.0f       /* stop early above this */
#define TUNE_MAX_MOVES      400u

/* Supervision */
#define MIN_FWD_DBM         20.0f       /* don't tune below 100 mW            */
#define MAX_TUNE_FWD_DBM    37.0f       /* don't hot-switch relays above 5 W */
#define RETUNE_RL_DB        10.0f       /* retune when RL drops below this (VSWR ~1.9) */
#define MATCHED_RL_DB       15.0f       /* green LED threshold (VSWR ~1.43) */
#define MONITOR_PERIOD_MS   200u

#define UART_BAUD           115200u

#endif
