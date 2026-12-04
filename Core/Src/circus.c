#include "circus.h"

/*
 * Entry of the Gladiators (Julius Fučík, 1897), melody only.
 * Written two octaves up so the line sits around 1.6–4 kHz, where this piezo is loud.
 * Halve every pitch below if the top notes come out thin.
 *
 * TICK is one sixteenth note, in milliseconds. Raise it to slow the whole song.
 * TONGUE is the little gap at the end of a note so the next one speaks.
 * Keep TICK larger than TONGUE.
 */

#define TICK   80
#define TONGUE 12

#define G6  1568
#define GS6 1661
#define A6  1760
#define AS6 1865
#define B6  1976
#define C7  2093
#define CS7 2217
#define D7  2349
#define DS7 2489
#define E7  2637
#define F7  2794
#define FS7 2960
#define G7  3136
#define GS7 3322
#define A7  3520
#define AS7 3729
#define B7  3951
#define C8  4186

/* One sixteenth, tongued. */
#define S(hz) { (uint16_t)(hz), (uint16_t)(TICK - TONGUE), (uint16_t)TONGUE }

/* A note of N sixteenths, tongued at the end so the bar still adds up. */
#define H(hz, n) { (uint16_t)(hz), (uint16_t)((n) * TICK - TONGUE), (uint16_t)TONGUE }

/* Silence, in sixteenths. */
#define REST(n) { 0, 0, (uint16_t)((n) * TICK) }

const tone_t circus_theme[] = {
  /* Chromatic climb. This is the part that gives it away. */
  S(G6), S(GS6), S(A6), S(AS6), S(B6),
  S(C7), S(CS7), S(D7), S(DS7), S(E7), S(F7), S(FS7), S(G7),

  /* Sol la ti do, then the turn back down. */
  H(G7, 2), H(A7, 2), H(B7, 2), H(C8, 4),
  S(B7), S(AS7), S(B7), S(AS7), H(A7, 2), H(G7, 2),

  H(G7, 2), H(FS7, 2), H(G7, 2), H(A7, 2),
  S(G7), S(G7), S(GS7), H(G7, 2),

  S(F7), S(FS7), H(E7, 2), H(DS7, 2), H(E7, 2),
  H(G7, 2), S(F7), H(F7, 2),

  H(C7, 2), H(D7, 2), H(G7, 2), S(F7), S(F7),
  H(C7, 2), H(D7, 4),

  /* Same climb, same answer, then the laugh. */
  S(G6), S(GS6), S(A6), S(AS6), S(B6),
  S(C7), S(CS7), S(D7), S(DS7), S(E7), S(F7), S(FS7), S(G7),

  H(G7, 2), H(A7, 2), H(B7, 2), H(C8, 4),
  S(B7), S(AS7), S(B7), S(AS7), H(A7, 2), H(G7, 2),

  H(B7, 2), H(B7, 2), H(B7, 4),
  S(B7), S(B7), S(B7), S(B7), S(B7), S(B7), H(B7, 2),

  H(G7, 2), H(E7, 2), H(C7, 4),
  REST(4),
};

const uint16_t circus_theme_len = (uint16_t)(sizeof circus_theme / sizeof circus_theme[0]);
