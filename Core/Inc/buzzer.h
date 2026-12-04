#ifndef BUZZER_H
#define BUZZER_H

#include <stdint.h>
#include "tone.h"

/*
 * Piezo between PC7 (CN10 pin 19) and PC6 (CN10 pin 4).
 * The two pins are always opposite while a note is playing, and both sit low when quiet.
 */

void buzzer_init(void);
void buzzer_silence(void);

/*
 * Play an arbitrary list. Each step is one tone_t.
 * loop is nonzero to start over after the last step, which is what the alarm wants.
 */
void buzzer_play(const tone_t *steps, uint16_t count, uint8_t loop);

/* Advance the score. Call this from the main loop; it does not block. */
void buzzer_poll(void);

#endif
