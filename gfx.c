#include <gb/gb.h>
#include "gfx.h"
#include "assets.h"

#define PAL_NORMAL  0xE4u
#define PAL_SUBTLE  0xD0u

static uint8_t flash_cnt = 0;

void gfx_init(void) {
    set_bkg_data(128, NUM_BIO_TILES, bio_tiles);
}
void gfx_tile(uint8_t x, uint8_t y, uint8_t tile_idx) {
    set_bkg_tile_xy(x, y, tile_idx);
}
void gfx_flash(void) { flash_cnt = 1; }
void gfx_update(void) {
    if (flash_cnt > 0) { BGP_REG = PAL_SUBTLE; flash_cnt--; }
    else               { BGP_REG = PAL_NORMAL; }
}
/* fade in: white → normal over ~0.5s */
void gfx_fade_in(void) {
    uint8_t i;
    static const uint8_t steps[5] = { 0x00, 0x40, 0x90, 0xD0, 0xE4 };
    for (i = 0; i < 5; i++) {
        BGP_REG = steps[i];
        { uint8_t f; for (f = 0; f < 6; f++) wait_vbl_done(); }
    }
}
/* fade out: normal → white */
void gfx_fade_out(void) {
    uint8_t i;
    static const uint8_t steps[5] = { 0xE4, 0xD0, 0x90, 0x40, 0x00 };
    for (i = 0; i < 5; i++) {
        BGP_REG = steps[i];
        { uint8_t f; for (f = 0; f < 6; f++) wait_vbl_done(); }
    }
}
