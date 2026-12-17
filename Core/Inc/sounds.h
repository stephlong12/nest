#ifndef SOUNDS_H
#define SOUNDS_H

#include <stdint.h>

/*
 * Alarm voices. The first ten are birds, written from the real call
 * (interval, rhythm, and rough pitch) and shifted up where a piezo
 * cannot speak a low hoot. The rest are ordinary alarms.
 */

uint8_t sounds_count(void);
const char *sounds_name(uint8_t index);
uint8_t sounds_is_bird(uint8_t index);

/* loop is nonzero to keep going, which is what a ringing alarm wants. */
void sounds_play(uint8_t index, uint8_t loop);

#endif
