// YamuraLog V6.1 (Teensy 4.1 CAN FD bus analyzer - formerly CAN_Sniffer)
// Teensy 4.1/CAN FD (CAN3, pins 30 RX / 31 TX - edge pins on the 4.1)
//
// Brian B. Smith
// brianbsmith.com
// February 2022 updated for Visual Code and PlatformIO November 2026
// Part of the YamuraLog project
//
// Listens to every YamuraLog CAN id and prints the selected message types to serial.
// Pick message types from the serial menu (M shows it).
//
#include <FlexCAN_T4.h>
#include <TimeLib.h>
#include "../../YamuraLog_Common/src/YamuraLog_Structures.h"
#include "USBHost_t36.h"

USBHost myusb;
USBHub hub1(myusb);

FlexCAN_T4FD<CAN3, RX_SIZE_256, TX_SIZE_16> canFD;  // can3 port
// using 11 bit Identifiers
//          1
// 01234567890
// -------      7 bit node type   (0x00 to 0x3F)
//        ----  4 bit node number (0x00 to 0x0F)
// hub gets lowest possible number so it has bus priority
  // YamuraLog device IDs (all use standard 11 bit IDs)
  // HUB       0000001 0000      (only one allowed) 0x10  (this node)
  // (0x20 was the Control box - obsolete, removed)
  // A2D       0000011 0000-1111                    0x30-0x3F
  // Accel     0000100 0000      (only one allowed) 0x40
  // GPS       0000101 0000      (only one allowed) 0x50
  // Tire      0000110 0000-1111                    0x60-0x6F
  // Shock     0000111 0000-1111                    0x70-0x7F
  // WheelSpd  0001000 0000-1111                    0x80-0x8F
  // RPM       0001001 0000      (only one allowed) 0x90
  // CAN       0001010 0000      (only one allowed) 0xA0
#define CANID  0x010
CANFD_timings_t config;

// index of a full buffer
#define SEND_BUFFER 256
#define LOCAL 0
#define REMOTE 1
//
int led = 13;

char buffer512[512];

bool timeValid = true;
// 0 unused,1 A/D,2 IMU,3 GPS,4 tire,5 wheel,6 shock,7 RPM,8 CAN,9 hub,10 IMU ext,11 GPS ext,12 node config,
// 13 GPS-RTK status
#define DISPLAY_COUNT 14
#define DISPLAY_IMU_EX 10
#define DISPLAY_GPS_EX 11
#define DISPLAY_CONFIG 12
#define DISPLAY_RTK 13
bool displayMessages[DISPLAY_COUNT] = {false};
// unformatted mode - print id, length and raw bytes of every message received, any id
bool displayRaw = false;
// bus status mode (E) - once a second: frames received, error state, error counters, error types
bool displayStatus = false;
volatile uint32_t framesReceived = 0;   // counted in PrintRaw, which every handler calls once per frame
// bus time of those frames (us), summed in PrintRaw: without stuff bits, and with the most a frame
// could have - the real figure is between the two (see FrameBusTime)
float busTimeUs = 0.0f;
float busTimeWorstUs = 0.0f;
void FrameBusTime(const CANFD_message_t &msg, float &nominalUs, float &worstUs);
uint32_t esr1Seen = 0;                  // ESR1 error flags clear when read - collected between reports
uint32_t lastStatusMs = 0;
// error counts since the last report, one per ESR1 error flag (see PrintBusStatus for the bits).
// The library's receive interrupt also clears ESR1, so errors just before a good frame can be
// missed - the counts are a lower bound.
struct ErrorType { uint8_t bit; const char *name; };
const ErrorType errorTypes[] =
{
  {10, "STUFF"}, {11, "FORM"}, {12, "CRC"}, {13, "ACK"}, {14, "BIT0"}, {15, "BIT1"},
  {26, "FD-STUFF"}, {27, "FD-FORM"}, {28, "FD-CRC"}, {30, "FD-BIT0"}, {31, "FD-BIT1"},
  {21, "OVERRUN"},
};
#define ERROR_TYPE_COUNT (sizeof(errorTypes) / sizeof(errorTypes[0]))
uint32_t errorCounts[ERROR_TYPE_COUNT] = {0};
uint32_t CollectErrors();
// listen-only mode (default on) - L toggles it
bool listenOnly = true;
void PrintBusStatus();
// forward declarations
void DisplayMenu();
void CAN_A2DMessage(const CANFD_message_t &msg);
void CAN_AccelMessage(const CANFD_message_t &msg);
void CAN_GPSMessage(const CANFD_message_t &msg);
void CAN_RtkStatusMessage(const CANFD_message_t &msg);
void CAN_TireIRMessage(const CANFD_message_t &msg);
void CAN_WheelSpeedMessage(const CANFD_message_t &msg);
void CAN_ShockMessage(const CANFD_message_t &msg);
void CAN_RPMMessage(const CANFD_message_t &msg);
void CAN_CANMessage(const CANFD_message_t &msg);
void CAN_HubMessage(const CANFD_message_t &msg);
void CAN_OtherMessage(const CANFD_message_t &msg);
void CAN_ConfigMessage(const CANFD_message_t &msg);
bool PrintRaw(const CANFD_message_t &msg);
void sendHeartbeat();
// sample rate per id, from the time since the previous sample (the node's own timestamps) - shown as
// "Hz" on each formatted line. Cleared whenever a menu key is pressed, so the first line after shows "- Hz".
// An odd rate (or "- Hz") right after a heartbeat is the node realigning its clock to the hub's.
uint32_t lastSampleMs[256];
bool haveLastSample[256] = {false};
const char *SampleDelta(uint32_t id, uint32_t timestamp, char *out);

//
//
//
void setup(void) 
{
  pinMode(led, OUTPUT);   
  digitalWrite(led,HIGH);
  Serial.begin(115200); 
  Serial.println("YamuraLog CAN Sniffer");
  digitalWrite(led,LOW);
  delay(1000);

  canFD.begin();
  config.clock = CLK_24MHz;
  //config.clock = CLK_60MHz;
  config.baudrate =   ARB_BAUD;
  config.baudrateFD = FD_BAUD;
  //config.baudrateFD = 1500000;       // 1500kbps data rate
  //config.baudrateFD = 1000000;       // 1000kbps data rate
  config.propdelay = 190;
  config.bus_length = 1;
  config.sample = 75;
  canFD.setRegions(64);
  // listen-only: never ACKs or sends error frames, so the analyzer can't disturb the bus
  // (L toggles it - B needs it off to send a heartbeat)
  canFD.setBaudRateAdvanced(config, 1, 1, listenOnly ? LISTEN_ONLY : TX);
  // receive MBs start at 0
  canFD.setMB(MB0,RX,STD);
  canFD.setMB(MB1,RX,STD);
  canFD.setMB(MB2,RX,STD);
  canFD.setMB(MB3,RX,STD);
  canFD.setMB(MB4,RX,STD);
  canFD.setMB(MB5,RX,STD);
  canFD.setMB(MB6,RX,STD);
  canFD.setMB(MB7,RX,STD);
  canFD.setMB(MB8,RX,STD);
  canFD.setMB(MB9,RX,STD);
  canFD.setMB(MB10,RX,STD);
  canFD.setMB(MB11,RX,STD);
  canFD.enableMBInterrupts();
  
  // mailbox 0 - ids 0x20-0x2F (no YamuraLog node uses them; only shown in unformatted mode)
  // (setRegions(64) gives 14 mailboxes: 0-11 receive, 12-13 transmit)
  canFD.setMBFilterRange(MB0,0x20,0x2F); 
  canFD.enhanceFilter(MB0);
  canFD.onReceive(MB0,CAN_OtherMessage);
  
  // mailbox 1 - messages from A2D nodes
  canFD.setMBFilterRange(MB1,0x30,0x3F); 
  canFD.enhanceFilter(MB1);
  canFD.onReceive(MB1,CAN_A2DMessage);
  
  // mailbox 2 - messages from accelerometer node
  canFD.setMBFilterRange(MB2,0x40,0x4F); 
  canFD.enhanceFilter(MB2);
  canFD.onReceive(MB2,CAN_AccelMessage);
  
  // mailbox 3 - messages from gps node
  canFD.setMBFilterRange(MB3,0x50,0x5F); 
  canFD.enhanceFilter(MB3);
  canFD.onReceive(MB3,CAN_GPSMessage);
  
  // mailbox 4 - messages from IR tire temp nodes
  canFD.setMBFilterRange(MB4,0x60,0x6F); 
  canFD.enhanceFilter(MB4);
  canFD.onReceive(MB4,CAN_TireIRMessage);
  
  // mailbox 5 - messages from shock position nodes
  canFD.setMBFilterRange(MB5,0x70,0x7F); 
  canFD.enhanceFilter(MB5);
  canFD.onReceive(MB5,CAN_ShockMessage);
  
  // mailbox 6 - messages from wheel speed nodes
  canFD.setMBFilterRange(MB6,0x80,0x8F); 
  canFD.enhanceFilter(MB6);
  canFD.onReceive(MB6,CAN_WheelSpeedMessage);
  
  // mailbox 7 - messages from wheel speed nodes
  canFD.setMBFilterRange(MB7,0x90,0x9F); 
  canFD.enhanceFilter(MB7);
  canFD.onReceive(MB7,CAN_RPMMessage);

  // mailbox 8 - messages from wheel speed nodes
  canFD.setMBFilterRange(MB8,0xA0,0xAF); 
  canFD.enhanceFilter(MB8);
  canFD.onReceive(MB8,CAN_CANMessage);

  // FlexCAN_T4 setMBFilterRange silently sets NO filter for a range starting at 0 or spanning more
  // than 1000 ids - the mailbox then takes every frame, and as a frame goes to the lowest matching
  // empty mailbox, it swallowed everything the mailboxes below it didn't. Keep ranges inside that.

  // mailbox 9 - messages from hub node
  canFD.setMBFilterRange(MB9,0x10,0x1F);
  canFD.enhanceFilter(MB9);
  canFD.onReceive(MB9,CAN_HubMessage);

  // mailbox 10 - node configuration: config 0x600+node (hub -> node), hello 0x700+node (node -> hub)
  canFD.setMBFilterRange(MB10,NODE_CONFIG_BASE,NODE_HELLO_BASE + 0xFF);
  canFD.enhanceFilter(MB10);
  canFD.onReceive(MB10,CAN_ConfigMessage);

  // mailbox 11 - no filter: everything the mailboxes above don't take - ids outside the YamuraLog
  // ranges, and frames that arrive while their own mailbox is still full. CAN_OtherMessage hands
  // each to its decoder by id. MB12 and MB13 stay transmit mailboxes (heartbeat).
  canFD.onReceive(MB11,CAN_OtherMessage);

  canFD.mailboxStatus();
  DisplayMenu();
}
//
//
//
void loop() 
{
  // check CAN messages
  canFD.events();
  if (displayStatus)
  {
    CollectErrors();
    if (millis() - lastStatusMs >= 1000)
    {
      PrintBusStatus();
    }
  }
  char menuChoice;
  if (Serial.available()) 
  {
    for(int idx = 0; idx < DISPLAY_COUNT; idx++)
    {
      displayMessages[idx] = false;
    }
    displayRaw = false;
    displayStatus = false;
    memset(haveLastSample, 0, sizeof(haveLastSample));

    menuChoice = Serial.read();
    switch (menuChoice) 
    {
      case 'm': 
      case 'M': 
        Serial.println("All messages OFF");
        DisplayMenu(); 
        break;
      case 'a':
      case 'A':
        Serial.println("All messages ON");
        for(int idx = 0; idx < DISPLAY_COUNT; idx++)
        {
          displayMessages[idx] = true;
        }
        break;
      case 'h': 
      case 'H':
        Serial.println("HUB messages (id 0x10) ON");
        displayMessages[9] = true;
        break;
      case 'd': 
      case 'D':
        Serial.println("A/D messages (ids 0x30-0x3F) ON");
        displayMessages[1] = true;
        break;
      case 'i': 
        Serial.println("IMU accel-only messages (id 0x40, 16 bytes) ON");
        displayMessages[2] = true;
        break;
      case 'I':
        Serial.println("IMU accel+gyro messages (id 0x40 28 bytes, or id 0x41) ON");
        displayMessages[DISPLAY_IMU_EX] = true;
        break;
      case 'g': 
        Serial.println("GPS basic messages (id 0x50, 28 bytes) ON");
        displayMessages[3] = true;
        break;
      case 'G':
        Serial.println("GPS extended messages (id 0x50, 38 bytes) ON");
        displayMessages[DISPLAY_GPS_EX] = true;
        break;
      case 'n':
      case 'N':
        Serial.println("GPS-RTK NTRIP bridge status (id 0x51) ON");
        displayMessages[DISPLAY_RTK] = true;
        break;
      case 't': 
      case 'T':
        Serial.println("IR Tire messages (ids 0x60-0x6F) ON");
        displayMessages[4] = true;
        break;
      case 's': 
      case 'S':
        Serial.println("Shock Position messages (ids 0x70-0x7F) ON");
        displayMessages[6] = true;
        break;
      case 'w': 
      case 'W':
        Serial.println("Wheel Speed messages (ids 0x80-0x8F) ON");
        displayMessages[5] = true;
        break;
      case 'r': 
      case 'R':
        Serial.println("RPM messages (id 0x90) ON");
        displayMessages[7] = true;
        break;
      case 'x': 
      case 'X':
        Serial.println("CAN messages (id 0xA0) ON");
        displayMessages[8] = true;
        break;
      case 'c':
      case 'C':
        Serial.println("Node configuration messages (hello 0x700+node, config 0x600+node) ON");
        displayMessages[DISPLAY_CONFIG] = true;
        break;
      case 'e':
      case 'E':
        Serial.println("Bus status ON - once a second: frames, bus load, error state, error counters, error types");
        displayStatus = true;
        framesReceived = 0;
        busTimeUs = 0.0f;
        busTimeWorstUs = 0.0f;
        CollectErrors();   // clears old error flags (counts are zeroed just below)
        esr1Seen = 0;
        for (uint32_t idx = 0; idx < ERROR_TYPE_COUNT; idx++)
        {
          errorCounts[idx] = 0;
        }
        lastStatusMs = millis();
        break;
      case 'l':
      case 'L':
        listenOnly = !listenOnly;
        // same timings as setup (choices 1, 1), without reprinting the timing tables
        canFD.setBaudRate(config, listenOnly ? LISTEN_ONLY : TX);
        Serial.println(listenOnly ? "Listen-only ON - no ACKs or error frames sent"
                                  : "Listen-only OFF - analyzer ACKs frames and sends error frames");
        DisplayMenu();
        break;
      case 'u':
      case 'U':
        Serial.println("Unformatted messages (all ids 0x000-0x7FF) ON");
        Serial.println("millis\tid\tlen\tbytes (hex)");
        displayRaw = true;
        break;
      case 'b': 
      case 'B':
        if (listenOnly)
        {
          Serial.println("Listen-only is ON - press L to turn it off before sending a heartbeat");
          DisplayMenu();
          break;
        }
        Serial.println("Send Heartbeat message");
        displayMessages[8] = true;
        sendHeartbeat();
        DisplayMenu(); 
        break;
      default:
        Serial.print(menuChoice);
        Serial.println(" - unknown option");
        Serial.println("All messages OFF");
        break;
    }
    while (Serial.read() != -1); // remove rest of characters. 
  }
}
///
///
///
void DisplayMenu()
{
  for(int idx = 0; idx < DISPLAY_COUNT; idx++)
  {
    displayMessages[idx] = false;
  }
  displayRaw = false;
  displayStatus = false;
  Serial.println();

  Serial.println("CAN Configuration:");
  sprintf(buffer512, "Clock\t\t%d", config.clock);
  Serial.println(buffer512);  
  sprintf(buffer512, "Arbitration\t%lf", config.baudrate);
  Serial.println(buffer512);
  sprintf(buffer512, "FD\t\t%lf", config.baudrateFD);
  Serial.println(buffer512);
  Serial.println();
  Serial.println("Menu Options:");
  Serial.println("\tH - Show Hub messages            (id 0x10)");
  Serial.println("\tD - Show A/D messages            (ids 0x30-0x3F)");
  Serial.println("\ti - Show IMU accel-only messages (id 0x40, 16 bytes)");
  Serial.println("\tI - Show IMU accel+gyro messages (id 0x40 28 bytes, or 0x41)");
  Serial.println("\tg - Show GPS basic messages      (id 0x50, 28 bytes)");
  Serial.println("\tG - Show GPS extended messages   (id 0x50, 38 bytes)");
  Serial.println("\tN - Show GPS-RTK NTRIP status    (id 0x51)");
  Serial.println("\tT - Show IR Tire messages        (ids 0x60-0x6F)");
  Serial.println("\tW - Show Wheel Speed messages    (ids 0x80-0x8F)");
  Serial.println("\tS - Show Shock Position messages (ids 0x70-0x7F)");
  Serial.println("\tR - Show RPM messages            (id 0x90)");
  Serial.println("\tX - Show CAN messages            (id 0xA0)");
  Serial.println("\tC - Show node configuration      (hello 0x700+node, config 0x600+node)");
  Serial.println("\tA - Show All messages            (ids 0x10-0xA0, node configuration)");
  Serial.println("\tU - Show all messages unformatted (id, length, raw bytes)");
  Serial.println("\tE - Bus status once a second     (frames, bus load, error state, error counts)");
  Serial.println(listenOnly ? "\tL - Listen-only is ON  (press to turn off)"
                            : "\tL - Listen-only is OFF (press to turn on)");
  Serial.println("\tB - Send Heartbeat               (listen-only must be off)");
  Serial.println();
  Serial.println("\tM - Menu");
  Serial.println();
}
//
// CAN mailbox message handlers
//
// A2D node message
//
void CAN_A2DMessage(const CANFD_message_t &msg) 
{
  if(PrintRaw(msg))
  {
    return;
  }
  if(!displayMessages[1])
  {
    return;
  }
  // mask message: timestamp | analog mask | digital mask | digital bits | analog values in port order
  memset(adMaskData.dataBuffer, 0, sizeof(adMaskData.dataBuffer));
  memcpy(adMaskData.dataBuffer, msg.buf, min((int)msg.len, AD_MASK_MAX_SIZE));
  const AD_Mask_Structure &ad = adMaskData.dataStructure;
  char dt[16];
  int pos = sprintf(buffer512, "%08lu\t0x%02X\tA+D\t%s", (unsigned long)ad.timestamp, (unsigned int)msg.id,
                    SampleDelta(msg.id, ad.timestamp, dt));
  // the frame must hold every analog value the mask says is there
  if (msg.len < AD_MASK_LEN(ad.analogMask))
  {
    sprintf(&buffer512[pos], "\tshort message: len %d, analog mask 0x%02X needs %d", msg.len, ad.analogMask, AD_MASK_LEN(ad.analogMask));
    Serial.println(buffer512);
    return;
  }
  // per port: A3=1023 (analog), D2=1 (digital), A5 - (off)
  int analogIdx = 0;
  for (int port = 0; port < AD_PORTS; port++)
  {
    uint8_t bit = 1 << port;
    if (ad.analogMask & bit)
    {
      pos += sprintf(&buffer512[pos], "\tA%d=%4u", port, ad.analogVal[analogIdx++]);
    }
    else if (ad.digitalMask & bit)
    {
      pos += sprintf(&buffer512[pos], "\tD%d=%d", port, (ad.digitalBits & bit) ? 1 : 0);
    }
    else
    {
      pos += sprintf(&buffer512[pos], "\t%d -", port);
    }
  }
  Serial.println(buffer512);
}
//
// Accelerometer node message
//
void CAN_AccelMessage(const CANFD_message_t &msg) 
{
  if(PrintRaw(msg))
  {
    return;
  }
  // accel + gyro: 28 bytes on 0x40 (CAN FD sends it as 32), or id 0x41
  bool extended = (msg.id == 0x41) || (msg.len >= 28);
  if(!displayMessages[extended ? DISPLAY_IMU_EX : 2])
  {
    return;
  }
  for(int idx = 0; idx < IMU_SIZE; idx++)
  {
    imuData.dataBuffer[idx] = msg.buf[idx];
  }
  char dt[16];
  sprintf(buffer512, "%08d\t0x%02X\tIMU\t%s\tlen %d\tXYZ\t%0.4f\t%0.4f\t%0.4f", imuData.dataStructure.timestamp,
                                                                 msg.id,
                                                                 SampleDelta(msg.id, imuData.dataStructure.timestamp, dt),
                                                                 msg.len,
                                                                 imuData.dataStructure.accel[0],
                                                                 imuData.dataStructure.accel[1],
                                                                 imuData.dataStructure.accel[2]);
  Serial.print(buffer512);
  // gyro X/Y/Z follow the accel, deg/s
  if (extended)
  {
    float gyro[3];
    memcpy(gyro, &msg.buf[IMU_SIZE], sizeof(gyro));
    sprintf(buffer512, "\tGYRO\t%0.3f\t%0.3f\t%0.3f", gyro[0], gyro[1], gyro[2]);
    Serial.print(buffer512);
  }
  Serial.println();
}
//
// GPS node message
//
void CAN_GPSMessage(const CANFD_message_t &msg)
{
  if (msg.id == RTK_STATUS_ID)
  {
    CAN_RtkStatusMessage(msg);
    return;
  }
  if(PrintRaw(msg))
  {
    return;
  }
  // extended: 38 bytes on 0x50 (CAN FD sends it as 48). (0x51 is the hub's log record type for
  // it - on the bus, 0x51 is the GPS-RTK node's status.)
  bool extended = (msg.len >= 38);
  if(!displayMessages[extended ? DISPLAY_GPS_EX : 3])
  {
    return;
  }
  //for(int idx = 0; idx < GPS_SIZE; idx++)
  //{
  //  gpsData.dataBuffer[idx] = msg.buf[idx];
  //}
  memcpy(gpsData.dataBuffer, msg.buf, GPS_SIZE);
  char dt[16];
  sprintf(buffer512, "%08d\t0x%02X\tGPS\t%s\t%02d/%02d/%04d %02d:%02d:%02d\tLAT\t%d\tLONG\t%d\tCOURSE\t%d\tSPEED\t%d\tSIV\t%d", gpsData.dataStructure.timestamp,
                                                                                                                 msg.id,
                                                                                                                 SampleDelta(msg.id, gpsData.dataStructure.timestamp, dt),
                                                                                                                 gpsData.dataStructure.gpsDay,
                                                                                                                 gpsData.dataStructure.gpsMonth,
                                                                                                                 gpsData.dataStructure.gpsYear,
                                                                                                                 gpsData.dataStructure.gpsHour,
                                                                                                                 gpsData.dataStructure.gpsMinute,
                                                                                                                 gpsData.dataStructure.gpsSecond,
                                                                                                                 gpsData.dataStructure.latitude,
                                                                                                                 gpsData.dataStructure.longitude,
                                                                                                                 gpsData.dataStructure.course,
                                                                                                                 gpsData.dataStructure.speed,   // mm/s
                                                                                                                 gpsData.dataStructure.SIV);
  Serial.print(buffer512);
  // time of week (ms), horizontal accuracy (mm), fix type and RTK state follow the basic fields
  if (extended)
  {
    uint32_t iTOW, hAcc;
    memcpy(&iTOW, &msg.buf[GPS_SIZE], 4);
    memcpy(&hAcc, &msg.buf[GPS_SIZE + 4], 4);
    sprintf(buffer512, "\tTOW\t%lu\tHACC\t%lu\tFIX\t%d\tRTK\t%d", (unsigned long)iTOW, (unsigned long)hAcc,
            msg.buf[GPS_SIZE + 8], msg.buf[GPS_SIZE + 9]);
    Serial.print(buffer512);
  }
  Serial.println();
}
//
// GPS-RTK node status (0x51): its ESP32 NTRIP bridge, once a second (RTK_Status_Structure)
//
void CAN_RtkStatusMessage(const CANFD_message_t &msg)
{
  if(PrintRaw(msg))
  {
    return;
  }
  if(!displayMessages[DISPLAY_RTK])
  {
    return;
  }
  if (msg.len < RTK_STATUS_SIZE)
  {
    sprintf(buffer512, "%lu\t0x%02X\tRTK\tshort message: len %d, expected %d", (unsigned long)millis(),
            (unsigned int)msg.id, msg.len, RTK_STATUS_SIZE);
    Serial.println(buffer512);
    return;
  }
  RTK_Status_Structure status;
  memcpy(&status, msg.buf, sizeof(status));
  char dt[16];
  int pos = sprintf(buffer512, "%08lu\t0x%02X\tRTK\t%s", (unsigned long)status.timestamp, (unsigned int)msg.id,
                    SampleDelta(msg.id, status.timestamp, dt));
  if (!status.bridgeAlive)
  {
    sprintf(&buffer512[pos], "\tbridge\tnot answering");
    Serial.println(buffer512);
    return;
  }
  static const char *const ntripStates[] = { "no wifi", "no login", "waiting for position", "logging in",
                                             "streaming", "retrying", "refused" };
  static const char *const wifiStates[] = { "no network", "searching", "connected" };
  static const char *const ggaSources[] = { "none", "F9P", "fallback" };
  const char *ntrip = status.ntripState < 7 ? ntripStates[status.ntripState] : "?";
  const char *gga = status.ggaSource < 3 ? ggaSources[status.ggaSource] : "?";
  char wifi[24];
  if (status.wifiState == 2)
  {
    sprintf(wifi, "%d dBm", status.rssi);
  }
  else
  {
    strcpy(wifi, status.wifiState < 3 ? wifiStates[status.wifiState] : "?");
  }
  char age[16];
  if (status.correctionAgeMs == RTK_STATUS_AGE_NONE)
  {
    strcpy(age, "-");
  }
  else
  {
    sprintf(age, "%.1f s", status.correctionAgeMs / 1000.0);
  }
  sprintf(&buffer512[pos], "\tNTRIP\t%s\tcaster\t%u B/s\t%u frames/s\tcorr age\t%s\tWiFi\t%s\tGGA\t%s\tF9P in\t%u B/s"
                           "\tbad frames\t%u\tsettings\t%s",
          ntrip, status.rtcmBytesPerSec, status.framesPerSec, age, wifi, gga, status.f9pBytesPerSec,
          status.badFrames, status.hubSettings ? "hub" : "secrets.h");
  Serial.println(buffer512);
}
//
// IR tire temp node message
//
void CAN_TireIRMessage(const CANFD_message_t &msg) 
{
  if(PrintRaw(msg))
  {
    return;
  }
  if(!displayMessages[4])
  {
    return;
  }
  for(int idx = 0; idx < IR_SIZE; idx++)
  {
    irData.dataBuffer[idx] = msg.buf[idx];
  }
  char dt[16];
  sprintf(buffer512, "%08d\t0x%02X\tTireIR\t%s\t", irData.dataStructure.timestamp,
                                               msg.id,
                                               SampleDelta(msg.id, irData.dataStructure.timestamp, dt));
  Serial.print(buffer512);
  for(int bufIdx = 0; bufIdx < 60; bufIdx++)
  {
    Serial.print(irData.dataStructure.tempVal[bufIdx] + 50);
    Serial.print(" ");
  }
  Serial.println();
}
//
// Wheel speed message (note 1 canID per wheel, 0x80-0x83, 0x84-0x87 etc...)
//
void CAN_WheelSpeedMessage(const CANFD_message_t &msg) 
{
  if(PrintRaw(msg))
  {
    return;
  }
  if(!displayMessages[5])
  {
    return;
  }
 
  for(int idx = 0; idx < SPEED_SIZE; idx++)
  {
    speedData.dataBuffer[idx] = msg.buf[idx];
  }
  char dt[16];
  // time between pulses: microseconds with SPEED_PERIOD_US set (0 = stopped), else milliseconds
  uint32_t speedVal = speedData.dataStructure.speedVal;
  sprintf(buffer512, "%08lu\t0x%02X\tSpeed\t%s\t%05lu %s", (unsigned long)speedData.dataStructure.timestamp,
                                                  (unsigned int)msg.id,
                                                  SampleDelta(msg.id, speedData.dataStructure.timestamp, dt),
                                                  (unsigned long)(speedVal & ~SPEED_PERIOD_US),
                                                  (speedVal & SPEED_PERIOD_US) ? "us" : "ms");
  Serial.println(buffer512);
}
//
// Shock position message (undefined)
//
void CAN_ShockMessage(const CANFD_message_t &msg) 
{
  if(PrintRaw(msg))
  {
    return;
  }
  if(!displayMessages[6])
  {
    return;
  }
  
  Serial.print(millis());
  Serial.print("\tShock");
  Serial.print("\tID\t"); Serial.print(msg.id, HEX);
  Serial.print("\tMB\t"); Serial.print(msg.mb);
  Serial.print("\tOVERRUN\t"); Serial.print(msg.flags.overrun);
  Serial.print("\tLEN\t"); Serial.print(msg.len);
  Serial.print("\tEXT\t"); Serial.print(msg.flags.extended);
  Serial.print("\tTS\t"); Serial.print(msg.timestamp);
  Serial.print("\tBuffer");
  for ( uint8_t i = 0; i < msg.len; i++ ) 
  {
    Serial.print("\t");
    Serial.print(msg.buf[i], HEX); 
  } 
  Serial.println();
}
//
// RPM message (undefined)
//
void CAN_RPMMessage(const CANFD_message_t &msg) 
{
  if(PrintRaw(msg))
  {
    return;
  }
  if(!displayMessages[7])
  {
    return;
  }
  
  Serial.print(millis());
  Serial.print("\tRPM    ");
  Serial.print("\tID\t"); Serial.print(msg.id, HEX);
  Serial.print("\tMB\t"); Serial.print(msg.mb);
  Serial.print("\tOVERRUN\t"); Serial.print(msg.flags.overrun);
  Serial.print("\tLEN\t"); Serial.print(msg.len);
  Serial.print("\tEXT\t"); Serial.print(msg.flags.extended);
  Serial.print("\tTS\t"); Serial.print(msg.timestamp);
  Serial.print("\tBuffer");
  for ( uint8_t i = 0; i < msg.len; i++ ) 
  {
    Serial.print("\t");
    Serial.print(msg.buf[i], HEX); 
  } 
  Serial.println();
}
//
// CAN transfer message  (undefined)
//
void CAN_CANMessage(const CANFD_message_t &msg) 
{
  if(PrintRaw(msg))
  {
    return;
  }
  if(!displayMessages[8])
  {
    return;
  }
  
  Serial.print(millis());
  Serial.print("\tCANxfer");
  Serial.print("\tID\t"); Serial.print(msg.id, HEX);
  Serial.print("\tMB\t"); Serial.print(msg.mb);
  Serial.print("\tOVERRUN\t"); Serial.print(msg.flags.overrun);
  Serial.print("\tLEN\t"); Serial.print(msg.len);
  Serial.print("\tEXT\t"); Serial.print(msg.flags.extended);
  Serial.print("\tTS\t"); Serial.print(msg.timestamp);
  Serial.print("\tBuffer");
  for ( uint8_t i = 0; i < msg.len; i++ ) 
  {
    Serial.print("\t");
    Serial.print(msg.buf[i], HEX); 
  } 
  Serial.println();
}
//
// CAN transfer message  (undefined)
//
void CAN_HubMessage(const CANFD_message_t &msg)  
{
  if(PrintRaw(msg))
  {
    return;
  }
  if(!displayMessages[9])
  {
    return;
  }

  if(msg.buf[0] == 1)
  {
    timeStampData.byteBuffer[0] = msg.buf[1];
    timeStampData.byteBuffer[1] = msg.buf[2];
    timeStampData.byteBuffer[2] = msg.buf[3];
    timeStampData.byteBuffer[3] = msg.buf[4];
    char dt[16];
    sprintf(buffer512, "%08d\t0x%02X\tHub\t%s\tHeartbeat message\tLocal %d\tSource %d", timeStampData.timestamp,
                                                                                  msg.id,
                                                                                  SampleDelta(msg.id, timeStampData.timestamp, dt),
                                                                                  millis(),
                                                                                  timeStampData.timestamp);
  }
  else
  {
    sprintf(buffer512, "%lu\t0x%02X\tHub\tUnknown message 0x%02X (local time)", (unsigned long)millis(), (unsigned int)msg.id,
                                                                                msg.buf[0]);
  }
  Serial.println(buffer512);      
}
//
// any id outside the YamuraLog range - only shown unformatted
//
void CAN_OtherMessage(const CANFD_message_t &msg)
{
  // catch-all mailboxes: decode by id, as its own mailbox would have
  uint32_t id = msg.id;
  if      (id >= 0x10 && id <= 0x1F) CAN_HubMessage(msg);
  else if (id >= 0x30 && id <= 0x3F) CAN_A2DMessage(msg);
  else if (id >= 0x40 && id <= 0x4F) CAN_AccelMessage(msg);
  else if (id >= 0x50 && id <= 0x5F) CAN_GPSMessage(msg);
  else if (id >= 0x60 && id <= 0x6F) CAN_TireIRMessage(msg);
  else if (id >= 0x70 && id <= 0x7F) CAN_ShockMessage(msg);
  else if (id >= 0x80 && id <= 0x8F) CAN_WheelSpeedMessage(msg);
  else if (id >= 0x90 && id <= 0x9F) CAN_RPMMessage(msg);
  else if (id >= 0xA0 && id <= 0xAF) CAN_CANMessage(msg);
  else if (id >= NODE_CONFIG_BASE && id <= NODE_HELLO_BASE + 0xFF) CAN_ConfigMessage(msg);
  else PrintRaw(msg);
}
//
// node name from its data id (low byte of a hello/config id), e.g. 0x30 -> "A2D 0"
//
const char *NodeName(uint8_t nodeId, char *out)
{
  const char *type;
  switch (nodeId & 0xF0)
  {
    case 0x30: type = "A2D";      break;
    case 0x40: type = "IMU";      break;
    case 0x50: type = "GPS";      break;
    case 0x60: type = "TireIR";   break;
    case 0x70: type = "Shock";    break;
    case 0x80: type = "Speed";    break;
    case 0x90: type = "RPM";      break;
    case 0xA0: type = "OBDII";    break;
    case 0xB0: type = "BT";       break;
    default:   type = "node";     break;
  }
  sprintf(out, "%s %d (0x%02X)", type, nodeId & 0x0F, nodeId);
  return out;
}
//
// node configuration: hello (node -> hub, 0x700 + node id) and configuration (hub -> node,
// 0x600 + node id). Times are local - these messages carry no hub timestamp.
//
void CAN_ConfigMessage(const CANFD_message_t &msg)
{
  if(PrintRaw(msg))
  {
    return;
  }
  if(!displayMessages[DISPLAY_CONFIG])
  {
    return;
  }
  char name[32];
  uint8_t nodeId = msg.id & 0xFF;
  NodeName(nodeId, name);
  int pos;
  if (msg.id >= NODE_HELLO_BASE)
  {
    pos = sprintf(buffer512, "%lu\t0x%03lX\tHello\t%s", (unsigned long)millis(), (unsigned long)msg.id, name);
    if (msg.buf[0] == NODE_MSG_HELLO && msg.len >= NODE_HELLO_SIZE)
    {
      Node_Hello_Structure hello;
      memcpy(&hello, msg.buf, sizeof(hello));
      sprintf(&buffer512[pos], "\tfirmware %d\tCRC %04X\t%s", hello.firmwareVersion, hello.configCrc,
              hello.configSource == NODE_CONFIG_FROM_DEFAULTS ? "built-in defaults" :
              hello.configSource == NODE_CONFIG_FROM_STORED ? "stored configuration" : "unknown source");
    }
    else
    {
      sprintf(&buffer512[pos], "\tunexpected: type %d, len %d", msg.buf[0], msg.len);
    }
    Serial.println(buffer512);
    return;
  }

  pos = sprintf(buffer512, "%lu\t0x%03lX\tConfig\t%s", (unsigned long)millis(), (unsigned long)msg.id, name);
  if (msg.buf[0] != NODE_MSG_CONFIG)
  {
    sprintf(&buffer512[pos], "\tunexpected: type %d, len %d", msg.buf[0], msg.len);
    Serial.println(buffer512);
    return;
  }
  // only the A2D node has a configuration message so far
  if ((nodeId & 0xF0) == 0x30 && msg.len >= AD_CONFIG_MSG_SIZE)
  {
    AD_Config_Message cfg;
    memcpy(&cfg, msg.buf, sizeof(cfg));
    uint16_t crc = NodeConfigCrc((const uint8_t *)&cfg.settings, sizeof(cfg.settings));
    pos += sprintf(&buffer512[pos], "\trate %u ms\tports", cfg.settings.rateMs);
    // A = analog, D = digital, - = off, ? = unknown mode
    for (int port = 0; port < AD_PORTS; port++)
    {
      uint8_t mode = cfg.settings.portMode[port];
      pos += sprintf(&buffer512[pos], " %d%c", port,
                     mode == AD_PORT_ANALOG ? 'A' : mode == AD_PORT_DIGITAL ? 'D' : mode == AD_PORT_OFF ? '-' : '?');
    }
    sprintf(&buffer512[pos], "\tCRC %04X %s", cfg.crc, cfg.crc == crc ? "ok" : "BAD");
    if (cfg.crc != crc)
    {
      Serial.println(buffer512);
      sprintf(buffer512, "\t\t\t\t(CRC of the settings is %04X)", crc);
    }
  }
  else
  {
    // a node type without a decoder here - raw bytes
    pos += sprintf(&buffer512[pos], "\tlen %d\t", msg.len);
    for (uint8_t idx = 0; idx < msg.len && idx < 64; idx++)
    {
      pos += sprintf(&buffer512[pos], "%02X ", msg.buf[idx]);
    }
  }
  Serial.println(buffer512);
}
//
// sample rate from the time since this id's previous sample (node timestamps, ms resolution):
// "100.0 Hz", or "- Hz" for the first one, a repeated timestamp or a clock step back
//
const char *SampleDelta(uint32_t id, uint32_t timestamp, char *out)
{
  if (id > 0xFF)
  {
    strcpy(out, "- Hz");
    return out;
  }
  int32_t dtMs = (int32_t)(timestamp - lastSampleMs[id]);
  if (haveLastSample[id] && dtMs > 0)
  {
    sprintf(out, "%.1f Hz", 1000.0f / dtMs);
  }
  else
  {
    strcpy(out, "- Hz");
  }
  lastSampleMs[id] = timestamp;
  haveLastSample[id] = true;
  return out;
}
//
// unformatted mode: print local time, id, length and raw bytes, return true if printed
//
bool PrintRaw(const CANFD_message_t &msg)
{
  framesReceived++;
  float nominalUs, worstUs;
  FrameBusTime(msg, nominalUs, worstUs);
  busTimeUs += nominalUs;
  busTimeWorstUs += worstUs;
  if(!displayRaw)
  {
    return false;
  }
  int pos = sprintf(buffer512, "%lu\t0x%03lX\t%d\t", (unsigned long)millis(), (unsigned long)msg.id, msg.len);
  for(uint8_t idx = 0; (idx < msg.len) && (idx < 64); idx++)
  {
    pos += sprintf(&buffer512[pos], "%02X ", msg.buf[idx]);
  }
  Serial.println(buffer512);
  return true;
}
//
// how long a received frame held the bus, from its format (classic or FD, bit rate switch, 11 or 29
// bit id) and length, at the configured rates. Counted from SOF through the 3-bit intermission.
//   classic: SOF, id, RTR/SRR, IDE (+18 id bits, RTR), reserved, DLC, data, CRC 15 - all stuffable -
//            then CRC delimiter, ACK slot + delimiter, EOF 7, intermission 3
//   FD:      SOF, id, RRS/SRR, IDE (+18 id bits, RRS), FDF, res, BRS at the arbitration rate; ESI,
//            DLC, data (stuffable), stuff count 4, CRC 17 (up to 16 bytes) or 21, its fixed stuff
//            bits (6 or 7) and the CRC delimiter at the data rate when BRS is set; then ACK slot +
//            delimiter, EOF 7, intermission 3 at the arbitration rate
// Stuff bits depend on the data, so nominalUs has none and worstUs the most possible (one per 4
// bits). Error frames, overload frames and frames this controller lost aren't counted.
//
void FrameBusTime(const CANFD_message_t &msg, float &nominalUs, float &worstUs)
{
  const float arbBitUs = 1e6f / (float)config.baudrate;
  const uint32_t dataBits = 8 * (uint32_t)msg.len;
  const bool extended = msg.flags.extended;
  if (!msg.edl)
  {
    uint32_t stuffable = (extended ? 39 : 19) + dataBits + 15;
    uint32_t bits = stuffable + 13;
    nominalUs = bits * arbBitUs;
    worstUs = (bits + (stuffable - 1) / 4) * arbBitUs;
    return;
  }
  const float dataBitUs = msg.brs ? 1e6f / (float)config.baudrateFD : arbBitUs;
  uint32_t header = extended ? 36 : 17;                    // arbitration rate
  uint32_t dataStuffable = 5 + dataBits;                    // ESI, DLC, data
  uint32_t crcField = (msg.len <= 16) ? 4 + 17 + 6 + 1      // stuff count, CRC, fixed stuff, delimiter
                                      : 4 + 21 + 7 + 1;
  uint32_t tail = 12;                                       // ACK slot + delimiter, EOF, intermission
  nominalUs = (header + tail) * arbBitUs + (dataStuffable + crcField) * dataBitUs;
  worstUs = nominalUs + ((header - 1) / 4) * arbBitUs + (dataStuffable / 4) * dataBitUs;
}
//
// bus status (E): frames received in the last second, the controller's error state and counters
// (ECR), and the error types seen since the last report (ESR1 flags, which clear when read).
//   nothing at all, state OK, counters 0 - no frames reach the RX pin (wiring, transceiver standby)
//   BIT/FORM/STUFF/CRC errors, counters climbing - frames arrive but garbled (CAN H/L swapped,
//     bad transceiver, missing termination, or a bit rate / timing mismatch)
//   fast-phase (FD) errors only - the data-phase timing doesn't match the other nodes
// In listen-only mode the controller freezes its error counters and never sends, so the RX/TX
// counters stay put and BIT0/BIT1 can't happen - watch the per-second error counts instead.
//
// read ESR1 (which clears its error flags) and count each error type that was flagged.
// The overrun flag (ERROVR, bit 21) is the exception: it stays set until a 1 is written to it,
// so it's cleared here - left set, it was counted on every poll (millions a second)
#define ESR1_ERROVR (1UL << 21)
uint32_t CollectErrors()
{
  uint32_t esr1 = FLEXCANb_ESR1(CAN3);
  if (esr1 & ESR1_ERROVR)
  {
    FLEXCANb_ESR1(CAN3) = ESR1_ERROVR;
  }
  esr1Seen |= esr1;
  for (uint32_t idx = 0; idx < ERROR_TYPE_COUNT; idx++)
  {
    if (esr1 & (1UL << errorTypes[idx].bit))
    {
      errorCounts[idx]++;
    }
  }
  return esr1;
}

void PrintBusStatus()
{
  uint32_t now = millis();
  uint32_t esr1 = CollectErrors();   // current state bits (fault confinement, synced)
  uint32_t ecr = FLEXCANb_ECR(CAN3);
  uint32_t frames = framesReceived;
  framesReceived = 0;
  // share of the time since the last report the bus carried frames
  float elapsedUs = (now - lastStatusMs) * 1000.0f;
  float load = elapsedUs > 0 ? 100.0f * busTimeUs / elapsedUs : 0.0f;
  float loadWorst = elapsedUs > 0 ? 100.0f * busTimeWorstUs / elapsedUs : 0.0f;
  busTimeUs = 0.0f;
  busTimeWorstUs = 0.0f;
  lastStatusMs = now;

  // fault confinement state, ESR1 bits 4-5
  const char *state;
  switch ((esr1 >> 4) & 3)
  {
    case 0:  state = "error active (OK)"; break;
    case 1:  state = "ERROR PASSIVE";     break;
    default: state = "BUS OFF";           break;
  }
  int pos = sprintf(buffer512, "%lu\tBus\t%lu frames/s\tload %.1f%% (%.1f%% max stuffing)\t%s\t%s\t%s\tRX err %lu\tTX err %lu\tFD RX err %lu\tFD TX err %lu\terrors/s:",
                    (unsigned long)now, (unsigned long)frames, load, loadWorst,
                    listenOnly ? "listen-only" : "normal",
                    state,
                    (esr1 & (1UL << 18)) ? "synced" : "NOT SYNCED",
                    (unsigned long)((ecr >> 8) & 0xFF), (unsigned long)(ecr & 0xFF),
                    (unsigned long)((ecr >> 24) & 0xFF), (unsigned long)((ecr >> 16) & 0xFF));
  // error counts since the last report - arbitration phase, then FD data phase
  uint32_t total = 0;
  for (uint32_t idx = 0; idx < ERROR_TYPE_COUNT; idx++)
  {
    if (errorCounts[idx] > 0)
    {
      pos += sprintf(&buffer512[pos], " %s %lu", errorTypes[idx].name, (unsigned long)errorCounts[idx]);
      total += errorCounts[idx];
    }
    errorCounts[idx] = 0;
  }
  if (total == 0)
  {
    sprintf(&buffer512[pos], " none");
  }
  esr1Seen = 0;
  Serial.println(buffer512);
}
//
// send a timestamp heartbeat
//
void sendHeartbeat() 
{
  CANFD_message_t msg;
  msg.len = 5;
  msg.id = CANID;
  msg.seq = 1;
  timeStampData.timestamp = millis();
  //#ifdef DEBUG_EXTRA_VERBOSE
  Serial.printf("%d\tHeartbeat\n", timeStampData.timestamp);
  //#endif
  msg.buf[0] = 1;
  for (uint8_t i = 1; i < msg.len; i++) {
    msg.buf[i] = timeStampData.byteBuffer[i - 1];
  }
  canFD.write(msg);  // write to can3 mailbox 12
}
///
/// TIME HANDLERS
///
///
/// get the Teensy RTC value
///
//time_t getTeensy4Time()
//{
//  return Teensy3Clock.get();
//}
