#pragma once

// Waveshare ESP32-S3-ePaper-1.54 pin map, from the Waveshare examples
// (02_Example) and schematic. Same on V1 and V2.

// e-Paper (SSD1681, 200x200), SPI
#define EPD_SCK_PIN 12
#define EPD_MOSI_PIN 13
#define EPD_CS_PIN 11
#define EPD_DC_PIN 10
#define EPD_RST_PIN 9
#define EPD_BUSY_PIN 8   // HIGH = busy
#define EPD_PWR_PIN 6    // LOW = e-Paper powered
#define EPD_ROTATION 0   // 0..3; change if the picture is upside down

// Power
#define VBAT_PWR_PIN 17  // HIGH keeps the board on when running from battery
#define AUDIO_PWR_PIN 42 // LOW = audio codec powered (unused, kept off)

// Buttons (LOW when pressed)
#define BOOT_BUTTON_PIN 0
#define PWR_BUTTON_PIN 18

// IR LED transistor: GPIO1, pin 1 of the 2x6 expansion header.
// Header: 1 GPIO1, 2 VSYS, 3 GPIO2, 4 3V3, 5 GPIO3, 6 GND,
//         7 USB D-, 8 GPIO48 (I2C SCL), 9 USB D+, 10 GPIO47 (I2C SDA),
//         11 GPIO43 (TX), 12 GPIO44 (RX)
#define IR_PIN 1
