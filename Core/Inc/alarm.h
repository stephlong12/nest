#ifndef ALARM_H
#define ALARM_H

/*
 * Two states. COUNTING prints the remaining seconds.
 * RINGING holds the count at 0 and lets the chirp run
 * until a tag shows up.
 */

void alarm_init(void);
void alarm_poll(void);

/* A tag was just activated. Back to the start, and the piezo goes quiet. */
void alarm_on_tag(void);

#endif
