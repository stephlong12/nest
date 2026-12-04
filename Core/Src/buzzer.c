#include "buzzer.h"
#include "globals.h"
#include "main.h"

/*
 * Passive piezo bridged across two pins of the same timer, through about 1 kOhm.
 *   PC7  TIM3 channel 2  CN10 pin 19
 *   PC6  TIM3 channel 1  CN10 pin 4
 * While a note plays they are opposite, so the ceramic sees 6.6 V peak to peak.
 * Between notes, and on a rest, both pins are low.
 *
 * The score is just a list of tone_t. buzzer_poll walks it from the main loop.
 */

#define BUZZER_HOT_PIN 7U
#define BUZZER_RET_PIN 6U
#define BUZZER_AF      2U

typedef enum {
  PHASE_IDLE = 0,
  PHASE_SUSTAIN,
  PHASE_GAP
} phase_t;

static const tone_t *score = 0;
static uint16_t score_len = 0;
static uint16_t index = 0;
static uint8_t loop_score = 0;
static phase_t phase = PHASE_IDLE;
static uint32_t phase_started_ms = 0;

static void pin_to_timer(uint32_t pin)
{
  uint32_t shift = pin * 2U;
  uint32_t af_shift = pin * 4U;

  GPIOC->MODER = (GPIOC->MODER & ~(3UL << shift)) | (2UL << shift);
  GPIOC->OTYPER &= ~(1UL << pin);
  GPIOC->OSPEEDR = (GPIOC->OSPEEDR & ~(3UL << shift)) | (1UL << shift);
  GPIOC->PUPDR &= ~(3UL << shift);
  GPIOC->AFR[0] = (GPIOC->AFR[0] & ~(0xFUL << af_shift)) | ((uint32_t)BUZZER_AF << af_shift);
}

/* Both channels forced inactive, active-high, so each pin is low. */
static void pins_low(void)
{
  TIM3->CCMR1 = TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC2M_2;
  TIM3->CCER = TIM_CCER_CC1E | TIM_CCER_CC2E;
  TIM3->CCR1 = 0;
  TIM3->CCR2 = 0;
  TIM3->EGR = TIM_EGR_UG;
  TIM3->CR1 &= ~TIM_CR1_CEN;
}

/* PWM mode 1, 50 percent, channel 1 inverted. hz == 0 drops both pins. */
static void set_tone(uint16_t hz)
{
  uint32_t ticks;
  uint32_t half;

  if ((hz < 20U) || (g_buzzer_timer_hz < 2UL)) {
    pins_low();
    return;
  }

  ticks = g_buzzer_timer_hz / hz;
  if (ticks < 2UL) {
    ticks = 2UL;
  }
  if (ticks > 65536UL) {
    ticks = 65536UL;
  }
  half = ticks / 2UL;

  TIM3->ARR = ticks - 1UL;
  TIM3->CCR1 = half;
  TIM3->CCR2 = half;
  TIM3->CNT = 0;
  TIM3->CCMR1 = TIM_CCMR1_OC1PE | TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1M_1
              | TIM_CCMR1_OC2PE | TIM_CCMR1_OC2M_2 | TIM_CCMR1_OC2M_1;
  /* Channel 1 (PC6) is the complement of channel 2 (PC7). */
  TIM3->CCER = TIM_CCER_CC1E | TIM_CCER_CC1P | TIM_CCER_CC2E;
  TIM3->EGR = TIM_EGR_UG;
  TIM3->CR1 |= TIM_CR1_CEN;
}

static void begin_step(void)
{
  uint16_t guard = 0;

  if ((score == 0) || (score_len == 0U)) {
    phase = PHASE_IDLE;
    set_tone(0);
    return;
  }

  /* Skip blank steps so a {0, 0, 0} in the list cannot stall the loop. */
  while ((score[index].sustain_ms == 0U) && (score[index].pause_ms == 0U)) {
    index++;
    if (index >= score_len) {
      if (loop_score == 0U) {
        phase = PHASE_IDLE;
        set_tone(0);
        return;
      }
      index = 0;
    }
    guard++;
    if (guard >= score_len) {
      phase = PHASE_IDLE;
      set_tone(0);
      return;
    }
  }

  phase_started_ms = HAL_GetTick();
  if (score[index].sustain_ms != 0U) {
    set_tone(score[index].hz);
    phase = PHASE_SUSTAIN;
  } else {
    set_tone(0);
    phase = PHASE_GAP;
  }
}

static void advance(void)
{
  index++;
  if (index >= score_len) {
    if (loop_score == 0U) {
      phase = PHASE_IDLE;
      set_tone(0);
      return;
    }
    index = 0;
  }
  begin_step();
}

void buzzer_init(void)
{
  RCC->IOPENR |= RCC_IOPENR_GPIOCEN;
  RCC->APBENR1 |= RCC_APBENR1_TIM3EN;
  (void)RCC->APBENR1;

  pin_to_timer(BUZZER_HOT_PIN);
  pin_to_timer(BUZZER_RET_PIN);

  TIM3->PSC = 0;
  TIM3->ARR = 999;
  TIM3->CNT = 0;
  TIM3->CR1 = TIM_CR1_ARPE;
  set_tone(0);

  score = 0;
  score_len = 0;
  index = 0;
  loop_score = 0;
  phase = PHASE_IDLE;
}

void buzzer_silence(void)
{
  phase = PHASE_IDLE;
  set_tone(0);
}

void buzzer_play(const tone_t *steps, uint16_t count, uint8_t loop)
{
  score = steps;
  score_len = count;
  loop_score = loop;
  index = 0;

  if ((steps == 0) || (count == 0U)) {
    buzzer_silence();
    return;
  }

  begin_step();
}

void buzzer_poll(void)
{
  const tone_t *step;
  uint32_t now;

  if (phase == PHASE_IDLE) {
    return;
  }

  step = &score[index];
  now = HAL_GetTick();

  if (phase == PHASE_SUSTAIN) {
    if ((now - phase_started_ms) < step->sustain_ms) {
      return;
    }
    set_tone(0);
    if (step->pause_ms == 0U) {
      advance();
    } else {
      phase = PHASE_GAP;
      phase_started_ms = now;
    }
    return;
  }

  if ((now - phase_started_ms) >= step->pause_ms) {
    advance();
  }
}
