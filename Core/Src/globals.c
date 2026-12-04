#include "globals.h"

/* Seconds left when the clock (re)starts, and how long each tick lasts. */
uint16_t g_countdown_start_s = 10;
uint16_t g_countdown_step_ms = 1000;

uint32_t g_buzzer_timer_hz = 16000000UL;
