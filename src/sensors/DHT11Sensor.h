#ifndef DHT11_SENSOR_H
#define DHT11_SENSOR_H

#include <Arduino.h>
#include <DHT.h>

class DHT11Sensor {
public:
  DHT11Sensor(uint8_t pin);

  void begin();
  bool read();  // returns true if readings are valid (not NaN)

  float getTemperature() const { return _temp; }
  float getHumidity()    const { return _hum; }

private:
  DHT*   _dht;
  uint8_t _pin;
  float  _temp;
  float  _hum;
};

#endif
