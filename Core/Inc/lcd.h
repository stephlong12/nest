#ifndef LCD_H
#define LCD_H

#include <stdint.h>

/* 16x2 character LCD on a PCF8574 backpack. SDA is PB9, SCL is PB8. */

void lcd_init(void);
void lcd_puts_at(uint8_t row, uint8_t col, const char *text);
void lcd_write_at(uint8_t row, uint8_t col, uint8_t ch);
void lcd_define_char(uint8_t index, const uint8_t bitmap[8]);

#endif
