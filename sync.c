#include <gb/gb.h>
#include "sync.h"

/* ---- MIDI bytes --------------------------------------------------- */
#define MIDI_CLOCK  0xF8
#define MIDI_START  0xFA
#define MIDI_CONT   0xFB
#define MIDI_STOP   0xFC

/* ---- Estado público ----------------------------------------------- */
volatile uint8_t  sync_mode         = SYNC_DETECT;
volatile uint8_t  sync_active       = 0;
volatile uint8_t  sync_tick         = 0;
volatile uint8_t  sync_clock_active = 0;
volatile uint8_t  sync_note_active  = 0;
volatile uint8_t  sync_last_note    = 0;
volatile uint16_t sync_bpm          = 0;

/* ---- Ring buffer (32 bytes) --------------------------------------- */
#define RB_SIZE 32
static volatile uint8_t rb_data[RB_SIZE];
static volatile uint8_t rb_head = 0;
static volatile uint8_t rb_tail = 0;

static volatile uint8_t tx_busy = 0;

/* ISR debe distinguir: en INTERNAL (sin listen) el byte recibido es
 * basura de nuestra propia transmisión → solo limpia tx_busy.
 * En DETECT / EXTERNAL / INTERNAL+listen, encolamos el byte. */
static volatile uint8_t listening = 1;

/* ---- Parser state ------------------------------------------------- */
static uint8_t  running_status = 0;
static uint8_t  midi_data_need = 0;
static uint8_t  midi_data0     = 0;
static uint8_t  midi_cur_status= 0;

/* ---- Tempo measurement (24 PPQN) ---------------------------------- */
static uint16_t clock_frame_ctr  = 0;
static uint8_t  clock_tick_ctr   = 0;

/* ---- Timing ------------------------------------------------------- */
static uint8_t  tx_pending   = 0;
static uint16_t detect_timer = 0;
static uint16_t timeout_ctr  = 0;

/* listen window en INTERNAL para hot-reconnect */
static uint16_t listen_ctr   = 0;    /* frames desde último ciclo    */
static uint8_t  in_listen    = 0;    /* 1 durante ventana de escucha */
static uint16_t listen_period= 180;  /* ~3s; se randomiza cada ciclo */

#define DETECT_FRAMES   120u
#define TIMEOUT_FRAMES  120u
#define LISTEN_WINDOW    18u   /* 0.3s escuchando (no rompe slave)   */
#define LISTEN_PERIOD   180u   /* ~3s entre ventanas                 */
#define LISTEN_JITTER    90u   /* ±1.5s de jitter pseudo-aleatorio   */
#define TICKS_PER_STEP    6

/* ---- Arm helpers (inline en ISR/main) ----------------------------- */
static void arm_slave(void) {
    listening = 1;
    SB_REG = 0x00;
    SC_REG = 0x80;   /* external clock, wait for bits */
}

/* ---- ISR serial --------------------------------------------------- */
static void serial_isr(void) {
    uint8_t b = SB_REG;

    if (!listening) {
        /* estamos transmitiendo como master: byte recibido = basura */
        tx_busy = 0;
        return;
    }

    /* enqueue */
    {
        uint8_t nh = (uint8_t)((rb_head + 1) & (RB_SIZE - 1));
        if (nh != rb_tail) {
            rb_data[rb_head] = b;
            rb_head = nh;
        }
    }
    arm_slave();   /* re-armar para siguiente byte */
}

/* ---- Init --------------------------------------------------------- */
void sync_init(void) {
    sync_mode         = SYNC_DETECT;
    sync_active       = 0;
    sync_tick         = 0;
    sync_clock_active = 0;
    sync_note_active  = 0;
    sync_last_note    = 0;
    sync_bpm          = 0;

    rb_head = 0; rb_tail = 0;
    tx_busy = 0; tx_pending = 0;
    running_status = 0; midi_data_need = 0; midi_cur_status = 0;
    clock_frame_ctr = 0; clock_tick_ctr = 0;
    detect_timer = 0; timeout_ctr = 0;
    listen_ctr = 0; in_listen = 0; listen_period = LISTEN_PERIOD;

    add_SIO(serial_isr);
    set_interrupts(VBL_IFLAG | SIO_IFLAG);

    arm_slave();
}

/* ---- Forzar re-detect (manual) ----------------------------------- */
void sync_redetect(void) {
    sync_mode    = SYNC_DETECT;
    sync_active  = 0;
    sync_bpm     = 0;
    detect_timer = 0;
    timeout_ctr  = 0;
    in_listen    = 0;
    listen_ctr   = 0;
    tx_pending   = 0;
    running_status = 0; midi_data_need = 0;
    clock_tick_ctr = 0; clock_frame_ctr = 0;
    arm_slave();
}

/* ---- Parser MIDI -------------------------------------------------- */
static void handle_status(uint8_t b) {
    if (b >= 0xF8) {   /* real-time, no rompe running status */
        switch (b) {
            case MIDI_CLOCK:
                sync_tick = 1;
                sync_clock_active = 30;
                clock_tick_ctr++;
                if (sync_mode != SYNC_EXTERNAL) {
                    sync_mode   = SYNC_EXTERNAL;
                    sync_active = 1;
                }
                timeout_ctr = 0;
                break;
            case MIDI_START:
            case MIDI_CONT:
            case MIDI_STOP:
                break;
            default: break;
        }
        return;
    }
    if (b >= 0xF0) {
        running_status = 0; midi_data_need = 0; midi_cur_status = 0;
        return;
    }
    running_status  = b;
    midi_cur_status = b;
    {
        uint8_t msg = (uint8_t)(b & 0xF0);
        midi_data_need = (msg == 0xC0 || msg == 0xD0) ? 1 : 2;
    }
}

static void handle_data(uint8_t b) {
    uint8_t msg;
    if (midi_data_need == 0) {
        if (!running_status) return;
        midi_cur_status = running_status;
        msg = (uint8_t)(running_status & 0xF0);
        midi_data_need = (msg == 0xC0 || msg == 0xD0) ? 1 : 2;
    }
    if (midi_data_need == 2) {
        midi_data0 = b;
        midi_data_need = 1;
        return;
    }
    /* último byte de datos */
    msg = (uint8_t)(midi_cur_status & 0xF0);
    if (msg == 0x90 && b > 0) {
        sync_last_note   = midi_data0;
        sync_note_active = 30;
        if (sync_mode != SYNC_EXTERNAL) {
            sync_mode   = SYNC_EXTERNAL;
            sync_active = 1;
        }
        timeout_ctr = 0;
    }
    midi_data_need = (msg == 0xC0 || msg == 0xD0) ? 1 : 2;
}

static void parse_byte(uint8_t b) {
    if (b & 0x80) handle_status(b);
    else          handle_data(b);
}

static void drain_rx(void) {
    while (rb_tail != rb_head) {
        uint8_t b = rb_data[rb_tail];
        rb_tail = (uint8_t)((rb_tail + 1) & (RB_SIZE - 1));
        if (b == 0xFF) continue;   /* línea idle */
        parse_byte(b);
    }
}

/* ---- Enviar byte como master -------------------------------------- */
static void tx_one(uint8_t b) {
    if (tx_busy) return;
    listening = 0;
    tx_busy   = 1;
    SB_REG    = b;
    SC_REG    = 0x81;   /* internal clock, start */
}

/* ---- LFSR simple para jitter pseudo-random ------------------------ */
static uint16_t jrng = 0xACE1;
static uint16_t next_rng(void) {
    uint16_t b = (uint16_t)(((jrng >> 0) ^ (jrng >> 2) ^ (jrng >> 3) ^ (jrng >> 5)) & 1u);
    jrng = (uint16_t)((jrng >> 1) | (b << 15));
    return jrng;
}

/* ---- Update (1x/frame) -------------------------------------------- */
void sync_update(void) {
    drain_rx();

    if (sync_clock_active) sync_clock_active--;
    if (sync_note_active)  sync_note_active--;

    /* medir BPM cada segundo en SLAVE */
    clock_frame_ctr++;
    if (clock_frame_ctr >= 60) {
        if (sync_mode == SYNC_EXTERNAL && clock_tick_ctr > 0) {
            uint16_t bpm = (uint16_t)clock_tick_ctr * 5u / 2u;
            sync_bpm = bpm;
        } else if (sync_mode != SYNC_EXTERNAL) {
            sync_bpm = 0;
        }
        clock_frame_ctr = 0;
        clock_tick_ctr  = 0;
    }

    /* --- DETECT --- */
    if (sync_mode == SYNC_DETECT) {
        detect_timer++;
        if (detect_timer >= DETECT_FRAMES) {
            sync_mode   = SYNC_INTERNAL;
            sync_active = 0;
            listen_ctr  = 0;
            in_listen   = 0;
            listen_period = LISTEN_PERIOD + (uint16_t)(next_rng() % LISTEN_JITTER);
        }
        return;
    }

    /* --- EXTERNAL: detectar desconexión --- */
    if (sync_mode == SYNC_EXTERNAL) {
        timeout_ctr++;
        if (timeout_ctr >= TIMEOUT_FRAMES) {
            sync_mode   = SYNC_INTERNAL;
            sync_active = 0;
            sync_bpm    = 0;
            listen_ctr  = 0;
            in_listen   = 0;
            listen_period = LISTEN_PERIOD + (uint16_t)(next_rng() % LISTEN_JITTER);
            arm_slave();
        }
        return;
    }

    /* --- INTERNAL (master) ---
     * Alternar ciclos TX + ventana de escucha para hot-reconnect. */
    if (sync_mode == SYNC_INTERNAL) {
        listen_ctr++;

        if (in_listen) {
            /* durante la ventana: slave armado, no transmitir */
            if (listen_ctr >= LISTEN_WINDOW) {
                in_listen  = 0;
                listen_ctr = 0;
                listen_period = LISTEN_PERIOD
                              + (uint16_t)(next_rng() % LISTEN_JITTER);
                /* al salir de listen, si llegó algo nos convertimos en
                 * EXTERNAL automáticamente (lo habrá hecho el parser);
                 * si no, seguimos INTERNAL y reanudamos tx          */
                tx_pending = 0;   /* descartar backlog viejo */
            }
            return;
        }

        /* fuera de listen: enviar ticks pendientes, 1 por frame */
        if (tx_pending > 0) {
            tx_one(MIDI_CLOCK);
            tx_pending--;
        }

        /* al llegar al período, abrir ventana de escucha */
        if (listen_ctr >= listen_period) {
            in_listen  = 1;
            listen_ctr = 0;
            tx_pending = 0;
            arm_slave();
        }
    }
}

/* ---- Queue clocks (master) ---------------------------------------- */
void sync_queue_step(void) {
    if (in_listen) return;
    tx_pending += TICKS_PER_STEP;
    if (tx_pending > 24) tx_pending = 24;
}
