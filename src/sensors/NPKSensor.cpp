#include "NPKSensor.h"
#include "../config.h"

NPKSensor* NPKSensor::_instance = nullptr;

NPKSensor::NPKSensor(uint8_t rePin, uint8_t dePin, uint8_t rxPin, uint8_t txPin)
  : _rePin(rePin), _dePin(dePin), _rxPin(rxPin), _txPin(txPin),
    _slaveId(1), _baudRate(9600),
    _n(0), _p(0), _k(0), _lastError(0),
    _serial(nullptr)
{
  _instance = this;
}

void NPKSensor::begin(uint8_t slaveId, uint32_t baudRate) {
  _slaveId = slaveId;
  _baudRate = baudRate;

  _serial = &Serial2;
  _serial->begin(_baudRate, SERIAL_8N1, _rxPin, _txPin);

  pinMode(_rePin, OUTPUT);
  pinMode(_dePin, OUTPUT);
  digitalWrite(_rePin, LOW);  // receiver enabled (active low)
  digitalWrite(_dePin, LOW);  // driver disabled

  _node.begin(_slaveId, *_serial);
  _node.preTransmission(preTransmission);
  _node.postTransmission(postTransmission);
}

bool NPKSensor::read() {
  uint8_t result = _node.readHoldingRegisters(NPK_REG_N, 3);

  if (result == _node.ku8MBSuccess) {
    _n = _node.getResponseBuffer(0);
    _p = _node.getResponseBuffer(1);
    _k = _node.getResponseBuffer(2);
    _lastError = 0;
    return true;
  }

  _lastError = result;
  return false;
}

void NPKSensor::preTransmission() {
  if (_instance) {
    digitalWrite(_instance->_rePin, HIGH);  // disable receiver
    digitalWrite(_instance->_dePin, HIGH);  // enable driver
  }
}

void NPKSensor::postTransmission() {
  if (_instance) {
    digitalWrite(_instance->_dePin, LOW);   // disable driver
    digitalWrite(_instance->_rePin, LOW);   // enable receiver
  }
}
