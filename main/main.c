#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"

// Signalling pins
#define PIN_RS                      GPIO_NUM_21 /*!< Register Select */
#define PIN_RW                      GPIO_NUM_20 /*!< Read / Write */
#define PIN_E                       GPIO_NUM_6  /*!< Enable Flag */

// Data pins
#define PIN_DB7                     GPIO_NUM_25 /*!< Data Bit 7 / 3 */
#define PIN_DB6                     GPIO_NUM_32 /*!< Data Bit 6 / 2 */
#define PIN_DB5                     GPIO_NUM_36 /*!< Data Bit 5 / 1 */
#define PIN_DB4                     GPIO_NUM_1  /*!< Data Bit 4 / 0 */

// Flags
#define INST_REG                    (0)     /*!< Instruction Operation */
#define DATA_REG                    (1)     /*!< Data Operation */
#define WRITE_OP                    (0)     /*!< Write Operation */
#define READ_OP                     (1)     /*!< Read Operation */
#define LSB_OP                      (0)     /*!< Bits [3:0] Operation */
#define MSB_OP                      (1)     /*!< Bits [7:4] Operation */

// Clear Display - Takes 1.5ms
#define CMD_CLEAR_DISPLAY           (0x01)  /*!< Clear Display */

// Return Home - Takes 1.5ms
#define CMD_RETURN_HOME             (0x02)  /*!< Return Home */

// Entry Mode Set - RAM behavior
#define CMD_ENTRY_MODE_SET          (0x04)  /*!< Entry Mode Set */
#define OPT_ENTRY_DEC               (0x0)   /*!< Entry Mode Set: Decrement memory on read / write */
#define OPT_ENTRY_INC               (0x2)   /*!< Entry Mode Set: Increment memory on read / write */
#define OPT_ENTRY_SHIFT_OFF         (0x0)   /*!< Entry Mode Set: Disable shift */
#define OPT_ENTRY_SHIFT_ON          (0x1)   /*!< Entry Mode Set: Enable shift */

// Display On/Off Control - Including cursor its blinking
#define CMD_DISPLAY_ON_OFF_CONTROL  (0x08)  /*!< Display On / Off Control */
#define OPT_DISPLAY_OFF             (0x0)   /*!< Display On / Off Control: Display off */
#define OPT_DISPLAY_ON              (0x4)   /*!< Display On / Off Control: Display on */
#define OPT_CURSOR_OFF              (0x0)   /*!< Display On / Off Control: Cursor off */
#define OPT_CURSOR_ON               (0x2)   /*!< Display On / Off Control: Cursor on */
#define OPT_BLINK_OFF               (0x0)   /*!< Display On / Off Control: Cursor blink off */
#define OPT_BLINK_ON                (0x1)   /*!< Display On / Off Control: Cursor blink on */

// Cursor or Display Shift - Positional movement
#define CMD_CURSOR_OR_DISPLAY_SHIFT (0x10)  /*!< Cursor or Display Shift */
#define OPT_SHIFT_CURSOR            (0x0)   /*!< Cursor or Display Shift: Move cursor */
#define OPT_SHIFT_SCREEN            (0x8)   /*!< Cursor or Display Shift: Move screen */
#define OPT_LEFT_SHIFT              (0x0)   /*!< Cursor or Display Shift: Shift Left */
#define OPT_RIGHT_SHIFT             (0x4)   /*!< Cursor or Display Shift: Shift Right */

// Function Set - Configuring the display interface
#define CMD_FUNCTION_SET            (0x20)  /*!< Function Set */
#define OPT_DATA_LENGTH_4BIT        (0x02)  /*!< Function Set: 4-bit mode */
#define OPT_DATA_LENGTH_8BIT        (0x10)  /*!< Function Set: 8-bit mode */
#define OPT_NUM_1LINE               (0x0)   /*!< Function Set: 1-line display */
#define OPT_NUM_2LINE               (0x8)   /*!< Function Set: 2-line display */
#define OPT_FONT_5X8                (0x0)   /*!< Function Set: 5x8 font */
#define OPT_FONT_5X10               (0x4)   /*!< Function Set: 5x10 font */

// Character Generator RAM Address
#define CMD_SET_CGRAM_ADDRESS       (0x40)  /*!< Set Character Generation Address */

// Display Data RAM Address
#define CMD_SET_DDRAM_ADDRESS       (0x80)  /*!< Set Display Data Address */

/**
 * Perform a 4-bit operation
 * @param read_flag Indicate if a read (1) operation, rather than a write (0:default)
 * @param data_flag Indicate if a data (1) operation, rather than an instruction (0:default)
 * @param msb_flag Indicate if working on top 4 bits, rather than bottom 4 bits (0:default)
 * @param buf Data store
 */
void op_4bit(bool read_flag, bool data_flag, bool msb_flag, uint8_t *buf) {
    gpio_set_level(PIN_RS, data_flag);
    gpio_set_level(PIN_RW, read_flag);
    esp_rom_delay_us(1);        // Time for Address Setup (tAS) > 40ns

    gpio_set_level(PIN_E, 1); 
    esp_rom_delay_us(1);        // Pulse Width Enable High (PWEH) > 230ns

    if (read_flag) {
        *buf |= gpio_get_level(PIN_DB7) << (msb_flag * 4 + 3);
        *buf |= gpio_get_level(PIN_DB6) << (msb_flag * 4 + 2);
        *buf |= gpio_get_level(PIN_DB5) << (msb_flag * 4 + 1);
        *buf |= gpio_get_level(PIN_DB4) << (msb_flag * 4);
    } else {
        gpio_set_level(PIN_DB7, (*buf >> (msb_flag * 4 + 3)) & 0x1);
        gpio_set_level(PIN_DB6, (*buf >> (msb_flag * 4 + 2)) & 0x1);
        gpio_set_level(PIN_DB5, (*buf >> (msb_flag * 4 + 1)) & 0x1);
        gpio_set_level(PIN_DB4, (*buf >> (msb_flag * 4)) & 0x1); 
    }
    
    gpio_set_level(PIN_E, 0);
    esp_rom_delay_us(1);        // Time for Data Hold Read (tDHR) > 5ns / Enable Cycle 
}

/**
 * Read byte
 * @param data_flag Indicate if a data (1) operation, rather than an instruction (0:default)
 * @returns `uint8_t` - 8-bits of data returned
 */
uint8_t read_byte(uint8_t data_flag) {
    uint8_t val = 0;
    gpio_set_direction(PIN_DB7, GPIO_MODE_INPUT);
    gpio_set_direction(PIN_DB6, GPIO_MODE_INPUT);
    gpio_set_direction(PIN_DB5, GPIO_MODE_INPUT);
    gpio_set_direction(PIN_DB4, GPIO_MODE_INPUT);

    op_4bit(READ_OP, data_flag, MSB_OP, &val);
    op_4bit(READ_OP, data_flag, LSB_OP, &val);
    return val;
}

/**
 * Write bytes
 * @param data_flag Indicate if a data (1) operation, rather than an instruction (0:default)
 * @param buf Pointer to data bytes to be written
 * @param len Length of data bytes to be written
 */
void write_bytes(bool data_flag, uint8_t *buf, size_t len) {
    gpio_set_direction(PIN_DB7, GPIO_MODE_OUTPUT);
    gpio_set_direction(PIN_DB6, GPIO_MODE_OUTPUT);
    gpio_set_direction(PIN_DB5, GPIO_MODE_OUTPUT);
    gpio_set_direction(PIN_DB4, GPIO_MODE_OUTPUT);
    
    for (int i = 0; i < len; i++) {
        op_4bit(WRITE_OP, data_flag, MSB_OP, buf + i);
        op_4bit(WRITE_OP, data_flag, LSB_OP, buf + i);
        esp_rom_delay_us(37);
    }
}

/**
 * Helper function to write a single byte
 * @param data_flag Indicate if a data (1) operation, rather than an instruction (0:default)
 * @param buf Data byte to be written
 */
void write_byte(bool data, uint8_t buf) {
    write_bytes(data, &buf, 1);
}

/**
 * Helper function to return Busy Flag (BF)
 * @returns `bool` - Return Busy Flag state
 */
bool get_busy_flag(void) {
    // Take the first bit [7]
    return (read_byte(0) & 0x80) >> 7;
}

/**
 * Helper function to return Address Counter (AC)
 * @returns `uint8_t` - Return Address Counter [6:0]
 */
uint8_t get_address_counter(void) {
    // Take the last 7 bits [6:0]
    return read_byte(0) & 0x7f;
}

void app_main(void)
{
    vTaskDelay(3000 / portTICK_PERIOD_MS);

    /*
     * Example Initialisation
     */
    // One time initialisation of RS, RW and E pins
    gpio_set_direction(PIN_RS, GPIO_MODE_OUTPUT); 
    gpio_set_direction(PIN_RW, GPIO_MODE_OUTPUT);
    gpio_set_direction(PIN_E, GPIO_MODE_OUTPUT);    
    gpio_set_level(PIN_RS, 0);
    gpio_set_level(PIN_RW, 0);
    gpio_set_level(PIN_E, 0);

    // Signal display it is in 4-bit mode
    vTaskDelay(15 / portTICK_PERIOD_MS); // Wait > 15ms
    write_byte(INST_REG, (CMD_FUNCTION_SET | OPT_DATA_LENGTH_8BIT | OPT_DATA_LENGTH_4BIT)); 

    // Function set: DL=0(4bits), N=1(2lines), F=0 
    write_byte(INST_REG, (CMD_FUNCTION_SET | OPT_NUM_2LINE | OPT_FONT_5X8)); 
    
    // Display On/Off Control: D=1,C=1,B=1
    write_byte(INST_REG, (CMD_DISPLAY_ON_OFF_CONTROL | OPT_DISPLAY_ON | OPT_CURSOR_ON | OPT_BLINK_OFF));
    
    // Entry mode set: I=1, S=0
    write_byte(INST_REG, (CMD_ENTRY_MODE_SET | OPT_ENTRY_INC | OPT_ENTRY_SHIFT_OFF)); 

    // Clear display and wait
    write_byte(INST_REG, CMD_CLEAR_DISPLAY);
    // Wait until clear display is done
    while(get_busy_flag()) {
        esp_rom_delay_us(1);
    };

    /*
     * Example Usage
     */
    uint8_t string[] = "Hello";

    // Line 1
    write_byte(INST_REG, CMD_SET_DDRAM_ADDRESS | 0x00);
    write_bytes(DATA_REG, string, sizeof(string) - 1);

    // Line 2
    write_byte(INST_REG, CMD_SET_DDRAM_ADDRESS | 0x40);
    write_bytes(DATA_REG, string, sizeof(string) - 1);

    // Test the address counter to find current cursor position
    printf("Current Pos: 0x%02x\n", get_address_counter());

    while(true) {
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
}
