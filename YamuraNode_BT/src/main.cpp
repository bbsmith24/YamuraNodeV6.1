// YamuraLog V6.1 (Teensy 4.0 CAN FD Bluetooth node)
// Teensy 4.0/CAN FD + ESP32 (Bluetooth Classic + BLE) on Serial2
//
// Brian B. Smith
// brianbsmith.com
// November 2026
// Part of the YamuraLog project
//
// The ESP32 (YamuraNode_BT/esp32) does all the Bluetooth work - OBD-II dongle polling and BLE TPMS
// sensors - and sends readings here over Serial2 (common/BT_Link.h). This node timestamps them in
// hub time and sends them to the hub on CAN FD:
//   0xB0 OBD reading, 0xB1 TPMS reading, 0xB2 link status (once a second)
//
//#define VERBOSE // uncomment for debug output to serial
//#define EXTRA_VERBOSE // uncomment for more debug output to serial
#include <FlexCAN_T4.h>
#include "..\..\YamuraLog_Common\src\YamuraLog_Structures.h"
#include "BT_Link.h"
#include "config.h"

#define STATUS_LED 13
#define CANID BT_OBD_ID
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
// CAN       0001010 0000      (one allowed) 0xA0
// BT        0001011 0000-0010 (one allowed) 0xB0 OBD, 0xB1 TPMS, 0xB2 status (this node)
//
// ESP32 connections - Serial2 is pins 7 (RX2) and 8 (TX2)
//   Teensy 8 (TX2) -> ESP32 GPIO16 (RX2)
//   Teensy 7 (RX2) <- ESP32 GPIO17 (TX2)
//   Teensy 2       -> ESP32 EN   (reset, active low)
//   Teensy 3       -> ESP32 GPIO0 (boot mode, low at reset = download mode)
#define ESP_SERIAL Serial2
#define ESP_EN_PIN 2
#define ESP_BOOT_PIN 3
#define HELLO_WAIT_MS 3000      // push the configuration anyway if the ESP32 hasn't said hello by then
#define ESP_ALIVE_MS 3000       // ESP32 counts as alive if it sent anything this recently
#define STATUS_INTERVAL_MS 1000
//
// flexcan FD port
//
FlexCAN_T4FD<CAN3, RX_SIZE_256, TX_SIZE_16> canFD;  // can3 port
char buffer512[512];
// adjust for local to hub time
uint32_t deltaTime = 0;
// ESP32 link
LinkParser linkParser;
uint32_t espStartMillis = 0;
uint32_t lastEspFrameMillis = 0;
bool configSent = false;
LinkStatus lastLinkStatus = {};
uint32_t lastStatusMillis = 0;
//
//
void ResetEsp32(bool downloadMode);
void SendConfig();
void HandleLinkFrame();
void SendCan(uint32_t id, const uint8_t *buf, uint8_t len);
void HubMessages();
void RunPassthrough();

void setup(void)
{
  pinMode(STATUS_LED, OUTPUT);
  digitalWrite(STATUS_LED, HIGH);
  Serial.begin(115200);
  delay(1000);
  #ifdef VERBOSE
  Serial.println("YamuraLog Bluetooth Node/Teensy 4.0 + ESP32");
  #endif
  digitalWrite(STATUS_LED, LOW);
  pinMode(ESP_EN_PIN, OUTPUT);
  pinMode(ESP_BOOT_PIN, OUTPUT);
  #ifdef ESP_PASSTHROUGH
    // flashing the ESP32 through the Teensy - no CAN, just the bridge
    RunPassthrough();
  #endif
  ESP_SERIAL.begin(BT_LINK_BAUD);
  ResetEsp32(false);
  //
  // CAN-FD setup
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
}
//
// loop - hub messages, ESP32 frames, status
//
void loop()
{
  // needed for sequential frame transmit and callback queues
  canFD.events();
  HubMessages();
  // frames from the ESP32
  while(ESP_SERIAL.available())
  {
    if(linkParser.Feed((uint8_t)ESP_SERIAL.read()))
    {
      lastEspFrameMillis = millis();
      HandleLinkFrame();
    }
  }
  // the ESP32 may have been running already (no hello after our reset) - configure it anyway
  if(!configSent && (millis() - espStartMillis > HELLO_WAIT_MS))
  {
    SendConfig();
  }
  // link status to the hub once a second
  if(millis() - lastStatusMillis >= STATUS_INTERVAL_MS)
  {
    lastStatusMillis = millis();
    bool espAlive = (lastEspFrameMillis != 0) && (millis() - lastEspFrameMillis < ESP_ALIVE_MS);
    btStatusData.dataStructure.timestamp = millis() + deltaTime;
    btStatusData.dataStructure.obdState = espAlive ? lastLinkStatus.obdState : BT_OBD_STATE_OFF;
    btStatusData.dataStructure.obdRssi = lastLinkStatus.obdRssi;
    btStatusData.dataStructure.tpmsSeen = espAlive ? lastLinkStatus.tpmsSeen : 0;
    btStatusData.dataStructure.espAlive = espAlive ? 1 : 0;
    btStatusData.dataStructure.obdRequests = lastLinkStatus.obdRequests;
    btStatusData.dataStructure.obdReplies = lastLinkStatus.obdReplies;
    SendCan(BT_STATUS_ID, btStatusData.dataBuffer, BT_STATUS_SIZE);
    digitalWrite(STATUS_LED, espAlive ? HIGH : LOW);
  }
}
//
// reset the ESP32 - downloadMode holds GPIO0 low so it starts the ROM bootloader
//
void ResetEsp32(bool downloadMode)
{
  digitalWrite(ESP_BOOT_PIN, downloadMode ? LOW : HIGH);
  digitalWrite(ESP_EN_PIN, LOW);
  delay(50);
  digitalWrite(ESP_EN_PIN, HIGH);
  delay(50);
  digitalWrite(ESP_BOOT_PIN, HIGH);
  espStartMillis = millis();
  configSent = false;
}
//
// push config.h to the ESP32 - on its hello, or HELLO_WAIT_MS after a reset
//
void SendConfig()
{
  LinkCfgObd obd = {};
  obd.transport = OBD_TRANSPORT;
  obd.useMac = OBD_USE_MAC;
  const uint8_t obdMac[6] = OBD_MAC;
  memcpy(obd.mac, obdMac, 6);
  strncpy(obd.name, OBD_NAME, sizeof(obd.name) - 1);
  obd.bleService = OBD_BLE_SERVICE;
  obd.bleNotify = OBD_BLE_NOTIFY;
  obd.bleWrite = OBD_BLE_WRITE;
  LinkSend(ESP_SERIAL, LINK_CFG_OBD, &obd, sizeof(obd));
  for(size_t idx = 0; idx < sizeof(OBD_PIDS) / sizeof(OBD_PIDS[0]); idx++)
  {
    LinkSend(ESP_SERIAL, LINK_CFG_PID, &OBD_PIDS[idx], sizeof(LinkCfgPid));
  }
  for(size_t idx = 0; idx < sizeof(TPMS_SENSORS) / sizeof(TPMS_SENSORS[0]); idx++)
  {
    if(TPMS_SENSORS[idx].wheel <= LINK_WHEEL_RR)
    {
      LinkSend(ESP_SERIAL, LINK_CFG_TPMS, &TPMS_SENSORS[idx], sizeof(LinkCfgTpms));
    }
  }
  LinkSend(ESP_SERIAL, LINK_CFG_DONE, nullptr, 0);
  configSent = true;
  #ifdef VERBOSE
  Serial.println("Configuration sent to the ESP32");
  #endif
}
//
// a complete frame from the ESP32
//
void HandleLinkFrame()
{
  uint8_t type = linkParser.type;
  uint8_t len = linkParser.len;
  const uint8_t *payload = linkParser.payload;
  switch(type)
  {
    case LINK_HELLO:
      #ifdef VERBOSE
      if(len >= sizeof(LinkHello))
      {
        Serial.printf("ESP32 started, firmware %u\n", ((const LinkHello *)payload)->firmwareVersion);
      }
      #endif
      SendConfig();
      break;
    case LINK_OBD:
      if(len >= sizeof(LinkObd))
      {
        const LinkObd *obd = (const LinkObd *)payload;
        btObdData.dataStructure.timestamp = millis() + deltaTime - obd->ageMs;
        btObdData.dataStructure.mode = obd->mode;
        btObdData.dataStructure.pid = obd->pid;
        btObdData.dataStructure.byteCount = obd->byteCount;
        memcpy(btObdData.dataStructure.data, obd->data, 4);
        btObdData.dataStructure.reserved = 0;
        SendCan(BT_OBD_ID, btObdData.dataBuffer, BT_OBD_SIZE);
        #ifdef EXTRA_VERBOSE
        Serial.printf("OBD %02X %02X: %02X %02X %02X %02X\n", obd->mode, obd->pid,
                      obd->data[0], obd->data[1], obd->data[2], obd->data[3]);
        #endif
      }
      break;
    case LINK_TPMS:
      if(len >= sizeof(LinkTpms))
      {
        const LinkTpms *tpms = (const LinkTpms *)payload;
        btTpmsData.dataStructure.timestamp = millis() + deltaTime - tpms->ageMs;
        btTpmsData.dataStructure.wheel = tpms->wheel;
        btTpmsData.dataStructure.flags = tpms->flags;
        btTpmsData.dataStructure.pressure = tpms->pressure;
        btTpmsData.dataStructure.temperature = tpms->temperature;
        btTpmsData.dataStructure.battery = tpms->battery;
        btTpmsData.dataStructure.rssi = tpms->rssi;
        SendCan(BT_TPMS_ID, btTpmsData.dataBuffer, BT_TPMS_SIZE);
        #ifdef VERBOSE
        Serial.printf("TPMS wheel %u: %.1f kPa %.1f C batt %u%% rssi %d\n", tpms->wheel,
                      tpms->pressure / 10.0, tpms->temperature / 10.0, tpms->battery, tpms->rssi);
        #endif
      }
      break;
    case LINK_STATUS:
      if(len >= sizeof(LinkStatus))
      {
        memcpy(&lastLinkStatus, payload, sizeof(LinkStatus));
      }
      break;
    case LINK_LOG:
      // discovery output and errors from the ESP32 - always shown, it's what the log is for
      Serial.write(payload, len);
      Serial.println();
      break;
    default:
      #ifdef VERBOSE
      Serial.printf("Unknown frame type 0x%02X from the ESP32\n", type);
      #endif
      break;
  }
}
//
// send one CAN FD frame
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
    if(msg.id == 0x10)
    {
      if(msg.buf[0] == 1)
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
      #ifdef VERBOSE
      else
      {
        sprintf(buffer512, "%ld\tUnknown submessage %02X from hub", millis(), (int)msg.buf[0]);
        Serial.println(buffer512);
      }
      #endif
    }
    #ifdef VERBOSE
    else
    {
      Serial.print("Unknown MB: ");
      Serial.print(msg.mb);
      Serial.print("  ID: 0x");
      Serial.println(msg.id, HEX);
    }
    #endif
  }
}
//
// ESP_PASSTHROUGH build: USB serial <-> ESP32 bridge so esptool (PlatformIO upload) can flash the
// ESP32 through the Teensy. DTR/RTS drive EN/GPIO0 the same way a USB-serial adapter's
// auto-reset circuit does, and the ESP32 serial follows the baud rate esptool sets
//
void RunPassthrough()
{
  ESP_SERIAL.begin(115200);
  uint32_t baud = 115200;
  while(true)
  {
    bool dtr = Serial.dtr();
    bool rts = Serial.rts();
    digitalWrite(ESP_EN_PIN, (rts && !dtr) ? LOW : HIGH);
    digitalWrite(ESP_BOOT_PIN, (dtr && !rts) ? LOW : HIGH);
    if(Serial.baud() != baud && Serial.baud() != 0)
    {
      baud = Serial.baud();
      ESP_SERIAL.begin(baud);
    }
    while(Serial.available() && ESP_SERIAL.availableForWrite())
    {
      ESP_SERIAL.write(Serial.read());
    }
    while(ESP_SERIAL.available())
    {
      Serial.write(ESP_SERIAL.read());
    }
  }
}
