// YamuraLog V6.1 (Teensy 4.0/4.1 CAN FD A2D+Digital node)
// Teensy 4.0 or 4.1/CAN FD
//
// Brian B. Smith
// brianbsmith.com
// February 2022 updated for Visual Code and PlatformIO July 2026
// Part of the YamuraLog project
//
//#define VERBOSE // uncomment for debug output to serial
//#define EXTRA_VERBOSE // uncomment for more debug output to serial
#include <FlexCAN_T4.h>
#include <EEPROM.h>
#include "..\..\YamuraLog_Common\src\YamuraLog_Structures.h"

#define STATUS_LED 13
#define CANID 0x30
#define FIRMWARE_VERSION 2         // 2: mask message + configuration over CAN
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
//
// ports - 8, each off, analog or digital (AD_PORT_xx). Port n is pin 14 + n (A0-A7), which can be
// read either way. The modes and the sample rate come from the hub's config.ini over CAN, are kept
// in EEPROM, and default to DEFAULT_SETTINGS (ports 0-3 digital, 4-7 analog, 100 Hz)
#define AD_FIRST_PIN 14
uint8_t portMode[AD_PORTS];
uint8_t analogMask = 0;
uint8_t digitalMask = 0;
const AD_Config_Settings DEFAULT_SETTINGS = { SAMPLE_100Hz,
                                              { AD_PORT_DIGITAL, AD_PORT_DIGITAL, AD_PORT_DIGITAL, AD_PORT_DIGITAL,
                                                AD_PORT_ANALOG,  AD_PORT_ANALOG,  AD_PORT_ANALOG,  AD_PORT_ANALOG } };
AD_Config_Settings settings;       // in use
uint8_t configSource = NODE_CONFIG_FROM_DEFAULTS;
//
// configuration kept in EEPROM - checked on load, defaults if it doesn't check out
//
#define EEPROM_CONFIG_ADDRESS 0
#define EEPROM_CONFIG_MAGIC 0x4459   // "YD"
#define EEPROM_CONFIG_VERSION 1
struct __attribute__((packed)) StoredConfig
{
  uint16_t magic;
  uint8_t  version;
  uint8_t  reserved;
  AD_Config_Settings settings;
  uint16_t crc;
};
//
// flexcan FD port
//
FlexCAN_T4FD<CAN3, RX_SIZE_256, TX_SIZE_16> canFD;  // can3 port
// timer for samples
IntervalTimer timer;
uint8_t d = 0;
char buffer512[512];
// adjust for local to hub time
uint32_t deltaTime = 0;
uint32_t lastHelloMs = 0;
//
//
void ApplyPortModes(const uint8_t *modes);
void ApplySettings(const AD_Config_Settings &newSettings);
bool ValidSettings(const AD_Config_Settings &check);
void LoadStoredConfig();
void SaveStoredConfig();
void SendHello();
void HandleConfigMessage(const CANFD_message_t &msg);
void SendSensorValues();

void setup(void)
{
  pinMode(STATUS_LED, OUTPUT);
  digitalWrite(STATUS_LED, HIGH);
  Serial.begin(115200);
  delay(1000);
  #ifdef VERBOSE
  Serial.println("YamuraLog A2D and Digital Node/Teensy 4.x");
  #endif
  digitalWrite(STATUS_LED, LOW);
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
  canFD.setMB(MB0, RX, STD);
  canFD.setMB(MB1, RX, STD);
  canFD.setMBFilter(REJECT_ALL);
  // mailbox 0 - hub heartbeat
  canFD.setMBFilterRange(MB0, 0x10, 0x10);
  canFD.enhanceFilter(MB0);
  // mailbox 1 - this node's configuration from the hub
  canFD.setMBFilterRange(MB1, NODE_CONFIG_BASE + CANID, NODE_CONFIG_BASE + CANID);
  canFD.enhanceFilter(MB1);
  // ports and sample rate from EEPROM (or the defaults), which also starts the sample timer
  LoadStoredConfig();
  SendHello();
}
//
// send sensor data
//
void SendSensorValues()
{
  adMaskData.dataStructure.timestamp = millis() + deltaTime;
  adMaskData.dataStructure.analogMask = analogMask;
  adMaskData.dataStructure.digitalMask = digitalMask;
  adMaskData.dataStructure.digitalBits = 0;
  // digital ports set their bit, analog ports append a value - in port order
  int analogCount = 0;
  for (int port = 0; port < AD_PORTS; port++)
  {
    if (portMode[port] == AD_PORT_DIGITAL)
    {
      if (digitalRead(AD_FIRST_PIN + port))
      {
        adMaskData.dataStructure.digitalBits |= (uint8_t)(1 << port);
      }
    }
    else if (portMode[port] == AD_PORT_ANALOG)
    {
      adMaskData.dataStructure.analogVal[analogCount++] = analogRead(AD_FIRST_PIN + port);
    }
  }
  // 7 + 2 per analog port; the CAN FD frame is padded up to the next valid length
  uint8_t length = AD_MASK_LEN(analogMask);
  CANFD_message_t msg;
  msg.len = length;
  msg.id = CANID;
  msg.seq = 1;
  memset(msg.buf, 0, sizeof(msg.buf));
  memcpy(msg.buf, adMaskData.dataBuffer, length);
  #ifdef EXTRA_VERBOSE
  sprintf(buffer512, "Send\t%lu\tid\t0x%02X\tanalog mask 0x%02X\tdigital mask 0x%02X\tdigital 0x%02X\t%d bytes",
          (unsigned long)adMaskData.dataStructure.timestamp,
          (int)msg.id,
          analogMask,
          digitalMask,
          adMaskData.dataStructure.digitalBits,
          length);
  Serial.println(buffer512);
  #endif
  // write to can3
  canFD.write(msg);
}
//
// loop - check for received messages
// send handled by timer
//
void loop()
{
  // needed for sequential frame transmit and callback queues
  canFD.events();
  // hello to the hub - it sends the configuration if ours differs from config.ini
  if (millis() - lastHelloMs >= NODE_HELLO_INTERVAL_MS)
  {
    SendHello();
  }
  CANFD_message_t msg;
  if (canFD.readMB(msg))
  {
    // configuration from the hub
    if(msg.id == NODE_CONFIG_BASE + CANID)
    {
      HandleConfigMessage(msg);
    }
    // hub messages
    else if(msg.id == 0x10)
    {
      #ifdef VERBOSE
      Serial.print(millis());
      Serial.print("\tHub");
      Serial.print("\tID\t");
      Serial.print(msg.id, HEX);
      Serial.print("\tMB\t");
      Serial.println(msg.mb);
      #endif
      if(msg.buf[0] == 1)
      {
        uint32_t localTime = millis();
        timeStampData.byteBuffer[0] = msg.buf[1];
        timeStampData.byteBuffer[1] = msg.buf[2];
        timeStampData.byteBuffer[2] = msg.buf[3];
        timeStampData.byteBuffer[3] = msg.buf[4];
        #ifdef VERBOSE
        sprintf(buffer512, "%ld\tHeartbeat\tmsgid=02x%X", millis(), (int)msg.id);
        #endif
        deltaTime = timeStampData.timestamp - localTime;
      }
      #ifdef VERBOSE
      else
      {
        sprintf(buffer512, "%ld\tUnknown submessage %02X from hub", millis(), (int)msg.buf[0]);
      }
      Serial.println(buffer512);
      #endif
    }
    else
    {
      #ifdef VERBOSE
      Serial.print("Unknown MB: ");
      Serial.print(msg.mb);
      Serial.print("  ID: 0x");
      Serial.print(msg.id, HEX);
      Serial.print("  TS: ");
      Serial.println(msg.timestamp);
      #endif
    }
  }
}
//
//
//
// use new settings: stop the sample timer (it reads the port modes), set the ports, restart at the new rate
//
void ApplySettings(const AD_Config_Settings &newSettings)
{
  timer.end();
  settings = newSettings;
  ApplyPortModes(settings.portMode);
  timer.begin(SendSensorValues, settings.rateMs * 1000);
}
bool ValidSettings(const AD_Config_Settings &check)
{
  if (check.rateMs < AD_CONFIG_RATE_MIN_MS || check.rateMs > AD_CONFIG_RATE_MAX_MS)
  {
    return false;
  }
  for (int port = 0; port < AD_PORTS; port++)
  {
    if (check.portMode[port] > AD_PORT_DIGITAL)
    {
      return false;
    }
  }
  return true;
}
//
// EEPROM - a blank or wiped Teensy reads 0xFF everywhere, so magic, version and CRC are all checked
//
void LoadStoredConfig()
{
  StoredConfig stored;
  EEPROM.get(EEPROM_CONFIG_ADDRESS, stored);
  if (stored.magic == EEPROM_CONFIG_MAGIC && stored.version == EEPROM_CONFIG_VERSION &&
      stored.crc == NodeConfigCrc((const uint8_t *)&stored.settings, sizeof(stored.settings)) &&
      ValidSettings(stored.settings))
  {
    configSource = NODE_CONFIG_FROM_STORED;
    ApplySettings(stored.settings);
    #ifdef VERBOSE
    Serial.printf("Configuration from EEPROM: %u ms\n", settings.rateMs);
    #endif
  }
  else
  {
    configSource = NODE_CONFIG_FROM_DEFAULTS;
    ApplySettings(DEFAULT_SETTINGS);
    #ifdef VERBOSE
    Serial.println("No configuration in EEPROM - defaults");
    #endif
  }
}
// EEPROM.put only writes bytes that changed - a flash erase can stall for tens of ms, so this is
// only called when a new configuration arrives (the hub doesn't send one while logging)
void SaveStoredConfig()
{
  StoredConfig stored;
  stored.magic = EEPROM_CONFIG_MAGIC;
  stored.version = EEPROM_CONFIG_VERSION;
  stored.reserved = 0;
  stored.settings = settings;
  stored.crc = NodeConfigCrc((const uint8_t *)&stored.settings, sizeof(stored.settings));
  EEPROM.put(EEPROM_CONFIG_ADDRESS, stored);
}
//
// hello: firmware version and the CRC of the configuration in use
//
void SendHello()
{
  lastHelloMs = millis();
  Node_Hello_Structure hello = {};
  hello.msgType = NODE_MSG_HELLO;
  hello.firmwareVersion = FIRMWARE_VERSION;
  hello.configCrc = NodeConfigCrc((const uint8_t *)&settings, sizeof(settings));
  hello.configSource = configSource;
  CANFD_message_t msg;
  msg.id = NODE_HELLO_BASE + CANID;
  msg.len = NODE_HELLO_SIZE;
  msg.seq = 1;
  memset(msg.buf, 0, sizeof(msg.buf));
  memcpy(msg.buf, &hello, sizeof(hello));
  canFD.write(msg);
}
//
// configuration from the hub: check it, use it, keep it, and say hello with the new CRC
//
void HandleConfigMessage(const CANFD_message_t &msg)
{
  if (msg.len < sizeof(AD_Config_Message) - 2 || msg.buf[0] != NODE_MSG_CONFIG)
  {
    return;
  }
  AD_Config_Message config;
  memcpy(&config, msg.buf, sizeof(config));
  if (config.crc != NodeConfigCrc((const uint8_t *)&config.settings, sizeof(config.settings)) ||
      !ValidSettings(config.settings))
  {
    #ifdef VERBOSE
    Serial.println("Configuration from the hub failed its check - ignored");
    #endif
    return;
  }
  if (configSource == NODE_CONFIG_FROM_STORED && memcmp(&config.settings, &settings, sizeof(settings)) == 0)
  {
    SendHello();   // already in use - just acknowledge
    return;
  }
  ApplySettings(config.settings);
  configSource = NODE_CONFIG_FROM_STORED;
  SaveStoredConfig();
  #ifdef VERBOSE
  Serial.printf("New configuration from the hub: %u ms, analog mask 0x%02X, digital mask 0x%02X\n",
                settings.rateMs, analogMask, digitalMask);
  #endif
  SendHello();
}
//
// set each port's mode and pin, and the masks the data message carries
//
void ApplyPortModes(const uint8_t *modes)
{
  analogMask = 0;
  digitalMask = 0;
  for (int port = 0; port < AD_PORTS; port++)
  {
    portMode[port] = modes[port];
    int pin = AD_FIRST_PIN + port;
    if (portMode[port] == AD_PORT_DIGITAL)
    {
      pinMode(pin, INPUT_PULLUP);
      digitalMask |= (uint8_t)(1 << port);
    }
    else if (portMode[port] == AD_PORT_ANALOG)
    {
      pinMode(pin, INPUT_DISABLE);   // analog input - no pull-up or keeper skewing the reading
      analogMask |= (uint8_t)(1 << port);
    }
    else
    {
      pinMode(pin, INPUT_DISABLE);
    }
  }
}
