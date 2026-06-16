/*
 * ENJAMBRE — Modulador Armónico
 *
 * LUTs de escalas: cada escala es un array de semitonos relativos
 * a la raíz. El arpegiador indexa por grado (Y del boid) y suma
 * la nota raíz para obtener MIDI absoluto.
 *
 * Cada escala tiene 16 grados (2 octavas+) para cubrir el rango
 * vertical de la pantalla (16 filas jugables: y=2..17).
 * Los grados envuelven por octava naturalmente.
 */
#ifndef ENJAMBRE_SCALES_H
#define ENJAMBRE_SCALES_H

#include <stdint.h>

#define NUM_SCALES    7
#define SCALE_LEN    16   /* grados disponibles (filas de juego) */

/* Nombres cortos para UI (8 chars max) */
static const char * const scale_names[NUM_SCALES] = {
    "PENTA M",  /* pentatónica mayor          */
    "PENTA m",  /* pentatónica menor          */
    "MINOR H",  /* menor armónica             */
    "DORICA ",  /* dórica                     */
    "WHOLE T",  /* tonos enteros              */
    "CROMAT ",  /* cromática                  */
    "MAJOR  ",  /* mayor natural / jónica     */
};

/*
 * scale_degrees[escala][grado] = semitonos desde la raíz.
 *
 * Construcción: se toma el patrón de intervalos de cada escala,
 * se repite ascendiendo por octavas hasta llenar 16 grados.
 *
 * Pentatónica Mayor:   0 2 4 7 9  | +12 +14 +16 +19 +21 | +24 ...
 * Pentatónica Menor:   0 3 5 7 10 | +12 +15 +17 +19 +22 | +24 ...
 * Menor Armónica:      0 2 3 5 7 8 11 | +12 +14 +15 +17 +19 +20 +23 | +24 ...
 * Dórica:              0 2 3 5 7 9 10 | +12 +14 +15 +17 +19 +21 +22 | +24 ...
 * Tonos Enteros:       0 2 4 6 8 10 | +12 +14 +16 +18 +20 +22 | +24 ...
 * Cromática:           0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15
 * Mayor (Jónica):      0 2 4 5 7 9 11 | +12 +14 +16 +17 +19 +21 +23 | +24 ...
 */
static const uint8_t scale_degrees[NUM_SCALES][SCALE_LEN] = {

    /* 0: PENTATÓNICA MAYOR — C D E G A */
    {  0,  2,  4,  7,  9,
      12, 14, 16, 19, 21,
      24, 26, 28, 31, 33, 36 },

    /* 1: PENTATÓNICA MENOR — C Eb F G Bb */
    {  0,  3,  5,  7, 10,
      12, 15, 17, 19, 22,
      24, 27, 29, 31, 34, 36 },

    /* 2: MENOR ARMÓNICA — C D Eb F G Ab B */
    {  0,  2,  3,  5,  7,  8, 11,
      12, 14, 15, 17, 19, 20, 23,
      24, 26 },

    /* 3: DÓRICA — C D Eb F G A Bb */
    {  0,  2,  3,  5,  7,  9, 10,
      12, 14, 15, 17, 19, 21, 22,
      24, 26 },

    /* 4: TONOS ENTEROS — C D E F# G# A# */
    {  0,  2,  4,  6,  8, 10,
      12, 14, 16, 18, 20, 22,
      24, 26, 28, 30 },

    /* 5: CROMÁTICA — todos los semitonos */
    {  0,  1,  2,  3,  4,  5,  6,  7,
       8,  9, 10, 11, 12, 13, 14, 15 },

    /* 6: MAYOR (JÓNICA) — C D E F G A B */
    {  0,  2,  4,  5,  7,  9, 11,
      12, 14, 16, 17, 19, 21, 23,
      24, 26 },
};

/* Nombres de notas para UI de la raíz */
static const char * const note_names[12] = {
    "C ", "C#", "D ", "D#", "E ", "F ",
    "F#", "G ", "G#", "A ", "A#", "B ",
};

#endif
