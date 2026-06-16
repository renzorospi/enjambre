#ifndef ENJAMBRE_TYPES_H
#define ENJAMBRE_TYPES_H

#include <stdint.h>

#define SCR_W 20
#define SCR_H 18

#define CH_P1    0
#define CH_P2    1
#define CH_WAVE  2
#define CH_NOISE 3

#define ENJ_MAX 16
#define NUM_TEMPOS 8
#define NUM_SUBDIVS 5

typedef struct {
    int8_t  x, y;
    int8_t  dx, dy;
    uint8_t alive;
    uint8_t anim;
} EnjDot;

typedef struct {
    uint8_t magic[4];        /* "ENJ4" */
    uint8_t tempo_idx;
    uint8_t master_vol;
    uint8_t current_root;
    uint8_t current_scale;
    uint8_t current_subdiv;  /* 0=1/4 1=1/8 2=1/6 3=1/16 */
    uint8_t noise_on;
    uint8_t reserved;

    EnjDot  dots[ENJ_MAX];
    uint8_t n_alive;
    int8_t  cx, cy;
    uint8_t playhead_col;    /* 1..SCR_W-2 */
    uint8_t frame_cnt;
    uint8_t speed;           /* frames per column (internal mode) */
    uint8_t sync_tick_cnt;   /* MIDI ticks accumulated (external mode) */
    uint8_t drift_cnt;
} State;

#endif
