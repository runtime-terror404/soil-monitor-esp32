#ifndef NPK_SENSOR_H
#define NPK_SENSOR_H

#include <Arduino.h>
#include <ModbusMaster.h>

class NPKSensor {
public:
  NPKSensor(uint8_t rePin, uint8_t dePin, uint8_t rxPin, uint8_t txPin);

  void begin(uint8_t slaveId, uint32_t baudRate);
  bool read();  // returns true on success, keeps last good values on failure

  uint16_t getN() const { return _n; }
  uint16_t getP() const { return _p; }
  uint16_t getK() const { return _k; }
  uint8_t  getLastError() const { return _lastError; }

private:
  static void preTransmission();
  static void postTransmission();
  // ModbusMaster callbacks are static C functions, so they use this pointer to reach the pins.
  static NPKSensor* _instance;

  uint8_t  _rePin, _dePin;
  uint8_t  _rxPin, _txPin;
  uint8_t  _slaveId;
  uint32_t _baudRate;

  uint16_t _n, _p, _k;
  uint8_t  _lastError;

  ModbusMaster _node;
  HardwareSerial* _serial;
};

#endif
