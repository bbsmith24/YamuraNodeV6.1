// YamuraLog V6.1 (Teensy 4.0 / 4.1 CAN FD wheel speed node)
// Teensy 4.0/CAN FD
//
// Brian B. Smith
// brianbsmith.com
// February 2022 updated for Visual Code and PlatformIO November 2026
// Part of the YamuraLog project
//
#include <FlexCAN_T4.h>
#include "../../YamuraLog_Common/src/YamuraLog_Structures.h"

#define STATUS_LED 13
#define CANID  0x80
int canIDnode = 0;
// using 11 bit Identifiers
//          1
// 01234567890
// -------      7 bit node type   (0x00 to 0x3F)
//        ----  4 bit node number (0x00 to 0x0F)
// hub gets lowest possible number so it has bus priority
  // YamuraLog device IDs (all use standard 11 bit IDs)
  // HUB       0000001 0000      (only one allowed) 0x10  
  // (0x20 was the Control box - obsolete, removed)
  // A2D       0000011 0000-1111                    0x30-0x3F (this node)
  // Accel     0000100 0000      (only one allowed) 0x40
  // GPS       0000101 0000      (only one allowed) 0x50
  // Tire      0000110 0000-1111                    0x60-0x6F
  // Shock     0000111 0000-1111                    0x70-0x7F
  // WheelSpd  0001000 0000-1111                    0x80-0x8F
  // RPM       0001001 0000      (only one allowed) 0x90
  // CAN       0001010 0000      (only one allowed) 0xA0
//#define VERBOSE // uncomment for output to serial

// pins 5-8 rising edge interrupts for wheel speed sensors
// the value sent is the time in microseconds since that wheel's previous pulse, with SPEED_PERIOD_US
// set (see YamuraLog_Structures.h). Converted to speed on the analysis side
#define NUM_WHEELS 4
// first wheel sensor pin
#define WHEEL_PIN 5
// pulses closer together than this are noise (four magnets at 200 mph are about 5000 us apart)
#define MIN_PERIOD_US 200
// no pulse for this long = stopped (four magnets on a 1.84 m tire: slower than about 1 mph)
#define STOP_US 1000000UL
// while stopped, repeat the zero this often, so a log started on the grid has it
#define STOP_REPEAT_US 1000000UL

// written by the interrupts
struct WheelPulse
{
  uint32_t lastUs;      // micros() at the latest pulse
  uint32_t lastMs;      // millis() at the latest pulse
  uint32_t periodUs;    // time between the latest two pulses
  bool     hasPulse;    // lastUs is valid: false until the first pulse, and again once stopped
  bool     newPeriod;   // periodUs hasn't been sent yet
};
volatile WheelPulse wheelPulse[NUM_WHEELS];
// used by loop() only
uint32_t slowUs[NUM_WHEELS];       // send a falling speed when this long has passed without a pulse, 0 = off
bool     stopped[NUM_WHEELS];      // was turning, now stopped
uint32_t stopSentUs[NUM_WHEELS];
//
// flexcan FD port
//
FlexCAN_T4FD<CAN3, RX_SIZE_256, TX_SIZE_16> canFD;  // can3 port
//
// sample delay doesn't apply for wheelspeed node
// data is sent as soon as a sensor is triggered
// depends on wheel size, number of magnets, and speed
//
char buffer512[512];
// adjust for local to hub time
uint32_t deltaTime = 0;
// forward declarations
void SendSensorValues(int wheelNum, uint32_t timeMs, uint32_t periodUs);
void CheckWheel(int wheelNum);
void WheelInt(int wheelNum);
void Speed0Int();
void Speed1Int();
void Speed2Int();
void Speed3Int();

//
//
//
void setup(void) 
{
  #ifdef VERBOSE
  Serial.begin(115200); 
  Serial.println("YamuraLog WheelSpeed Node");
  #endif
  // 
  // jumpers for CANID modifier
  // in bands of 4 
  // 0x80-0x83 (all jumpers closed)
  // 0x84-0x87 (jumper 1 open)
  // 0x88-0x8B (jumper 2 open)
  // 0x8C-0x8F (jumper 3 open)
  pinMode(1, INPUT_PULLUP);
  pinMode(2, INPUT_PULLUP);
  pinMode(3, INPUT_PULLUP);
  canIDnode = CANID;
  if(digitalRead(3) == HIGH)
  {
    canIDnode += 0x0C;
  }
  else if(digitalRead(2) == HIGH)
  {
    canIDnode += 0x08;
  }
  else if(digitalRead(1) == HIGH)
  {
    canIDnode += 0x04;
  }
  #ifdef VERBOSE
  Serial.printf("full CAN ids 0x%02X - 0x%02X\n", canIDnode, canIDnode + 3);
  #endif
  // 
  // digital pin configuration
  // set to INPUT_PULLUP for all digital pins
  // attach rising edge interrupts
  for(int idx = 0; idx < NUM_WHEELS; idx++)
  {
    pinMode(idx + WHEEL_PIN, INPUT_PULLUP);
  }
  attachInterrupt(WHEEL_PIN,     Speed0Int, RISING);
  attachInterrupt(WHEEL_PIN + 1, Speed1Int, RISING);
  attachInterrupt(WHEEL_PIN + 2, Speed2Int, RISING);
  attachInterrupt(WHEEL_PIN + 3, Speed3Int, RISING);
  // CAN-FD setup
  //
  canFD.begin();
  CANFD_timings_t config;
  config.clock = CLK_24MHz;
  //config.clock = CLK_60MHz;
  config.baudrate =   ARB_BAUD;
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
// send sensor data
//
void SendSensorValues(int wheelNum, uint32_t timeMs, uint32_t periodUs)
{
  CANFD_message_t msg;
  msg.len = SPEED_SIZE;
  msg.id = canIDnode + wheelNum;
  msg.seq = 1;
  speedData.dataStructure.timestamp = timeMs + deltaTime;
  speedData.dataStructure.speedVal = periodUs | SPEED_PERIOD_US;
  // load the message payload (copy from speedData.dataBuffer
  for(int idx = 0; idx < SPEED_SIZE; idx++)
  {
    msg.buf[idx] = speedData.dataBuffer[idx];
  }
  // write to can3
  canFD.write(msg);         
  #ifdef VERBOSE 
  sprintf(buffer512, "%lu\t0x%X\tSpeed\t%lu us", (unsigned long)speedData.dataStructure.timestamp,
                                              (unsigned int)msg.id,
                                              (unsigned long)periodUs);
  Serial.println(buffer512);
  #endif
}
//
// send a wheel's new pulse time, or notice that its pulses have stopped
//
// A wheel that locks sends no more pulses. The time already waited is then the shortest its next
// period can be, so it goes out as the period each time it doubles: the speed falls quickly instead of
// sticking at the last value. After STOP_US the speed is zero.
//
void CheckWheel(int wheelNum)
{
  // copy what the interrupt writes, with the time, in one piece
  noInterrupts();
  uint32_t nowUs = micros();
  uint32_t nowMs = millis();
  uint32_t lastUs = wheelPulse[wheelNum].lastUs;
  uint32_t lastMs = wheelPulse[wheelNum].lastMs;
  uint32_t periodUs = wheelPulse[wheelNum].periodUs;
  bool hasPulse = wheelPulse[wheelNum].hasPulse;
  bool newPeriod = wheelPulse[wheelNum].newPeriod;
  wheelPulse[wheelNum].newPeriod = false;
  bool stopNow = hasPulse && (nowUs - lastUs) >= STOP_US;
  if(stopNow)
  {
    // the next pulse only starts the timing again
    wheelPulse[wheelNum].hasPulse = false;
  }
  interrupts();

  if(newPeriod)
  {
    SendSensorValues(wheelNum, lastMs, periodUs);
    slowUs[wheelNum] = 2 * periodUs;
    stopped[wheelNum] = false;
  }
  if(stopNow)
  {
    SendSensorValues(wheelNum, nowMs, 0);
    slowUs[wheelNum] = 0;
    stopped[wheelNum] = true;
    stopSentUs[wheelNum] = nowUs;
  }
  else if(hasPulse && slowUs[wheelNum] != 0 && (nowUs - lastUs) >= slowUs[wheelNum])
  {
    SendSensorValues(wheelNum, nowMs, nowUs - lastUs);
    slowUs[wheelNum] = 2 * (nowUs - lastUs);
  }
  else if(stopped[wheelNum] && (nowUs - stopSentUs[wheelNum]) >= STOP_REPEAT_US)
  {
    SendSensorValues(wheelNum, nowMs, 0);
    stopSentUs[wheelNum] = nowUs;
  }
}
//
// loop - check for received messages, check for new sensor values to send
//
void loop() 
{
  // needed for sequential frame transmit and callback queues
  canFD.events();
  for(int idx = 0; idx < NUM_WHEELS; idx++)
  {
    CheckWheel(idx);
  }
  CANFD_message_t msg;
  if (  canFD.readMB(msg) ) 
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
        sprintf(buffer512, "%d\tHeartbeat\tmsgid=0x%X", millis(), msg.id);// - Local time\t%d\tAdjusted\t%d", localTime, (localTime + deltaTime)); 
        Serial.println(buffer512);      
        #endif
        deltaTime = timeStampData.timestamp - localTime;
      }
      #ifdef VERBOSE
      else
      {
        sprintf(buffer512, "%d\tUnknown submessage %X from hub", millis(), msg.buf[0]); 
        Serial.println(buffer512);      
      }
      #endif
    }
    else
    {
      #ifdef VERBOSE
      Serial.print("Unknown MB: "); Serial.print(msg.mb);
      Serial.print("  ID: 0x"); Serial.print(msg.id, HEX );
      Serial.print("  TS: "); Serial.println(msg.timestamp);
      #endif
    }
  }
}
//
// sensor interrupts
//
void WheelInt(int wheelNum)
{
  uint32_t nowUs = micros();
  volatile WheelPulse &pulse = wheelPulse[wheelNum];
  if(pulse.hasPulse)
  {
    uint32_t period = nowUs - pulse.lastUs;
    if(period < MIN_PERIOD_US)
    {
      return;
    }
    // no period from the first pulse after a stop: the wait says nothing about the speed now
    if(period < STOP_US)
    {
      pulse.periodUs = period;
      pulse.newPeriod = true;
    }
  }
  pulse.lastUs = nowUs;
  pulse.lastMs = millis();
  pulse.hasPulse = true;
}
void Speed0Int() { WheelInt(0); }
void Speed1Int() { WheelInt(1); }
void Speed2Int() { WheelInt(2); }
void Speed3Int() { WheelInt(3); }
