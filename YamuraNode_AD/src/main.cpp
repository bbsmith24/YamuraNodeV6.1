// YamuraLog V6.1 (Teensy 4.0 CAN FD A2D+Digital node)
// Teensy 4.0/CAN FD
//
// Brian B. Smith
// brianbsmith.com
// February 2022 updated for Visual Code and PlatformIO July 2026
// Part of the YamuraLog project
//
//#define VERBOSE // uncomment for debug output to serial
//#define EXTRA_VERBOSE // uncomment for more debug output to serial
#include <FlexCAN_T4.h>
#include "..\..\YamuraLog_Common\src\YamuraLog_Structures.h"

#define STATUS_LED 13
#define CANID 0x30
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
// read either way. Set in SetupChannels() for now; step 3 sends it from the hub's config.ini
#define AD_FIRST_PIN 14
uint8_t portMode[AD_PORTS];
uint8_t analogMask = 0;
uint8_t digitalMask = 0;
//
// flexcan FD port
//
FlexCAN_T4FD<CAN3, RX_SIZE_256, TX_SIZE_16> canFD;  // can3 port
// timer for samples
uint32_t sampleDelay = SAMPLE_100Hz;
IntervalTimer timer;
uint8_t d = 0;
char buffer512[512];
// adjust for local to hub time
uint32_t deltaTime = 0;
//
//
void SetupChannels();
void ApplyPortModes(const uint8_t *modes);
void SendSensorValues();

void setup(void)
{
  pinMode(STATUS_LED, OUTPUT);
  digitalWrite(STATUS_LED, HIGH);
  Serial.begin(115200);
  delay(1000);
  #ifdef VERBOSE
  Serial.println("YamuraLog A2D and Digital Node/Teensy 4.0");
  #endif
  digitalWrite(STATUS_LED, LOW);
  // setup A/D pins
  SetupChannels();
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
  // sensor value send timer
  timer.begin(SendSensorValues, (sampleDelay * 1000));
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
  CANFD_message_t msg;
  if (canFD.readMB(msg))
  {
    // hub messages
    if(msg.id == 0x10)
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
void SetupChannels() {
  // ports 0-3 (pins 14-17) digital, ports 4-7 (pins 18-21) analog - the same as before the mask
  // message. Step 3 replaces this with the configuration sent by the hub
  const uint8_t defaultModes[AD_PORTS] = { AD_PORT_DIGITAL, AD_PORT_DIGITAL, AD_PORT_DIGITAL, AD_PORT_DIGITAL,
                                           AD_PORT_ANALOG,  AD_PORT_ANALOG,  AD_PORT_ANALOG,  AD_PORT_ANALOG };
  ApplyPortModes(defaultModes);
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
