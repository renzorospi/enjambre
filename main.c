/*
 * ENJAMBRE — standalone ROM
 * Un arpegiador orgánico para Game Boy.
 *
 * por Renzo Rospigliosi
 */

#include <gb/gb.h>
#include <gb/hardware.h>
#include <gbdk/console.h>
#include <stdio.h>

#include "types.h"
#include "audio.h"
#include "gfx.h"
#include "assets.h"
#include "save.h"
#include "sync.h"
#include "minifont.h"

extern State st;

void enj_enter(void);
void enj_update(uint8_t pressed, uint8_t held);
void enj_draw(void);
void enj_draw_frame(void);

static uint8_t prev_keys = 0;
static uint16_t autosave_ctr = 0;
#define AUTOSAVE_FRAMES (60u * 15u)

/* ---- boot screen -------------------------------------------------- */

/* 16 organismos en óvalo limpio, sin pisar texto.
 * Texto en filas 6, 9, 10, 14 → organismos las evitan. */
#define NUM_ORGS 16
static const uint8_t org_data[NUM_ORGS][4] = {
    /* arco superior */
    { 6, 2, T_CELL_LG, 0},  {10, 1, T_CELL_SM, 1},  {14, 2, T_CELL_LG, 2},
    { 4, 4, T_CELL_SM, 3},  {16, 4, T_CELL_SM, 0},
    /* laterales */
    { 2, 6, T_CELL_LG, 1},  {17, 6, T_CELL_SM, 2},
    { 2, 8, T_CELL_SM, 3},  {17, 8, T_CELL_LG, 0},
    { 2,11, T_CELL_LG, 1},  {17,11, T_CELL_SM, 2},
    /* arco inferior */
    { 3,13, T_CELL_SM, 3},  {17,13, T_CELL_LG, 0},
    { 5,15, T_CELL_LG, 1},  {15,15, T_CELL_SM, 2},
    {10,16, T_CELL_SM, 3},
};

/* Tile IDs para mini-font. Empiezan justo después de los bio-tiles.
 *   139..147 (9)  "RENZO ROSPIGLIOSI "
 *   148..153 (6)  "@RENZOROSPI "
 *   154..159 (6)  "CC BY-SA 4.0"
 *   160..165 (6)  "PRESS START "
 */
#define MF_BASE_L1 139u
#define MF_BASE_L2 148u
#define MF_BASE_L3 154u
#define MF_BASE_PS 160u
#define MF_PS_LEN  6u

static void draw_logo_tiles(void) {
    gfx_tile( 8, 7, T_LOGO_EN);
    gfx_tile( 9, 7, T_LOGO_JA);
    gfx_tile(10, 7, T_LOGO_MB);
    gfx_tile(11, 7, T_LOGO_RE);
}

static void boot_screen(void) {
    uint8_t x, y, i;
    uint16_t f;

    /* fondo limpio — sin bordes, como placa de Petri */
    for (y = 0; y < SCR_H; y++)
        for (x = 0; x < SCR_W; x++)
            gfx_tile(x, y, T_EMPTY);

    /* colocar organismos */
    for (i = 0; i < NUM_ORGS; i++)
        gfx_tile(org_data[i][0], org_data[i][1], org_data[i][2]);

    /* mini-logo: 4 tiles × 32 px, centrado horizontalmente */
    draw_logo_tiles();

    /* créditos en mini-font 4x5 (cadenas de longitud par) */
    mf_puts(6, 10, MF_BASE_L1, "RENZO ROSPIGLIOSI ");
    mf_puts(7, 11, MF_BASE_L2, "@RENZOROSPI ");
    mf_puts(7, 12, MF_BASE_L3, "CC BY-SA 4.0");

    /* PRESS START — fila 14, centrado */
    mf_puts(7, 14, MF_BASE_PS, "PRESS START ");

    /* fade in (todo el contenido ya dibujado) */
    gfx_fade_in();

    /* acorde suave */
    audio_set_p1(0, 8, 0, 6);
    audio_set_p2(1, 6, 0, 6);
    audio_set_wave(1);
    audio_load_wave(3);
    audio_note_wave(48);
    audio_note_p2(55);

    /* animación mientras espera START */
    f = 0;
    while (1) {
        uint8_t k = joypad();
        if (k & J_START) break;

        f++;

        /* parpadeo PRESS START: alternar entre mostrar los tiles
         * y un vacío (T_EMPTY) en las 6 posiciones */
        if ((f & 63) == 0) {
            for (i = 0; i < MF_PS_LEN; i++)
                gfx_tile(7 + i, 14, T_EMPTY);
        } else if ((f & 63) == 32) {
            for (i = 0; i < MF_PS_LEN; i++)
                gfx_tile(7 + i, 14, (uint8_t)(MF_BASE_PS + i));
        }

        /* pulso de organismos por grupo */
        {
            uint8_t phase = (uint8_t)((f >> 5) & 3);
            for (i = 0; i < NUM_ORGS; i++) {
                uint8_t grp = org_data[i][3];
                uint8_t tile;
                if (grp == phase)
                    tile = T_CELL_LG;
                else if (grp == ((phase + 2) & 3))
                    tile = T_CELL_SM;
                else
                    tile = org_data[i][2];
                gfx_tile(org_data[i][0], org_data[i][1], tile);
            }
        }

        /* redibujar logo defensivamente por si algo tocó VRAM */
        draw_logo_tiles();

        wait_vbl_done();
    }

    while (joypad() & J_START) wait_vbl_done();
    gfx_fade_out();

    /* limpiar — sólo tiles de BKG; el juego inicia desde cero */
    for (y = 0; y < SCR_H; y++)
        for (x = 0; x < SCR_W; x++)
            gfx_tile(x, y, T_EMPTY);
}

/* ---- main loop ---------------------------------------------------- */
void main(void) {
    DISPLAY_ON;
    SHOW_BKG;

    gfx_init();
    audio_init();
    save_load();
    audio_set_vca(st.master_vol);
    sync_init();

    boot_screen();

    enj_enter();
    gfx_fade_in();
    /* redibujar el marco tras el fade-in (defensivo: garantiza que
     * los muros laterales e inferior queden visibles). */
    enj_draw_frame();

    prev_keys = joypad();

    while (1) {
        uint8_t k = joypad();
        uint8_t pressed = (uint8_t)(k & ~prev_keys);
        prev_keys = k;

        sync_update();
        enj_update(pressed, k);
        enj_draw();

        if (audio_note_fired) {
            audio_note_fired = 0;
            gfx_flash();
        }

        autosave_ctr++;
        if (autosave_ctr >= AUTOSAVE_FRAMES) {
            autosave_ctr = 0;
            save_store();
        }

        wait_vbl_done();
        gfx_update();
    }
}
