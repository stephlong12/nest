#include "buzzer.h"
#include "clock.h"
#include "globals.h"
#include "lcd.h"
#include "main.h"
#include "sounds.h"

/*
 * Count-up clock on the LCD, HH:MM.
 * The set button is PC5, CN10 pin 6. One track of the switch goes to 5 V,
 * the other track goes to this pin. Pressed means the pin reads high.
 *
 * Same gesture as a bedside alarm clock:
 *   hold 2 seconds  -> hours flash, "TIME SET" shows
 *   turn the dial   -> raise or lower the flashing number, wrapping
 *   tap             -> minutes flash
 *   turn the dial   -> raise or lower the minutes
 *   tap             -> back to running, seconds start over
 * The count stays put while a field is flashing.
 */

#define SET_PIN 5U
#define ALARM_PIN 12U
/* Shaft switch of the PEC12R. PB11, CN10 pin 18. Press brings the pin high. */
#define SOUND_PIN 11U

typedef enum {
  MODE_RUN = 0,
  MODE_SET_HOUR,
  MODE_SET_MIN,
  MODE_ALM_HOUR,
  MODE_ALM_MIN,
  MODE_SOUND
} mode_t;

static uint8_t hours = 0;
static uint8_t minutes = 0;
static uint8_t seconds = 0;
static uint8_t alarm_hours = 0;
static uint8_t alarm_minutes = 1;
static uint8_t alarm_latched = 0;
static uint8_t snoozed = 0;
static uint8_t snooze_hours = 0;
static uint8_t snooze_minutes = 0;
static uint8_t snooze_latched = 0;
static uint8_t drawn_snoozed = 0xFFU;
static uint8_t last_tag[8];
static uint8_t last_tag_len = 0;
static uint32_t last_tag_ms = 0;
static uint32_t tick_mark_ms = 0;

static mode_t mode = MODE_RUN;
static uint8_t held = 0;
static uint8_t hold_fired = 0;
static uint32_t held_since_ms = 0;
static uint8_t alm_held = 0;
static uint8_t alm_hold_fired = 0;
static uint32_t alm_held_since_ms = 0;
static volatile uint8_t snd_event = 0;
static uint32_t snd_edge_ms = 0;
static uint8_t sound_index = 0;
static uint8_t sound_glyphs = 0xFFU;
static volatile uint8_t enc_last = 0;
static volatile int8_t enc_count = 0;
static volatile int16_t enc_steps = 0;
static volatile uint8_t enc_live = 1;

static uint8_t blink_on = 1;
static uint32_t blink_mark_ms = 0;
static uint8_t drawn_mode = 0xFFU;
static uint8_t drawn_blink = 0xFFU;
static uint8_t drawn_minutes = 0xFFU;
static uint8_t drawn_hours = 0xFFU;

static void button_init(void)
{
  RCC->IOPENR |= RCC_IOPENR_GPIOCEN;
  (void)RCC->IOPENR;

  GPIOC->MODER &= ~(3UL << (SET_PIN * 2U));
  /* Pull down, so an open switch sits at ground and a press to 5 V reads high. */
  GPIOC->PUPDR = (GPIOC->PUPDR & ~(3UL << (SET_PIN * 2U))) | (2UL << (SET_PIN * 2U));

  /* Encoder A is PC9, B is PC8. Both edges interrupt, so a fast spin is not missed. */
  {
    GPIO_InitTypeDef gpio = {0};

    gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    gpio.Mode = GPIO_MODE_IT_RISING_FALLING;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOC, &gpio);
  }
  enc_last = (uint8_t)((((GPIOC->IDR >> 9) & 1UL) << 1) | ((GPIOC->IDR >> 8) & 1UL));
  enc_count = 0;
  enc_steps = 0;

  /* Alarm button, PB12. Same idea as the time button: press brings the pin high. */
  RCC->IOPENR |= RCC_IOPENR_GPIOBEN;
  GPIOB->MODER &= ~(3UL << (ALARM_PIN * 2U));
  GPIOB->PUPDR = (GPIOB->PUPDR & ~(3UL << (ALARM_PIN * 2U))) | (2UL << (ALARM_PIN * 2U));

  /*
   * Dial button, PB11. Same electrical idea as the other two buttons:
   * the chip pulls the pin down, and a press to 5 V reads high.
   * The edge is caught here because the NFC reader blocks the main loop
   * longer than a tap, and pin 9 is already the encoder interrupt.
   */
  {
    GPIO_InitTypeDef gpio = {0};

    gpio.Pin = GPIO_PIN_11;
    gpio.Mode = GPIO_MODE_IT_RISING;
    gpio.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(GPIOB, &gpio);
  }
}

static uint8_t pin_high(GPIO_TypeDef *port, uint8_t pin)
{
  return (port->IDR & (1UL << pin)) != 0U;
}

/*
 * Each digit is 3 columns wide and both rows tall.
 * The eight custom characters are the corners and bars those digits are built from.
 * Columns 13-15 stay free for a short label, so an alarm-set label can use the same spot later.
 */
static const uint8_t big_glyph[8][8] = {
  { 0x07, 0x0F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F },
  { 0x1F, 0x1F, 0x1F, 0x00, 0x00, 0x00, 0x00, 0x00 },
  { 0x1C, 0x1E, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F },
  { 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x0F, 0x07 },
  { 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F, 0x1F, 0x1F },
  { 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1E, 0x1C },
  { 0x1F, 0x1F, 0x1F, 0x00, 0x00, 0x00, 0x1F, 0x1F },
  { 0x00, 0x0E, 0x1F, 0x1F, 0x1F, 0x1F, 0x0E, 0x00 }
};

/* 255 means a blank cell. Top row, then bottom row, three cells each. */
static const uint8_t big_digit[10][6] = {
  { 0, 1, 2,  3, 4, 5 },
  { 255, 255, 2,  255, 255, 5 },
  { 6, 6, 2,  3, 4, 4 },
  { 6, 6, 2,  4, 4, 5 },
  { 3, 4, 2,  255, 255, 5 },
  { 0, 6, 6,  4, 4, 5 },
  { 0, 6, 6,  3, 4, 5 },
  { 1, 1, 2,  255, 255, 5 },
  { 0, 6, 2,  3, 4, 5 },
  { 0, 6, 2,  255, 4, 5 }
};

static void load_glyphs(void)
{
  uint8_t i;

  for (i = 0U; i < 8U; i++) {
    lcd_define_char(i, big_glyph[i]);
  }
}

/*
 * Two frames of a 10 by 16 picture. Slots 0-3 are frame A, 4-7 are frame B.
 * Each frame is top-left, top-right, bottom-left, bottom-right.
 * Bit 4 of a row is the left pixel.
 */
static const uint8_t bird_glyph[8][8] = {
  { 0x02, 0x07, 0x0F, 0x0E, 0x04, 0x04, 0x04, 0x00 },
  { 0x00, 0x10, 0x1E, 0x1F, 0x1E, 0x0C, 0x00, 0x00 },
  { 0x04, 0x04, 0x0A, 0x11, 0x00, 0x00, 0x00, 0x00 },
  { 0x00, 0x00, 0x04, 0x0E, 0x1F, 0x0E, 0x04, 0x00 },
  { 0x06, 0x0F, 0x0E, 0x04, 0x04, 0x04, 0x04, 0x00 },
  { 0x00, 0x1F, 0x1E, 0x1C, 0x08, 0x00, 0x00, 0x00 },
  { 0x04, 0x04, 0x0A, 0x11, 0x00, 0x00, 0x00, 0x00 },
  { 0x00, 0x04, 0x0E, 0x1F, 0x0E, 0x04, 0x00, 0x00 }
};

static const uint8_t tone_glyph[8][8] = {
  { 0x01, 0x03, 0x07, 0x07, 0x07, 0x03, 0x01, 0x00 },
  { 0x00, 0x08, 0x04, 0x02, 0x04, 0x08, 0x00, 0x00 },
  { 0x04, 0x0E, 0x1F, 0x0E, 0x04, 0x04, 0x04, 0x00 },
  { 0x00, 0x00, 0x00, 0x0E, 0x0E, 0x0E, 0x0E, 0x00 },
  { 0x01, 0x03, 0x07, 0x07, 0x07, 0x03, 0x01, 0x00 },
  { 0x10, 0x08, 0x04, 0x02, 0x04, 0x08, 0x10, 0x00 },
  { 0x04, 0x0E, 0x1F, 0x0E, 0x04, 0x04, 0x04, 0x00 },
  { 0x0E, 0x0E, 0x0E, 0x0E, 0x00, 0x00, 0x00, 0x00 }
};

static void load_sound_glyphs(uint8_t bird)
{
  const uint8_t (*table)[8] = (bird != 0U) ? bird_glyph : tone_glyph;
  uint8_t i;

  for (i = 0U; i < 8U; i++) {
    lcd_define_char(i, table[i]);
  }
  sound_glyphs = bird;
}

static void put_cell(uint8_t row, uint8_t col, uint8_t cell)
{
  if (cell == 255U) {
    lcd_write_at(row, col, (uint8_t)' ');
  } else {
    lcd_write_at(row, col, cell);
  }
}

static void draw_digit(uint8_t col, uint8_t value, uint8_t visible)
{
  uint8_t i;

  if (visible == 0U) {
    lcd_puts_at(0, col, "   ");
    lcd_puts_at(1, col, "   ");
    return;
  }

  for (i = 0U; i < 3U; i++) {
    put_cell(0, (uint8_t)(col + i), big_digit[value][i]);
    put_cell(1, (uint8_t)(col + i), big_digit[value][i + 3U]);
  }
}

static void draw_sound(void)
{
  char line[11];
  const char *name = sounds_name(sound_index);
  uint8_t count = sounds_count();
  uint8_t n = (uint8_t)(sound_index + 1U);
  uint8_t i;
  uint8_t frame = (blink_on != 0U) ? 0U : 4U;

  for (i = 0U; i < 10U; i++) {
    line[i] = (name[i] == '\0') ? ' ' : name[i];
  }
  line[10] = '\0';

  lcd_write_at(0, 0, frame);
  lcd_write_at(0, 1, (uint8_t)(frame + 1U));
  lcd_write_at(1, 0, (uint8_t)(frame + 2U));
  lcd_write_at(1, 1, (uint8_t)(frame + 3U));
  lcd_puts_at(0, 3, line);
  lcd_puts_at(0, 13, "SND");

  line[0] = (char)('0' + (n / 10U));
  line[1] = (char)('0' + (n % 10U));
  line[2] = '/';
  line[3] = (char)('0' + (count / 10U));
  line[4] = (char)('0' + (count % 10U));
  line[5] = ' ';
  if (sounds_is_bird(sound_index) != 0U) {
    line[6] = 'B';
    line[7] = 'I';
    line[8] = 'R';
    line[9] = 'D';
  } else {
    line[6] = 'B';
    line[7] = 'E';
    line[8] = 'E';
    line[9] = 'P';
  }
  line[10] = '\0';
  lcd_puts_at(1, 3, line);
  lcd_puts_at(1, 13, "SET");
}

static void draw(void)
{
  uint8_t show_hours = 1U;
  uint8_t show_minutes = 1U;
  uint8_t disp_h = hours;
  uint8_t disp_m = minutes;
  uint8_t editing_alarm = (uint8_t)((mode == MODE_ALM_HOUR) || (mode == MODE_ALM_MIN));

  if (mode == MODE_SOUND) {
    if (sound_glyphs != sounds_is_bird(sound_index)) {
      load_sound_glyphs(sounds_is_bird(sound_index));
    }
    draw_sound();
    drawn_mode = (uint8_t)mode;
    drawn_blink = blink_on;
    drawn_minutes = minutes;
    drawn_hours = hours;
    drawn_snoozed = snoozed;
    return;
  }

  if (editing_alarm != 0U) {
    disp_h = alarm_hours;
    disp_m = alarm_minutes;
  }
  if (((mode == MODE_SET_HOUR) || (mode == MODE_ALM_HOUR)) && (blink_on == 0U)) {
    show_hours = 0U;
  }
  if (((mode == MODE_SET_MIN) || (mode == MODE_ALM_MIN)) && (blink_on == 0U)) {
    show_minutes = 0U;
  }

  draw_digit(0, (uint8_t)(disp_h / 10U), show_hours);
  draw_digit(3, (uint8_t)(disp_h % 10U), show_hours);
  lcd_write_at(0, 6, 7U);
  lcd_write_at(1, 6, 7U);
  draw_digit(7, (uint8_t)(disp_m / 10U), show_minutes);
  draw_digit(10, (uint8_t)(disp_m % 10U), show_minutes);

  if ((mode == MODE_SET_HOUR) || (mode == MODE_SET_MIN)) {
    lcd_puts_at(0, 13, "TIM");
    lcd_puts_at(1, 13, "SET");
  } else if ((mode == MODE_ALM_HOUR) || (mode == MODE_ALM_MIN)) {
    lcd_puts_at(0, 13, "ALM");
    lcd_puts_at(1, 13, "SET");
  } else if (snoozed != 0U) {
    lcd_puts_at(0, 13, "SNO");
    lcd_puts_at(1, 13, "OZE");
  } else {
    lcd_puts_at(0, 13, "   ");
    lcd_puts_at(1, 13, "   ");
  }

  drawn_mode = (uint8_t)mode;
  drawn_blink = blink_on;
  drawn_minutes = minutes;
  drawn_hours = hours;
  drawn_snoozed = snoozed;
}

static void enter_mode(mode_t next)
{
  mode_t previous = mode;

  mode = next;
  blink_on = 1U;
  blink_mark_ms = HAL_GetTick();
  if (next == MODE_RUN) {
    if (previous != MODE_SOUND) {
      seconds = 0;
      tick_mark_ms = HAL_GetTick();
    }
    load_glyphs();
    sound_glyphs = 0xFFU;
  }
  if (next == MODE_SOUND) {
    sound_glyphs = 0xFFU;
  }
  enc_live = 1U;
  enc_count = 0;
  draw();
}

static void on_time_hold(void)
{
  if (mode == MODE_RUN) {
    enter_mode(MODE_SET_HOUR);
  }
}

static void on_time_tap(void)
{
  if (mode == MODE_SET_HOUR) {
    enter_mode(MODE_SET_MIN);
  } else if (mode == MODE_SET_MIN) {
    enter_mode(MODE_RUN);
  }
}

static void on_alarm_hold(void)
{
  if ((mode == MODE_RUN) || (mode == MODE_SET_HOUR) || (mode == MODE_SET_MIN)) {
    enter_mode(MODE_ALM_HOUR);
  }
}

static void on_sound_press(void)
{
  if (mode == MODE_RUN) {
    enter_mode(MODE_SOUND);
    sounds_play(sound_index, 0U);
  } else if (mode == MODE_SOUND) {
    buzzer_silence();
    enter_mode(MODE_RUN);
  }
}

static void on_alarm_tap(void)
{
  if (mode == MODE_ALM_HOUR) {
    enter_mode(MODE_ALM_MIN);
  } else if (mode == MODE_ALM_MIN) {
    enter_mode(MODE_RUN);
  }
}

static void add_field(uint8_t *value, uint8_t span, int16_t delta)
{
  int16_t next = (int16_t)(*value) + delta;
  int16_t mod = (int16_t)span;

  next %= mod;
  if (next < 0) {
    next = (int16_t)(next + mod);
  }
  *value = (uint8_t)next;
}

static void apply_steps(int16_t delta)
{
  if (delta == 0) {
    return;
  }
  if (mode == MODE_RUN) {
    int16_t level = (int16_t)g_lcd_level + delta;

    if (level < 0) {
      level = 0;
    } else if (level > 10) {
      level = 10;
    }
    g_lcd_level = (uint8_t)level;
    return;
  }
  if (mode == MODE_SET_HOUR) {
    add_field(&hours, 24U, delta);
  } else if (mode == MODE_SET_MIN) {
    add_field(&minutes, 60U, delta);
  } else   if (mode == MODE_ALM_HOUR) {
    add_field(&alarm_hours, 24U, delta);
  } else if (mode == MODE_ALM_MIN) {
    add_field(&alarm_minutes, 60U, delta);
  } else if (mode == MODE_SOUND) {
    add_field(&sound_index, sounds_count(), delta);
    sounds_play(sound_index, 0U);
    draw();
    return;
  } else {
    return;
  }

  blink_on = 1U;
  blink_mark_ms = HAL_GetTick();
  draw();
}

/*
 * Runs from the pin interrupt. One full quadrature cycle is one detent.
 * Steps are only counted here. The display is updated later from the main loop.
 */
static void encoder_on_edge(uint16_t GPIO_Pin)
{
  static const int8_t table[16] = {
    0, -1, 1, 0,
    1, 0, 0, -1,
    -1, 0, 0, 1,
    0, 1, -1, 0
  };
  uint8_t cur;
  uint8_t idx;

  if ((GPIO_Pin != GPIO_PIN_8) && (GPIO_Pin != GPIO_PIN_9)) {
    return;
  }

  cur = (uint8_t)((((GPIOC->IDR >> 9) & 1UL) << 1) | ((GPIOC->IDR >> 8) & 1UL));
  idx = (uint8_t)((enc_last << 2) | cur);
  enc_last = cur;

  if (enc_live == 0U) {
    enc_count = 0;
    return;
  }

  enc_count = (int8_t)(enc_count + table[idx]);
  if (enc_count >= 4) {
    enc_count = 0;
    if (enc_steps < 300) {
      enc_steps++;
    }
  } else if (enc_count <= -4) {
    enc_count = 0;
    if (enc_steps > -300) {
      enc_steps--;
    }
  }
}

void HAL_GPIO_EXTI_Rising_Callback(uint16_t GPIO_Pin)
{
  uint32_t now;

  if (GPIO_Pin == GPIO_PIN_11) {
    now = HAL_GetTick();
    if ((now - snd_edge_ms) >= 40U) {
      snd_edge_ms = now;
      snd_event = 1U;
    }
    return;
  }
  encoder_on_edge(GPIO_Pin);
}

void HAL_GPIO_EXTI_Falling_Callback(uint16_t GPIO_Pin)
{
  encoder_on_edge(GPIO_Pin);
}

static void take_encoder_steps(void)
{
  int16_t steps;

  __disable_irq();
  steps = enc_steps;
  enc_steps = 0;
  __enable_irq();
  apply_steps(steps);
}

static void poll_one_button(uint32_t now, uint8_t down, uint8_t *held_flag,
                            uint8_t *fired, uint32_t *since,
                            void (*on_hold)(void), void (*on_release)(void))
{
  uint16_t hold_ms = g_clock_hold_ms;

  if (hold_ms == 0U) {
    hold_ms = 2000U;
  }

  if (down != 0U) {
    if (*held_flag == 0U) {
      *held_flag = 1U;
      *fired = 0U;
      *since = now;
    } else if ((*fired == 0U) && ((now - *since) >= hold_ms)) {
      *fired = 1U;
      on_hold();
    }
    return;
  }

  if (*held_flag == 0U) {
    return;
  }
  if ((*fired == 0U) && ((now - *since) >= 40U)) {
    on_release();
  }
  *held_flag = 0U;
}

static void poll_blink(uint32_t now)
{
  uint16_t flash_ms = g_clock_flash_ms;

  if (mode == MODE_RUN) {
    blink_on = 1U;
    return;
  }
  if (flash_ms == 0U) {
    blink_on = 1U;
    return;
  }
  if ((now - blink_mark_ms) < flash_ms) {
    return;
  }
  blink_mark_ms = now;
  blink_on = (uint8_t)!blink_on;
}

void clock_init(void)
{
  lcd_init();
  load_glyphs();
  button_init();
  hours = 0;
  minutes = 0;
  seconds = 0;
  tick_mark_ms = HAL_GetTick();
  blink_mark_ms = tick_mark_ms;
  mode = MODE_RUN;
  draw();
}

void clock_poll(void)
{
  uint32_t now = HAL_GetTick();

  poll_one_button(now, pin_high(GPIOC, SET_PIN), &held, &hold_fired, &held_since_ms,
                  on_time_hold, on_time_tap);
  poll_one_button(now, pin_high(GPIOB, ALARM_PIN), &alm_held, &alm_hold_fired,
                  &alm_held_since_ms, on_alarm_hold, on_alarm_tap);
  if (snd_event != 0U) {
    snd_event = 0U;
    on_sound_press();
  }
  take_encoder_steps();
  buzzer_poll();
  poll_blink(now);

  /* Time-set freezes the clock. Alarm-set leaves it running behind the display. */
  if ((mode == MODE_RUN) || (mode == MODE_SOUND) ||
      (mode == MODE_ALM_HOUR) || (mode == MODE_ALM_MIN)) {
    if ((g_clock_step_ms != 0U) && ((now - tick_mark_ms) >= g_clock_step_ms)) {
      tick_mark_ms += g_clock_step_ms;
      if (g_clock_fast != 0U) {
        minutes++;
      } else {
        seconds++;
        if (seconds >= 60U) {
          seconds = 0;
          minutes++;
        }
      }
      if (minutes >= 60U) {
        minutes = 0;
        hours++;
        if (hours >= 24U) {
          hours = 0;
        }
      }
    }
  }

  if (mode == MODE_RUN) {
    if ((hours == alarm_hours) && (minutes == alarm_minutes)) {
      if (alarm_latched == 0U) {
        alarm_latched = 1U;
        sounds_play(sound_index, 1U);
      }
    } else {
      alarm_latched = 0U;
    }

    if ((snoozed != 0U) && (hours == snooze_hours) && (minutes == snooze_minutes)) {
      if (snooze_latched == 0U) {
        snooze_latched = 1U;
        sounds_play(sound_index, 1U);
      }
    } else {
      snooze_latched = 0U;
    }
  }

  if ((drawn_mode != (uint8_t)mode) || (drawn_blink != blink_on) ||
      (drawn_minutes != minutes) || (drawn_hours != hours) ||
      (drawn_snoozed != snoozed)) {
    draw();
  }
}

static uint8_t same_id(const uint8_t *id, uint8_t len, const uint8_t *want, uint8_t want_len)
{
  uint8_t i;

  if (len != want_len) {
    return 0U;
  }
  for (i = 0U; i < len; i++) {
    if (id[i] != want[i]) {
      return 0U;
    }
  }
  return 1U;
}

static void schedule_snooze(void)
{
  uint16_t ahead = g_snooze_minutes;
  uint16_t total;

  if (ahead == 0U) {
    ahead = 10U;
  }
  total = (uint16_t)((uint16_t)hours * 60U + minutes + ahead);
  snooze_hours = (uint8_t)((total / 60U) % 24U);
  snooze_minutes = (uint8_t)(total % 60U);
  snoozed = 1U;
  snooze_latched = 0U;
}

void clock_on_tag(const uint8_t *id, uint8_t len)
{
  static const uint8_t dismiss_id[] = {0x53, 0x97, 0xED, 0x74, 0xA3, 0x00, 0x01};
  static const uint8_t snooze_id[] = {0x53, 0x96, 0xED, 0x74, 0xA3, 0x00, 0x01};
  uint32_t now;
  uint8_t i;

  if ((id == 0) || (len == 0U)) {
    return;
  }

  /*
   * The reader reports the same tag again about twice a second while it
   * stays in the field. Refreshing this stamp keeps one presentation as one action.
   */
  now = HAL_GetTick();
  if ((len == last_tag_len) && (same_id(id, len, last_tag, last_tag_len) != 0U) &&
      ((now - last_tag_ms) < 3000U)) {
    last_tag_ms = now;
    return;
  }
  last_tag_len = (len > (uint8_t)sizeof(last_tag)) ? (uint8_t)sizeof(last_tag) : len;
  for (i = 0U; i < last_tag_len; i++) {
    last_tag[i] = id[i];
  }
  last_tag_ms = now;

  if (same_id(id, len, dismiss_id, (uint8_t)sizeof(dismiss_id)) != 0U) {
    buzzer_silence();
    snoozed = 0U;
    if ((hours == alarm_hours) && (minutes == alarm_minutes)) {
      alarm_latched = 1U;
    }
    draw();
    return;
  }

  if (same_id(id, len, snooze_id, (uint8_t)sizeof(snooze_id)) != 0U) {
    buzzer_silence();
    if ((hours == alarm_hours) && (minutes == alarm_minutes)) {
      alarm_latched = 1U;
    }
    schedule_snooze();
    draw();
  }
}
