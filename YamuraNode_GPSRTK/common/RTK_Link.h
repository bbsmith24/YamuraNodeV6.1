#ifndef RTK_LINK_H
#define RTK_LINK_H
//
// YamuraNode_GPSRTK - serial link between the Teensy 4.0 (GPS-RTK node) and the ESP32 NTRIP bridge
// shared by both projects: YamuraNode_GPSRTK (Teensy) and YamuraNode_GPSRTK/esp32
//
// Same frame as the BT node's link (YamuraNode_BT/common/BT_Link.h):
//   0xA5 | type | len | payload (len bytes, max RTK_LINK_MAX_PAYLOAD) | CRC-16 (low byte first)
// the CRC (CCITT, init 0xFFFF) covers type, len and payload
// both processors are little endian, so the packed structs below go over the wire as they are
//
// Wiring: ESP32 GPIO26 -> 1k -> Teensy 7 (RX2), Teensy 8 (TX2) -> 1k -> ESP32 GPIO25, and GND.
// Each 1k sits at the receiving end and keeps the current into an unpowered board's pin under
// ~1 mA when the other one is powered first. No reset line (the ESP32 has its own watchdog).
//
#include <Arduino.h>

#define RTK_LINK_BAUD        115200  // a status frame a second and a few log lines - no need for more
#define RTK_LINK_SYNC        0xA5
#define RTK_LINK_MAX_PAYLOAD 200

// ESP32 -> Teensy
#define RTK_LINK_HELLO   0x01  // RtkLinkHello - the ESP32 started
#define RTK_LINK_STATUS  0x04  // RtkLinkStatus, once a second
#define RTK_LINK_LOG     0x05  // text for the Teensy's USB serial (connects, refusals, retries)
// Teensy -> ESP32: settings from the hub ([gpsrtk] in its config.ini, sent over CAN), passed on
// in pieces. The ESP32 checks the CRC, saves the text and restarts with it; its HELLO and
// STATUS carry the CRC of the settings it is using, which the Teensy reports to the hub.
#define RTK_LINK_SETTINGS_PART 0x10  // uint16_t offset, then text (up to RTK_LINK_SETTINGS_DATA)
#define RTK_LINK_SETTINGS_END  0x11  // RtkLinkSettingsEnd - all pieces sent: check and use it
#define RTK_LINK_SETTINGS_MAX  512   // = RTK_CONFIG_TEXT_MAX in YamuraLog_Structures.h
#define RTK_LINK_SETTINGS_DATA 192

// RtkLinkStatus.wifiState
#define RTK_WIFI_NO_NETWORK  0  // no network saved (secrets.h or the ESP32 console)
#define RTK_WIFI_SEARCHING   1
#define RTK_WIFI_CONNECTED   2

// RtkLinkStatus.ntripState
#define RTK_NTRIP_NO_WIFI    0
#define RTK_NTRIP_NO_LOGIN   1
#define RTK_NTRIP_WAIT_GGA   2  // no position yet (a NEAREST mount needs one)
#define RTK_NTRIP_LOGGING_IN 3
#define RTK_NTRIP_STREAMING  4
#define RTK_NTRIP_RETRYING   5
#define RTK_NTRIP_REFUSED    6  // bad login or unknown mount

// RtkLinkStatus.ggaSource - where the position sent to the caster comes from
#define RTK_GGA_NONE         0
#define RTK_GGA_F9P          1
#define RTK_GGA_SAVED        2  // the fallback position (the F9P has no fix, or sends no GGA)

#define RTK_AGE_NONE         0xFFFF  // correctionAgeMs: not streaming, or over 65 s

struct __attribute__((packed)) RtkLinkHello
{
  uint16_t firmwareVersion;
  uint8_t  hubSettings;      // 1: running settings from the hub, 0: secrets.h only
  uint16_t settingsCrc;      // RtkSettingsCrc of the hub settings text ("" when none)
};
struct __attribute__((packed)) RtkLinkSettingsEnd
{
  uint16_t length;           // whole text
  uint16_t crc;              // RtkSettingsCrc of the whole text
};
struct __attribute__((packed)) RtkLinkStatus
{
  uint8_t  wifiState;        // RTK_WIFI_xx
  int8_t   rssi;             // dBm, while connected
  uint8_t  ntripState;       // RTK_NTRIP_xx
  uint8_t  ggaSource;        // RTK_GGA_xx
  uint16_t rtcmBytesPerSec;  // from the caster, last second
  uint16_t correctionAgeMs;  // since the last byte from the caster; RTK_AGE_NONE when not streaming
  uint8_t  framesPerSec;     // complete RTCM3 frames, last second
  uint8_t  hubSettings;      // as in RtkLinkHello
  uint16_t f9pBytesPerSec;   // anything from the F9P's TX2, last second (0: no GGA output, or wiring)
  uint16_t badFrames;        // RTCM3 CRC failures since start (saturates)
  uint16_t settingsCrc;      // as in RtkLinkHello
};

inline const char *RtkNtripStateText(uint8_t state)
{
  switch(state)
  {
    case RTK_NTRIP_NO_WIFI:    return "no wifi";
    case RTK_NTRIP_NO_LOGIN:   return "no login";
    case RTK_NTRIP_WAIT_GGA:   return "waiting for position";
    case RTK_NTRIP_LOGGING_IN: return "logging in";
    case RTK_NTRIP_STREAMING:  return "streaming";
    case RTK_NTRIP_RETRYING:   return "retrying";
    case RTK_NTRIP_REFUSED:    return "refused";
  }
  return "?";
}

//
// CRC-16/CCITT-FALSE
//
inline uint16_t RtkLinkCrc(uint16_t crc, uint8_t value)
{
  crc ^= (uint16_t)value << 8;
  for(int bit = 0; bit < 8; bit++)
  {
    crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
  }
  return crc;
}
// the same CRC over a block - the hub's NodeConfigCrc, so settings CRCs match end to end
inline uint16_t RtkSettingsCrc(const void *data, size_t length)
{
  const uint8_t *bytes = (const uint8_t *)data;
  uint16_t crc = 0xFFFF;
  for(size_t idx = 0; idx < length; idx++)
  {
    crc = RtkLinkCrc(crc, bytes[idx]);
  }
  return crc;
}
//
// send one frame
//
inline void RtkLinkSend(Stream &port, uint8_t type, const void *payload, uint8_t len)
{
  const uint8_t *bytes = (const uint8_t *)payload;
  uint16_t crc = 0xFFFF;
  crc = RtkLinkCrc(crc, type);
  crc = RtkLinkCrc(crc, len);
  for(int idx = 0; idx < len; idx++)
  {
    crc = RtkLinkCrc(crc, bytes[idx]);
  }
  uint8_t header[3] = { RTK_LINK_SYNC, type, len };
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
class RtkLinkParser
{
public:
  uint8_t type = 0;
  uint8_t len = 0;
  uint8_t payload[RTK_LINK_MAX_PAYLOAD];
  uint32_t badFrames = 0;    // CRC errors and oversize frames

  bool Feed(uint8_t value)
  {
    switch(state)
    {
      case WAIT_SYNC:
        if(value == RTK_LINK_SYNC)
        {
          state = WAIT_TYPE;
        }
        return false;
      case WAIT_TYPE:
        type = value;
        crc = RtkLinkCrc(0xFFFF, value);
        state = WAIT_LEN;
        return false;
      case WAIT_LEN:
        if(value > RTK_LINK_MAX_PAYLOAD)
        {
          badFrames++;
          state = WAIT_SYNC;
          return false;
        }
        len = value;
        count = 0;
        crc = RtkLinkCrc(crc, value);
        state = (len == 0) ? WAIT_CRC_LO : WAIT_PAYLOAD;
        return false;
      case WAIT_PAYLOAD:
        payload[count++] = value;
        crc = RtkLinkCrc(crc, value);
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
