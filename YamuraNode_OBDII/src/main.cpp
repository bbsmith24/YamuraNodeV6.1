// YamuraLog V6.1 (Teensy 4.0 hardwired OBD-II node)
// Teensy 4.0: car CAN (OBD-II) on CAN1, YamuraLog CAN FD on CAN3
//
// Brian B. Smith
// brianbsmith.com
// November 2026
// Part of the YamuraLog project
//
// Polls OBD-II mode 0x01 PIDs over the car's CAN bus (ISO 15765-4, 11-bit ids) and sends each reply to
// the hub as a 0xA0 record (raw reply bytes, same layout as the Bluetooth node's 0xB0), plus a 0xA1
// status record once a second. At start-up it asks the car which PIDs it supports and drops the
// configured ones it doesn't. Only OBD requests are ever sent on the car's bus.
//
//#define VERBOSE // uncomment for debug output to serial
//#define EXTRA_VERBOSE // uncomment for more debug output to serial
#include <FlexCAN_T4.h>
#include "..\..\YamuraLog_Common\src\YamuraLog_Structures.h"
#include "config.h"

#define STATUS_LED 13
// using 11 bit Identifiers
// 7 bit node type   (0x00 to 0x3F)
// 4 bit node number (0x00 to 0x0F)
// hub gets lowest possible number so it has bus priority
// YamuraLog device IDs (all use standard 11 bit IDs)
// HUB       0000001 0000      (one allowed) 0x10
// (0x20 was the Control box - obsolete, removed)
// A2D       0000011 0000-1111               0x30-0x3F
// Accel     0000100 0000      (one allowed) 0x40
// GPS       0000101 0000      (one allowed) 0x50
// Tire      0000110 0000-1111               0x60-0x6F
// Shock     0000111 0000-1111               0x70-0x7F
// WheelSpd  0001000 0000-1111               0x80-0x8F
// RPM       0001001 0000      (one allowed) 0x90
// CAN       0001010 0000-0001 (one allowed) 0xA0 OBD-II reading, 0xA1 status (this node)
// BT        0001011 0000-0010 (one allowed) 0xB0 OBD, 0xB1 TPMS, 0xB2 status
//
// car CAN: CAN1 is pins 22 (CTX1) and 23 (CRX1), through a 3.3 V CAN transceiver to the OBD-II
// connector pins 6 (CAN-H) and 14 (CAN-L), ground to pin 4/5. No terminating resistor - the car's
// bus is already terminated.
//
#define STATUS_INTERVAL_MS 1000
#define MAX_PIDS 32
//
// YamuraLog CAN FD (CAN3) and car CAN (CAN1)
//
FlexCAN_T4FD<CAN3, RX_SIZE_256, TX_SIZE_16> canFD;
FlexCAN_T4<CAN1, RX_SIZE_256, TX_SIZE_16> carCan;
char buffer512[512];
// adjust for local to hub time
uint32_t deltaTime = 0;
//
// polling state
//
bool pidSupported[256];             // mode 0x01 PIDs the car reports (index = PID)
PidConfig activePids[MAX_PIDS];     // configured PIDs the car supports
uint32_t lastRequestMs[MAX_PIDS];
int activePidCount = 0;
uint8_t state = OBD_STATE_STARTING;
// one request in flight at a time
bool waiting = false;
uint8_t waitingPid = 0;
uint32_t requestSentMs = 0;
int noReplyCount = 0;
uint32_t lastRetryMs = 0;
// status counters (per second)
uint16_t requestCount = 0;
uint16_t replyCount = 0;
uint16_t sendFailureCount = 0;
uint32_t lastStatusMs = 0;
//
//
bool SendObdRequest(uint8_t mode, uint8_t pid);
bool ReadObdReply(uint8_t mode, uint8_t pid, uint8_t *data, uint8_t &byteCount, uint8_t &ecu);
bool FindSupportedPids();
void PollNextPid();
void SendStatus();
void SendCan(uint32_t id, const uint8_t *buf, uint8_t len);
void HubMessages();

void setup(void)
{
  pinMode(STATUS_LED, OUTPUT);
  digitalWrite(STATUS_LED, HIGH);
  Serial.begin(115200);
  delay(1000);
  #ifdef VERBOSE
  Serial.println("YamuraLog OBD-II Node/Teensy 4.0");
  #endif
  digitalWrite(STATUS_LED, LOW);
  //
  // YamuraLog CAN-FD setup
  //
  canFD.begin();
  CANFD_timings_t config;
  config.clock = CLK_24MHz;
  config.baudrate = ARB_BAUD;
  config.baudrateFD = FD_BAUD;
  config.propdelay = 190;
  config.bus_length = 1;
  config.sample = 75;
  canFD.setRegions(64);
  canFD.setBaudRateAdvanced(config, 1, 1);
  canFD.setMBFilter(REJECT_ALL);
  // mailbox 0 - messages from the hub, ignore all others
  canFD.setMBFilterRange(MB0, 0x10, 0x10);
  canFD.enhanceFilter(MB0);
  //
  // car CAN setup - only OBD replies are accepted, the rest of the car's traffic is filtered out
  //
  carCan.begin();
  carCan.setBaudRate(OBD_BITRATE);
  carCan.setMaxMB(16);
  carCan.enableFIFO();
  carCan.setFIFOFilter(REJECT_ALL);
  carCan.setFIFOFilterRange(0, OBD_REPLY_FIRST, OBD_REPLY_LAST, STD);
}
//
// loop - hub messages, OBD polling, status
//
void loop()
{
  // needed for sequential frame transmit and callback queues
  canFD.events();
  HubMessages();
  if(state != OBD_STATE_POLLING)
  {
    // find the car's PIDs at start-up, and again every OBD_RETRY_MS while it isn't answering
    if(lastRetryMs == 0 || millis() - lastRetryMs >= OBD_RETRY_MS)
    {
      lastRetryMs = millis();
      if(FindSupportedPids())
      {
        state = OBD_STATE_POLLING;
        noReplyCount = 0;
      }
      else
      {
        state = OBD_STATE_NO_REPLY;
      }
    }
  }
  else
  {
    PollNextPid();
  }
  if(millis() - lastStatusMs >= STATUS_INTERVAL_MS)
  {
    lastStatusMs = millis();
    SendStatus();
  }
}
//
// ISO-TP single frame request: length, mode, PID, padding
//
bool SendObdRequest(uint8_t mode, uint8_t pid)
{
  CAN_message_t msg;
  msg.id = OBD_REQUEST_ID;
  msg.len = 8;
  msg.buf[0] = 0x02;
  msg.buf[1] = mode;
  msg.buf[2] = pid;
  for(int idx = 3; idx < 8; idx++)
  {
    msg.buf[idx] = 0x55;   // padding
  }
  requestCount++;
  if(carCan.write(msg) <= 0)
  {
    sendFailureCount++;
    return false;
  }
  return true;
}
//
// one reply frame for mode/PID, if one is waiting: single frame, length, mode + 0x40, PID, data.
// Negative responses (0x7F) and replies to other requests are skipped
//
bool ReadObdReply(uint8_t mode, uint8_t pid, uint8_t *data, uint8_t &byteCount, uint8_t &ecu)
{
  CAN_message_t msg;
  while(carCan.read(msg))
  {
    if(msg.id < OBD_REPLY_FIRST || msg.id > OBD_REPLY_LAST || msg.len < 3)
    {
      continue;
    }
    uint8_t length = msg.buf[0] & 0x0F;          // single frame: low nibble is the length
    if((msg.buf[0] & 0xF0) != 0x00 || length < 2 || length > 7)
    {
      continue;                                  // multi-frame replies aren't used for these PIDs
    }
    if(msg.buf[1] != (uint8_t)(mode + 0x40) || msg.buf[2] != pid)
    {
      continue;
    }
    byteCount = length - 2;
    if(byteCount > 4)
    {
      byteCount = 4;
    }
    for(int idx = 0; idx < byteCount; idx++)
    {
      data[idx] = msg.buf[3 + idx];
    }
    ecu = (uint8_t)(msg.id - OBD_REPLY_FIRST);
    return true;
  }
  return false;
}
//
// ask for the supported-PID bitmaps (PIDs 0x00, 0x20, 0x40, 0x60 - each reports the next 32) and keep
// the configured PIDs the car supports. False if the car doesn't answer
//
bool FindSupportedPids()
{
  memset(pidSupported, 0, sizeof(pidSupported));
  state = OBD_STATE_STARTING;
  for(int base = 0x00; base <= 0x60; base += 0x20)
  {
    // a bitmap PID is only asked for if the previous bitmap says it exists (bit 0 of D)
    if(base != 0x00 && !pidSupported[base])
    {
      break;
    }
    uint8_t data[4] = {};
    uint8_t byteCount = 0;
    uint8_t ecu = 0;
    bool answered = false;
    if(SendObdRequest(0x01, base))
    {
      uint32_t start = millis();
      while(millis() - start < OBD_REPLY_TIMEOUT_MS * 4)
      {
        if(ReadObdReply(0x01, base, data, byteCount, ecu))
        {
          answered = (byteCount == 4);
          break;
        }
        canFD.events();
      }
    }
    if(!answered)
    {
      if(base == 0x00)
      {
        #ifdef VERBOSE
        Serial.println("OBD: no reply to 0100 - ignition on? bit rate right?");
        #endif
        return false;
      }
      break;
    }
    replyCount++;
    uint32_t bits = ((uint32_t)data[0] << 24) | ((uint32_t)data[1] << 16) | ((uint32_t)data[2] << 8) | data[3];
    for(int bit = 0; bit < 32; bit++)
    {
      if(bits & (0x80000000UL >> bit))
      {
        pidSupported[base + 1 + bit] = true;
      }
    }
  }
  activePidCount = 0;
  for(size_t idx = 0; idx < sizeof(OBD_PIDS) / sizeof(OBD_PIDS[0]) && activePidCount < MAX_PIDS; idx++)
  {
    if(pidSupported[OBD_PIDS[idx].pid])
    {
      activePids[activePidCount] = OBD_PIDS[idx];
      lastRequestMs[activePidCount] = 0;
      activePidCount++;
    }
    #ifdef VERBOSE
    else
    {
      Serial.printf("OBD: car doesn't support PID %02X - skipped\n", OBD_PIDS[idx].pid);
    }
    #endif
  }
  #ifdef VERBOSE
  Serial.printf("OBD: polling %d of %d configured PIDs\n", activePidCount, (int)(sizeof(OBD_PIDS) / sizeof(OBD_PIDS[0])));
  #endif
  waiting = false;
  return true;
}
//
// one step of polling: collect the reply to the request in flight, or send the next one
//
void PollNextPid()
{
  if(waiting)
  {
    uint8_t data[4] = {};
    uint8_t byteCount = 0;
    uint8_t ecu = 0;
    if(ReadObdReply(0x01, waitingPid, data, byteCount, ecu))
    {
      waiting = false;
      noReplyCount = 0;
      replyCount++;
      obdReadingData.dataStructure.timestamp = millis() + deltaTime;
      obdReadingData.dataStructure.mode = 0x01;
      obdReadingData.dataStructure.pid = waitingPid;
      obdReadingData.dataStructure.byteCount = byteCount;
      memset(obdReadingData.dataStructure.data, 0, 4);
      memcpy(obdReadingData.dataStructure.data, data, byteCount);
      obdReadingData.dataStructure.ecu = ecu;
      SendCan(OBD_READING_ID, obdReadingData.dataBuffer, OBD_READING_SIZE);
      #ifdef EXTRA_VERBOSE
      Serial.printf("OBD %02X: %02X %02X %02X %02X (%u bytes, %lu ms)\n", waitingPid,
                    data[0], data[1], data[2], data[3], byteCount, millis() - requestSentMs);
      #endif
    }
    else if(millis() - requestSentMs >= OBD_REPLY_TIMEOUT_MS)
    {
      waiting = false;
      if(++noReplyCount >= OBD_MAX_NO_REPLY)
      {
        #ifdef VERBOSE
        Serial.println("OBD: car stopped answering");
        #endif
        state = OBD_STATE_NO_REPLY;
        lastRetryMs = millis();
      }
    }
    return;
  }
  // send the request for the PID that is most overdue
  int next = -1;
  uint32_t mostOverdue = 0;
  uint32_t now = millis();
  for(int idx = 0; idx < activePidCount; idx++)
  {
    uint32_t since = now - lastRequestMs[idx];
    if(since >= activePids[idx].intervalMs && since - activePids[idx].intervalMs >= mostOverdue)
    {
      mostOverdue = since - activePids[idx].intervalMs;
      next = idx;
    }
  }
  if(next < 0)
  {
    return;
  }
  lastRequestMs[next] = now;
  if(SendObdRequest(0x01, activePids[next].pid))
  {
    waiting = true;
    waitingPid = activePids[next].pid;
    requestSentMs = now;
  }
}
//
// once a second: state and request/reply counts
//
void SendStatus()
{
  obdStatusData.dataStructure.timestamp = millis() + deltaTime;
  obdStatusData.dataStructure.state = state;
  obdStatusData.dataStructure.supportedPids = (uint8_t)activePidCount;
  obdStatusData.dataStructure.requests = requestCount;
  obdStatusData.dataStructure.replies = replyCount;
  obdStatusData.dataStructure.sendFailures = (sendFailureCount > 255) ? 255 : (uint8_t)sendFailureCount;
  obdStatusData.dataStructure.reserved = 0;
  SendCan(OBD_STATUS_ID, obdStatusData.dataBuffer, OBD_STATUS_SIZE);
  #ifdef VERBOSE
  Serial.printf("OBD state %u: %u requests, %u replies, %u send failures\n", state, requestCount, replyCount, sendFailureCount);
  #endif
  requestCount = 0;
  replyCount = 0;
  sendFailureCount = 0;
  digitalWrite(STATUS_LED, (state == OBD_STATE_POLLING) ? HIGH : LOW);
}
//
// send one CAN FD frame to the hub
//
void SendCan(uint32_t id, const uint8_t *buf, uint8_t len)
{
  CANFD_message_t msg;
  msg.len = len;
  msg.id = id;
  msg.seq = 1;
  memcpy(msg.buf, buf, len);
  canFD.write(msg);
}
//
// hub heartbeat - keeps timestamps in hub time
//
void HubMessages()
{
  CANFD_message_t msg;
  if (canFD.readMB(msg))
  {
    if(msg.id == 0x10 && msg.buf[0] == 1)
    {
      uint32_t localTime = millis();
      timeStampData.byteBuffer[0] = msg.buf[1];
      timeStampData.byteBuffer[1] = msg.buf[2];
      timeStampData.byteBuffer[2] = msg.buf[3];
      timeStampData.byteBuffer[3] = msg.buf[4];
      deltaTime = timeStampData.timestamp - localTime;
      #ifdef VERBOSE
      sprintf(buffer512, "%ld\tHeartbeat\tmsgid=0x%X", millis(), (int)msg.id);
      Serial.println(buffer512);
      #endif
    }
  }
}
