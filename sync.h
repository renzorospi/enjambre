/*
 * ENJAMBRE — Link Cable Sync
 *
 * Protocolo compatible con Arduinoboy en modo mGB (raw MIDI forwarding)
 * y GB-to-GB.
 *
 * Al arrancar entra en modo DETECT: escucha como slave ~2 seg.
 *   → Si recibe 0xF8 (MIDI clock) → SYNC_EXTERNAL (slave)
 *   → Si timeout sin datos → SYNC_INTERNAL (master, emite clock)
 *
 * Para soportar RECONEXIÓN HOT (desconectar y volver a conectar el
 * cable) en modo INTERNAL el master abre una ventana de escucha cada
 * pocos segundos (offset random). Si durante la ventana recibe un
 * byte MIDI válido, se transforma en SLAVE. Esto también resuelve
 * el caso de que ambas GameBoys arranquen como master (ganan por
 * desfase aleatorio).
 *
 * Parser MIDI lee eventos completos con running status:
 *   0xF8 → clock (24 PPQN)  | 0xFA/FC → start/stop
 *   0x90-0x9F → note on     (testigo visual)
 *
 * Ring buffer de 32 bytes en la ISR para no perder datos.
 */
#ifndef ENJAMBRE_SYNC_H
#define ENJAMBRE_SYNC_H

#include <stdint.h>

#define SYNC_DETECT   0   /* fase de detección (~2 seg) */
#define SYNC_EXTERNAL 1   /* slave: reloj externo       */
#define SYNC_INTERNAL 2   /* master: reloj interno      */

extern volatile uint8_t sync_mode;
extern volatile uint8_t sync_active;  /* link detectado            */

/* tick de 24 PPQN recibido — enjambre.c lo usa para subdivisiones */
extern volatile uint8_t sync_tick;

/* testigos de actividad (frames de decay) */
extern volatile uint8_t sync_clock_active;
extern volatile uint8_t sync_note_active;
extern volatile uint8_t sync_last_note;

/* BPM estimado en SLAVE (ticks/s × 2.5). 0 = aún sin estimar. */
extern volatile uint16_t sync_bpm;

void sync_init(void);

/* Llamar cada frame desde el main loop */
void sync_update(void);

/* Llamar cuando el arpegiador avanza una columna en modo INTERNAL.
 * Encola 6 MIDI clocks para enviar al slave. */
void sync_queue_step(void);

/* Forzar re-detección (p.ej. SELECT+START).
 * Queda armado como slave durante ~2 seg listening. */
void sync_redetect(void);

#endif
