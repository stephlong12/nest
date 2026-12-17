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

/* How long one second of the displayed clock lasts, and the LCD's I2C address. */
extern uint16_t g_clock_step_ms;
extern uint8_t g_lcd_addr;

/* Backlight level, 0 off through 10 full. The contrast screw still sets the digit darkness. */
extern uint8_t g_lcd_level;

/* Hold the set button this long to change field. The flashing digits blink at this rate. */
extern uint16_t g_clock_hold_ms;
extern uint16_t g_clock_flash_ms;

/* 1: each tick adds a minute, for testing. 0: each tick is one second. */
extern uint8_t g_clock_fast;

/* Minutes added when the snooze tag is read. */
extern uint8_t g_snooze_minutes;

#endif
