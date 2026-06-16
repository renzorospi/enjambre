#include <gb/gb.h>
#include <string.h>
#include "types.h"
#include "save.h"
#include "scales.h"

extern State st;
void data_init_defaults(void);

#define SRAM_ADDR ((uint8_t *)0xA000)
#define SRAM_ENABLE  (*(volatile uint8_t *)0x0000)
#define SRAM_BANK    (*(volatile uint8_t *)0x4000)

static void sram_on(void)  { SRAM_BANK = 0; SRAM_ENABLE = 0x0A; }
static void sram_off(void) { SRAM_ENABLE = 0x00; }

void save_load(void) {
    sram_on();
    memcpy(&st, SRAM_ADDR, sizeof(State));
    sram_off();
    if (st.magic[0] != 'E' || st.magic[1] != 'N' ||
        st.magic[2] != 'J' || st.magic[3] != '4') {
        data_init_defaults();
        return;
    }
    /* sanity */
    if (st.current_scale >= NUM_SCALES) st.current_scale = 0;
    if (st.current_root < 24) st.current_root = 48;
    if (st.current_root > 84) st.current_root = 48;
    if (st.tempo_idx >= NUM_TEMPOS) st.tempo_idx = 3;
    if (st.current_subdiv >= NUM_SUBDIVS) st.current_subdiv = 2;
    if (st.noise_on > 1) st.noise_on = 1;
    if (st.master_vol > 7) st.master_vol = 7;
}
void save_store(void) {
    sram_on();
    memcpy(SRAM_ADDR, &st, sizeof(State));
    sram_off();
}
