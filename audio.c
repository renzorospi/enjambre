#include <gb/gb.h>
#include "audio.h"

#define NUM_WAVES 4
static const uint8_t wave_tables[NUM_WAVES][16] = {
    /* TRI */ { 0x01,0x23,0x45,0x67,0x89,0xAB,0xCD,0xEF,
                0xFE,0xDC,0xBA,0x98,0x76,0x54,0x32,0x10 },
    /* SAW */ { 0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,
                0x88,0x99,0xAA,0xBB,0xCC,0xDD,0xEE,0xFF },
    /* SQR */ { 0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
                0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00 },
    /* BEL */ { 0x8A,0xCD,0xEF,0xFE,0xDC,0xBA,0x97,0x53,
                0x20,0x13,0x47,0x8A,0xCB,0xA8,0x64,0x21 },
};

volatile uint8_t audio_note_fired = 0;

static const uint16_t midi_to_gb[] = {
       44,  156,  262,  363,  457,  547,  631,  710,  786,  854,  923,  986,
     1046, 1102, 1155, 1205, 1253, 1297, 1339, 1379, 1417, 1452, 1486, 1517,
     1546, 1575, 1602, 1627, 1650, 1673, 1694, 1714, 1732, 1750, 1767, 1783,
     1798, 1812, 1825, 1837, 1849, 1860, 1871, 1881, 1890, 1899, 1907, 1915,
     1923, 1930, 1936, 1943, 1949, 1954, 1959, 1964, 1969, 1974, 1978, 1982,
     1985, 1988, 1992, 1995, 1998, 2001, 2004, 2006, 2009, 2011, 2013, 2015,
     2017
};
static const uint8_t duty_bits[4] = { 0x00, 0x40, 0x80, 0xC0 };

static uint8_t p1_duty=2, p1_vol=15, p1_edir=0, p1_eper=3;
static uint8_t p2_duty=1, p2_vol=15, p2_edir=0, p2_eper=3;
static uint8_t w3_volcode=1;
static uint8_t n4_vol=15, n4_edir=0, n4_eper=2, n4_width=0;
static uint8_t vca = 7;

static uint16_t midi_freq(uint8_t midi) {
    if (midi < 24) midi = 24;
    if (midi > 96) midi = 96;
    return midi_to_gb[midi - 24];
}

static uint8_t env_byte_vca(uint8_t vol, uint8_t dir, uint8_t base_period) {
    uint8_t sp = (vca >= 7) ? base_period
                            : (uint8_t)((uint16_t)base_period * vca / 7u);
    return (uint8_t)((vol << 4) | (dir ? 0x08 : 0x00) | (sp & 0x07));
}

void audio_init(void) {
    NR52_REG = 0x80;
    NR51_REG = 0xFF;
    NR50_REG = 0x77;
    audio_load_wave(0);
}

void audio_load_wave(uint8_t idx) {
    uint8_t i;
    if (idx >= NUM_WAVES) idx = 0;
    NR30_REG = 0x00;
    for (i = 0; i < 16; i++) ((uint8_t*)0xFF30)[i] = wave_tables[idx][i];
    /* DAC se queda apagado — audio_note_wave lo enciende al disparar */
}

void audio_set_vca(uint8_t v) {
    vca = v & 7;
    NR50_REG = (uint8_t)((vca << 4) | vca);
}

void audio_set_p1(uint8_t d, uint8_t v, uint8_t ed, uint8_t ep)
    { p1_duty=d&3; p1_vol=v&15; p1_edir=ed&1; p1_eper=ep&7; }
void audio_set_p2(uint8_t d, uint8_t v, uint8_t ed, uint8_t ep)
    { p2_duty=d&3; p2_vol=v&15; p2_edir=ed&1; p2_eper=ep&7; }
void audio_set_wave(uint8_t vc) { w3_volcode = vc & 3; }
void audio_set_noise(uint8_t v, uint8_t ed, uint8_t ep, uint8_t w)
    { n4_vol=v&15; n4_edir=ed&1; n4_eper=ep&7; n4_width=w&1; }

void audio_note_p1(uint8_t midi) {
    uint16_t f = midi_freq(midi);
    NR10_REG = 0x00;
    NR11_REG = duty_bits[p1_duty];
    NR12_REG = env_byte_vca(p1_vol, p1_edir, p1_eper);
    NR13_REG = (uint8_t)(f & 0xFF);
    NR14_REG = 0x80 | (uint8_t)((f >> 8) & 0x07);
    audio_note_fired = 1;
}
void audio_note_p2(uint8_t midi) {
    uint16_t f = midi_freq(midi);
    NR21_REG = duty_bits[p2_duty];
    NR22_REG = env_byte_vca(p2_vol, p2_edir, p2_eper);
    NR23_REG = (uint8_t)(f & 0xFF);
    NR24_REG = 0x80 | (uint8_t)((f >> 8) & 0x07);
    audio_note_fired = 1;
}
void audio_note_wave(uint8_t midi) {
    uint16_t f;
    if (midi >= 36) f = midi_to_gb[(midi - 12) - 24];
    else            f = midi_freq(midi);
    NR30_REG = 0x80; NR31_REG = 0x00;
    NR32_REG = (uint8_t)(w3_volcode << 5);
    NR33_REG = (uint8_t)(f & 0xFF);
    NR34_REG = 0x80 | (uint8_t)((f >> 8) & 0x07);
    audio_note_fired = 1;
}
void audio_note_noise(uint8_t midi) {
    uint8_t shift, div, w, reg;
    if (midi < 48) { shift=5; div=4; w=0; }
    else if (midi < 60) { shift=3; div=2; w=1; }
    else { shift=1; div=0; w=n4_width; }
    reg = (uint8_t)((shift << 4) | (w ? 0x08 : 0x00) | (div & 0x07));
    NR41_REG = 0x00;
    NR42_REG = env_byte_vca(n4_vol, n4_edir, n4_eper);
    NR43_REG = reg; NR44_REG = 0x80;
    audio_note_fired = 1;
}
void audio_note(uint8_t ch, uint8_t midi) {
    switch (ch) {
        case 0: audio_note_p1(midi); break;
        case 1: audio_note_p2(midi); break;
        case 2: audio_note_wave(midi); break;
        case 3: audio_note_noise(midi); break;
    }
}
void audio_all_off(void) {
    NR12_REG = 0x00; NR14_REG = 0x80;   /* P1: vol=0, trigger */
    NR22_REG = 0x00; NR24_REG = 0x80;   /* P2: vol=0, trigger */
    NR30_REG = 0x00; NR32_REG = 0x00;   /* Wave: DAC off, vol=0 */
    NR42_REG = 0x00; NR44_REG = 0x80;   /* Noise: vol=0, trigger */
    /* NR30 se deja a 0 — audio_note_wave lo activa cuando sea necesario */
}
