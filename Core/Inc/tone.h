#ifndef TONE_H
#define TONE_H

#include <stdint.h>

/*
 * One step of a tune. Three 16-bit fields:
 *   hz          pitch. 0 is a rest (sustain_ms of silence).
 *   sustain_ms  how long that pitch is held.
 *   pause_ms    silence after it, before the next step.
 * A rest can also be hz 0 with the time in pause_ms and sustain_ms 0.
 */

typedef struct {
  uint16_t hz;
  uint16_t sustain_ms;
  uint16_t pause_ms;
} tone_t;

#endif
