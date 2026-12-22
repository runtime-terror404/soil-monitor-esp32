#include "MoistureSensor.h"

MoistureSensor::MoistureSensor(uint8_t pin)
  : _pin(pin), _airValue(595), _waterValue(355), _raw(0), _percent(0)
{
}

void MoistureSensor::begin(int airValue, int waterValue) {
  _airValue = airValue;
  _waterValue = waterValue;
  pinMode(_pin, INPUT);
}

bool MoistureSensor::read() {
  _raw = analogRead(_pin);
  _percent = map(_raw, _airValue, _waterValue, 0, 100);
  _percent = constrain(_percent, 0, 100);
  return true;
}

void MoistureSensor::setCalibration(int airValue, int waterValue) {
  _airValue = airValue;
  _waterValue = waterValue;
}
