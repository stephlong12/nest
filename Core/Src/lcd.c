#include "lcd.h"
#include "globals.h"
#include "main.h"

/*
 * Bit-banged I2C, because this project does not have the HAL I2C driver compiled in.
 * PB9 SDA, CN10 pin 5, Arduino D14.
 * PB8 SCL, CN10 pin 3, Arduino D15.
 * The backpack already has pull-ups, so the pins are open-drain and idle high.
 *
 * PCF8574 bit map used by the usual backpack:
 *   P0 RS, P1 RW, P2 E, P3 backlight, P4-P7 data D4-D7.
 */

#define SDA_PIN 9U
#define SCL_PIN 8U

#define LCD_RS 0x01U
#define LCD_EN 0x04U
#define LCD_BL 0x08U

static uint8_t bus_idle = 0;
static volatile uint8_t bl_on = 1;
static volatile uint8_t dim_ready = 0;
static uint8_t dim_phase = 0;

static void hold(uint32_t spins)
{
  while (spins-- != 0U) {
    __NOP();
  }
}

static void sda_low(void)  { GPIOB->BSRR = (1UL << (SDA_PIN + 16U)); }
static void sda_high(void) { GPIOB->BSRR = (1UL << SDA_PIN); }
static void scl_low(void)  { GPIOB->BSRR = (1UL << (SCL_PIN + 16U)); }
static void scl_high(void) { GPIOB->BSRR = (1UL << SCL_PIN); }

static void i2c_start(void)
{
  sda_high();
  scl_high();
  hold(40);
  sda_low();
  hold(40);
  scl_low();
}

static void i2c_stop(void)
{
  sda_low();
  hold(20);
  scl_high();
  hold(20);
  sda_high();
  hold(40);
}

/* Returns 1 when the device acknowledges. */
static uint8_t i2c_write(uint8_t byte)
{
  uint8_t bit;
  uint8_t ack;

  for (bit = 0U; bit < 8U; bit++) {
    if ((byte & 0x80U) != 0U) {
      sda_high();
    } else {
      sda_low();
    }
    byte <<= 1;
    hold(20);
    scl_high();
    hold(30);
    scl_low();
  }

  sda_high();
  hold(20);
  scl_high();
  hold(30);
  ack = (GPIOB->IDR & (1UL << SDA_PIN)) == 0U;
  scl_low();
  return ack;
}

static void pcf_send(uint8_t value)
{
  uint32_t masked = __get_PRIMASK();

  __disable_irq();
  i2c_start();
  (void)i2c_write((uint8_t)(g_lcd_addr << 1));
  (void)i2c_write(value);
  i2c_stop();
  __set_PRIMASK(masked);
}

static void pcf_write(uint8_t value)
{
  uint8_t out = (uint8_t)(value & (uint8_t)~LCD_BL);

  if (bl_on != 0U) {
    out |= LCD_BL;
  }
  pcf_send(out);
  if ((value & LCD_EN) == 0U) {
    bus_idle = out;
  }
}

static void backlight_set(uint8_t on)
{
  if (on != 0U) {
    bus_idle |= LCD_BL;
  } else {
    bus_idle &= (uint8_t)~LCD_BL;
  }
  bl_on = on;
  pcf_send(bus_idle);
}

/* 1 kHz. Ten steps makes a 100 Hz glow, fast enough that it looks steady. */
void TIM6_DAC_LPTIM1_IRQHandler(void)
{
  uint8_t level;
  uint8_t on;

  if ((TIM6->SR & TIM_SR_UIF) == 0U) {
    return;
  }
  TIM6->SR = 0U;
  if (dim_ready == 0U) {
    return;
  }

  level = g_lcd_level;
  if (level > 10U) {
    level = 10U;
  }
  dim_phase++;
  if (dim_phase >= 10U) {
    dim_phase = 0U;
  }
  on = (uint8_t)(dim_phase < level);
  if (on == bl_on) {
    return;
  }
  backlight_set(on);
}

static uint8_t pcf_probe(uint8_t addr)
{
  uint8_t ack;

  i2c_start();
  ack = i2c_write((uint8_t)(addr << 1));
  i2c_stop();
  return ack;
}

static void pulse(uint8_t data)
{
  pcf_write(data | LCD_EN);
  hold(80);
  pcf_write(data & (uint8_t)~LCD_EN);
  hold(200);
}

static void write_nibble(uint8_t nibble, uint8_t rs)
{
  uint8_t data = (uint8_t)((nibble & 0x0FU) << 4);
  if (rs != 0U) {
    data |= LCD_RS;
  }
  pulse(data);
}

static void write_byte(uint8_t value, uint8_t rs)
{
  write_nibble((uint8_t)(value >> 4), rs);
  write_nibble(value, rs);
}

static void command(uint8_t value)
{
  write_byte(value, 0U);
  if ((value == 0x01U) || (value == 0x02U)) {
    HAL_Delay(2);
  }
}

void lcd_init(void)
{
  uint32_t shift;

  RCC->IOPENR |= RCC_IOPENR_GPIOBEN;
  (void)RCC->IOPENR;

  for (shift = 8U; shift <= 9U; shift++) {
    GPIOB->MODER = (GPIOB->MODER & ~(3UL << (shift * 2U))) | (1UL << (shift * 2U));
    GPIOB->OTYPER |= (1UL << shift);
    GPIOB->PUPDR &= ~(3UL << (shift * 2U));
    GPIOB->OSPEEDR &= ~(3UL << (shift * 2U));
  }
  sda_high();
  scl_high();

  HAL_Delay(50);

  if (pcf_probe(g_lcd_addr) == 0U) {
    if (pcf_probe(0x3FU) != 0U) {
      g_lcd_addr = 0x3FU;
    } else if (pcf_probe(0x27U) != 0U) {
      g_lcd_addr = 0x27U;
    }
  }

  /* Wake the controller in 8-bit mode, then drop to 4-bit. */
  write_nibble(0x03U, 0U);
  HAL_Delay(5);
  write_nibble(0x03U, 0U);
  hold(2000);
  write_nibble(0x03U, 0U);
  write_nibble(0x02U, 0U);

  command(0x28U);
  command(0x0CU);
  command(0x06U);
  command(0x01U);

  RCC->APBENR1 |= RCC_APBENR1_TIM6EN;
  (void)RCC->APBENR1;
  TIM6->PSC = 15;
  TIM6->ARR = 999;
  TIM6->SR = 0U;
  TIM6->DIER = TIM_DIER_UIE;
  TIM6->CR1 = TIM_CR1_CEN;
  HAL_NVIC_SetPriority(TIM6_DAC_LPTIM1_IRQn, 2, 0);
  HAL_NVIC_EnableIRQ(TIM6_DAC_LPTIM1_IRQn);
  dim_ready = 1U;
}

static void at(uint8_t row, uint8_t col)
{
  uint8_t addr = (row == 0U) ? 0x00U : 0x40U;

  command((uint8_t)(0x80U | (addr + col)));
}

void lcd_puts_at(uint8_t row, uint8_t col, const char *text)
{
  at(row, col);
  while (*text != '\0') {
    write_byte((uint8_t)*text, 1U);
    text++;
  }
}

void lcd_write_at(uint8_t row, uint8_t col, uint8_t ch)
{
  at(row, col);
  write_byte(ch, 1U);
}

void lcd_define_char(uint8_t index, const uint8_t bitmap[8])
{
  uint8_t row;

  command((uint8_t)(0x40U | ((index & 0x07U) << 3)));
  for (row = 0U; row < 8U; row++) {
    write_byte(bitmap[row], 1U);
  }
}
