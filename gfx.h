#ifndef ENJAMBRE_GFX_H
#define ENJAMBRE_GFX_H
#include <stdint.h>
void gfx_init(void);
void gfx_tile(uint8_t x, uint8_t y, uint8_t tile_idx);
void gfx_flash(void);
void gfx_update(void);
void gfx_fade_in(void);
void gfx_fade_out(void);
#endif
