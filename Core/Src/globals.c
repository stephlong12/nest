#include "globals.h"

/* Seconds left when the clock (re)starts, and how long each tick lasts. */
uint16_t g_countdown_start_s = 10;
uint16_t g_countdown_step_ms = 1000;

uint32_t g_buzzer_timer_hz = 16000000UL;

/* 1000 ms is a real second. Drop this if you want the minutes to roll faster while testing. */
uint16_t g_clock_step_ms = 1000;
uint8_t g_lcd_addr = 0x27;

/* 10 is as bright as the backlight goes. Lower it to dim. */
uint8_t g_lcd_level = 10;

uint16_t g_clock_hold_ms = 2000;
uint16_t g_clock_flash_ms = 500;

/* Test pace: one real second moves the clock by one minute. Set this to 0 for real time. */
uint8_t g_clock_fast = 1;

/* The snooze tag schedules the tune this many minutes ahead on the clock. */
uint8_t g_snooze_minutes = 10;
