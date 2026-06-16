#ifndef ENJAMBRE_AUDIO_H
#define ENJAMBRE_AUDIO_H

#include <stdint.h>

extern volatile uint8_t audio_note_fired;

void audio_init(void);
void audio_load_wave(uint8_t idx);

void audio_set_p1(uint8_t duty, uint8_t vol, uint8_t env_dir, uint8_t env_period);
void audio_set_p2(uint8_t duty, uint8_t vol, uint8_t env_dir, uint8_t env_period);
void audio_set_wave(uint8_t volcode);
void audio_set_noise(uint8_t vol, uint8_t env_dir, uint8_t env_period, uint8_t width);

void audio_note_p1(uint8_t midi);
void audio_note_p2(uint8_t midi);
void audio_note_wave(uint8_t midi);
void audio_note_noise(uint8_t midi);
void audio_note(uint8_t ch, uint8_t midi);

void audio_set_vca(uint8_t v);
void audio_all_off(void);

#endif
