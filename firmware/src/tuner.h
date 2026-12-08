#ifndef TUNER_H
#define TUNER_H

#include <stdint.h>
#include <stdbool.h>

/* C_AT_LOAD: shunt C across the load, series L to the source (load R > 50)
   C_AT_SRC : series L to the load, shunt C at the source side (load R < 50) */
typedef enum { C_AT_LOAD = 0, C_AT_SRC = 1 } c_side_t;

typedef struct {
    int16_t  l_code;
    int16_t  c_code;
    c_side_t side;
} tuner_setting_t;

typedef struct {
    /* apply a setting to the relays and wait for them to settle */
    void  (*apply)(const tuner_setting_t *s, void *ctx);
    /* return loss in dB at the current setting (higher is better) */
    float (*measure)(void *ctx);
    void  *ctx;
} tuner_io_t;

typedef struct {
    tuner_setting_t best;
    float           best_rl_db;
    uint32_t        moves;      /* settings tried */
} tuner_result_t;

/* Hill climb from `start` on one network side */
void tuner_climb(const tuner_io_t *io, tuner_setting_t start, tuner_result_t *res);

/* Full tune: climb from `start`; if that isn't good enough, coarse-scan
   both topologies and climb from the best points. Leaves the best setting
   applied. */
void tuner_tune(const tuner_io_t *io, tuner_setting_t start, tuner_result_t *res);

/* Relay bit pattern: L in bits 0..6, C in bits 8..14, side in bit 15 */
uint16_t tuner_relay_word(const tuner_setting_t *s);

#endif
