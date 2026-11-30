// YamuraLog V6.1 - YamuraNode_BT, ESP32 side
// Bluetooth co-processor for the Teensy 4.0 Bluetooth node: OBD-II dongle (Classic or BLE) and
// BLE TPMS sensors. Everything it reads goes to the Teensy over Serial2 (common/BT_Link.h).
//
// Brian B. Smith
// brianbsmith.com
// November 2026
// Part of the YamuraLog project
//
// Start-up: say hello to the Teensy once a second until it sends the configuration (config.h on the
// Teensy side) ending with LINK_CFG_DONE, then start Bluetooth. A second configuration restarts the
// ESP32 so it starts clean.
//
#include <Arduino.h>
#include <BLEDevice.h>
#include <stdarg.h>
#include "BT_Link.h"
#include "Shared.h"
#include "Obd.h"
#include "Tpms.h"

#define TEENSY_SERIAL Serial2
#define TEENSY_RX_PIN 16
#define TEENSY_TX_PIN 17
#define HELLO_INTERVAL_MS 1000
#define STATUS_INTERVAL_MS 1000
#define QUEUE_DEPTH 32

// configuration
LinkCfgObd obdConfig = {};
LinkCfgPid pidConfig[MAX_PIDS];
int pidCount = 0;
LinkCfgTpms tpmsConfig[MAX_TPMS];
int tpmsCount = 0;
// status
volatile uint8_t obdState = LINK_OBD_STATE_OFF;
volatile int8_t obdRssi = 0;
volatile uint16_t obdRequestCount = 0;
volatile uint16_t obdReplyCount = 0;
volatile uint32_t tpmsLastSeen[4] = { 0, 0, 0, 0 };

static QueueHandle_t outQueue = nullptr;
static LinkParser linkParser;
static bool configured = false;
static bool started = false;
static uint32_t lastHelloMs = 0;
static uint32_t lastStatusMs = 0;

void HandleTeensyFrame();
void SendStatus();

//
// queue a frame for the Teensy - safe from any task or callback
//
void QueueFrame(uint8_t type, const void *data, uint8_t len, uint32_t measuredMs)
{
  if(!outQueue || len > BT_LINK_MAX_PAYLOAD)
  {
    return;
  }
  OutFrame frame;
  frame.type = type;
  frame.len = len;
  frame.measuredMs = measuredMs;
  memcpy(frame.data, data, len);
  xQueueSend(outQueue, &frame, 0);    // drop it if the queue is full rather than block Bluetooth
}
//
// text for the Teensy's USB serial, also printed on this ESP32's USB serial
//
void LogToTeensy(const char *format, ...)
{
  char text[BT_LINK_MAX_PAYLOAD + 1];
  va_list args;
  va_start(args, format);
  int len = vsnprintf(text, sizeof(text), format, args);
  va_end(args);
  if(len < 0)
  {
    return;
  }
  if(len > BT_LINK_MAX_PAYLOAD)
  {
    len = BT_LINK_MAX_PAYLOAD;
  }
  Serial.println(text);
  QueueFrame(LINK_LOG, text, (uint8_t)len, millis());
}

void setup()
{
  Serial.begin(115200);
  TEENSY_SERIAL.setRxBufferSize(1024);
  TEENSY_SERIAL.begin(BT_LINK_BAUD, SERIAL_8N1, TEENSY_RX_PIN, TEENSY_TX_PIN);
  outQueue = xQueueCreate(QUEUE_DEPTH, sizeof(OutFrame));
  Serial.printf("YamuraNode_BT ESP32 firmware %d - waiting for the Teensy's configuration\n", FIRMWARE_VERSION);
}

void loop()
{
  // configuration from the Teensy
  while(TEENSY_SERIAL.available())
  {
    if(linkParser.Feed((uint8_t)TEENSY_SERIAL.read()))
    {
      HandleTeensyFrame();
    }
  }
  // hello until configured
  if(!configured && millis() - lastHelloMs >= HELLO_INTERVAL_MS)
  {
    lastHelloMs = millis();
    LinkHello hello = { FIRMWARE_VERSION };
    LinkSend(TEENSY_SERIAL, LINK_HELLO, &hello, sizeof(hello));
  }
  // start Bluetooth once configured
  if(configured && !started)
  {
    started = true;
    BLEDevice::init("YamuraBT");
    TpmsStart();
    ObdStart();
  }
  if(started)
  {
    TpmsService();
  }
  // queued frames -> Teensy; ageMs (first two bytes of LinkObd / LinkTpms) is filled in now
  OutFrame frame;
  while(outQueue && xQueueReceive(outQueue, &frame, 0) == pdTRUE)
  {
    if(frame.type == LINK_OBD || frame.type == LINK_TPMS)
    {
      uint32_t age = millis() - frame.measuredMs;
      uint16_t ageMs = (age > 0xFFFF) ? 0xFFFF : (uint16_t)age;
      memcpy(frame.data, &ageMs, sizeof(ageMs));
    }
    LinkSend(TEENSY_SERIAL, frame.type, frame.data, frame.len);
  }
  // status once a second
  if(started && millis() - lastStatusMs >= STATUS_INTERVAL_MS)
  {
    lastStatusMs = millis();
    SendStatus();
  }
  delay(1);
}
//
// configuration frames from the Teensy
//
// a configuration is collected here first; LINK_CFG_DONE applies it (or restarts, if it differs
// from the one already running - the Teensy answering two hellos sends the same one twice)
static LinkCfgObd newObd = {};
static LinkCfgPid newPids[MAX_PIDS];
static int newPidCount = 0;
static LinkCfgTpms newTpms[MAX_TPMS];
static int newTpmsCount = 0;

void HandleTeensyFrame()
{
  const uint8_t *payload = linkParser.payload;
  uint8_t len = linkParser.len;
  switch(linkParser.type)
  {
    case LINK_CFG_OBD:
      if(len >= sizeof(LinkCfgObd))
      {
        memcpy(&newObd, payload, sizeof(LinkCfgObd));
        newObd.name[sizeof(newObd.name) - 1] = '\0';
        newPidCount = 0;
        newTpmsCount = 0;
      }
      break;
    case LINK_CFG_PID:
      if(len >= sizeof(LinkCfgPid) && newPidCount < MAX_PIDS)
      {
        memcpy(&newPids[newPidCount++], payload, sizeof(LinkCfgPid));
      }
      break;
    case LINK_CFG_TPMS:
      if(len >= sizeof(LinkCfgTpms) && newTpmsCount < MAX_TPMS)
      {
        LinkCfgTpms sensor;
        memcpy(&sensor, payload, sizeof(LinkCfgTpms));
        if(sensor.wheel <= LINK_WHEEL_RR)
        {
          newTpms[newTpmsCount++] = sensor;
        }
      }
      break;
    case LINK_CFG_DONE:
      if(!configured)
      {
        obdConfig = newObd;
        memcpy(pidConfig, newPids, sizeof(pidConfig));
        pidCount = newPidCount;
        memcpy(tpmsConfig, newTpms, sizeof(tpmsConfig));
        tpmsCount = newTpmsCount;
        configured = true;
        Serial.printf("Configured: OBD transport %d '%s', %d PIDs, %d TPMS sensors\n",
                      obdConfig.transport, obdConfig.name, pidCount, tpmsCount);
      }
      else if(memcmp(&newObd, &obdConfig, sizeof(LinkCfgObd)) != 0 ||
              newPidCount != pidCount || memcmp(newPids, pidConfig, pidCount * sizeof(LinkCfgPid)) != 0 ||
              newTpmsCount != tpmsCount || memcmp(newTpms, tpmsConfig, tpmsCount * sizeof(LinkCfgTpms)) != 0)
      {
        // a different configuration while running - restart so Bluetooth starts clean with it
        Serial.println("New configuration - restarting");
        delay(100);
        ESP.restart();
      }
      break;
    default:
      break;
  }
}
//
// once a second: connection state and request counts
//
void SendStatus()
{
  LinkStatus status = {};
  status.obdState = obdState;
  status.obdRssi = obdRssi;
  for(int wheel = 0; wheel < 4; wheel++)
  {
    if(tpmsLastSeen[wheel] != 0 && millis() - tpmsLastSeen[wheel] < TPMS_SEEN_MS)
    {
      status.tpmsSeen |= (1 << wheel);
    }
  }
  status.obdRequests = obdRequestCount;
  status.obdReplies = obdReplyCount;
  obdRequestCount = 0;
  obdReplyCount = 0;
  LinkSend(TEENSY_SERIAL, LINK_STATUS, &status, sizeof(status));
}
