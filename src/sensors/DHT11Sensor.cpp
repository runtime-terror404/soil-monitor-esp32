#include "DHT11Sensor.h"

DHT11Sensor::DHT11Sensor(uint8_t pin)
  : _dht(nullptr), _pin(pin), _temp(NAN), _hum(NAN)
{
}

void DHT11Sensor::begin() {
  _dht = new DHT(_pin, DHT11);
  _dht->begin();
}

bool DHT11Sensor::read() {
  if (!_dht) return false;

  float newTemp = _dht->readTemperature();
  float newHum  = _dht->readHumidity();

  // Keep last good values if read fails (returns NaN)
  if (!isnan(newTemp) && !isnan(newHum)) {
    _temp = newTemp;
    _hum  = newHum;
    return true;
  }

  return false;
}
