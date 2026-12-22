#ifndef MOISTURE_SENSOR_H
#define MOISTURE_SENSOR_H

#include <Arduino.h>

class MoistureSensor {
public:
  MoistureSensor(uint8_t pin);

  void begin(int airValue, int waterValue);
  bool read();  // returns true (analog reads always succeed on ESP32)

  int  getRaw()     const { return _raw; }
  int  getPercent() const { return _percent; }

  void setCalibration(int airValue, int waterValue);

private:
  uint8_t _pin;
  int     _airValue;
  int     _waterValue;
  int     _raw;
  int     _percent;
};

#endif
