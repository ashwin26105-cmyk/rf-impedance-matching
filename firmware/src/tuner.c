/*
 * Hill-climbing L-network tuner.
 *
 * tuner_climb(): from the current setting, try one step in L, in C, and in both. Keep any
 * move that improves return loss by at least TUNE_MIN_GAIN_DB. When no move
 * helps, halve the step. Stop at step 0, when return loss is good enough,
 * or after TUNE_MAX_MOVES tries.
 *
 * tuner_tune(): climb from the last setting first, since the load has usually
 * only drifted. If that doesn't reach TUNE_GOOD_RL_DB, do a coarse log-spaced
 * scan of both topologies and climb from the best points found.
 */
#include "rf_config.h"
#include "tuner.h"

static int16_t clamp(int16_t v, int16_t max)
{
    if (v < 0)   { return 0; }
    if (v > max) { return max; }
    return v;
}

static float try_setting(const tuner_io_t *io, const tuner_setting_t *s, tuner_result_t *res)
{
    io->apply(s, io->ctx);
    res->moves++;
    return io->measure(io->ctx);
}

void tuner_climb(const tuner_io_t *io, tuner_setting_t start, tuner_result_t *res)
{
    /* 8 neighbours: L and C alone, and both together (needed to leave
       bypass on a resistive mismatch, where either one alone makes it worse) */
    static const int8_t dl[8] = { +1, -1,  0,  0, +1, +1, -1, -1 };
    static const int8_t dc[8] = {  0,  0, +1, -1, +1, -1, +1, -1 };
    tuner_setting_t cur = start;
    float cur_rl;
    int16_t step = TUNE_START_STEP;

    res->moves = 0;
    cur_rl = try_setting(io, &cur, res);

    while (step > 0 && cur_rl < TUNE_GOOD_RL_DB && res->moves < TUNE_MAX_MOVES) {
        bool improved = false;

        for (int k = 0; k < 8; k++) {
            tuner_setting_t t = cur;
            float rl;

            t.l_code = clamp((int16_t)(cur.l_code + dl[k] * step), L_MAX_CODE);
            t.c_code = clamp((int16_t)(cur.c_code + dc[k] * step), C_MAX_CODE);
            if (t.l_code == cur.l_code && t.c_code == cur.c_code) {
                continue;               /* at a bank limit */
            }

            rl = try_setting(io, &t, res);
            if (rl >= cur_rl + TUNE_MIN_GAIN_DB) {
                cur = t;
                cur_rl = rl;
                improved = true;
                break;                  /* climb from the new point */
            }
        }

        if (!improved) {
            step /= 2;
        }
    }

    io->apply(&cur, io->ctx);
    res->best = cur;
    res->best_rl_db = cur_rl;
}

/* Log-spaced codes for the coarse scan, suits binary-weighted banks */
static const int16_t k_grid[] = { 0, 2, 4, 8, 16, 32, 64, 127 };
#define GRID_N  ((int)(sizeof k_grid / sizeof k_grid[0]))

static void coarse_scan(const tuner_io_t *io, c_side_t side,
                        tuner_setting_t *best, float *best_rl, uint32_t *moves)
{
    tuner_result_t dummy = { { 0, 0, side }, 0.0f, 0 };

    *best_rl = -1.0f;
    for (int a = 0; a < GRID_N; a++) {
        for (int b = 0; b < GRID_N; b++) {
            tuner_setting_t t = { k_grid[a], k_grid[b], side };
            float rl;

            if (t.l_code > L_MAX_CODE) { t.l_code = L_MAX_CODE; }
            if (t.c_code > C_MAX_CODE) { t.c_code = C_MAX_CODE; }
            rl = try_setting(io, &t, &dummy);
            if (rl > *best_rl) {
                *best_rl = rl;
                *best = t;
            }
        }
    }
    *moves += dummy.moves;
}

static void keep_better(tuner_result_t *res, const tuner_result_t *r)
{
    if (r->best_rl_db > res->best_rl_db) {
        res->best = r->best;
        res->best_rl_db = r->best_rl_db;
    }
}

void tuner_tune(const tuner_io_t *io, tuner_setting_t start, tuner_result_t *res)
{
    tuner_result_t  r;
    tuner_setting_t g[2];
    float           g_rl[2];
    uint32_t        moves;
    int             first;

    /* 1. Usually the load has only drifted: climb from the last setting */
    tuner_climb(io, start, res);
    moves = res->moves;
    if (res->best_rl_db >= TUNE_GOOD_RL_DB) {
        return;
    }

    /* 2. Coarse scan of both topologies to find the right region */
    coarse_scan(io, C_AT_LOAD, &g[0], &g_rl[0], &moves);
    coarse_scan(io, C_AT_SRC,  &g[1], &g_rl[1], &moves);

    /* 3. Climb from the best grid point, then from the other side's best */
    first = (g_rl[1] > g_rl[0]) ? 1 : 0;
    tuner_climb(io, g[first], &r);
    moves += r.moves;
    keep_better(res, &r);

    if (res->best_rl_db < TUNE_GOOD_RL_DB) {
        tuner_climb(io, g[1 - first], &r);
        moves += r.moves;
        keep_better(res, &r);
    }

    io->apply(&res->best, io->ctx);
    res->moves = moves;
}

uint16_t tuner_relay_word(const tuner_setting_t *s)
{
    return (uint16_t)(((uint16_t)s->l_code & L_MAX_CODE) |
                      (((uint16_t)s->c_code & C_MAX_CODE) << 8) |
                      ((s->side == C_AT_SRC) ? 0x8000u : 0u));
}
