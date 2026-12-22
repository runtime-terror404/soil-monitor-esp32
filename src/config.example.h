// Copy this file to src/config.h and fill in your own WiFi credentials and
// Google Apps Script deployment URLs (Deploy -> New deployment -> Web App).

#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// --- WiFi Credentials ---
#define WIFI_SSID     "YOUR_WIFI_SSID"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"

// --- Google Script URLs ---
// Auto-logging: sensor data posted every 5 minutes (no sample name)
const String LOG_SCRIPT_URL = "https://script.google.com/macros/s/YOUR_LOG_SCRIPT_ID/exec";
// Calibration: manual readings with sample name, posted on button press
const String CALIBRATION_SCRIPT_URL = "https://script.google.com/macros/s/YOUR_CALIBRATION_SCRIPT_ID/exec";
// Error logging: V3 model predictions + error% saved on button press
const String ERR_LOG_SCRIPT_URL = "https://script.google.com/macros/s/YOUR_ERROR_LOG_SCRIPT_ID/exec";

// --- MAX485 Pins (separate RE and DE) ---
// RE is active LOW (LOW = receive enabled)
// DE is active HIGH (HIGH = transmit enabled)
#define MAX485_RE  4
#define MAX485_DE  5

// --- RS485 Pins (ESP32 hardware UART 2) ---
#define RS485_RX  16   // RO on MAX485
#define RS485_TX  17   // DI on MAX485

// --- Modbus Sensor Settings ---
#define NPK_SLAVE_ID    1
#define NPK_BAUD_RATE   9600
#define NPK_REG_N       0x0000
#define NPK_REG_P       0x0001
#define NPK_REG_K       0x0002

// --- Soil Moisture Sensor (ESP32 12-bit ADC: 0-4095) ---
#define MOISTURE_PIN   34   // GPIO34 / ADC1_CH6
// Calibration: read raw value in air (dry) and submerged in water (wet)
// ESP32 ADC reads ~4x higher than 10-bit Arduino (4096 vs 1024 steps)
// To recalibrate: flash and note raw values in Serial Monitor
#define MOISTURE_AIR_VALUE    3600   // dry sensor in open air
#define MOISTURE_WATER_VALUE  1900   // sensor submerged in water

// --- DHT11 (Future) ---
#define DHT11_PIN   12

// --- OLED (SSD1306 128x64 I2C) ---
#define SCREEN_WIDTH    128
#define SCREEN_HEIGHT   64
#define OLED_ADDR       0x3C

// --- Task Intervals (milliseconds) ---
#define INTERVAL_NPK_READ         2000
#define INTERVAL_MOISTURE_READ    1000
#define INTERVAL_DHT11_READ       2000
#define INTERVAL_DISPLAY_REFRESH   200
#define INTERVAL_LOG             300000   // 5 minutes
#define INTERVAL_WIFI_CHECK      10000

// --- Screen Durations (milliseconds) ---
#define SCREEN_DURATION_IP        5000
#define SCREEN_DURATION_NPK      10000
#define SCREEN_DURATION_MOISTURE 10000
#define SCREEN_DURATION_DHT11    10000

#endif
