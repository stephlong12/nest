#ifndef CLOCK_H
#define CLOCK_H

#include <stdint.h>

/* Counts up from 00:00. The display is hours and minutes. A minute is 60 seconds. */

void clock_init(void);
void clock_poll(void);

/* The dismiss tag silences the tune. The snooze tag schedules it 10 minutes ahead. */
void clock_on_tag(const uint8_t *id, uint8_t len);

#endif
