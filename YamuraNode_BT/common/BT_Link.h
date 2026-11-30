#ifndef BT_LINK_H
#define BT_LINK_H
//
// YamuraNode_BT - serial link between the Teensy 4.0 (CAN FD node) and the ESP32 (Bluetooth)
// shared by both projects: YamuraNode_BT (Teensy) and YamuraNode_BT/esp32
//
// frame: 0xA5 | type | len | payload (len bytes, max BT_LINK_MAX_PAYLOAD) | CRC-16 (low byte first)
// the CRC (CCITT, init 0xFFFF) covers type, len and payload
// both processors are little endian, so the packed structs below go over the wire as they are
//
#include <Arduino.h>

#define BT_LINK_BAUD        921600
#define BT_LINK_SYNC        0xA5
#define BT_LINK_MAX_PAYLOAD 200   // len is one byte; long enough for a discovery log line

// ESP32 -> Teensy
#define LINK_HELLO        0x01  // ESP32 started - the Teensy answers with the configuration
#define LINK_OBD          0x02  // LinkObd
#define LINK_TPMS         0x03  // LinkTpms
#define LINK_STATUS       0x04  // LinkStatus, once a second
#define LINK_LOG          0x05  // text for the Teensy's USB serial (discovery output, errors)
// Teensy -> ESP32
#define LINK_CFG_OBD      0x10  // LinkCfgObd - the OBD dongle to connect to
#define LINK_CFG_PID      0x11  // LinkCfgPid - one PID to poll
#define LINK_CFG_TPMS     0x12  // LinkCfgTpms - one TPMS sensor
#define LINK_CFG_DONE     0x1F  // configuration complete - start

#define LINK_OBD_NONE     0     // no OBD dongle
#define LINK_OBD_CLASSIC  1     // Bluetooth Classic serial port profile (SPP)
#define LINK_OBD_BLE      2     // BLE serial service

// OBD connection state - same values as BT_OBD_STATE_xx in YamuraLog_Structures.h
#define LINK_OBD_STATE_OFF        0
#define LINK_OBD_STATE_SEARCHING  1
#define LINK_OBD_STATE_INIT       2
#define LINK_OBD_STATE_POLLING    3
#define LINK_OBD_STATE_NO_REPLY   4

#define LINK_WHEEL_FL 0
#define LINK_WHEEL_FR 1
#define LINK_WHEEL_RL 2
#define LINK_WHEEL_RR 3

#define TPMS_FORMAT_LOG_ONLY 0  // print the sensor's advertisements, don't decode (to work out its format)

struct __attribute__((packed)) LinkHello
{
  uint16_t firmwareVersion;
};
struct __attribute__((packed)) LinkObd
{
  uint16_t ageMs;            // ms between the reply arriving and this frame being sent
  uint8_t  mode;
  uint8_t  pid;
  uint8_t  byteCount;        // 1-4
  uint8_t  data[4];
};
struct __attribute__((packed)) LinkTpms
{
  uint16_t ageMs;
  uint8_t  wheel;            // LINK_WHEEL_xx
  uint8_t  flags;            // same bits as TPMS_FLAG_xx in YamuraLog_Structures.h
  uint16_t pressure;         // 0.1 kPa
  int16_t  temperature;      // 0.1 deg C
  uint8_t  battery;          // percent
  int8_t   rssi;             // dBm
};
struct __attribute__((packed)) LinkStatus
{
  uint8_t  obdState;         // same values as BT_OBD_STATE_xx
  int8_t   obdRssi;
  uint8_t  tpmsSeen;         // bit per wheel
  uint8_t  reserved;
  uint16_t obdRequests;      // in the last second
  uint16_t obdReplies;
};
struct __attribute__((packed)) LinkCfgObd
{
  uint8_t  transport;        // LINK_OBD_xx
  uint8_t  useMac;           // 1 = connect by mac, 0 = by name
  uint8_t  mac[6];
  char     name[24];         // Bluetooth name, null terminated
  uint16_t bleService;       // BLE serial service and characteristics (16-bit UUIDs)
  uint16_t bleNotify;        // characteristic the dongle replies on
  uint16_t bleWrite;         // characteristic commands are written to
};
struct __attribute__((packed)) LinkCfgPid
{
  uint8_t  mode;
  uint8_t  pid;
  uint16_t intervalMs;       // how often to request it
};
struct __attribute__((packed)) LinkCfgTpms
{
  uint8_t  wheel;            // LINK_WHEEL_xx
  uint8_t  format;           // TPMS_FORMAT_xx - which decoder to use
  uint8_t  mac[6];
};

//
// CRC-16/CCITT-FALSE
//
inline uint16_t LinkCrc(uint16_t crc, uint8_t value)
{
  crc ^= (uint16_t)value << 8;
  for(int bit = 0; bit < 8; bit++)
  {
    crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
  }
  return crc;
}
//
// send one frame
//
inline void LinkSend(Stream &port, uint8_t type, const void *payload, uint8_t len)
{
  const uint8_t *bytes = (const uint8_t *)payload;
  uint16_t crc = 0xFFFF;
  crc = LinkCrc(crc, type);
  crc = LinkCrc(crc, len);
  for(int idx = 0; idx < len; idx++)
  {
    crc = LinkCrc(crc, bytes[idx]);
  }
  uint8_t header[3] = { BT_LINK_SYNC, type, len };
  uint8_t trailer[2] = { (uint8_t)(crc & 0xFF), (uint8_t)(crc >> 8) };
  port.write(header, 3);
  if(len)
  {
    port.write(bytes, len);
  }
  port.write(trailer, 2);
}
//
// receive - feed it bytes, it returns true when a complete frame with a good CRC has arrived
// (type, len and payload are then valid until the next Feed())
//
class LinkParser
{
public:
  uint8_t type = 0;
  uint8_t len = 0;
  uint8_t payload[BT_LINK_MAX_PAYLOAD];
  uint32_t badFrames = 0;    // CRC errors and oversize frames

  bool Feed(uint8_t value)
  {
    switch(state)
    {
      case WAIT_SYNC:
        if(value == BT_LINK_SYNC)
        {
          state = WAIT_TYPE;
        }
        return false;
      case WAIT_TYPE:
        type = value;
        crc = LinkCrc(0xFFFF, value);
        state = WAIT_LEN;
        return false;
      case WAIT_LEN:
        if(value > BT_LINK_MAX_PAYLOAD)
        {
          badFrames++;
          state = WAIT_SYNC;
          return false;
        }
        len = value;
        count = 0;
        crc = LinkCrc(crc, value);
        state = (len == 0) ? WAIT_CRC_LO : WAIT_PAYLOAD;
        return false;
      case WAIT_PAYLOAD:
        payload[count++] = value;
        crc = LinkCrc(crc, value);
        if(count >= len)
        {
          state = WAIT_CRC_LO;
        }
        return false;
      case WAIT_CRC_LO:
        crcLow = value;
        state = WAIT_CRC_HI;
        return false;
      case WAIT_CRC_HI:
        state = WAIT_SYNC;
        if((uint16_t)(crcLow | (value << 8)) == crc)
        {
          return true;
        }
        badFrames++;
        return false;
    }
    state = WAIT_SYNC;
    return false;
  }

private:
  enum State { WAIT_SYNC, WAIT_TYPE, WAIT_LEN, WAIT_PAYLOAD, WAIT_CRC_LO, WAIT_CRC_HI };
  State state = WAIT_SYNC;
  uint16_t crc = 0;
  uint8_t crcLow = 0;
  uint8_t count = 0;
};

#endif
