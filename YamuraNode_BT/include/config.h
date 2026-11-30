#ifndef BT_NODE_CONFIG_H
#define BT_NODE_CONFIG_H
//
// YamuraNode_BT configuration - pushed to the ESP32 every time it starts
//
#include "BT_Link.h"

//
// OBD-II dongle (ELM327 compatible)
//   LINK_OBD_NONE    - no dongle
//   LINK_OBD_CLASSIC - Bluetooth Classic serial port (older Kiwi models, most ELM327 clones)
//   LINK_OBD_BLE     - BLE serial service (iOS-compatible dongles - check yours with nRF Connect)
// Set OBD_USE_MAC to 1 and fill in OBD_MAC to connect by address instead of name.
// For BLE, OBD_BLE_SERVICE / NOTIFY / WRITE are the dongle's serial service and characteristics.
// FFF0 / FFF1 / FFF2 is common on ELM327 BLE clones, others use FFE0 / FFE1 / FFE1 -
// look the dongle up in nRF Connect and use what it shows.
//
#define OBD_TRANSPORT    LINK_OBD_NONE
#define OBD_NAME         "Kiwi 3"
#define OBD_USE_MAC      0
#define OBD_MAC          { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }
#define OBD_BLE_SERVICE  0xFFF0
#define OBD_BLE_NOTIFY   0xFFF1
#define OBD_BLE_WRITE    0xFFF2

//
// PIDs to poll: mode, PID, interval (ms). Each request takes roughly 30-60 ms through the
// dongle and the car, so the total across all PIDs is about 15-30 requests a second.
//
static const LinkCfgPid OBD_PIDS[] =
{
  { 0x01, 0x0C,  100 },   // engine RPM            (256A + B) / 4
  { 0x01, 0x0D,  100 },   // vehicle speed km/h    A
  { 0x01, 0x11,  100 },   // throttle position %   100A / 255
  { 0x01, 0x05, 1000 },   // coolant temp C        A - 40
  { 0x01, 0x0F, 1000 },   // intake air temp C     A - 40
};

//
// TPMS sensors: wheel, decoder format, MAC address.
// With no sensors listed, the ESP32 runs in discovery mode: it prints every BLE advertisement that
// carries manufacturer data to the Teensy's USB serial, to find the sensors and work out their format.
// TPMS_FORMAT_LOG_ONLY prints one sensor's advertisements without decoding them.
//
static const LinkCfgTpms TPMS_SENSORS[] =
{
  // { LINK_WHEEL_FL, TPMS_FORMAT_LOG_ONLY, { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
  { 0xFF, 0, { 0, 0, 0, 0, 0, 0 } },    // placeholder so the array isn't empty - wheel 0xFF is skipped
};

#endif
