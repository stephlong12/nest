#include "alarm.h"
#include "buzzer.h"
#include "circus.h"
#include "globals.h"
#include "logger.h"

/*
 * COUNTING walks g_countdown_start_s down to 0, one line per tick ("10s", "9s", ...).
 * RINGING stays on 0 and loops the tune until alarm_on_tag() pulls it back.
 *
 * A tag that is already in the field holds the clock at the start value,
 * so the tune does not run while the checkpoint is present.
 */

typedef enum {
  ALARM_COUNTING = 0,
  ALARM_RINGING
} alarm_state_t;

static alarm_state_t state = ALARM_COUNTING;
static uint16_t seconds_left = 0;
static uint32_t tick_mark_ms = 0;

static void say_seconds(uint16_t seconds)
{
  logUsart("%us\r\n", (unsigned)seconds);
}

void alarm_init(void)
{
  buzzer_init();
  state = ALARM_COUNTING;
  seconds_left = g_countdown_start_s;
  tick_mark_ms = HAL_GetTick();
  say_seconds(seconds_left);

  if (seconds_left == 0U) {
    state = ALARM_RINGING;
    buzzer_play(circus_theme, circus_theme_len, 1);
  }
}

void alarm_on_tag(void)
{
  if ((state == ALARM_RINGING) || (seconds_left != g_countdown_start_s)) {
    buzzer_silence();
    state = ALARM_COUNTING;
    seconds_left = g_countdown_start_s;
    tick_mark_ms = HAL_GetTick();
    say_seconds(seconds_left);
    return;
  }

  /* Still at the start. Keep the second from expiring while the tag is here. */
  buzzer_silence();
  tick_mark_ms = HAL_GetTick();
}

void alarm_poll(void)
{
  uint32_t elapsed;
  uint32_t steps;

  if (state == ALARM_RINGING) {
    buzzer_poll();
    return;
  }

  if (g_countdown_step_ms == 0U) {
    return;
  }

  elapsed = HAL_GetTick() - tick_mark_ms;
  if (elapsed < g_countdown_step_ms) {
    return;
  }

  /* If the reader blocked for several seconds, jump once instead of dumping a burst of lines. */
  steps = elapsed / g_countdown_step_ms;
  tick_mark_ms += steps * g_countdown_step_ms;

  if (steps >= seconds_left) {
    seconds_left = 0U;
  } else {
    seconds_left = (uint16_t)(seconds_left - steps);
  }

  say_seconds(seconds_left);

  if (seconds_left == 0U) {
    state = ALARM_RINGING;
    buzzer_play(circus_theme, circus_theme_len, 1);
  }
}
