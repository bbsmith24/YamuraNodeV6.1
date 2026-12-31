// ISM330DHCX accelerometer + gyro on I2C (Adafruit 4502, SparkFun SEN-19895)
// Only what this node needs, straight from the ST datasheet (DS13012): +/-4 g, +/-500 deg/s,
// both sampled at 416 Hz with low-pass filters under half of the node's 100 Hz message rate.
//
#pragma once
#include <Arduino.h>
#include <Wire.h>

class Ism330dhcx
{
public:
  // finds the sensor at either address and sets it up; false if it isn't there
  bool begin()
  {
    const uint8_t addresses[2] = {0x6A, 0x6B};        // Adafruit's default is 0x6A, SparkFun's 0x6B
    for(int idx = 0; idx < 2; idx++)
    {
      address = addresses[idx];
      uint8_t id = 0;
      if(readRegs(0x0F, &id, 1) && (id == 0x6B))      // WHO_AM_I
      {
        return configure();
      }
    }
    return false;
  }
  // accel in g, gyro in deg/s, one burst so both are from the same moment; false on an I2C error
  bool read(float accel[3], float gyro[3])
  {
    uint8_t raw[12];                                  // gyro X Y Z, then accel X Y Z, low byte first
    if(!readRegs(0x22, raw, sizeof(raw)))
    {
      return false;
    }
    for(int axis = 0; axis < 3; axis++)
    {
      gyro[axis] = (int16_t)(raw[axis * 2] | (raw[axis * 2 + 1] << 8)) * 0.0175F;          // 17.50 mdps/LSB
      accel[axis] = (int16_t)(raw[6 + axis * 2] | (raw[7 + axis * 2] << 8)) * 0.000122F;   // 0.122 mg/LSB
    }
    return true;
  }

private:
  uint8_t address = 0x6A;

  bool configure()
  {
    if(!writeReg(0x12, 0x01))                         // CTRL3_C: software reset
    {
      return false;
    }
    delay(10);
    return writeReg(0x12, 0x44)                       // CTRL3_C: whole samples only (BDU), auto-increment
        && writeReg(0x18, 0xE2)                       // CTRL9_XL: DEVICE_CONF, as ST requires
        && writeReg(0x17, 0x20)                       // CTRL8_XL: accel low-pass at rate/10 = 42 Hz
        && writeReg(0x15, 0x05)                       // CTRL6_C: gyro low-pass 48 Hz at 416 Hz
        && writeReg(0x13, 0x02)                       // CTRL4_C: gyro low-pass on
        && writeReg(0x10, 0x6A)                       // CTRL1_XL: 416 Hz, +/-4 g, low-pass on
        && writeReg(0x11, 0x64);                      // CTRL2_G: 416 Hz, +/-500 deg/s
  }
  bool writeReg(uint8_t reg, uint8_t value)
  {
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
  }
  bool readRegs(uint8_t reg, uint8_t *data, uint8_t count)
  {
    Wire.beginTransmission(address);
    Wire.write(reg);
    if(Wire.endTransmission(false) != 0)
    {
      return false;
    }
    if(Wire.requestFrom(address, count) != count)
    {
      return false;
    }
    for(uint8_t idx = 0; idx < count; idx++)
    {
      data[idx] = Wire.read();
    }
    return true;
  }
};
