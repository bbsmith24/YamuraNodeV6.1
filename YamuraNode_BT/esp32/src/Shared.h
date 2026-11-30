#ifndef BT_SHARED_H
#define BT_SHARED_H
//
// state shared by the ESP32 tasks: configuration from the Teensy, and the queue of frames
// waiting to go to the Teensy (OBD task and BLE scan callback -> loop())
//
#include <Arduino.h>
#include "BT_Link.h"

#define FIRMWARE_VERSION 1
#define MAX_PIDS 16
#define MAX_TPMS 8
#define TPMS_SEEN_MS 60000      // a wheel counts as seen if heard this recently

// configuration (written before the tasks start, read-only after)
extern LinkCfgObd obdConfig;
extern LinkCfgPid pidConfig[MAX_PIDS];
extern int pidCount;
extern LinkCfgTpms tpmsConfig[MAX_TPMS];
extern int tpmsCount;

// frames for the Teensy
struct OutFrame
{
  uint8_t type;
  uint8_t len;
  uint32_t measuredMs;          // millis() when measured - loop() turns it into ageMs
  uint8_t data[BT_LINK_MAX_PAYLOAD];
};
void QueueFrame(uint8_t type, const void *data, uint8_t len, uint32_t measuredMs);
void LogToTeensy(const char *format, ...);

// status counters (written by the tasks, read once a second by loop())
extern volatile uint8_t obdState;
extern volatile int8_t obdRssi;
extern volatile uint16_t obdRequestCount;
extern volatile uint16_t obdReplyCount;
extern volatile uint32_t tpmsLastSeen[4];

#endif
