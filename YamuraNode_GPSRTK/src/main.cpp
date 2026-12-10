// YamuraLog V6.1 (Teensy 4.1 GPS-RTK node)
// Teensy 4.1 + SparkFun GPS-RTK-SMA Breakout (u-blox ZED-F9P)
//
// Brian B. Smith
// brianbsmith.com
// November 2026
// Part of the YamuraLog project
//
// Each fix is packed into the same 38-byte extended GPS record the GPS node sends, sent on
// CAN id 0x50 and printed to USB serial. Use this node or YamuraNode_GPS, not both: they
// share the id.
//
// CAN FD (CAN3): Teensy 30 (CRX3) and 31 (CTX3) to a CAN FD transceiver, as on the other
// nodes. From the hub: the heartbeat (0x10) and the ESP32's settings ([gpsrtk] in the hub's
// config.ini) on 0x650, in pieces. To the hub: fixes on 0x50, and a hello on 0x750 every 5 s
// carrying the CRC of the settings the ESP32 is running, so the hub sends them only when they
// differ (and never while it's logging). This node passes them to the ESP32 and never prints
// them: they hold passwords.
//
// Wiring (Teensy 4.1 <-> ZED-F9P breakout):
//   3.3V -> 3V3, GND -> GND, pin 18 (SDA) -> SDA, pin 19 (SCL) -> SCL
//   (or a Qwiic cable to the breakout's Qwiic connector)
//   Correction radio TX -> breakout RX2 (UART2, RTCM3 in at RTCM_UART2_BAUD)
//   or the ESP32 NTRIP bridge (esp32/): GPIO17 -> RX2, GPIO16 <- TX2 (GGA out, 1 Hz)
//
// ESP32 NTRIP bridge link (common/RTK_Link.h) - Serial2 is pins 7 (RX2) and 8 (TX2):
//   Teensy 7 (RX2) <- 1k <- ESP32 GPIO26   status once a second, event lines
//   Teensy 8 (TX2) -> 1k -> ESP32 GPIO25   settings from the hub
//   GND -- GND
// Each series 1k sits at the receiving end and keeps the current into an unpowered board's
// pin under ~1 mA when the other board is powered first.
// No reset line: the ESP32 restarts itself from its own watchdog, so no wire from its 3.3 V
// side can drive this Teensy while it's unpowered. Without an ESP32 (radio setup) none of
// this does anything.
//
// RTCM corrections reach the F9P two ways:
//   1. a radio or the ESP32 NTRIP bridge on the breakout's UART2 (the in-car setup) - no
//      firmware involved beyond turning on GGA output on UART2 for the bridge
//   2. bytes sent to the Teensy's USB serial port are pushed to the F9P over
//      I2C (bench testing, e.g. str2str/RTKLIB from an NTRIP caster to the COM port)
//
#define DEBUG_VERBOSE // uncomment for a line per fix on USB serial
// #define SAT_DIAGNOSTICS // uncomment for a bench build: 1 Hz solutions, and satellites
//                         // per constellation (used/tracked) added to the status line.
//                         // The F9P only sends NAV-SAT at 1 Hz, so not for logging laps.
#include <Wire.h>
#include <FlexCAN_T4.h>
#include <SparkFun_u-blox_GNSS_v3.h>
#include "../../YamuraLog_Common/src/YamuraLog_Structures.h"
#include "RTK_Link.h"

#define STATUS_LED 13         // off: no RTK, blinking: RTK float, on: RTK fixed
#define GPS_AQ_LED 22         // on when there is a 3D (or better) fix
#ifdef SAT_DIAGNOSTICS
#define NAV_RATE_HZ 1         // solutions per second (NAV-SAT needs 1 Hz)
#else
#define NAV_RATE_HZ 10        // solutions per second
#endif
#define RTCM_UART2_BAUD 57600 // must match the correction radio's serial baud
#define CANID 0x050           // same id as the GPS node
#define FIRMWARE_VERSION 2    // in the hello (2: status message on 0x51)
#define ESP_SERIAL Serial2    // ESP32 NTRIP bridge link
#define ESP_ALIVE_MS 3000     // the bridge counts as alive if it sent a frame this recently
#define SETTINGS_PENDING_MS 15000  // after passing settings on: the ESP32 restarts with them -
                                   // the hello reports no bridge until it shows the new CRC

// extended GPS record - same layout as YamuraNode_GPS sends on CAN 0x50
// (the hub tells it from the 28-byte basic record by length and logs it as record 0x51)
#define GPS_EX_SIZE 38
struct __attribute__((packed)) GPS_Ex_Structure
{
  GPS_Structure base;        // 28 bytes - same layout as the basic message
  uint32_t iTOW;             //  4 bytes - GPS time of week of the fix, ms
  uint32_t hAcc;             //  4 bytes - horizontal accuracy estimate, mm
  uint8_t fixType;           //  1 byte  - 0 none, 2 2D, 3 3D, 4 GNSS + dead reckoning, 5 time only
  uint8_t carrSoln;          //  1 byte  - RTK: 0 none, 1 float, 2 fixed
                             // --------
                             // 38 total bytes
};
union GPS_Ex_Data
{
  GPS_Ex_Structure dataStructure;
  uint8_t dataBuffer[GPS_EX_SIZE];
} gpsExData;

SFE_UBLOX_GNSS gnssDevice;
char buffer512[512];
FlexCAN_T4FD<CAN3, RX_SIZE_256, TX_SIZE_16> canFD;  // pins 30 (CRX3), 31 (CTX3)
// hub time offset, from its heartbeat
uint32_t deltaTime = 0;
uint32_t lastHelloMs = 0;
// settings from the hub, arriving in pieces over CAN
char hubSettings[RTK_CONFIG_TEXT_MAX];
size_t hubSettingsLen = 0;
bool hubSettingsBad = false;
uint32_t settingsSentMs = 0;   // when settings were passed to the ESP32 (0: none pending)
uint16_t settingsSentCrc = 0;

// NAV-PVT lastCorrectionAge: 0 none received, else a range code (F9pCorrectionAgeText). The F9P
// keeps an RTK solution going on its last corrections until they are older than its DGNSS
// timeout (60 s by default), so RTK float can outlast the corrections by up to a minute
uint8_t f9pCorrectionAge = 0;
// once-a-second status
uint32_t lastStatus = 0;
uint16_t fixesThisSecond = 0;
uint32_t rtcmBytesThisSecond = 0;
uint8_t rtcmBuffer[256];
// ESP32 NTRIP bridge
RtkLinkParser linkParser;
uint8_t espRxBuffer[1024];     // Serial2's own buffer is 64 bytes: room for the frames that
                               // arrive while setup() configures the F9P
uint8_t espTxBuffer[1024];     // a whole settings text goes out without waiting
bool espSeen = false;          // any frame since start-up - no ESP32 (radio setup): stays false
uint32_t lastEspFrame = 0;
bool espSilentReported = false;
RtkLinkStatus espStatus = {};
bool espStatusValid = false;
bool espSettingsKnown = false; // from its hello or status
uint8_t espHubSettings = 0;
uint16_t espSettingsCrc = 0;
#ifdef SAT_DIAGNOSTICS
// satellites per constellation from NAV-SAT: used in the solution / tracked (signal present)
enum { CONST_GPS, CONST_GLO, CONST_GAL, CONST_BDS, CONST_COUNT };
uint8_t satsUsed[CONST_COUNT] = {0};
uint8_t satsTracked[CONST_COUNT] = {0};
void NavSatReceived(UBX_NAV_SAT_data_t *navSat);
// signals per band from NAV-SIG: used / tracked (code locked), mean C/N0 of tracked
// signals, and how many signals use corrections (RTCM pseudorange or carrier)
enum { BAND_L1, BAND_L2, BAND_COUNT };
uint8_t sigUsed[BAND_COUNT] = {0};
uint8_t sigTracked[BAND_COUNT] = {0};
uint8_t sigCn0[BAND_COUNT] = {0};
uint8_t sigCorrected = 0;
void NavSigReceived(UBX_NAV_SIG_data_t *navSig);
#endif

// forward declarations
void ConfigureGNSS();
void ReadFix();
void ForwardUsbCorrections();
void UpdateLeds();
void PrintFix();
void PrintStatus();
const char* CarrSolnText(uint8_t carrSoln);
const char* FixTypeName(uint8_t fixType);
const char* RtkName(uint8_t carrSoln);
const char* F9pCorrectionAgeText(uint8_t code);
void ServiceEspLink();
void HandleEspFrame();
void SetupCan();
void ServiceCan();
void SendFix();
void SendHello();
void SendStatus();
void HandleSettingsMessage(const CANFD_message_t &msg);
void PassSettingsToEsp(uint16_t length, uint16_t crc);
void EspSettingsReport(uint8_t hubSettings, uint16_t crc);

//
//
//
void setup(void)
{
  pinMode(STATUS_LED, OUTPUT);
  pinMode(GPS_AQ_LED, OUTPUT);
  digitalWrite(STATUS_LED, LOW);
  digitalWrite(GPS_AQ_LED, HIGH);
  for(int cnt = 0; cnt < 10; cnt++)
  {
    digitalWrite(GPS_AQ_LED, LOW);
    digitalWrite(STATUS_LED, HIGH);
    delay(100);
    digitalWrite(GPS_AQ_LED, HIGH);
    digitalWrite(STATUS_LED, LOW);
    delay(100);
  }
  digitalWrite(STATUS_LED, LOW);
  digitalWrite(GPS_AQ_LED, LOW);
  Serial.begin(115200);
  delay(1000);
  Serial.println("YamuraLog GPS-RTK Node/Teensy 4.1 (ZED-F9P)");

  // ESP32 NTRIP bridge link: listen from the start, so the frames it sends while the F9P is
  // configured below are kept
  ESP_SERIAL.addMemoryForRead(espRxBuffer, sizeof(espRxBuffer));
  ESP_SERIAL.addMemoryForWrite(espTxBuffer, sizeof(espTxBuffer));
  ESP_SERIAL.begin(RTK_LINK_BAUD);
  SetupCan();

  Wire.begin();
  Wire.setClock(400000);
  while (gnssDevice.begin(Wire) == false)
  {
    Serial.println("ZED-F9P not detected on I2C. Retry in 5 sec");
    delay(5000);
  }
  Serial.println("ZED-F9P detected on I2C bus");
  ConfigureGNSS();
  lastStatus = millis();
}
//
// configure the F9P - settings go to RAM and battery-backed RAM (the v3 library default)
//
// a setting that the F9P didn't acknowledge is named on the USB serial port
static bool CheckSetting(bool result, const char *name)
{
  if (!result)
  {
    Serial.print("ZED-F9P setting failed: ");
    Serial.println(name);
  }
  return result;
}

void ConfigureGNSS()
{
  bool ok = true;
  // I2C: UBX only out (no NMEA noise); UBX + RTCM3 in (RTCM3 for USB-forwarded corrections)
  ok &= CheckSetting(gnssDevice.setI2COutput(COM_TYPE_UBX), "I2C output");
  ok &= CheckSetting(gnssDevice.setI2CInput(COM_TYPE_UBX | COM_TYPE_RTCM3), "I2C input");
  // UART2: corrections in from the radio or the ESP32 NTRIP bridge; NMEA GGA out once a
  // second for the bridge, which passes it to the caster so a NEAREST mount picks the
  // station closest to the car. GGA only - the other default NMEA messages at 10 Hz would
  // overrun 57600 baud. (A LoRa radio wired to RX2 alone never sees the GGA.)
  ok &= CheckSetting(gnssDevice.setVal32(UBLOX_CFG_UART2_BAUDRATE, RTCM_UART2_BAUD), "UART2 baud");
  ok &= CheckSetting(gnssDevice.setUART2Input(COM_TYPE_RTCM3), "UART2 input");
  ok &= CheckSetting(gnssDevice.setUART2Output(COM_TYPE_NMEA), "UART2 output");
  ok &= CheckSetting(gnssDevice.setVal8(UBLOX_CFG_MSGOUT_NMEA_ID_GGA_UART2, NAV_RATE_HZ), "UART2 GGA 1 Hz");
  ok &= CheckSetting(gnssDevice.setVal8(UBLOX_CFG_MSGOUT_NMEA_ID_GLL_UART2, 0), "UART2 GLL off");
  ok &= CheckSetting(gnssDevice.setVal8(UBLOX_CFG_MSGOUT_NMEA_ID_GSA_UART2, 0), "UART2 GSA off");
  ok &= CheckSetting(gnssDevice.setVal8(UBLOX_CFG_MSGOUT_NMEA_ID_GSV_UART2, 0), "UART2 GSV off");
  ok &= CheckSetting(gnssDevice.setVal8(UBLOX_CFG_MSGOUT_NMEA_ID_RMC_UART2, 0), "UART2 RMC off");
  ok &= CheckSetting(gnssDevice.setVal8(UBLOX_CFG_MSGOUT_NMEA_ID_VTG_UART2, 0), "UART2 VTG off");
  // constellations: GPS + GLONASS + Galileo. The MDOT CORS stream carries GPS and
  // GLONASS corrections, so those two give RTK; Galileo adds satellites to the
  // standalone solution. BeiDou is off: nothing sends corrections for it, and three
  // constellations keep the solution rate up. If the measured rate (status line)
  // stays under NAV_RATE_HZ, disable Galileo too.
  ok &= CheckSetting(gnssDevice.enableGNSS(true, SFE_UBLOX_GNSS_ID_GPS), "GPS on");
  ok &= CheckSetting(gnssDevice.enableGNSS(true, SFE_UBLOX_GNSS_ID_GLONASS), "GLONASS on");
  ok &= CheckSetting(gnssDevice.enableGNSS(true, SFE_UBLOX_GNSS_ID_GALILEO), "Galileo on");
  ok &= CheckSetting(gnssDevice.enableGNSS(false, SFE_UBLOX_GNSS_ID_BEIDOU), "BeiDou off");
  ok &= CheckSetting(gnssDevice.enableGNSS(false, SFE_UBLOX_GNSS_ID_SBAS), "SBAS off");
  ok &= CheckSetting(gnssDevice.enableGNSS(false, SFE_UBLOX_GNSS_ID_QZSS), "QZSS off");
  delay(2000); // a constellation change restarts the GNSS - give it time
  ok &= CheckSetting(gnssDevice.setDynamicModel(DYN_MODEL_AUTOMOTIVE), "dynamic model");
  ok &= CheckSetting(gnssDevice.setNavigationFrequency(NAV_RATE_HZ), "navigation rate");
  ok &= CheckSetting(gnssDevice.setAutoPVT(true), "auto NAV-PVT");
  // NAV-SAT / NAV-SIG: the F9P only sends them at a 1 Hz solution rate (tested
  // 2026-11-24: nothing at 5 or 10 Hz). The SAT_DIAGNOSTICS build runs at 1 Hz and
  // turns NAV-SAT on; the normal build turns both off, which also clears any rate
  // left in battery-backed RAM by a diagnostics build.
#ifdef SAT_DIAGNOSTICS
  ok &= CheckSetting(gnssDevice.setAutoNAVSATcallbackPtr(&NavSatReceived), "auto NAV-SAT");
  ok &= CheckSetting(gnssDevice.setAutoNAVSIGcallbackPtr(&NavSigReceived), "auto NAV-SIG");
#else
  ok &= CheckSetting(gnssDevice.setVal8(UBLOX_CFG_MSGOUT_UBX_NAV_SAT_I2C, 0), "NAV-SAT off");
  ok &= CheckSetting(gnssDevice.setVal8(UBLOX_CFG_MSGOUT_UBX_NAV_SIG_I2C, 0), "NAV-SIG off");
#endif
  sprintf(buffer512, "ZED-F9P configured%s - %d Hz, UART2 RTCM3 in at %d baud, GGA out 1 Hz",
          ok ? "" : " (some settings failed)",
          gnssDevice.getNavigationFrequency(),
          RTCM_UART2_BAUD);
  Serial.println(buffer512);
}
//
// loop - read fixes, forward any USB corrections, report once a second
//
void loop()
{
  ForwardUsbCorrections();
  if (gnssDevice.getPVT() && (gnssDevice.getInvalidLlh() == false))
  {
    ReadFix();
    fixesThisSecond++;
    SendFix();
    #ifdef DEBUG_VERBOSE
    PrintFix();
    #endif
  }
  ServiceCan();
#ifdef SAT_DIAGNOSTICS
  gnssDevice.checkUblox();       // take in NAV-SAT
  gnssDevice.checkCallbacks();   // runs NavSatReceived when one has arrived
#endif
  UpdateLeds();
  ServiceEspLink();
  if (millis() - lastStatus >= 1000)
  {
    SendStatus();
    PrintStatus();
    lastStatus += 1000;
    fixesThisSecond = 0;
    rtcmBytesThisSecond = 0;
  }
}
//
// copy the latest NAV-PVT solution into the extended GPS record
//
void ReadFix()
{
  GPS_Structure& base = gpsExData.dataStructure.base;
  base.timestamp = millis() + deltaTime;
  base.gpsYear =   gnssDevice.getYear();
  base.gpsMonth =  gnssDevice.getMonth();
  base.gpsDay =    gnssDevice.getDay();
  base.gpsHour =   gnssDevice.getHour();
  base.gpsMinute = gnssDevice.getMinute();
  base.gpsSecond = gnssDevice.getSecond();
  base.latitude =  gnssDevice.getLatitude();
  base.longitude = gnssDevice.getLongitude();
  base.course =    gnssDevice.getHeading();
  base.speed =     gnssDevice.getGroundSpeed();
  base.SIV =       gnssDevice.getSIV();
  gpsExData.dataStructure.iTOW =     gnssDevice.getTimeOfWeek();
  gpsExData.dataStructure.hAcc =     gnssDevice.getHorizontalAccEst();
  gpsExData.dataStructure.fixType =  gnssDevice.getFixType();
  gpsExData.dataStructure.carrSoln = gnssDevice.getCarrierSolutionType();
  // the same NAV-PVT: how old the F9P's latest correction is, as it sees it
  f9pCorrectionAge = gnssDevice.packetUBXNAVPVT->data.flags3.bits.lastCorrectionAge;
}
//
// bytes arriving on USB serial are RTCM3 corrections - push them to the F9P over I2C
//
void ForwardUsbCorrections()
{
  int available = Serial.available();
  if (available <= 0)
  {
    return;
  }
  size_t count = Serial.readBytes((char*)rtcmBuffer, min((size_t)available, sizeof(rtcmBuffer)));
  if (count > 0)
  {
    gnssDevice.pushRawData(rtcmBuffer, count);
    rtcmBytesThisSecond += count;
  }
}
//
// GPS_AQ_LED: on with a 3D fix. STATUS_LED: off no RTK, 2 Hz blink RTK float, on RTK fixed
//
void UpdateLeds()
{
  uint8_t fixType = gpsExData.dataStructure.fixType;
  uint8_t carrSoln = gpsExData.dataStructure.carrSoln;
  digitalWrite(GPS_AQ_LED, (fixType == 3 || fixType == 4) ? HIGH : LOW);
  if (carrSoln == 2)
  {
    digitalWrite(STATUS_LED, HIGH);
  }
  else if (carrSoln == 1)
  {
    digitalWrite(STATUS_LED, (millis() / 250) % 2 ? HIGH : LOW);
  }
  else
  {
    digitalWrite(STATUS_LED, LOW);
  }
}
//
// one line per fix, in the format YamuraNode_Analyze prints an extended GPS message
// (id 0x50, 38 bytes), except that FIX and RTK are words, not numbers:
// millis  id  GPS  DD/MM/YYYY hh:mm:ss  LAT n  LONG n  COURSE n  SPEED n  SIV n  TOW n  HACC n  FIX 3D  RTK Float
// FIX: None, DR, 2D, 3D, GNSS+DR, Time. RTK: None, Float, Fixed. GPS_Reader reads either form.
//
void PrintFix()
{
  const GPS_Structure& base = gpsExData.dataStructure.base;
  sprintf(buffer512, "%08lu\t0x%02X\tGPS\t%02d/%02d/%04d %02d:%02d:%02d\tLAT\t%ld\tLONG\t%ld\tCOURSE\t%ld\tSPEED\t%ld\tSIV\t%d"
                     "\tTOW\t%lu\tHACC\t%lu\tFIX\t%s\tRTK\t%s",
          (unsigned long)base.timestamp,
          CANID,
          base.gpsDay,
          base.gpsMonth,
          base.gpsYear,
          base.gpsHour,
          base.gpsMinute,
          base.gpsSecond,
          (long)base.latitude,
          (long)base.longitude,
          (long)base.course,
          (long)base.speed,   // mm/s
          base.SIV,
          (unsigned long)gpsExData.dataStructure.iTOW,
          (unsigned long)gpsExData.dataStructure.hAcc,
          FixTypeName(gpsExData.dataStructure.fixType),
          RtkName(gpsExData.dataStructure.carrSoln));
  Serial.println(buffer512);
}
//
// once a second: measured solution rate, fix quality, corrections forwarded from USB
//
void PrintStatus()
{
  sprintf(buffer512, "Status\trate\t%u Hz\tfix\t%d\tRTK\t%s\tSIV\t%d\thAcc\t%lu mm\tF9P corr age\t%s\tUSB RTCM\t%lu B/s",
          fixesThisSecond,
          gpsExData.dataStructure.fixType,
          CarrSolnText(gpsExData.dataStructure.carrSoln),
          gpsExData.dataStructure.base.SIV,
          (unsigned long)gpsExData.dataStructure.hAcc,
          F9pCorrectionAgeText(f9pCorrectionAge),
          (unsigned long)rtcmBytesThisSecond);
#ifdef SAT_DIAGNOSTICS
  // more name/value pairs: readers that look fields up by name (GPS_Reader) ignore them
  sprintf(buffer512 + strlen(buffer512), "\tGPS\t%u/%u\tGLO\t%u/%u\tGAL\t%u/%u\tBDS\t%u/%u",
          satsUsed[CONST_GPS], satsTracked[CONST_GPS],
          satsUsed[CONST_GLO], satsTracked[CONST_GLO],
          satsUsed[CONST_GAL], satsTracked[CONST_GAL],
          satsUsed[CONST_BDS], satsTracked[CONST_BDS]);
  sprintf(buffer512 + strlen(buffer512), "\tL1\t%u/%u\tL1 C/N0\t%u dBHz\tL2\t%u/%u\tL2 C/N0\t%u dBHz\tCORR\t%u",
          sigUsed[BAND_L1], sigTracked[BAND_L1], sigCn0[BAND_L1],
          sigUsed[BAND_L2], sigTracked[BAND_L2], sigCn0[BAND_L2],
          sigCorrected);
#endif
  // the ESP32 NTRIP bridge, once it has been heard from (nothing added in a radio setup)
  if (espSeen)
  {
    if (millis() - lastEspFrame >= ESP_ALIVE_MS || !espStatusValid)
    {
      strcat(buffer512, "\tNTRIP\tbridge silent");
    }
    else
    {
      char age[16];
      if (espStatus.correctionAgeMs == RTK_AGE_NONE)
      {
        strcpy(age, "-");
      }
      else
      {
        sprintf(age, "%.1f s", espStatus.correctionAgeMs / 1000.0);
      }
      char wifi[16];
      if (espStatus.wifiState == RTK_WIFI_CONNECTED)
      {
        sprintf(wifi, "%d dBm", espStatus.rssi);
      }
      else
      {
        strcpy(wifi, espStatus.wifiState == RTK_WIFI_SEARCHING ? "searching" : "no network");
      }
      const char *gga = espStatus.ggaSource == RTK_GGA_F9P ? "F9P" :
                        espStatus.ggaSource == RTK_GGA_SAVED ? "saved" : "none";
      sprintf(buffer512 + strlen(buffer512), "\tNTRIP\t%s\tcaster\t%u B/s\tcorr age\t%s\tWiFi\t%s\tGGA\t%s\tsettings\t%s",
              RtkNtripStateText(espStatus.ntripState), espStatus.rtcmBytesPerSec, age, wifi, gga,
              espStatus.hubSettings ? "hub" : "secrets.h");
    }
  }
  Serial.println(buffer512);
}
//
// frames from the bridge; a line when it goes silent and when it's back (it restarts itself
// from its own watchdog - the Teensy has no reset line)
//
void ServiceEspLink()
{
  while (ESP_SERIAL.available())
  {
    if (linkParser.Feed((uint8_t)ESP_SERIAL.read()))
    {
      espSeen = true;
      lastEspFrame = millis();
      if (espSilentReported)
      {
        Serial.println("ESP32 NTRIP bridge back");
        espSilentReported = false;
      }
      HandleEspFrame();
    }
  }
  if (espSeen && !espSilentReported && millis() - lastEspFrame > ESP_ALIVE_MS)
  {
    Serial.println("ESP32 NTRIP bridge silent");
    espStatusValid = false;
    espSettingsKnown = false;
    espSilentReported = true;
  }
}

void HandleEspFrame()
{
  uint8_t type = linkParser.type;
  uint8_t len = linkParser.len;
  const uint8_t *payload = linkParser.payload;
  switch (type)
  {
    case RTK_LINK_HELLO:
      if (len >= sizeof(RtkLinkHello))
      {
        RtkLinkHello hello;
        memcpy(&hello, payload, sizeof(hello));
        Serial.printf("ESP32 NTRIP bridge started, firmware %u, %s\n", hello.firmwareVersion,
                      hello.hubSettings ? "settings from the hub" : "secrets.h only");
        EspSettingsReport(hello.hubSettings, hello.settingsCrc);
      }
      else if (len >= sizeof(uint16_t))
      {
        Serial.println("ESP32 NTRIP bridge started - old firmware, can't take settings from the hub: update it");
      }
      break;
    case RTK_LINK_STATUS:
      if (len >= sizeof(RtkLinkStatus))
      {
        memcpy(&espStatus, payload, sizeof(RtkLinkStatus));
        espStatusValid = true;
        EspSettingsReport(espStatus.hubSettings, espStatus.settingsCrc);
      }
      break;
    case RTK_LINK_LOG:
      // connects, refusals, retries - always shown
      Serial.print("ESP32: ");
      Serial.write(payload, len);
      Serial.println();
      break;
    default:
      break;
  }
}
// the settings the ESP32 says it's running - a pending hand-over ends when they match
void EspSettingsReport(uint8_t hubSettings, uint16_t crc)
{
  espSettingsKnown = true;
  espHubSettings = hubSettings;
  espSettingsCrc = crc;
  if (settingsSentMs != 0 && crc == settingsSentCrc)
  {
    settingsSentMs = 0;
    SendHello();   // tell the hub now, rather than at the next 5 s hello
  }
}
//
// CAN FD, as on the other nodes: mailbox 0 the hub's heartbeat, mailbox 1 this node's settings
//
void SetupCan()
{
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
  canFD.setMBFilterRange(MB0, 0x10, 0x10);
  canFD.enhanceFilter(MB0);
  canFD.setMBFilterRange(MB1, NODE_CONFIG_BASE + CANID, NODE_CONFIG_BASE + CANID);
  canFD.enhanceFilter(MB1);
}

void ServiceCan()
{
  canFD.events();
  if (millis() - lastHelloMs >= NODE_HELLO_INTERVAL_MS)
  {
    SendHello();
  }
  // the hub sends a settings text as several frames back to back: take all that are waiting
  CANFD_message_t msg;
  while (canFD.readMB(msg))
  {
    if (msg.id == NODE_CONFIG_BASE + CANID)
    {
      HandleSettingsMessage(msg);
    }
    else if (msg.id == 0x10 && msg.buf[0] == 1)
    {
      // hub heartbeat: its millis(), for the fix timestamps
      uint32_t localTime = millis();
      timeStampData.byteBuffer[0] = msg.buf[1];
      timeStampData.byteBuffer[1] = msg.buf[2];
      timeStampData.byteBuffer[2] = msg.buf[3];
      timeStampData.byteBuffer[3] = msg.buf[4];
      deltaTime = timeStampData.timestamp - localTime;
    }
  }
}

// the extended GPS record (38 bytes) on 0x50 - the hub logs it as record 0x51
void SendFix()
{
  CANFD_message_t msg;
  msg.id = CANID;
  msg.len = GPS_EX_SIZE;
  msg.seq = 1;
  memset(msg.buf, 0, sizeof(msg.buf));
  memcpy(msg.buf, gpsExData.dataBuffer, GPS_EX_SIZE);
  canFD.write(msg);
}

// once a second on 0x51: the NTRIP bridge's state, for the log - zeros when it isn't answering
void SendStatus()
{
  RTK_Status_Structure status = {};
  status.timestamp = millis() + deltaTime;
  status.correctionAgeMs = RTK_STATUS_AGE_NONE;
  if (espStatusValid && millis() - lastEspFrame < ESP_ALIVE_MS)
  {
    status.bridgeAlive = 1;
    status.wifiState = espStatus.wifiState;
    status.rssi = espStatus.rssi;
    status.ntripState = espStatus.ntripState;
    status.ggaSource = espStatus.ggaSource;
    status.framesPerSec = espStatus.framesPerSec;
    status.rtcmBytesPerSec = espStatus.rtcmBytesPerSec;
    status.correctionAgeMs = espStatus.correctionAgeMs;
    status.f9pBytesPerSec = espStatus.f9pBytesPerSec;
    status.badFrames = espStatus.badFrames;
    status.hubSettings = espStatus.hubSettings;
  }
  CANFD_message_t msg;
  msg.id = RTK_STATUS_ID;
  msg.len = RTK_STATUS_SIZE;
  msg.seq = 1;
  memset(msg.buf, 0, sizeof(msg.buf));
  memcpy(msg.buf, &status, sizeof(status));
  canFD.write(msg);
}

// hello: the CRC of the ESP32's hub settings, so the hub sends [gpsrtk] only when it differs
void SendHello()
{
  lastHelloMs = millis();
  if (settingsSentMs != 0 && millis() - settingsSentMs > SETTINGS_PENDING_MS)
  {
    settingsSentMs = 0;        // the ESP32 never showed them: let the hub send them again
  }
  bool alive = espSettingsKnown && millis() - lastEspFrame < ESP_ALIVE_MS;
  Node_Hello_Structure hello = {};
  hello.msgType = NODE_MSG_HELLO;
  hello.firmwareVersion = FIRMWARE_VERSION;
  hello.configCrc = espSettingsCrc;
  if (!alive || settingsSentMs != 0)
  {
    hello.configSource = NODE_CONFIG_NO_BRIDGE;
  }
  else
  {
    hello.configSource = espHubSettings ? NODE_CONFIG_FROM_STORED : NODE_CONFIG_FROM_DEFAULTS;
  }
  CANFD_message_t msg;
  msg.id = NODE_HELLO_BASE + CANID;
  msg.len = NODE_HELLO_SIZE;
  msg.seq = 1;
  memset(msg.buf, 0, sizeof(msg.buf));
  memcpy(msg.buf, &hello, sizeof(hello));
  canFD.write(msg);
}

// settings from the hub: pieces in order from offset 0, then the end frame with length and CRC
void HandleSettingsMessage(const CANFD_message_t &msg)
{
  if (msg.buf[0] == NODE_MSG_CONFIG_PART)
  {
    uint8_t count = msg.buf[1];
    uint16_t offset = (uint16_t)(msg.buf[2] | (msg.buf[3] << 8));
    if (offset == 0)
    {
      hubSettingsLen = 0;      // a new set starts
      hubSettingsBad = false;
    }
    if (count == 0 || count > RTK_CONFIG_PART_DATA || msg.len < RTK_CONFIG_PART_HEADER + count ||
        offset != hubSettingsLen || hubSettingsLen + count > sizeof(hubSettings))
    {
      hubSettingsBad = true;
      return;
    }
    memcpy(hubSettings + hubSettingsLen, msg.buf + RTK_CONFIG_PART_HEADER, count);
    hubSettingsLen += count;
    return;
  }
  if (msg.buf[0] != NODE_MSG_CONFIG_END || msg.len < 6)
  {
    return;
  }
  uint16_t length = (uint16_t)(msg.buf[2] | (msg.buf[3] << 8));
  uint16_t crc = (uint16_t)(msg.buf[4] | (msg.buf[5] << 8));
  bool good = !hubSettingsBad && length == hubSettingsLen &&
              NodeConfigCrc((const uint8_t *)hubSettings, length) == crc;
  hubSettingsLen = 0;
  hubSettingsBad = false;
  if (!good)
  {
    Serial.println("Settings from the hub: pieces missing or CRC failed - ignored, the hub sends them again");
    return;
  }
  if (millis() - lastEspFrame >= ESP_ALIVE_MS || !espSeen)
  {
    Serial.println("Settings from the hub, but no ESP32 NTRIP bridge answering - dropped");
    return;
  }
  PassSettingsToEsp(length, crc);
}

// to the ESP32 in link-sized pieces; it checks the CRC, saves them and restarts
void PassSettingsToEsp(uint16_t length, uint16_t crc)
{
  uint8_t part[2 + RTK_LINK_SETTINGS_DATA];
  uint16_t offset = 0;
  do
  {
    uint16_t count = min((uint16_t)(length - offset), (uint16_t)RTK_LINK_SETTINGS_DATA);
    part[0] = (uint8_t)(offset & 0xFF);
    part[1] = (uint8_t)(offset >> 8);
    memcpy(part + 2, hubSettings + offset, count);
    RtkLinkSend(ESP_SERIAL, RTK_LINK_SETTINGS_PART, part, (uint8_t)(2 + count));
    offset += count;
  } while (offset < length);
  RtkLinkSettingsEnd end = { length, crc };
  RtkLinkSend(ESP_SERIAL, RTK_LINK_SETTINGS_END, &end, sizeof(end));
  settingsSentMs = millis();
  settingsSentCrc = crc;
  Serial.printf("Settings from the hub (%u bytes, CRC %04X) passed to the ESP32\n", length, crc);
}
#ifdef SAT_DIAGNOSTICS
//
// NAV-SAT: count satellites per constellation, used in the solution and tracked.
// gnssId: 0 GPS, 1 SBAS, 2 Galileo, 3 BeiDou, 5 QZSS, 6 GLONASS
//
void NavSatReceived(UBX_NAV_SAT_data_t *navSat)
{
  uint8_t used[CONST_COUNT] = {0};
  uint8_t tracked[CONST_COUNT] = {0};
  for (uint16_t i = 0; i < navSat->header.numSvs && i < UBX_NAV_SAT_MAX_BLOCKS; i++)
  {
    int c;
    switch (navSat->blocks[i].gnssId)
    {
      case 0:  c = CONST_GPS; break;
      case 6:  c = CONST_GLO; break;
      case 2:  c = CONST_GAL; break;
      case 3:  c = CONST_BDS; break;
      default: continue;
    }
    if (navSat->blocks[i].cno > 0)
    {
      tracked[c]++;
    }
    if (navSat->blocks[i].flags.bits.svUsed)
    {
      used[c]++;
    }
  }
  memcpy(satsUsed, used, sizeof(used));
  memcpy(satsTracked, tracked, sizeof(tracked));
}
//
// NAV-SIG: signals per band. L2 here means the second frequency: GPS L2C (sigId 3, 4),
// GLONASS L2OF (2), Galileo E5b (5, 6), BeiDou B2I (2, 3); everything else is L1/E1/B1.
// sigFlags bits (u-blox interface description): 0-1 health, 2 prSmoothed, 3 prUsed,
// 4 crUsed, 5 doUsed, 6 prCorrUsed, 7 crCorrUsed. Read from the raw word, because the
// library's bitfield gives health only one bit.
//
void NavSigReceived(UBX_NAV_SIG_data_t *navSig)
{
  uint8_t used[BAND_COUNT] = {0};
  uint8_t tracked[BAND_COUNT] = {0};
  uint16_t cn0Sum[BAND_COUNT] = {0};
  uint8_t corrected = 0;
  for (uint16_t i = 0; i < navSig->header.numSigs && i < UBX_NAV_SIG_MAX_BLOCKS; i++)
  {
    const UBX_NAV_SIG_block_t &s = navSig->blocks[i];
    bool second;
    switch (s.gnssId)
    {
      case 0:  second = (s.sigId == 3 || s.sigId == 4); break;   // GPS
      case 6:  second = (s.sigId == 2); break;                    // GLONASS
      case 2:  second = (s.sigId == 5 || s.sigId == 6); break;   // Galileo
      case 3:  second = (s.sigId == 2 || s.sigId == 3); break;   // BeiDou
      default: continue;
    }
    int b = second ? BAND_L2 : BAND_L1;
    uint16_t flags = s.sigFlags.all;
    if (s.qualityInd >= 4)
    {
      tracked[b]++;
      cn0Sum[b] += s.cno;
    }
    if (flags & (1 << 3))
    {
      used[b]++;
    }
    if (flags & ((1 << 6) | (1 << 7)))
    {
      corrected++;
    }
  }
  for (int b = 0; b < BAND_COUNT; b++)
  {
    sigUsed[b] = used[b];
    sigTracked[b] = tracked[b];
    sigCn0[b] = tracked[b] ? (uint8_t)(cn0Sum[b] / tracked[b]) : 0;
  }
  sigCorrected = corrected;
}
#endif

// fix line words (FIX / RTK fields)
const char* FixTypeName(uint8_t fixType)
{
  switch (fixType)
  {
    case 0:  return "None";
    case 1:  return "DR";        // dead reckoning only
    case 2:  return "2D";
    case 3:  return "3D";
    case 4:  return "GNSS+DR";
    case 5:  return "Time";      // time only
    default: return "Unknown";
  }
}

const char* RtkName(uint8_t carrSoln)
{
  switch (carrSoln)
  {
    case 1:  return "Float";
    case 2:  return "Fixed";
    default: return "None";
  }
}

const char* CarrSolnText(uint8_t carrSoln)
{
  switch (carrSoln)
  {
    case 1:  return "float";
    case 2:  return "fixed";
    default: return "none";
  }
}

// NAV-PVT lastCorrectionAge code as text
const char* F9pCorrectionAgeText(uint8_t code)
{
  static const char* const text[] = { "none", "<1 s", "1-2 s", "2-5 s", "5-10 s", "10-15 s",
                                      "15-20 s", "20-30 s", "30-45 s", "45-60 s", "60-90 s",
                                      "90-120 s", ">120 s" };
  return code < sizeof(text) / sizeof(text[0]) ? text[code] : "?";
}
