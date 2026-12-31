#ifndef YAMURALOG_COMMON_H
#define YAMURALOG_COMMON_H
#include <Arduino.h>
//
// YamuraLog V5 (sensor data structures)
//
// Brian B. Smith
// brianbsmith.com
// February 2022
//
//  MIT License
//  Copyright (c) 2022 Brian B Smith - info@brianbsmith.com
//
//  Permission is hereby granted, free of charge, to any person obtaining a copy
//  of this software and associated documentation files (the "Software"), to deal
//  in the Software without restriction, including without limitation the rights
//  to use, copy, modify, merge, publish, distribute, sublicense, and / or sell
//  copies of the Software, and to permit persons to whom the Software is
//  furnished to do so, subject to the following conditions:
//
//  The above copyright notice and this permission notice shall be included in all
//  copies or substantial portions of the Software.
//
//  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
//  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
//  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
//  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
//  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
//  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
//  SOFTWARE.
// 
// 
// Nodes use 11 bit CAN identifiers
//          1
// 01234567890
// -------      7 bit node type   (0x00 to 0x3F)
//        ----  4 bit node number (0x00 to 0x0F)
// hub gets lowest possible number so it has bus priority
// YamuraLog device IDs (all use standard 11 bit IDs)
// HUB       0000001 0000      (only one allowed) 0x10  
// (0x20 was the Control box - obsolete, removed)
// A2D       0000011 0000-1111                    0x30-0x3F (this node)
// IMU       0000100 0000      (only one allowed) 0x40
// GPS       0000101 0000      (only one allowed) 0x50
// Tire      0000110 0000-1111                    0x60-0x6F
// Shock     0000111 0000-1111                    0x70-0x7F
// WheelSpd  0001000 0000-1111                    0x80-0x8F
// RPM       0001001 0000      (only one allowed) 0x90
// CAN       0001010 0000-0001 (only one allowed) 0xA0 OBD-II reading, 0xA1 status (YamuraNode_OBDII)
// BT        0001011 0000-0010 (only one allowed) 0xB0 OBD, 0xB1 TPMS, 0xB2 link status
//
// CAN setup
#define ARB_BAUD 500000
#define FD_BAUD  500000
//
// sample freq defines (value is sample rate in ms)
//
#define SAMPLE_1000Hz    1
#define SAMPLE_500Hz     2
#define SAMPLE_250Hz     4
#define SAMPLE_200Hz     5
#define SAMPLE_125Hz     8
#define SAMPLE_100Hz    10
#define SAMPLE_50Hz     20
#define SAMPLE_25Hz     40
#define SAMPLE_20Hz     50
#define SAMPLE_10Hz    100
#define SAMPLE_1Hz    1000
//
// timestamp structure (used by all)
//
union TimeStamp
{
  uint32_t timestamp;
  uint8_t byteBuffer[4];
} timeStampData;

//
// 0x10 HUB structures
// no structure, sends current millis value as heartbeat at regular intervals


//
// node configuration over CAN - low priority ids, below every data message
//   node -> hub: hello on NODE_HELLO_BASE + node id (e.g. 0x730 for A2D node 0), every
//                NODE_HELLO_INTERVAL_MS, carrying the CRC of the configuration it is running
//   hub -> node: configuration on NODE_CONFIG_BASE + node id (e.g. 0x630), sent by the hub when the
//                CRC differs from config.ini and it isn't logging. The node's next hello, with the
//                new CRC, is the acknowledgement.
// A node keeps its configuration in EEPROM (emulated in flash, survives power cycles and uploads),
// so it runs the same way without a hub configuration.
//
#define NODE_CONFIG_BASE 0x600
#define NODE_HELLO_BASE  0x700
#define NODE_HELLO_INTERVAL_MS 5000
#define NODE_MSG_HELLO  1
#define NODE_MSG_CONFIG 2
#define NODE_CONFIG_FROM_DEFAULTS 0   // hello: running the built-in defaults
#define NODE_CONFIG_FROM_STORED   1   // hello: running a configuration from EEPROM / the hub
#define NODE_HELLO_SIZE 8
struct __attribute__((packed)) Node_Hello_Structure
{
  uint8_t  msgType;          // NODE_MSG_HELLO
  uint8_t  firmwareVersion;
  uint16_t configCrc;        // CRC of the configuration in use (NodeConfigCrc)
  uint8_t  configSource;     // NODE_CONFIG_FROM_xx
  uint8_t  reserved[3];
};
//
// CRC-16/CCITT-FALSE - the hub computes the same one over its config.ini values
//
inline uint16_t NodeConfigCrc(const uint8_t *data, size_t length)
{
  uint16_t crc = 0xFFFF;
  for(size_t idx = 0; idx < length; idx++)
  {
    crc ^= (uint16_t)data[idx] << 8;
    for(int bit = 0; bit < 8; bit++)
    {
      crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
    }
  }
  return crc;
}
//
// A2D node configuration - the CRC covers settings (rate and port modes), little endian
//
#define AD_CONFIG_RATE_MIN_MS 1
#define AD_CONFIG_RATE_MAX_MS 1000
struct __attribute__((packed)) AD_Config_Settings
{
  uint16_t rateMs;           // sample interval (ms)
  uint8_t  portMode[8];      // AD_PORT_xx per port
};
#define AD_CONFIG_MSG_SIZE 16      // valid CAN FD length (14 used)
struct __attribute__((packed)) AD_Config_Message
{
  uint8_t  msgType;          // NODE_MSG_CONFIG
  uint8_t  reserved;
  AD_Config_Settings settings;
  uint16_t crc;              // NodeConfigCrc(settings)
  uint8_t  padding[2];
};
// the hub builds and reads these messages by byte offset (YamuraHubV6.1 CAN_NodeHello) -
// these fail the build if a field moves
static_assert(sizeof(Node_Hello_Structure) == NODE_HELLO_SIZE, "hello is 8 bytes");
static_assert(offsetof(Node_Hello_Structure, configCrc) == 2, "hub reads the hello CRC at byte 2");
static_assert(sizeof(AD_Config_Settings) == 10, "rate (2) + 8 port modes");
static_assert(offsetof(AD_Config_Message, settings) == 2, "hub writes settings at byte 2");
static_assert(offsetof(AD_Config_Message, crc) == 12, "hub writes the CRC at byte 12");
static_assert(sizeof(AD_Config_Message) == AD_CONFIG_MSG_SIZE, "config message is 16 bytes");
//
// GPS-RTK node (0x50) configuration - settings text for its ESP32 NTRIP bridge (WiFi networks,
// correction service and login), "key=value" lines ending in '\n', from the [gpsrtk] section
// of the hub's config.ini. Too long for one frame, so the hub sends it in pieces on
// NODE_CONFIG_BASE + 0x50, every piece a 64-byte CAN FD frame:
//   part: [0] NODE_MSG_CONFIG_PART, [1] text bytes in this piece (1-60), [2-3] offset (LE),
//         [4...] text
//   end:  [0] NODE_MSG_CONFIG_END, [1] 0, [2-3] total length (LE), [4-5] NodeConfigCrc of the
//         whole text (LE)
// The node's hello carries the CRC of the text the ESP32 is using (configSource
// NODE_CONFIG_FROM_STORED), NODE_CONFIG_FROM_DEFAULTS when it has none (secrets.h only), or
// NODE_CONFIG_NO_BRIDGE when no ESP32 is answering - the hub then sends nothing.
// Never written to the log file: it holds passwords.
//
#define NODE_MSG_CONFIG_PART      3
#define NODE_MSG_CONFIG_END       4
#define NODE_CONFIG_NO_BRIDGE     2   // hello: GPS-RTK node with no ESP32 answering
#define RTK_CONFIG_TEXT_MAX       512 // settings text, bytes
#define RTK_CONFIG_PART_HEADER    4
#define RTK_CONFIG_PART_DATA      60  // text bytes per 64-byte frame
#define RTK_CONFIG_FRAME_SIZE     64

//
// 0x30 A2D structures
//
#define AD_SIZE 21
struct __attribute__((packed)) AD_v2_Structure
{
  unsigned long timestamp;   // 1*4 =  4 bytes
  uint8_t digitalVal;        // 1 =    1 bytes (max 8 digital channels, 1 bit/channel)
  uint16_t analogVal[8];     // 8*2 = 16 bytes (max 8 analog channels)
                             // ------------
                             //       21 total bytes
};
union AD_v2_Data
{
  AD_v2_Structure dataStructure;
  uint8_t dataBuffer[AD_SIZE];
} adData;
//
// 0x30-0x3F A2D mask message (replaces AD_v2 - nodes and hub are updated together). Each of the
// 8 ports is off, analog or digital; the masks say which, so the message is as long as the ports
// in use and needs no configuration to decode:
//   timestamp (4) | analog mask (1) | digital mask (1) | digital bits (1) | analog values (2 each)
// bit n of each mask / of the digital bits is port n; analog values follow in port order.
// The hub logs it as a length-prefixed record (0xE0) of AD_MASK_LEN(analogMask) bytes - the CAN
// frame itself is padded up to a valid CAN FD length (8, 12, 16, 20, 24).
//
#define AD_PORTS 8
#define AD_MASK_HEADER_SIZE 7
#define AD_MASK_MAX_SIZE (AD_MASK_HEADER_SIZE + 2 * AD_PORTS)   // 23
#define AD_PORT_OFF     0
#define AD_PORT_ANALOG  1
#define AD_PORT_DIGITAL 2          // input with pull-up
inline uint8_t AD_MASK_LEN(uint8_t analogMask)
{
  return AD_MASK_HEADER_SIZE + 2 * __builtin_popcount(analogMask);
}
struct __attribute__((packed)) AD_Mask_Structure
{
  uint32_t timestamp;        // 4 bytes - hub time (ms)
  uint8_t  analogMask;       // 1 byte  - bit per port: analog
  uint8_t  digitalMask;      // 1 byte  - bit per port: digital
  uint8_t  digitalBits;      // 1 byte  - bit per port: digital value (only digital ports are meaningful)
  uint16_t analogVal[AD_PORTS]; // 2 bytes per analog port, in port order (only the first N are sent)
};
union AD_Mask_Data
{
  AD_Mask_Structure dataStructure;
  uint8_t dataBuffer[AD_MASK_MAX_SIZE];
} adMaskData;
//
// IMU structures
//
#define IMU_SIZE 16
struct __attribute__((packed)) IMU_Structure
{
  unsigned long timestamp;   // 1*4 =  4 bytes
  float accel[3];            // 3*4 = 12 bytes
                             // --------------
                             // 16 total bytes
};
union IMU_Data
{
  IMU_Structure dataStructure;
  uint8_t dataBuffer[IMU_SIZE];
} imuData;

//
// GPS structures
//
#define GPS_SIZE 28
struct __attribute__((packed)) GPS_Structure
{
  uint32_t timestamp;        // 4 bytes
  uint16_t gpsYear;          // 2
  uint8_t gpsMonth;          // 1
  uint8_t gpsDay;            // 1
  uint8_t gpsHour;           // 1
  uint8_t gpsMinute;         // 1
  uint8_t gpsSecond;         // 1
  int32_t latitude;          // 4
  int32_t longitude;         // 4
  int32_t course;            // 4
  int32_t speed;             // 4
  uint8_t SIV;               // 1
};
union GPS_Data
{
  GPS_Structure dataStructure;
  uint8_t dataBuffer[GPS_SIZE];
} gpsData;
//
// GPS-RTK node status (CAN 0x51), once a second: the state of its ESP32 NTRIP bridge, as the
// ESP32 reports it over the link (RtkLinkStatus in YamuraNode_GPSRTK/common/RTK_Link.h, where the
// state values are defined). The hub logs it as a length-prefixed record (0xE0) of
// RTK_STATUS_SIZE bytes, so a viewer that doesn't know it skips it.
// When bridgeAlive is 0 (no status from the ESP32 lately) the bridge fields are zero and
// correctionAgeMs is RTK_STATUS_AGE_NONE.
//
#define RTK_STATUS_ID       0x51
#define RTK_STATUS_SIZE     20
#define RTK_STATUS_AGE_NONE 0xFFFF   // not streaming, or over 65 s
struct __attribute__((packed)) RTK_Status_Structure
{
  uint32_t timestamp;        // 4 bytes - hub time (ms)
  uint8_t  bridgeAlive;      // 1 - 1: the ESP32 sent its status within the last 3 s
  uint8_t  wifiState;        // 1 - 0 no network saved, 1 searching, 2 connected
  int8_t   rssi;             // 1 - dBm, while connected
  uint8_t  ntripState;       // 1 - 0 no wifi, 1 no login, 2 waiting for position, 3 logging in,
                             //     4 streaming, 5 retrying, 6 refused
  uint8_t  ggaSource;        // 1 - position sent to the caster: 0 none, 1 F9P, 2 fallback
  uint8_t  framesPerSec;     // 1 - complete RTCM3 frames from the caster, last second
  uint16_t rtcmBytesPerSec;  // 2 - from the caster, last second
  uint16_t correctionAgeMs;  // 2 - since the last byte from the caster
  uint16_t f9pBytesPerSec;   // 2 - from the F9P's TX2 (GGA), last second
  uint16_t badFrames;        // 2 - RTCM3 CRC failures since the ESP32 started (saturates)
  uint8_t  hubSettings;      // 1 - 1: running settings from the hub, 0: secrets.h only
  uint8_t  reserved;         // 1
                             // --------
                             // 20 total bytes
};
static_assert(sizeof(RTK_Status_Structure) == RTK_STATUS_SIZE, "RTK status is 20 bytes (a valid CAN FD length)");

//
// Tire temp structures
//
#define IR_SIZE 64
struct __attribute__((packed)) IR_Structure
{
  unsigned long timestamp;   //  1*4 =  4 bytes
  uint8_t tempVal[60];       // 60*1 = 60 bytes
                             // ------------
                             // 64 total bytes
};
union IR_Data
{
  IR_Structure dataStructure;
  uint8_t dataBuffer[IR_SIZE];
} irData;

//
// Shock structures
// not defined yet

//
// WheelSpd structures
//
// speedVal is the time between pulses. SPEED_PERIOD_US set: the other bits are microseconds,
// 0 = wheel stopped. Clear (older nodes and logs): milliseconds. Same size either way, so the hub
// logs both.
//
#define SPEED_SIZE 8
#define SPEED_PERIOD_US 0x80000000UL
struct __attribute__((packed)) SPEED_Structure
{
  unsigned long timestamp;   // 1*4 =  4 bytes
  unsigned long speedVal;    // 1*4 =  4 bytes
                             // ------------
                             //        8 total bytes
};
union SPEED_Data
{
  SPEED_Structure dataStructure;
  uint8_t dataBuffer[SPEED_SIZE];
} speedData;

//
// 0x90 RPM structures
//
#define RPM_SIZE 12                // valid CAN FD length
struct __attribute__((packed)) RPM_Structure
{
  uint32_t timestamp;        // 4 bytes - hub time (ms) of the latest tach pulse
  uint32_t periodUs;         // 4 bytes - averaged time between tach pulses (us), 0 = engine stopped
  uint16_t rpm;              // 2 bytes - engine rpm
  uint8_t  shiftState;       // 1 byte  - 0 off, 1 shift light on, 2 redline (flashing)
  uint8_t  reserved;         // 1 byte
                             // ------------
                             //       12 total bytes
};
union RPM_Data
{
  RPM_Structure dataStructure;
  uint8_t dataBuffer[RPM_SIZE];
} rpmData;

//
// 0xA0-0xA1 hardwired OBD-II node (YamuraNode_OBDII) structures
// one node; the low nibble is the record type, not a node number
//
#define OBD_READING_ID 0xA0
#define OBD_STATUS_ID  0xA1
//
// 0xA0 OBD-II reading - same layout as the Bluetooth node's 0xB0 record: the raw reply bytes,
// the viewer applies the PID's formula (e.g. mode 0x01 PID 0x0C RPM = (256*A + B) / 4)
//
#define OBD_READING_SIZE 12        // valid CAN FD length
struct __attribute__((packed)) OBD_Reading_Structure
{
  uint32_t timestamp;        // 4 bytes - hub time (ms) the reply arrived
  uint8_t  mode;             // 1 byte  - OBD mode, e.g. 0x01 current data
  uint8_t  pid;              // 1 byte  - PID
  uint8_t  byteCount;        // 1 byte  - data bytes used (1-4)
  uint8_t  data[4];          // 4 bytes - A, B, C, D
  uint8_t  ecu;              // 1 byte  - responding ECU (reply id - 0x7E8: 0 = engine)
                             // ------------
                             //       12 total bytes
};
union OBD_Reading_Data
{
  OBD_Reading_Structure dataStructure;
  uint8_t dataBuffer[OBD_READING_SIZE];
} obdReadingData;
//
// 0xA1 status - sent once a second
//
#define OBD_STATUS_SIZE 12         // valid CAN FD length
#define OBD_STATE_STARTING   0     // finding which PIDs the car supports
#define OBD_STATE_POLLING    1     // polling PIDs
#define OBD_STATE_NO_REPLY   2     // the car isn't answering (ignition off, wrong bit rate, not connected)
struct __attribute__((packed)) OBD_Status_Structure
{
  uint32_t timestamp;        // 4 bytes - hub time (ms)
  uint8_t  state;            // 1 byte  - OBD_STATE_xx
  uint8_t  supportedPids;    // 1 byte  - configured PIDs the car supports
  uint16_t requests;         // 2 bytes - requests in the last second
  uint16_t replies;          // 2 bytes - replies in the last second
  uint8_t  sendFailures;     // 1 byte  - requests that couldn't be sent in the last second (no ACK on
                             //           the car bus: not connected or wrong bit rate), capped at 255
  uint8_t  reserved;         // 1 byte
                             // ------------
                             //       12 total bytes
};
union OBD_Status_Data
{
  OBD_Status_Structure dataStructure;
  uint8_t dataBuffer[OBD_STATUS_SIZE];
} obdStatusData;

//
// 0xB0-0xB2 Bluetooth node structures (YamuraNode_BT)
// one node; the low nibble is the record type, not a node number
//
#define BT_OBD_ID    0xB0
#define BT_TPMS_ID   0xB1
#define BT_STATUS_ID 0xB2
//
// 0xB0 OBD-II reading - the raw reply bytes; the viewer applies the PID's formula
// (e.g. mode 0x01 PID 0x0C RPM = (256*A + B) / 4)
//
#define BT_OBD_SIZE 12             // valid CAN FD length
struct __attribute__((packed)) BT_OBD_Structure
{
  uint32_t timestamp;        // 4 bytes - hub time (ms) the reply was received
  uint8_t  mode;             // 1 byte  - OBD mode, e.g. 0x01 current data
  uint8_t  pid;              // 1 byte  - PID
  uint8_t  byteCount;        // 1 byte  - data bytes used (1-4)
  uint8_t  data[4];          // 4 bytes - A, B, C, D
  uint8_t  reserved;         // 1 byte
                             // ------------
                             //       12 total bytes
};
union BT_OBD_Data
{
  BT_OBD_Structure dataStructure;
  uint8_t dataBuffer[BT_OBD_SIZE];
} btObdData;
//
// 0xB1 TPMS reading
//
#define BT_TPMS_SIZE 12            // valid CAN FD length
#define TPMS_WHEEL_FL 0
#define TPMS_WHEEL_FR 1
#define TPMS_WHEEL_RL 2
#define TPMS_WHEEL_RR 3
#define TPMS_FLAG_ALARM   0x01     // sensor reports an alarm (leak, low pressure)
#define TPMS_FLAG_NO_TEMP 0x02     // sensor has no temperature
#define TPMS_FLAG_NO_BATT 0x04     // sensor has no battery level
struct __attribute__((packed)) BT_TPMS_Structure
{
  uint32_t timestamp;        // 4 bytes - hub time (ms) the advertisement was received
  uint8_t  wheel;            // 1 byte  - TPMS_WHEEL_xx
  uint8_t  flags;            // 1 byte  - TPMS_FLAG_xx
  uint16_t pressure;         // 2 bytes - 0.1 kPa (gauge)
  int16_t  temperature;      // 2 bytes - 0.1 deg C
  uint8_t  battery;          // 1 byte  - percent
  int8_t   rssi;             // 1 byte  - dBm
                             // ------------
                             //       12 total bytes
};
union BT_TPMS_Data
{
  BT_TPMS_Structure dataStructure;
  uint8_t dataBuffer[BT_TPMS_SIZE];
} btTpmsData;
//
// 0xB2 link status - sent once a second
//
#define BT_STATUS_SIZE 12          // valid CAN FD length
#define BT_OBD_STATE_OFF        0  // no OBD device configured
#define BT_OBD_STATE_SEARCHING  1  // connecting to the dongle
#define BT_OBD_STATE_INIT       2  // connected, initializing the ELM327
#define BT_OBD_STATE_POLLING    3  // polling PIDs
#define BT_OBD_STATE_NO_REPLY   4  // connected, but the car isn't answering
struct __attribute__((packed)) BT_STATUS_Structure
{
  uint32_t timestamp;        // 4 bytes - hub time (ms)
  uint8_t  obdState;         // 1 byte  - BT_OBD_STATE_xx
  int8_t   obdRssi;          // 1 byte  - dBm, 0 = unknown
  uint8_t  tpmsSeen;         // 1 byte  - bit per wheel, set if heard in the last 60 s
  uint8_t  espAlive;         // 1 byte  - 1 if the ESP32 sent anything in the last 3 s
  uint16_t obdRequests;      // 2 bytes - OBD requests in the last second
  uint16_t obdReplies;       // 2 bytes - OBD replies in the last second
                             // ------------
                             //       12 total bytes
};
union BT_STATUS_Data
{
  BT_STATUS_Structure dataStructure;
  uint8_t dataBuffer[BT_STATUS_SIZE];
} btStatusData;

#endif