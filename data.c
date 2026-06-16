#include "types.h"
#include "scales.h"

State st;

const uint8_t TEMPO_SPEED[NUM_TEMPOS]  = {  4,  5,  7, 10, 12, 15, 20, 30 };
const uint16_t TEMPO_BPM[NUM_TEMPOS]   = {225,180,128, 90, 75, 60, 45, 30 };

/* Subdivisions: "notas por media" (1/2=1, 1/4=2, 1/8=4, 1/6=6, 1/16=8)
 * frames/col = 7200 / (BPM * SUBDIV_DIV[i])   [interno]       */
const uint8_t SUBDIV_DIV[NUM_SUBDIVS]  = { 1, 2, 4, 6, 8 };
/* MIDI clocks por columna a 24 PPQN */
const uint8_t SUBDIV_TICKS[NUM_SUBDIVS]= {48,24,12, 8, 6 };
const char * const SUBDIV_NAMES[NUM_SUBDIVS] = { "1/2 ", "1/4 ", "1/8 ", "1/6 ", "1/16" };

void data_init_defaults(void) {
    uint8_t i;
    st.magic[0] = 'E'; st.magic[1] = 'N';
    st.magic[2] = 'J'; st.magic[3] = '4';
    st.tempo_idx = 3;          /* 90 BPM */
    st.master_vol = 7;
    st.current_root = 48;      /* C3 */
    st.current_scale = 0;      /* PENTA M */
    st.current_subdiv = 2;     /* 1/8 (índices: 0=1/2 1=1/4 2=1/8 3=1/6 4=1/16) */
    st.noise_on = 1;
    st.reserved = 0;

    for (i = 0; i < ENJ_MAX; i++) {
        st.dots[i].x = 0; st.dots[i].y = 0;
        st.dots[i].dx = 0; st.dots[i].dy = 0;
        st.dots[i].alive = 0; st.dots[i].anim = 0;
    }
    st.dots[0].x = 3;  st.dots[0].y = 12; st.dots[0].alive = 1;
    st.dots[1].x = 6;  st.dots[1].y = 9;  st.dots[1].alive = 1;
    st.dots[2].x = 9;  st.dots[2].y = 6;  st.dots[2].alive = 1;
    st.dots[3].x = 12; st.dots[3].y = 9;  st.dots[3].alive = 1;
    st.dots[4].x = 15; st.dots[4].y = 12; st.dots[4].alive = 1;
    st.n_alive = 5;
    st.cx = 10; st.cy = 9;
    st.playhead_col = 1;
    st.frame_cnt = 0;
    st.speed = 15;
    st.sync_tick_cnt = 0;
    st.drift_cnt = 0;
}
