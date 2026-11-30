#ifndef OBD_NODE_CONFIG_H
#define OBD_NODE_CONFIG_H
//
// YamuraNode_OBDII configuration
//
#include <Arduino.h>

//
// car CAN bus (OBD-II connector pins 6 CAN-H, 14 CAN-L). 500 kbit/s 11-bit is what almost every
// CAN car (2008 on in the US) uses for OBD-II; some use 250 kbit/s
//
#define OBD_BITRATE 500000

//
// who to ask: 0x7E0 is the engine ECU's physical address, so only the engine answers (one reply
// per request, the fastest polling). 0x7DF asks every ECU - the transmission etc. may answer too.
// Replies come from the request id + 8 (0x7E8 for the engine); with 0x7DF any of 0x7E8-0x7EF
//
#define OBD_REQUEST_ID 0x7E0
#define OBD_REPLY_FIRST 0x7E8
#define OBD_REPLY_LAST  0x7EF

#define OBD_REPLY_TIMEOUT_MS 50    // ECUs answer in about 5-20 ms
#define OBD_MAX_NO_REPLY 10        // requests in a row without a reply before the car counts as not answering
#define OBD_RETRY_MS 2000          // while the car isn't answering, try again this often

//
// PIDs to poll (mode 0x01): PID and interval (ms). PIDs the car doesn't support are dropped at
// start-up (it reports its supported PIDs). Each request takes one round trip, about 5-20 ms, so
// the total is roughly 50-150 requests a second across all PIDs.
//
struct PidConfig
{
  uint8_t pid;
  uint16_t intervalMs;
};
static const PidConfig OBD_PIDS[] =
{
  { 0x0C,   20 },   // engine RPM            (256A + B) / 4
  { 0x0D,   50 },   // vehicle speed km/h    A
  { 0x11,   20 },   // throttle position %   100A / 255
  { 0x49,   50 },   // accelerator pedal D % 100A / 255
  { 0x0B,  100 },   // intake manifold kPa   A
  { 0x0E,  100 },   // timing advance deg    A / 2 - 64
  { 0x05, 1000 },   // coolant temp C        A - 40
  { 0x0F, 1000 },   // intake air temp C     A - 40
  { 0x5C, 1000 },   // oil temp C            A - 40
  { 0x42, 1000 },   // module voltage V      (256A + B) / 1000
};

#endif
