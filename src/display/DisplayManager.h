#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

class DisplayManager {
public:
  DisplayManager(uint8_t width, uint8_t height, uint8_t addr);

  bool begin();  // returns false if display init fails

  void showIPScreen(const String& ip);
  void showNPKScreen(uint16_t n, uint16_t p, uint16_t k, bool valid = true);
  void showMoistureScreen(int percent);
  void showDHT11Screen(float temp, float hum);

private:
  void drawHeader(const char* title);

  Adafruit_SSD1306 _oled;
  uint8_t _width, _height;
};

#endif
