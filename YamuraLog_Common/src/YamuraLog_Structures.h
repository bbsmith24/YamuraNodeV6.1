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
#define SPEED_SIZE 8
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