# Nest

Firmware for the Nucleo-U083RC (STM32U083RCT6) with the X-NUCLEO-NFC08A1 reader. The demo polls for a tag. On top of that, a countdown prints over the serial log and a passive piezo plays a tune when it reaches zero. A tag puts the clock back to 10 seconds and stops the sound.

Serial log: USART2, 115200 8N1. On a Mac that is `/dev/cu.usbmodem*`.

## Buzzer

Passive piezo, bridged across two timer pins, with about 1 kΩ in one lead. Neither lead goes to ground. The pins sit low between notes, so the ceramic is not left at a DC voltage.

| Signal | MCU | Timer | Connector |
| --- | --- | --- | --- |
| Piezo side A | PC7 | TIM3 channel 2 | CN10 pin 19, Arduino D9 |
| Piezo side B | PC6 | TIM3 channel 1 | CN10 pin 4 |

CN10 pin 20, next to pin 19, is ground. Do not use it for the piezo.

While a note plays the two pins switch in opposite directions, so the piezo sees about 6.6 V peak to peak. The series resistor should stay at or above about 330 Ω. 470 Ω to 1 kΩ is the useful range. Under 330 Ω the edge current exceeds the 20 mA pin limit.

## LCD

The parallel header (VSS, VDD, D0–D7) is already on the backpack. Plug in the four I2C pins only.

| Backpack | Board |
| --- | --- |
| GND | CN6 pin 6, or CN10 pin 20 |
| VCC | CN6 pin 5 (5 V). PB8 and PB9 are 5 V tolerant. |
| SDA | PB9, CN10 pin 5, Arduino D14 |
| SCL | PB8, CN10 pin 3, Arduino D15 |

The screen shows `HH:MM`, starting at `00:00`. A minute is 60 one-second ticks, and an hour is 60 minutes. `g_clock_step_ms` in `globals.c` is the length of one tick. The usual backpack answers at `0x27`. If it does not, init also tries `0x3F`.

`g_lcd_level` in `globals.c` is the backlight, from 0 (off) to 10 (full). While the clock is running, the dial changes that level and stops at the ends. The contrast screw on the backpack still sets how dark the digits themselves are.

The set button reads 5 V when it is pressed. One track of the switch goes to 5 V (CN6 pin 5). The other track goes to CN10 pin 6 (PC5). Do not also tie that second track to ground, or the press shorts 5 V to ground. The pin pulls itself down, so it sits at 0 V until the press.

Hold the button for 2 seconds and the hours flash, with TIM SET at the right of the screen. Turn the dial to raise or lower the hours. They wrap from 23 back to 0. Tap the button and the minutes flash. The dial wraps those from 59 back to 0. Tap once more and the clock runs from the time you set, with the seconds starting over. The count does not advance while the time is being set.

The alarm button is the same kind of switch: 5 V on one side, the other side to CN10 pin 16 (PB12). CN10 pin 7 is analog power, not an input. If the wire is on pin 7, move it to pin 16. Hold that button for 2 seconds and the screen shows the alarm time with ALM SET, hours flashing. The dial changes it. Tap for the minutes, tap again to go back to the clock. The tune starts only when the running clock matches that alarm time. Tag `5397ED74A30001` dismisses it. Tag `5396ED74A30001` silences it and schedules it again `g_snooze_minutes` ahead (10). While that is waiting, the label reads SNO OZE.

For testing, each real second moves the clock forward one minute. `g_clock_fast` in `globals.c` turns that off when you want real time. The alarm starts at 00:01, so on this test pace it rings one second after boot.

The dial is a PEC12R. Use the three pins that sit in one straight row. The center pin is common: that goes to ground. One outer pin goes to CN10 pin 1 (PC9), the other outer pin to CN10 pin 2 (PC8). If a clockwise turn lowers the number, swap the two outer wires.

The two pins off to the side are the dial's own button. Wire it like the time and alarm buttons: one side to 5 V (CN6 pin 5), the other side to CN10 pin 18 (PB11). Do not also tie that side to ground. The chip's own pull-down is the resistor, so no extra part. A press opens the sound list. The dial moves through ten bird calls and five other alarms, and each stop plays a preview. Press the dial button again to keep that sound. The alarm and the snooze both use it. The list is in `sounds.c`.

## NFC shield

These pins belong to the ST25R3916B on the shield. Leave them alone.

| Signal | MCU | Connector |
| --- | --- | --- |
| SPI SCK | PA5 | Arduino D13 |
| SPI MISO | PA6 | Arduino D12 |
| SPI MOSI | PA7 | Arduino D11 |
| SPI chip select | PB6 | Arduino D10 |
| IRQ | PA0 | Arduino A0 |

SPI is mode 1, 4 Mbit/s, software chip select on PB6.

## Other pins already in use

| Signal | MCU | Connector |
| --- | --- | --- |
| Serial TX | PA2 | Arduino D1 |
| Serial RX | PA3 | Arduino D0 |
| User button | PC13 | B1 on the Nucleo |
| Field LED | PA8 | Arduino D7 |
| Demo LED A | PB0 | Arduino A3 |
| Demo LED B | PA4 | Arduino A2 |
| Demo LED F | PA1 | Arduino A1 |
| Demo LED V | PC1 | Morpho |
| Demo LED AP2P | PC0 | Morpho |

## Where the firmware lives

| File | What it is |
| --- | --- |
| `Core/Src/alarm.c` | Countdown. Prints `10s`, `9s`, … `0s`. Holds at 0 while the tune plays. |
| `Core/Src/buzzer.c` | Piezo driver. Plays any list of notes. |
| `Core/Src/circus.c` | The circus tune, one of the alarm voices. |
| `Core/Src/sounds.c` | Bird calls and the other alarm voices. |
| `Core/Src/globals.c` | Countdown length and the 16 MHz timer clock. |
| `X-CUBE-NFC6/Target/demo_polling.c` | Tag found. That resets the clock and silences the piezo. |
