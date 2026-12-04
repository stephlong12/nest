#ifndef GLOBALS_H
#define GLOBALS_H

#include <stdint.h>

/*
 * Countdown knobs, and the timer clock the buzzer divides down.
 * The tune itself is not here. A song is a tone_t list, see circus.c.
 */

extern uint16_t g_countdown_start_s;
extern uint16_t g_countdown_step_ms;

/* TIM3 clock. This board runs the CPU at 16 MHz with the APB prescaler at 1. */
extern uint32_t g_buzzer_timer_hz;

#endif
