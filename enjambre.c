/*
 * ENJAMBRE — arpegiador orgánico con modulador armónico + link sync
 *
 *   D-pad          mover cursor
 *   A              poner boid
 *   B              quitar el más cercano
 *   START          ciclar BPM (modo interno)
 *   SELECT hold    panel armónico:
 *     +UP/DOWN     raíz ±1 semitono
 *     +LEFT/RIGHT  cambiar escala
 *     +A          toggle canal noise
 *     +B          ciclar subdivisión (1/2, 1/4, 1/8, 1/6, 1/16)
 *     +START      forzar re-detección del cable link
 *   SELECT release guardar en SRAM
 *
 * Playhead: barre cada columna horizontal (x=1..SCR_W-2). Al llegar a
 * una columna que tiene boids vivos, suena(n). La distancia entre
 * boids determina el ritmo.
 */

#include <gb/gb.h>
#include <gbdk/console.h>
#include <stdio.h>
#include "types.h"
#include "audio.h"
#include "gfx.h"
#include "assets.h"
#include "scales.h"
#include "save.h"
#include "sync.h"

extern State st;
extern const uint8_t TEMPO_SPEED[];
extern const uint16_t TEMPO_BPM[];
extern const uint8_t SUBDIV_DIV[];
extern const uint8_t SUBDIV_TICKS[];
extern const char * const SUBDIV_NAMES[];

/* ---- escala → MIDI ------------------------------------------------ */
static uint8_t scale_note(uint8_t degree) {
    uint8_t semi;
    uint16_t midi;
    if (degree >= SCALE_LEN) degree = SCALE_LEN - 1;
    semi = scale_degrees[st.current_scale][degree];
    midi = (uint16_t)st.current_root + semi;
    if (midi > 96) midi = 96;
    if (midi < 24) midi = 24;
    return (uint8_t)midi;
}

/* ---- helpers ------------------------------------------------------ */
static int8_t prev_x[ENJ_MAX];
static int8_t prev_y[ENJ_MAX];
static int8_t prev_cx, prev_cy;
static uint8_t prev_playhead = 255;
static uint8_t select_held = 0;
static uint8_t select_dirty = 0;
static uint8_t overlay_active = 0;
static uint8_t chan_rotor = 0;

/* testigos cacheados para detectar cambios */
static uint8_t prev_status_frame = 255;

static uint16_t rng = 0xCAFE;
static uint8_t rng8(void) {
    rng = (uint16_t)(rng * 1103u + 12345u);
    return (uint8_t)(rng >> 8);
}
static uint8_t abs8(int8_t v) { return v < 0 ? (uint8_t)-v : (uint8_t)v; }

static void puts_at(uint8_t x, uint8_t y, const char *s) {
    gotoxy(x, y); while(*s) putchar(*s++);
}

static void put3num(uint8_t x, uint8_t y, uint16_t n) {
    gotoxy(x, y);
    putchar((uint8_t)((n / 100) % 10) + '0');
    putchar((uint8_t)((n / 10) % 10) + '0');
    putchar((uint8_t)(n % 10) + '0');
}

/* nombre corto de nota MIDI (ej. "C3 ", "F#4") */
static void note_name_short(uint8_t midi, char out[3]) {
    uint8_t n  = midi % 12;
    uint8_t oc = midi / 12;
    const char *nn = note_names[n];
    out[0] = nn[0];
    out[1] = nn[1];
    out[2] = '0' + (oc > 9 ? 9 : oc);
}

/* ---- cálculo de velocidad interna por BPM y subdivisión ---------- */
static void recompute_speed(void) {
    uint16_t bpm = TEMPO_BPM[st.tempo_idx];
    uint8_t  div = SUBDIV_DIV[st.current_subdiv];
    /* SUBDIV_DIV = notas por media nota:
     *   1/2=1 1/4=2 1/8=4 1/6=6 1/16=8
     * frames por columna = 7200 / (BPM * div)                     */
    uint16_t f = 7200u / ((uint16_t)bpm * div);
    if (f < 2)   f = 2;
    if (f > 255) f = 255;
    st.speed = (uint8_t)f;
}

/* ---- UI header --------------------------------------------------- */
/*
 * Layout 20 cols:
 *   0-2  modo (DET/MST/SLV)
 *   3    space
 *   4-6  BPM (3 dígitos)
 *   7    space
 *   8-11 subdivisión (4 chars)
 *   12   space
 *   13-14 "N+" / "N-"
 *   15   space
 *   16-18 estado link (LNK / CLK / nota)
 */
static void draw_mode(void) {
    const char *s;
    if      (sync_mode == SYNC_EXTERNAL) s = "SLV";
    else if (sync_mode == SYNC_DETECT)   s = "DET";
    else                                 s = "MST";
    puts_at(0, 0, s);
}

static void draw_bpm(void) {
    uint16_t b;
    if (sync_mode == SYNC_EXTERNAL && sync_bpm > 0) {
        b = sync_bpm;
    } else {
        b = TEMPO_BPM[st.tempo_idx];
    }
    if (b > 999) b = 999;
    put3num(4, 0, b);
}

static void draw_subdiv(void) {
    puts_at(8, 0, SUBDIV_NAMES[st.current_subdiv]);
}

static void draw_noise(void) {
    puts_at(13, 0, st.noise_on ? "N+" : "N-");
}

static void draw_link_status(void) {
    /* prioridad: nota recibida > clock activo > LNK > "   " */
    if (sync_note_active && sync_last_note) {
        char nn[3];
        note_name_short(sync_last_note, nn);
        gotoxy(16, 0);
        putchar(nn[0]); putchar(nn[1]); putchar(nn[2]);
    } else if (sync_clock_active) {
        puts_at(16, 0, "CLK");
    } else if (sync_mode == SYNC_EXTERNAL && sync_active) {
        puts_at(16, 0, "LNK");
    } else {
        puts_at(16, 0, "   ");
    }
}

static void draw_header(void) {
    uint8_t x;
    gotoxy(0, 0);
    for (x = 0; x < SCR_W; x++) putchar(' ');
    draw_mode();
    draw_bpm();
    draw_subdiv();
    draw_noise();
    draw_link_status();
}

/* ---- overlay armónico (fila de abajo) ----------------------------- */
/*
 * "C3 PENTA M  N+ 1/8"
 *  0   3       13 16
 */
static void draw_scale_overlay(void) {
    uint8_t root_note = st.current_root % 12;
    uint8_t octave = st.current_root / 12;
    uint8_t i;

    gotoxy(1, SCR_H - 2);
    for (i = 1; i < SCR_W - 1; i++) putchar(' ');

    /* raíz: "C3 " */
    gotoxy(1, SCR_H - 2);
    { const char *nn = note_names[root_note];
      putchar(nn[0]); putchar(nn[1]); }
    putchar('0' + (octave > 9 ? 9 : octave));
    putchar(' ');

    /* escala: 7 chars */
    { const char *sn = scale_names[st.current_scale];
      while (*sn) putchar(*sn++); }

    /* noise N+/N- */
    puts_at(13, SCR_H - 2, st.noise_on ? "N+" : "N-");

    /* subdivisión */
    puts_at(16, SCR_H - 2, SUBDIV_NAMES[st.current_subdiv]);

    overlay_active = 1;
}

static void clear_scale_overlay(void) {
    uint8_t x, i;
    gotoxy(1, SCR_H - 2);
    for (x = 1; x < SCR_W - 1; x++) putchar(' ');
    for (x = 1; x < SCR_W - 1; x++) gfx_tile(x, SCR_H - 2, T_EMPTY);
    for (i = 0; i < ENJ_MAX; i++) {
        if (st.dots[i].alive && st.dots[i].y == SCR_H - 2)
            gfx_tile((uint8_t)st.dots[i].x, (uint8_t)st.dots[i].y,
                     st.dots[i].anim > 0 ? T_CELL_LG : T_CELL_SM);
    }
    overlay_active = 0;
}

/* ---- recálculo de n_alive ----------------------------------------- */
static void recount_alive(void) {
    uint8_t i, n = 0;
    for (i = 0; i < ENJ_MAX; i++)
        if (st.dots[i].alive) n++;
    st.n_alive = n;
}

/* ---- draw frame --------------------------------------------------- */
void enj_draw_frame(void) {
    uint8_t x, y;
    for (x = 0; x < SCR_W; x++) {
        gfx_tile(x, 1, T_WALL_H);
        gfx_tile(x, SCR_H - 1, T_WALL_H);
    }
    for (y = 2; y < SCR_H - 1; y++) {
        gfx_tile(0, y, T_WALL_V);
        gfx_tile(SCR_W - 1, y, T_WALL_V);
    }
    for (y = 2; y < SCR_H - 1; y++)
        for (x = 1; x < SCR_W - 1; x++) gfx_tile(x, y, T_EMPTY);
}

/* ---- public API --------------------------------------------------- */
void enj_enter(void) {
    uint8_t i;
    audio_all_off();   /* silenciar boot chord antes de iniciar */
    for (i = 0; i < ENJ_MAX; i++) { prev_x[i] = -1; prev_y[i] = -1; }
    prev_cx = -1; prev_cy = -1;
    prev_playhead = 255;
    select_held = 0; select_dirty = 0; overlay_active = 0;
    chan_rotor = 0;
    prev_status_frame = 255;
    recount_alive();
    recompute_speed();
    st.frame_cnt = 0;
    st.sync_tick_cnt = 0;
    if (st.playhead_col < 1 || st.playhead_col > SCR_W - 2) st.playhead_col = 1;

    enj_draw_frame();
    draw_header();

    audio_set_p1(2, 13, 0, 3);
    audio_set_p2(1, 11, 0, 4);
    audio_set_wave(1);
    audio_set_noise(13, 0, 1, 0);
    audio_load_wave(0);
}

static void add_dot(int8_t x, int8_t y) {
    uint8_t i;
    for (i = 0; i < ENJ_MAX; i++)
        if (st.dots[i].alive && st.dots[i].x == x && st.dots[i].y == y) return;
    for (i = 0; i < ENJ_MAX; i++) {
        if (!st.dots[i].alive) {
            st.dots[i].x = x; st.dots[i].y = y;
            st.dots[i].dx = 0; st.dots[i].dy = 0;
            st.dots[i].alive = 1; st.dots[i].anim = 0;
            st.n_alive++;
            return;
        }
    }
}

static void remove_nearest(int8_t cx, int8_t cy) {
    uint8_t i, best = 255; uint16_t best_d = 0xFFFFu;
    for (i = 0; i < ENJ_MAX; i++) {
        if (!st.dots[i].alive) continue;
        { uint16_t d = abs8((int8_t)(st.dots[i].x - cx))
                     + abs8((int8_t)(st.dots[i].y - cy));
          if (d < best_d) { best_d = d; best = i; } }
    }
    if (best != 255) {
        if (prev_x[best] >= 0)
            gfx_tile((uint8_t)prev_x[best], (uint8_t)prev_y[best], T_EMPTY);
        prev_x[best] = -1;
        st.dots[best].alive = 0;
        if (st.n_alive > 0) st.n_alive--;
        if (st.n_alive == 0) audio_all_off();
    }
}

static void drift_step(void) {
    uint8_t i, pick, seen;
    int8_t nx, ny;
    uint8_t r;
    st.drift_cnt++;
    if (st.drift_cnt < 40) return;
    st.drift_cnt = 0;
    if (st.n_alive == 0) return;

    /* elegir un alive al azar */
    pick = (uint8_t)(rng8() % st.n_alive);
    seen = 0;
    for (i = 0; i < ENJ_MAX; i++) {
        if (!st.dots[i].alive) continue;
        if (seen == pick) break;
        seen++;
    }
    if (i >= ENJ_MAX) return;

    nx = st.dots[i].x; ny = st.dots[i].y;
    r = rng8() & 3;
    switch (r) { case 0: nx++; break; case 1: nx--; break;
                 case 2: ny++; break; default: ny--; }
    if (nx >= 1 && nx <= SCR_W - 2 && ny >= 2 && ny <= SCR_H - 2) {
        /* evitar colisión con otro boid */
        uint8_t k;
        for (k = 0; k < ENJ_MAX; k++) {
            if (k == i) continue;
            if (st.dots[k].alive && st.dots[k].x == nx && st.dots[k].y == ny) return;
        }
        st.dots[i].x = nx; st.dots[i].y = ny;
    }
}

/* ---- disparar boids en la columna actual -------------------------- */
static void trigger_column(uint8_t col) {
    uint8_t i, degree, midi, ch;
    for (i = 0; i < ENJ_MAX; i++) {
        if (!st.dots[i].alive) continue;
        if (st.dots[i].x != (int8_t)col) continue;
        degree = (uint8_t)(SCR_H - 2 - st.dots[i].y);
        if (degree >= SCALE_LEN) degree = SCALE_LEN - 1;
        midi = scale_note(degree);
        switch (chan_rotor % 3) {
            case 0:  ch = CH_P1; break;
            case 1:  ch = CH_P2; break;
            default: ch = CH_WAVE;
        }
        audio_note(ch, midi);
        st.dots[i].anim = 4;
        chan_rotor++;
    }
}

/* avanzar playhead una columna y tocar lo que haya */
static void advance_playhead(void) {
    uint8_t wrapped = 0;
    st.playhead_col++;
    if (st.playhead_col > SCR_W - 2) {
        st.playhead_col = 1;
        wrapped = 1;
    }
    trigger_column(st.playhead_col);
    /* noise marca el inicio del ciclo (solo si hay boids activos) */
    if (wrapped && st.noise_on && st.n_alive > 0) {
        audio_note_noise(48);
    }
}

void enj_update(uint8_t pressed, uint8_t held) {
    uint8_t sel_now = (held & J_SELECT) ? 1 : 0;

    /* SELECT soltado → guardar si hubo cambios */
    if (select_held && !sel_now) {
        if (overlay_active) clear_scale_overlay();
        if (select_dirty) { save_store(); select_dirty = 0; }
        select_held = 0;
    }

    /* SELECT sostenido → panel armónico */
    if (sel_now) {
        select_held = 1;
        if (pressed & J_UP) {
            if (st.current_root < 84) st.current_root++;
            select_dirty = 1;
            audio_note_p1(st.current_root);
        }
        if (pressed & J_DOWN) {
            if (st.current_root > 24) st.current_root--;
            select_dirty = 1;
            audio_note_p1(st.current_root);
        }
        if (pressed & J_RIGHT) {
            st.current_scale++;
            if (st.current_scale >= NUM_SCALES) st.current_scale = 0;
            select_dirty = 1;
            audio_note_p1(scale_note(0));
            audio_note_p2(scale_note(2));
        }
        if (pressed & J_LEFT) {
            if (st.current_scale == 0) st.current_scale = NUM_SCALES - 1;
            else st.current_scale--;
            select_dirty = 1;
            audio_note_p1(scale_note(0));
            audio_note_p2(scale_note(2));
        }
        if (pressed & J_A) {
            st.noise_on = st.noise_on ? 0 : 1;
            if (st.noise_on) audio_note_noise(48);
            select_dirty = 1;
            draw_noise();
        }
        if (pressed & J_B) {
            st.current_subdiv++;
            if (st.current_subdiv >= NUM_SUBDIVS) st.current_subdiv = 0;
            recompute_speed();
            st.sync_tick_cnt = 0;
            st.frame_cnt = 0;
            select_dirty = 1;
            draw_subdiv();
        }
        if (pressed & J_START) {
            /* forzar re-detección del link cable */
            sync_redetect();
            draw_mode();
            draw_link_status();
        }
        draw_scale_overlay();
        return;
    }

    /* --- modo normal --- */
    if (pressed & J_LEFT)  { if (st.cx > 1)         st.cx--; }
    if (pressed & J_RIGHT) { if (st.cx < SCR_W - 2) st.cx++; }
    if (pressed & J_UP)    { if (st.cy > 2)         st.cy--; }
    if (pressed & J_DOWN)  { if (st.cy < SCR_H - 2) st.cy++; }

    if (pressed & J_A) {
        add_dot(st.cx, st.cy);
        audio_note_p1(scale_note((uint8_t)(SCR_H - 2 - st.cy)));
    }
    if (pressed & J_B) remove_nearest(st.cx, st.cy);

    if (pressed & J_START) {
        st.tempo_idx++;
        if (st.tempo_idx >= NUM_TEMPOS) st.tempo_idx = 0;
        recompute_speed();
        draw_bpm();
    }

    drift_step();

    /* --- avance del playhead: sync externo o interno --- */
    if (sync_mode == SYNC_EXTERNAL) {
        if (sync_tick) {
            sync_tick = 0;
            st.sync_tick_cnt++;
            if (st.sync_tick_cnt >= SUBDIV_TICKS[st.current_subdiv]) {
                st.sync_tick_cnt = 0;
                advance_playhead();
            }
        }
    } else {
        st.frame_cnt++;
        if (st.frame_cnt >= st.speed) {
            st.frame_cnt = 0;
            advance_playhead();
            if (sync_mode == SYNC_INTERNAL) {
                sync_queue_step();
            }
        }
    }

    /* refrescar header (BPM medido / testigos) — barato */
    draw_mode();
    draw_bpm();
    draw_link_status();
}

/* ---- dibujar playhead en el muro superior ------------------------- */
static void draw_playhead(void) {
    if (prev_playhead == st.playhead_col) return;
    if (prev_playhead >= 1 && prev_playhead <= SCR_W - 2)
        gfx_tile(prev_playhead, 1, T_WALL_H);
    gfx_tile(st.playhead_col, 1, T_WALL_CN);
    prev_playhead = st.playhead_col;
}

void enj_draw(void) {
    uint8_t i;

    for (i = 0; i < ENJ_MAX; i++) {
        if (!st.dots[i].alive) continue;
        if (prev_x[i] >= 0 &&
            (prev_x[i] != st.dots[i].x || prev_y[i] != st.dots[i].y))
            gfx_tile((uint8_t)prev_x[i], (uint8_t)prev_y[i], T_EMPTY);
    }

    if (prev_cx >= 0 && (prev_cx != st.cx || prev_cy != st.cy)) {
        uint8_t found = 0;
        for (i = 0; i < ENJ_MAX; i++) {
            if (st.dots[i].alive && st.dots[i].x == prev_cx && st.dots[i].y == prev_cy) {
                gfx_tile((uint8_t)prev_cx, (uint8_t)prev_cy,
                         st.dots[i].anim > 0 ? T_CELL_LG : T_CELL_SM);
                found = 1; break;
            }
        }
        if (!found) gfx_tile((uint8_t)prev_cx, (uint8_t)prev_cy, T_EMPTY);
    }

    for (i = 0; i < ENJ_MAX; i++) {
        if (st.dots[i].alive) {
            gfx_tile((uint8_t)st.dots[i].x, (uint8_t)st.dots[i].y,
                     st.dots[i].anim > 0 ? T_CELL_LG : T_CELL_SM);
            prev_x[i] = st.dots[i].x; prev_y[i] = st.dots[i].y;
            if (st.dots[i].anim > 0) st.dots[i].anim--;
        } else {
            prev_x[i] = -1; prev_y[i] = -1;
        }
    }

    gfx_tile((uint8_t)st.cx, (uint8_t)st.cy, T_CURSOR);
    prev_cx = st.cx; prev_cy = st.cy;

    draw_playhead();
}
