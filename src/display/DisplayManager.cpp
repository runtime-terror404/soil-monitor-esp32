#include "DisplayManager.h"
#include "../config.h"
#include <cmath>

DisplayManager::DisplayManager(uint8_t width, uint8_t height, uint8_t addr)
  : _oled(width, height, &Wire, -1), _width(width), _height(height)
{
}

bool DisplayManager::begin() {
  if (!_oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    return false;
  }
  _oled.clearDisplay();
  _oled.setTextColor(SSD1306_WHITE);
  _oled.setTextSize(1);
  _oled.setCursor(10, 20);
  _oled.println("SOIL MONITOR");
  _oled.setCursor(20, 40);
  _oled.println("Booting...");
  _oled.display();
  return true;
}

void DisplayManager::drawHeader(const char* title) {
  _oled.setTextSize(1);
  _oled.setCursor(0, 0);
  _oled.println(title);
  _oled.drawFastHLine(0, 10, _width, SSD1306_WHITE);
}

// --- Screen 0: IP Address ---
void DisplayManager::showIPScreen(const String& ip) {
  _oled.clearDisplay();
  drawHeader("SOIL MONITOR");

  _oled.setTextSize(1);
  _oled.setCursor(0, 16);
  _oled.println("WiFi Connected");

  _oled.setTextSize(1);
  _oled.setCursor(0, 30);
  _oled.println("IP:");
  _oled.setCursor(0, 44);
  _oled.println(ip);
  _oled.display();
}

// --- Screen 1: NPK Values ---
void DisplayManager::showNPKScreen(uint16_t n, uint16_t p, uint16_t k, bool valid) {
  _oled.clearDisplay();
  drawHeader("NPK Sensor (mg/kg)");

  if (!valid) {
    _oled.setTextSize(2);
    _oled.setCursor(10, 30);
    _oled.print("NO SENSOR");
    _oled.display();
    return;
  }

  _oled.setTextSize(2);
  _oled.setCursor(0, 14);
  _oled.print("N:");
  _oled.print(n);

  _oled.setCursor(0, 30);
  _oled.print("P:");
  _oled.print(p);

  _oled.setCursor(0, 46);
  _oled.print("K:");
  _oled.print(k);
  _oled.display();
}

// --- Screen 2: Soil Moisture ---
void DisplayManager::showMoistureScreen(int percent) {
  _oled.clearDisplay();
  drawHeader("Soil Moisture");

  _oled.setTextSize(3);
  _oled.setCursor(0, 18);
  _oled.print(percent);
  _oled.setTextSize(1);
  _oled.print(" %");

  // Draw bar at bottom
  int barX = 4, barY = 54;
  int barW = _width - 8, barH = 8;
  _oled.drawRect(barX, barY, barW, barH, SSD1306_WHITE);
  int fillW = (barW - 2) * percent / 100;
  if (fillW > 0) {
    _oled.fillRect(barX + 1, barY + 1, fillW, barH - 2, SSD1306_WHITE);
  }
  _oled.display();
}

// --- Screen 3: DHT11 ---
void DisplayManager::showDHT11Screen(float temp, float hum) {
  _oled.clearDisplay();
  drawHeader("DHT11 Sensor");

  _oled.setTextSize(2);
  _oled.setCursor(0, 18);
  _oled.print("T:");
  if (isnan(temp)) {
    _oled.print("--");
  } else {
    _oled.print(temp, 1);
    _oled.print((char)247);
    _oled.print("C");
  }

  _oled.setCursor(0, 42);
  _oled.print("H:");
  if (isnan(hum)) {
    _oled.print("--");
  } else {
    _oled.print(hum, 1);
    _oled.print("%");
  }
  _oled.display();
}
