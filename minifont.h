/*
 * ENJAMBRE — mini-font 4x5 px empacado 2 chars por tile (8x8).
 *
 * Diseñado para créditos y textos discretos en el boot screen.
 * Glifos en MAYÚSCULAS + dígitos + símbolos mínimos (-,.,@).
 * Cada glifo ocupa 5 bytes; el nibble alto contiene los 4 bits
 * de pixeles de esa fila.  Para componer un tile, se toma el
 * char izquierdo y se combina con el derecho desplazado 4 bits.
 */
#ifndef ENJAMBRE_MINIFONT_H
#define ENJAMBRE_MINIFONT_H

#include <stdint.h>
#include <gb/gb.h>

/* Indices internos (0 = espacio) */
#define MF_SPACE  0
#define MF_AT     1
#define MF_DASH   2
#define MF_DOT    3
#define MF_0      4
#define MF_4      5
#define MF_A      6
#define MF_B      7
#define MF_C      8
#define MF_E      9
#define MF_G     10
#define MF_I     11
#define MF_L     12
#define MF_N     13
#define MF_O     14
#define MF_P     15
#define MF_R     16
#define MF_S     17
#define MF_T     18
#define MF_Y     19
#define MF_Z     20

#define MF_NUM_GLYPHS 21

/* 5 filas × 4 px (nibble alto). Los glifos se centran verticalmente
 * en un tile de 8 px: fila blanca, 5 filas de glifo, 2 blancas. */
static const uint8_t mf_glyphs[MF_NUM_GLYPHS * 5] = {
    /* SPACE */   0x00, 0x00, 0x00, 0x00, 0x00,
    /* @     */   0x60, 0xB0, 0xB0, 0x80, 0x70,
    /* -     */   0x00, 0x00, 0xF0, 0x00, 0x00,
    /* .     */   0x00, 0x00, 0x00, 0x00, 0x40,
    /* 0     */   0x60, 0x90, 0x90, 0x90, 0x60,
    /* 4     */   0x20, 0x60, 0xA0, 0xF0, 0x20,
    /* A     */   0x60, 0x90, 0xF0, 0x90, 0x90,
    /* B     */   0xE0, 0x90, 0xE0, 0x90, 0xE0,
    /* C     */   0x70, 0x80, 0x80, 0x80, 0x70,
    /* E     */   0xF0, 0x80, 0xE0, 0x80, 0xF0,
    /* G     */   0x70, 0x80, 0xB0, 0x90, 0x60,
    /* I     */   0x40, 0x40, 0x40, 0x40, 0x40,
    /* L     */   0x80, 0x80, 0x80, 0x80, 0xF0,
    /* N     */   0x90, 0xD0, 0xB0, 0x90, 0x90,
    /* O     */   0x60, 0x90, 0x90, 0x90, 0x60,
    /* P     */   0xE0, 0x90, 0xE0, 0x80, 0x80,
    /* R     */   0xE0, 0x90, 0xE0, 0xA0, 0x90,
    /* S     */   0x70, 0x80, 0x60, 0x10, 0xE0,
    /* T     */   0xF0, 0x40, 0x40, 0x40, 0x40,
    /* Y     */   0x90, 0x90, 0x60, 0x20, 0x20,
    /* Z     */   0xF0, 0x10, 0x20, 0x40, 0xF0,
};

/* ASCII → índice de glifo. -1 (0xFF) = no soportado → espacio. */
static uint8_t mf_index(char c) {
    switch (c) {
    case ' ': return MF_SPACE;
    case '@': return MF_AT;
    case '-': return MF_DASH;
    case '.': return MF_DOT;
    case '0': return MF_0;
    case '4': return MF_4;
    case 'A': return MF_A;
    case 'B': return MF_B;
    case 'C': return MF_C;
    case 'E': return MF_E;
    case 'G': return MF_G;
    case 'I': return MF_I;
    case 'L': return MF_L;
    case 'N': return MF_N;
    case 'O': return MF_O;
    case 'P': return MF_P;
    case 'R': return MF_R;
    case 'S': return MF_S;
    case 'T': return MF_T;
    case 'Y': return MF_Y;
    case 'Z': return MF_Z;
    default:  return MF_SPACE;
    }
}

/* Componer un tile (16 bytes, 2bpp idénticos = color 3) a partir
 * de dos chars.  Glifo centrado: filas 1..5 del tile (8 px alto). */
static void mf_compose(uint8_t *dst, char cl, char cr) {
    uint8_t i;
    const uint8_t *gl = &mf_glyphs[mf_index(cl) * 5];
    const uint8_t *gr = &mf_glyphs[mf_index(cr) * 5];

    /* fila 0: blanca */
    dst[0] = 0x00; dst[1] = 0x00;
    /* filas 1..5: glifo */
    for (i = 0; i < 5; i++) {
        uint8_t row = (gl[i] & 0xF0) | ((gr[i] >> 4) & 0x0F);
        dst[2 + i*2]     = row;
        dst[2 + i*2 + 1] = row;
    }
    /* filas 6..7: blancas */
    dst[12] = 0x00; dst[13] = 0x00;
    dst[14] = 0x00; dst[15] = 0x00;
}

/* Dibujar un string en mini-font a partir de (x,y), usando tile
 * IDs consecutivos empezando en base_tile.  Cada tile empaca 2
 * chars.  La longitud del string debe ser par (pad con espacios). */
static void mf_puts(uint8_t x, uint8_t y, uint8_t base_tile, const char *s) {
    uint8_t tile_data[16];
    uint8_t col = x;
    uint8_t t = base_tile;
    while (s[0] && s[1]) {
        mf_compose(tile_data, s[0], s[1]);
        set_bkg_data(t, 1, tile_data);
        set_bkg_tile_xy(col, y, t);
        s += 2;
        col++;
        t++;
    }
}

#endif
