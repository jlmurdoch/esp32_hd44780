# ESP HD44780

ESP32 and an old 16x2 character LCD display with white text, blue backlight. Single file example. This may evolve into a ULP demo at some point.

Specific components:
- [Waveshare ESP32-P4-WIFI6-DEV-KIT](https://www.waveshare.com/esp32-p4-wifi6-dev-kit.htm) which has a GPIO breakout header
- 16x02 LCD Display `LCM1602D V1.1` with the following wiring additions:
     - For the backlight 5V a [100 Ohm Resistor](https://www.calculator.net/resistor-calculator.html?bandnum=4&band1=brown&band2=black&band3=blue&multiplier=brown&tolerance=gold&temperatureCoefficient=brown&type=c&x=Calculate) is recommended
     - For VO/LCD Contrast, a voltage divider is needed, using a variable resistor or fixed resistors (this 14.24x ratio worked):
       - +5V: [4.7 kOhm Resistor](https://www.calculator.net/resistor-calculator.html?bandnum=4&band1=yellow&band2=violet&band3=blue&multiplier=red&tolerance=gold&temperatureCoefficient=brown&type=c&x=Calculate)
       - Center: to LCD VO pin
       - Ground: [330 Ohm Resistor](https://www.calculator.net/resistor-calculator.html?bandnum=4&band1=orange&band2=orange&band3=blue&multiplier=brown&tolerance=gold&temperatureCoefficient=brown&type=c&x=Calculate)

## Pinout

| Pin | Name | Comment                                   |
|-----|------|-------------------------------------------|
|  1  | GND  | Ground                                    |
|  2  | VDD  | +5V                                       |
|  3  | VO   | LCD Contrast - needs a voltage-divider    |
|  4  | RS   | Instructions:0, Data:1                    |
|  5  | R/W  | Write:0, Read:1                           |
|  6  | E    | Enable - signal to perform read / write   |
|  7  | DB0  | (Optional) 8-bit data LSB                 |
|  8  | DB1  | (Optional) 8-bit data                     |
|  9  | DB2  | (Optional) 8-bit data                     |
| 10  | DB3  | (Optional) 8-bit data                     |
| 11  | DB4  | 8/4-bit data                              |
| 12  | DB5  | 8/4-bit data                              |
| 13  | DB6  | 8/4-bit data                              |
| 14  | DB7  | 8/4-bit data, also Busy Flag (BF) on read |
| 15  | BL1  | Backlight +5V - needs a 100 Ohm resistor  |
| 16  | BL2  | Backlight ground                          |

## Notes

Some observations:
- A [Qingyun LCM1602D datasheet](https://www.jameco.com/Jameco/Products/ProdDS/2295303.pdf?srsltid=AfmBOooCLTrPvB4LjKY00zoX8vYtCUjRv6bjKvKrnT_P_N4bdAazKaht) has the initialisation flowchart without the first two time-sensitive 0x3 preambles. This does indeed work for the LCD module used here.
- The DDRAM (Display Data RAM) address range is as follows on a 16x2 LCD:
  - Line 1: 0x00-0x0F
  - Line 2: 0x40-0x4F
  - Therefore:
    - If line wrap behaviour is needed, move directly to 0x00 or 0x40 with Set DDRAM Address when 0x50 or 0x10 is met by the Address Counter (see below).
    - If downwards/upward cursor movement is needed, 0x30 needs to be added/subtracted to the existing Address Counter (see below) and set with Set DDRAM Address.
- Reading from the instruction register (RS=0):
  - Busy Flag (BF) is the MSB bit (first read of DB7) and seems only to be useful on Clear Screen or Return Home instructions
  - Address Counter (AC) provides the DDRAM / cursor location and is in following 7 bits after the Busy Flag (BF) (Range: 0x00-0x7F)
- Reading from the data register (RS=1):
  - Depends on whether a CGRAM (0x40) or DDRAM (0x80) address operation has been done.
  - Requires the Entry Mode (0x04) to decrement (0x0) or increment (0x2)