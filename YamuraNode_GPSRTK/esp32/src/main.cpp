// YamuraLog V6.1 - GPS-RTK node, ESP32 NTRIP bridge
//
// Brian B. Smith
// brianbsmith.com
// December 2026
// Part of the YamuraLog project
//
// The ESP32 joins a phone's hotspot (or any 2.4 GHz WiFi), logs in to an NTRIP caster (MDOT
// CORS by default) and writes the RTCM3 stream to the F9P's UART2 - the job the Pi + LoRa radio
// pair did, without the 455-byte burst limit. The F9P sends its own GGA back on UART2 once a
// second, and the caster gets it every 10 s, so a NEAREST mount point follows the car to
// whichever track it's at.
//
// A two-way link to the Teensy (common/RTK_Link.h): a status frame once a second and the event
// lines (connects, refusals, retries) go to the Teensy; settings from the hub come back.
// The ESP32 looks after itself: a 30 s watchdog restarts it if loop() ever hangs, so the
// Teensy needs no reset line.
//
// Two boards, picked by the PlatformIO environment: an ESP32 DevKit (esp32dev) or the Seeed XIAO
// ESP32-S3 on the GPS-RTK daughter board (xiao_s3). Only the pins, the LED and USB differ.
//
// Wiring, all 3.3 V logic (DevKit pin / XIAO pad):
//   GPIO17 / D3  -> F9P breakout RX2   RTCM3 in (take the LoRa radio's TX off RX2 first)
//   GPIO16 / D4  <- F9P breakout TX2   NMEA GGA out (the Teensy firmware turns it on)
//   GPIO26 / D5  -> 1k -> Teensy 7     link to the Teensy (1k at the Teensy end)
//   GPIO25 / D10 <- 1k <- Teensy 8     link from the Teensy (1k at this end)
//   GND          -- GND (breakout and Teensy)
//
// Settings come from two places only - nothing is set on the ESP32 itself:
//   include/secrets.h (git-ignored; copy secrets.example.h) - built in
//   [gpsrtk] in the hub's config.ini - sent over CAN to the Teensy, passed on over the link,
//     kept in the ESP32's NVS. Its networks are added to secrets.h's; its caster, mount, login
//     and position each replace secrets.h's. The ESP32 restarts to use new settings.
// Passwords are never printed. The USB serial port only prints (status and events).
//
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiMulti.h>
#include <Preferences.h>
#include <base64.h>
#include <stdarg.h>
#include <esp_task_wdt.h>
#include "RTK_Link.h"
#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "include/secrets.h not found - copy include/secrets.example.h to include/secrets.h and fill it in"
#include "secrets.example.h"
#endif

#define FIRMWARE_VERSION   3
#ifdef BOARD_XIAO_S3                 // Seeed XIAO ESP32-S3 on YamuraGPSRTKDaughter_T41
#define BOARD_NAME         "XIAO ESP32-S3"
#define F9P_RX_PIN         5         // D4:  ESP32 RX  <- F9P TX2 (GGA)
#define F9P_TX_PIN         4         // D3:  ESP32 TX  -> F9P RX2 (RTCM3)
#define TEENSY_RX_PIN      9         // D10: ESP32 RX  <- Teensy 8 (TX2)
#define TEENSY_TX_PIN      6         // D5:  ESP32 TX  -> Teensy 7 (RX2)
#define LED_PIN            21        // the XIAO's user LED, lit when low
#define LED_ON             LOW
#else                                // ESP32 DevKit
#define BOARD_NAME         "ESP32"
#define F9P_RX_PIN         16        // ESP32 RX  <- F9P TX2 (GGA)
#define F9P_TX_PIN         17        // ESP32 TX  -> F9P RX2 (RTCM3)
#define TEENSY_RX_PIN      25        // ESP32 RX  <- Teensy 8 (TX2)
#define TEENSY_TX_PIN      26        // ESP32 TX  -> Teensy 7 (RX2)
#define LED_PIN            2         // blue LED
#define LED_ON             HIGH
#endif
// LED: on streaming, slow blink WiFi up, fast blink no WiFi
#define F9P_BAUD           57600     // the F9P's UART2 baud (RTCM_UART2_BAUD in the Teensy firmware)
#define TEENSY_SERIAL      Serial1
#define WATCHDOG_S         30        // loop() silent this long: restart. Its longest blocking
                                     // calls (WiFi scan + connect, caster connect) stay well
                                     // under this

#define MAX_WIFI           3         // networks from each source (e.g. two phones and the shop)
#define WIFI_RETRY_MS      5000      // between connect attempts while WiFi is down
#define WIFI_RESTART_MS    30000     // WiFi down this long: restart the WiFi stack
#define GGA_INTERVAL_MS    10000     // GGA to the caster
#define GGA_FRESH_MS       30000     // an F9P GGA counts as current this long
#define HEADER_TIMEOUT_MS  10000     // caster reply
#define NO_DATA_MS         10000     // streaming but nothing for this long: reconnect
#define REFUSED_RETRY_MS   60000     // caster said no (bad login, unknown mount): wait longer
#define CONNECT_TIMEOUT_MS 5000
#define USER_AGENT         "NTRIP YamuraGPSRTK/1.0"

// the correction service: secrets.h, kept with its login so each service's address and account
// sit together (MDOT today; other states' DOT networks for races elsewhere). A secrets.h from
// before these were added still builds, with MDOT.
#ifndef SECRET_NTRIP_NAME
#define SECRET_NTRIP_NAME  "MDOT CORS"
#endif
#ifndef SECRET_NTRIP_HOST
#define SECRET_NTRIP_HOST  "148.149.0.87"       // MDOT CORS (MSRN)
#endif
#ifndef SECRET_NTRIP_PORT
#define SECRET_NTRIP_PORT  10001                // RTCM 3.1 GPS + GLONASS, single station
#endif
#ifndef SECRET_NTRIP_MOUNT
#define SECRET_NTRIP_MOUNT "NEAREST_RTCM3-GG"   // the station nearest the GGA position
#endif

//
// settings from the hub: the text as it arrived ("key=value" lines), kept in NVS namespace
// "hub", and what was read from it. "" / 0 = not set: secrets.h's is used.
//
struct HubSettings
{
  String ssid[MAX_WIFI];
  String pass[MAX_WIFI];
  String casterName;
  String host;
  uint16_t port = 0;
  String mount;
  String user;
  String password;
  bool hasPosition = false;
  double lat = 0;
  double lon = 0;
  float height = 0;
};
HubSettings hub;
String hubText;                  // "" = none
uint16_t hubCrc = 0xFFFF;        // RtkSettingsCrc(hubText) - reported to the Teensy, and by it to the hub
Preferences prefs;

void LoadSettings();
bool ParseSettings(const char *text, size_t length, HubSettings &out, String &error);

// networks and login built in from secrets.h ("" = not set)
const char *const secretSsid[MAX_WIFI] = { SECRET_WIFI_SSID_1, SECRET_WIFI_SSID_2, SECRET_WIFI_SSID_3 };
const char *const secretPass[MAX_WIFI] = { SECRET_WIFI_PASSWORD_1, SECRET_WIFI_PASSWORD_2, SECRET_WIFI_PASSWORD_3 };

// the login in use: the hub's if it sent one, else secrets.h's
String LoginUser()
{
  return hub.user.length() ? hub.user : String(SECRET_NTRIP_USER);
}
String LoginPassword()
{
  return hub.user.length() ? hub.password : String(SECRET_NTRIP_PASSWORD);
}
// the caster in use, the same way
String CasterName()
{
  return hub.host.length() ? (hub.casterName.length() ? hub.casterName : hub.host) : String(SECRET_NTRIP_NAME);
}
String CasterHost()
{
  return hub.host.length() ? hub.host : String(SECRET_NTRIP_HOST);
}
uint16_t CasterPort()
{
  return hub.host.length() && hub.port ? hub.port : (uint16_t)SECRET_NTRIP_PORT;
}
String CasterMount()
{
  return hub.mount.length() ? hub.mount : String(SECRET_NTRIP_MOUNT);
}
// fallback position for GGA while the F9P has no fix: the hub's, else secrets.h's, else none
bool FallbackPosition(double &lat, double &lon, float &height)
{
  if (hub.hasPosition)
  {
    lat = hub.lat;
    lon = hub.lon;
    height = hub.height;
    return true;
  }
#if defined(SECRET_POSITION_LAT) && defined(SECRET_POSITION_LON)
  lat = SECRET_POSITION_LAT;
  lon = SECRET_POSITION_LON;
#ifdef SECRET_POSITION_HEIGHT
  height = SECRET_POSITION_HEIGHT;
#else
  height = 0;
#endif
  return true;
#else
  return false;
#endif
}
bool HasFallbackPosition()
{
  double lat, lon;
  float height;
  return FallbackPosition(lat, lon, height);
}

//
// state
//
WiFiMulti wifiMulti;
WiFiClient client;
int savedNetworks = 0;           // networks given to wifiMulti at start-up (secrets.h + hub)
bool wifiWasUp = false;
uint32_t wifiDownSince = 0;
uint32_t lastWifiTry = 0;

enum NtripState { NTRIP_NO_WIFI, NTRIP_NO_LOGIN, NTRIP_WAIT_GGA, NTRIP_HEADER, NTRIP_STREAMING, NTRIP_RETRY, NTRIP_REFUSED };
NtripState ntripState = NTRIP_NO_WIFI;
uint32_t retryAt = 0;
uint8_t failures = 0;
uint32_t headerStart = 0;
uint8_t header[1024];
size_t headerLen = 0;
uint32_t lastData = 0;           // last RTCM byte from the caster
uint32_t lastGgaSent = 0;
String lastRefusal;

// GGA from the F9P
char ggaLine[128];
size_t ggaLen = 0;
String latestGga;                // with \r\n, ready to send
uint32_t latestGgaMs = 0;
uint32_t lastAnyGgaMs = 0;       // any valid GGA, fix or not - shows the F9P's TX2 is wired and on
String latestGgaTime = "000000.00";

// once-a-second counters
uint32_t lastStatus = 0;
uint32_t rtcmBytesThisSecond = 0;
uint16_t framesThisSecond = 0;
uint32_t badFrames = 0;
uint32_t totalBytes = 0;
uint32_t f9pBytesThisSecond = 0; // anything from the F9P's TX2: 0 means wiring or no GGA output

// RTCM3 frame scanner - only for the status line (the bytes go to the F9P as they arrive)
uint8_t frame[3 + 1023 + 3];
size_t frameLen = 0;
size_t frameNeed = 0;

// link to the Teensy
RtkLinkParser linkParser;
char settingsRx[RTK_LINK_SETTINGS_MAX];  // hub settings arriving in pieces
size_t settingsRxLen = 0;
bool settingsRxBad = false;      // a piece out of order or too long: wait for the next set

//
// an event line (connects, refusals, retries): printed here and sent to the Teensy, which
// prints it on its USB serial - in the car that's the port that's plugged in
//
void Log(const char *format, ...)
{
  char text[RTK_LINK_MAX_PAYLOAD + 1];
  va_list args;
  va_start(args, format);
  int len = vsnprintf(text, sizeof(text), format, args);
  va_end(args);
  if (len < 0)
  {
    return;
  }
  if (len > RTK_LINK_MAX_PAYLOAD)
  {
    len = RTK_LINK_MAX_PAYLOAD;
  }
  Serial.println(text);
  RtkLinkSend(TEENSY_SERIAL, RTK_LINK_LOG, text, (uint8_t)len);
}
void SendLinkStatus();

void ServiceWifi();
void ServiceNtrip();
void StartConnect();
void ReadHeader();
void StreamRtcm();
void Retry(const char *why, uint32_t delayMs = 0);
void ReadF9P();
String GgaToSend();
void ScanRtcm(const uint8_t *data, size_t len);
void ServiceTeensyLink();
void HandleTeensyFrame();
void PrintSettings();
void PrintStatus();
void UpdateLed();
const char *StateText();

//
//
//
void setup()
{
  pinMode(LED_PIN, OUTPUT);
#ifdef BOARD_XIAO_S3
  // The XIAO's Serial is the chip's own USB. With no PC attached (in the car) nothing empties its
  // buffer, so never wait for room in it: drop the text instead of stalling loop().
  Serial.setTxBufferSize(2048);
  Serial.setTxTimeoutMs(0);
#endif
  Serial.begin(115200);
  delay(500);
  Serial.printf("\nYamuraLog GPS-RTK NTRIP bridge (%s) v%d\n", BOARD_NAME, FIRMWARE_VERSION);

  Serial2.setRxBufferSize(1024);
  Serial2.setTxBufferSize(2048);
  Serial2.begin(F9P_BAUD, SERIAL_8N1, F9P_RX_PIN, F9P_TX_PIN);
  TEENSY_SERIAL.setRxBufferSize(1024);   // a whole settings text arrives in one go
  TEENSY_SERIAL.begin(RTK_LINK_BAUD, SERIAL_8N1, TEENSY_RX_PIN, TEENSY_TX_PIN);
  gpio_pullup_en((gpio_num_t)TEENSY_RX_PIN);   // idle high, not noise, if the wire is off
  LoadSettings();
  RtkLinkHello hello = {};
  hello.firmwareVersion = FIRMWARE_VERSION;
  hello.hubSettings = hubText.length() ? 1 : 0;
  hello.settingsCrc = hubCrc;
  RtkLinkSend(TEENSY_SERIAL, RTK_LINK_HELLO, &hello, sizeof(hello));
  if (esp_reset_reason() == ESP_RST_TASK_WDT || esp_reset_reason() == ESP_RST_INT_WDT)
  {
    Log("ESP32 restarted by its watchdog (loop stalled for %d s)", WATCHDOG_S);
  }
  // watchdog on loop(): re-initialising the task watchdog the core already started just
  // sets the new timeout (and keeps it panicking - i.e. restarting - when it fires)
  esp_task_wdt_init(WATCHDOG_S, true);
  esp_task_wdt_add(NULL);

  WiFi.persistent(false);        // our own NVS keeps the networks, not the WiFi driver's
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("yamura-gpsrtk");
  WiFi.setSleep(false);          // modem sleep adds 100+ ms latency to the stream
  // the hub's networks, then secrets.h's (the hub's entry for the same SSID wins)
  for (int i = 0; i < MAX_WIFI; i++)
  {
    if (hub.ssid[i].length())
    {
      wifiMulti.addAP(hub.ssid[i].c_str(), hub.pass[i].c_str());
      savedNetworks++;
    }
  }
  for (int i = 0; i < MAX_WIFI; i++)
  {
    bool fromHub = false;
    for (int j = 0; j < MAX_WIFI; j++)
    {
      fromHub |= hub.ssid[j] == secretSsid[i];
    }
    if (strlen(secretSsid[i]) && !fromHub)
    {
      wifiMulti.addAP(secretSsid[i], secretPass[i]);
      savedNetworks++;
    }
  }
  PrintSettings();
  if (savedNetworks == 0)
  {
    Log("No WiFi network: set one in secrets.h, or in [gpsrtk] in the hub's config.ini");
  }
  if (LoginUser().length() == 0)
  {
    Log("No caster login: set it in secrets.h, or in [gpsrtk] in the hub's config.ini");
  }
  lastStatus = millis();
}

void loop()
{
  esp_task_wdt_reset();
  ServiceTeensyLink();
  ReadF9P();
  ServiceWifi();
  ServiceNtrip();
  UpdateLed();
  if (millis() - lastStatus >= 1000)
  {
    lastStatus += 1000;
    SendLinkStatus();
    PrintStatus();
    rtcmBytesThisSecond = 0;
    framesThisSecond = 0;
    f9pBytesThisSecond = 0;
  }
}

//
// WiFi: WiFiMulti picks the strongest saved network in range. Its run() blocks while it
// scans and connects, so it's only called every WIFI_RETRY_MS while WiFi is down - and not
// at all with no network saved.
//
void ServiceWifi()
{
  if (savedNetworks == 0)
  {
    return;
  }
  uint32_t now = millis();
  bool up = WiFi.status() == WL_CONNECTED;
  if (up)
  {
    if (!wifiWasUp)
    {
      Log("WiFi connected to \"%s\", %d dBm, %s",
                    WiFi.SSID().c_str(), WiFi.RSSI(), WiFi.localIP().toString().c_str());
      wifiWasUp = true;
    }
    return;
  }
  if (wifiWasUp)
  {
    Log("WiFi lost");
    wifiWasUp = false;
    wifiDownSince = now;
  }
  if (wifiDownSince == 0)
  {
    wifiDownSince = now;
  }
  if (now - wifiDownSince > WIFI_RESTART_MS)
  {
    Log("WiFi down 30 s - restarting WiFi");
    WiFi.scanDelete();
    WiFi.disconnect(false, true);
    WiFi.mode(WIFI_OFF);
    delay(100);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    wifiDownSince = now;
  }
  if (lastWifiTry == 0 || now - lastWifiTry >= WIFI_RETRY_MS)
  {
    lastWifiTry = now;
    wifiMulti.run(CONNECT_TIMEOUT_MS);
  }
}

//
// NTRIP client
//
void ServiceNtrip()
{
  if (WiFi.status() != WL_CONNECTED)
  {
    if (ntripState != NTRIP_NO_WIFI)
    {
      client.stop();
      ntripState = NTRIP_NO_WIFI;
    }
    return;
  }
  if (LoginUser().length() == 0)
  {
    ntripState = NTRIP_NO_LOGIN;
    return;
  }
  switch (ntripState)
  {
    case NTRIP_NO_WIFI:
    case NTRIP_NO_LOGIN:
    case NTRIP_WAIT_GGA:
      StartConnect();
      break;
    case NTRIP_RETRY:
    case NTRIP_REFUSED:
      if ((int32_t)(millis() - retryAt) >= 0)
      {
        StartConnect();
      }
      break;
    case NTRIP_HEADER:
      ReadHeader();
      break;
    case NTRIP_STREAMING:
      StreamRtcm();
      break;
  }
}

// a NEAREST mount needs a position before it can pick a station, so wait for one
void StartConnect()
{
  String gga = GgaToSend();
  if (gga.length() == 0)
  {
    ntripState = NTRIP_WAIT_GGA;
    return;
  }
  client.stop();
  if (!client.connect(CasterHost().c_str(), CasterPort(), CONNECT_TIMEOUT_MS))
  {
    Retry("can't reach the caster");
    return;
  }
  String auth = base64::encode(LoginUser() + ":" + LoginPassword());
  String request = "GET /" + CasterMount() + " HTTP/1.0\r\n"
                   "User-Agent: " USER_AGENT "\r\n"
                   "Accept: */*\r\n"
                   "Authorization: Basic " + auth + "\r\n"
                   "Connection: close\r\n\r\n";
  client.print(request);
  headerLen = 0;
  headerStart = millis();
  ntripState = NTRIP_HEADER;
}

// the reply: "ICY 200 OK" (NTRIP v1) or "HTTP/1.x 200 OK", then a blank line. Anything after
// the header is already RTCM.
void ReadHeader()
{
  while (client.available() && headerLen < sizeof(header))
  {
    header[headerLen++] = client.read();
    // end of the header: a blank line, or the end of an ICY status line
    size_t end = 0;
    if (headerLen >= 4 && memcmp(header + headerLen - 4, "\r\n\r\n", 4) == 0)
    {
      end = headerLen;
    }
    else if (headerLen >= 2 && header[headerLen - 2] == '\r' && header[headerLen - 1] == '\n' &&
             memcmp(header, "ICY 200", 7) == 0)
    {
      end = headerLen;
    }
    if (end == 0)
    {
      continue;
    }
    size_t lineEnd = 0;
    while (lineEnd + 1 < headerLen && !(header[lineEnd] == '\r' && header[lineEnd + 1] == '\n'))
    {
      lineEnd++;
    }
    String status;
    for (size_t i = 0; i < lineEnd; i++)
    {
      status += (char)header[i];
    }
    // "SOURCETABLE 200 OK" is the caster's list of mounts - what it sends for an unknown mount
    if (status.startsWith("ICY 200") || (status.startsWith("HTTP/") && status.indexOf(" 200") >= 0))
    {
      Log("NTRIP connected to %s:%u/%s (%s)",
                    CasterHost().c_str(), CasterPort(), CasterMount().c_str(), status.c_str());
      ntripState = NTRIP_STREAMING;
      lastData = millis();
      lastRefusal = "";
      frameLen = 0;
      lastGgaSent = 0;   // GGA right away
      return;
    }
    lastRefusal = status.startsWith("SOURCETABLE") ? String("unknown mount point (caster sent its source table)") : status;
    Log("NTRIP refused: %s", lastRefusal.c_str());
    client.stop();
    ntripState = NTRIP_REFUSED;
    retryAt = millis() + REFUSED_RETRY_MS;
    return;
  }
  if (headerLen >= sizeof(header))
  {
    Retry("caster reply too long");
  }
  else if (!client.connected() && !client.available())
  {
    Retry("caster closed the connection");
  }
  else if (millis() - headerStart > HEADER_TIMEOUT_MS)
  {
    Retry("no reply from the caster");
  }
}

void StreamRtcm()
{
  uint32_t now = millis();
  if (lastGgaSent == 0 || now - lastGgaSent >= GGA_INTERVAL_MS)
  {
    String gga = GgaToSend();
    if (gga.length())
    {
      client.print(gga);
    }
    lastGgaSent = now;
  }
  uint8_t buffer[512];
  int available = client.available();
  while (available > 0)
  {
    int count = client.read(buffer, min((size_t)available, sizeof(buffer)));
    if (count <= 0)
    {
      break;
    }
    Serial2.write(buffer, count);
    ScanRtcm(buffer, count);
    rtcmBytesThisSecond += count;
    totalBytes += count;
    lastData = millis();
    failures = 0;
    available = client.available();
  }
  if (!client.connected() && !client.available())
  {
    Retry("caster closed the connection");
  }
  else if (millis() - lastData > NO_DATA_MS)
  {
    Retry("no corrections for 10 s");
  }
}

// back off 5, 10, 30, 30 ... s after failures in a row
void Retry(const char *why, uint32_t delayMs)
{
  client.stop();
  if (delayMs == 0)
  {
    static const uint32_t steps[] = { 5000, 10000, 30000 };
    delayMs = steps[min((int)failures, 2)];
  }
  if (failures < 255)
  {
    failures++;
  }
  Log("NTRIP: %s - retry in %lu s", why, (unsigned long)(delayMs / 1000));
  ntripState = NTRIP_RETRY;
  retryAt = millis() + delayMs;
}

//
// GGA from the F9P's UART2: keep the latest one with a valid checksum
//
void ReadF9P()
{
  while (Serial2.available())
  {
    char c = Serial2.read();
    f9pBytesThisSecond++;
    if (c == '$')
    {
      ggaLen = 0;
    }
    if (c == '\r' || c == '\n')
    {
      if (ggaLen == 0)
      {
        continue;
      }
      ggaLine[ggaLen] = 0;
      ggaLen = 0;
      // $xxGGA,...*hh
      char *star = strchr(ggaLine, '*');
      if (ggaLine[0] != '$' || star == nullptr || strncmp(ggaLine + 3, "GGA,", 4) != 0)
      {
        continue;
      }
      uint8_t sum = 0;
      for (char *p = ggaLine + 1; p < star; p++)
      {
        sum ^= (uint8_t)*p;
      }
      if (strtoul(star + 1, nullptr, 16) != sum)
      {
        continue;
      }
      // fields: 1 time, 2-3 lat, 4-5 lon, 6 fix quality (0 = no fix)
      char quality = '0';
      String time;
      int field = 0;
      for (char *p = ggaLine; p < star; p++)
      {
        if (*p == ',')
        {
          field++;
          if (field == 6)
          {
            quality = (p[1] == ',' || p + 1 >= star) ? '0' : p[1];
          }
          continue;
        }
        if (field == 1)
        {
          time += *p;
        }
      }
      if (time.length())
      {
        latestGgaTime = time;
      }
      lastAnyGgaMs = millis();
      if (quality != '0')
      {
        latestGga = String(ggaLine) + "\r\n";
        latestGgaMs = millis();
      }
      continue;
    }
    if (ggaLen < sizeof(ggaLine) - 1)
    {
      ggaLine[ggaLen++] = c;
    }
  }
}

// the F9P's position if it's current, else the fallback position, else nothing
String GgaToSend()
{
  if (latestGga.length() && millis() - latestGgaMs < GGA_FRESH_MS)
  {
    return latestGga;
  }
  double lat, lon;
  float height;
  if (!FallbackPosition(lat, lon, height))
  {
    return "";
  }
  // casters only use it to pick a station: fix quality 1, 12 satellites, HDOP 1.0, and the
  // ellipsoidal height all in the MSL field with geoid separation 0
  double latA = fabs(lat);
  double lonA = fabs(lon);
  char body[100];
  snprintf(body, sizeof(body), "GPGGA,%s,%02d%08.5f,%c,%03d%08.5f,%c,1,12,1.0,%.1f,M,0.0,M,,",
           latestGgaTime.c_str(),
           (int)latA, (latA - (int)latA) * 60.0, lat >= 0 ? 'N' : 'S',
           (int)lonA, (lonA - (int)lonA) * 60.0, lon >= 0 ? 'E' : 'W',
           height);
  uint8_t sum = 0;
  for (char *p = body; *p; p++)
  {
    sum ^= (uint8_t)*p;
  }
  char line[120];
  snprintf(line, sizeof(line), "$%s*%02X\r\n", body, sum);
  return String(line);
}

//
// RTCM3 frames: preamble 0xD3, 6 reserved bits + 10-bit length, payload, CRC-24Q
//
static uint32_t Crc24q(const uint8_t *data, size_t len)
{
  uint32_t crc = 0;
  for (size_t i = 0; i < len; i++)
  {
    crc ^= (uint32_t)data[i] << 16;
    for (int bit = 0; bit < 8; bit++)
    {
      crc <<= 1;
      if (crc & 0x1000000)
      {
        crc ^= 0x1864CFB;
      }
    }
  }
  return crc & 0xFFFFFF;
}

void ScanRtcm(const uint8_t *data, size_t len)
{
  for (size_t i = 0; i < len; i++)
  {
    uint8_t b = data[i];
    if (frameLen == 0 && b != 0xD3)
    {
      continue;
    }
    frame[frameLen++] = b;
    if (frameLen == 2 && (b & 0xFC) != 0)
    {
      frameLen = 0;              // reserved bits set: not a frame start
      continue;
    }
    if (frameLen == 3)
    {
      frameNeed = 3 + (((frame[1] & 0x03) << 8) | frame[2]) + 3;
    }
    if (frameLen >= 3 && frameLen == frameNeed)
    {
      uint32_t crc = ((uint32_t)frame[frameLen - 3] << 16) | ((uint32_t)frame[frameLen - 2] << 8) | frame[frameLen - 1];
      if (Crc24q(frame, frameLen - 3) == crc)
      {
        framesThisSecond++;
      }
      else
      {
        badFrames++;
      }
      frameLen = 0;
    }
  }
}

//
// frames from the Teensy: settings from the hub, in pieces, then an end frame with the CRC
//
void ServiceTeensyLink()
{
  while (TEENSY_SERIAL.available())
  {
    if (linkParser.Feed((uint8_t)TEENSY_SERIAL.read()))
    {
      HandleTeensyFrame();
    }
  }
}

void HandleTeensyFrame()
{
  const uint8_t *payload = linkParser.payload;
  uint8_t len = linkParser.len;
  if (linkParser.type == RTK_LINK_SETTINGS_PART)
  {
    if (len < 2)
    {
      return;
    }
    uint16_t offset = (uint16_t)(payload[0] | (payload[1] << 8));
    size_t count = len - 2;
    if (offset == 0)
    {
      settingsRxLen = 0;         // a new set starts
      settingsRxBad = false;
    }
    if (offset != settingsRxLen || settingsRxLen + count > sizeof(settingsRx))
    {
      settingsRxBad = true;
      return;
    }
    memcpy(settingsRx + settingsRxLen, payload + 2, count);
    settingsRxLen += count;
    return;
  }
  if (linkParser.type != RTK_LINK_SETTINGS_END || len < sizeof(RtkLinkSettingsEnd))
  {
    return;
  }
  RtkLinkSettingsEnd end;
  memcpy(&end, payload, sizeof(end));
  if (settingsRxBad || end.length != settingsRxLen)
  {
    Log("Settings from the hub: pieces missing (%u of %u bytes) - ignored, the hub sends them again",
        (unsigned)settingsRxLen, end.length);
    settingsRxLen = 0;
    return;
  }
  settingsRxLen = 0;
  if (RtkSettingsCrc(settingsRx, end.length) != end.crc)
  {
    Log("Settings from the hub: CRC check failed - ignored, the hub sends them again");
    return;
  }
  if (end.crc == hubCrc)
  {
    Log("Settings from the hub: already in use");
    return;
  }
  HubSettings check;
  String error;
  if (!ParseSettings(settingsRx, end.length, check, error))
  {
    Log("Settings from the hub refused: %s - fix [gpsrtk] in config.ini", error.c_str());
    return;
  }
  String text;
  text.reserve(end.length);
  for (size_t i = 0; i < end.length; i++)
  {
    text += settingsRx[i];
  }
  prefs.begin("hub", false);
  prefs.putString("text", text);
  prefs.end();
  Log("Settings from the hub saved (%u bytes, CRC %04X) - restarting to use them", end.length, end.crc);
#ifndef BOARD_XIAO_S3
  Serial.flush();                // on the XIAO this never returns with no PC on its USB
#endif
  TEENSY_SERIAL.flush();
  delay(100);
  ESP.restart();
}

//
// status frame to the Teensy, once a second
//
void SendLinkStatus()
{
  RtkLinkStatus s = {};
  bool up = WiFi.status() == WL_CONNECTED;
  s.wifiState = up ? RTK_WIFI_CONNECTED : (savedNetworks ? RTK_WIFI_SEARCHING : RTK_WIFI_NO_NETWORK);
  s.rssi = up ? (int8_t)WiFi.RSSI() : 0;
  switch (ntripState)
  {
    case NTRIP_NO_WIFI:   s.ntripState = RTK_NTRIP_NO_WIFI; break;
    case NTRIP_NO_LOGIN:  s.ntripState = RTK_NTRIP_NO_LOGIN; break;
    case NTRIP_WAIT_GGA:  s.ntripState = RTK_NTRIP_WAIT_GGA; break;
    case NTRIP_HEADER:    s.ntripState = RTK_NTRIP_LOGGING_IN; break;
    case NTRIP_STREAMING: s.ntripState = RTK_NTRIP_STREAMING; break;
    case NTRIP_RETRY:     s.ntripState = RTK_NTRIP_RETRYING; break;
    case NTRIP_REFUSED:   s.ntripState = RTK_NTRIP_REFUSED; break;
  }
  if (latestGga.length() && millis() - latestGgaMs < GGA_FRESH_MS)
  {
    s.ggaSource = RTK_GGA_F9P;
  }
  else
  {
    s.ggaSource = HasFallbackPosition() ? RTK_GGA_SAVED : RTK_GGA_NONE;
  }
  s.rtcmBytesPerSec = (uint16_t)min(rtcmBytesThisSecond, (uint32_t)0xFFFF);
  uint32_t age = millis() - lastData;
  s.correctionAgeMs = (ntripState == NTRIP_STREAMING && age < RTK_AGE_NONE) ? (uint16_t)age : RTK_AGE_NONE;
  s.framesPerSec = (uint8_t)min(framesThisSecond, (uint16_t)255);
  s.hubSettings = hubText.length() ? 1 : 0;
  s.f9pBytesPerSec = (uint16_t)min(f9pBytesThisSecond, (uint32_t)0xFFFF);
  s.badFrames = (uint16_t)min(badFrames, (uint32_t)0xFFFF);
  s.settingsCrc = hubCrc;
  RtkLinkSend(TEENSY_SERIAL, RTK_LINK_STATUS, &s, sizeof(s));
}

//
// status: one line a second, tab separated name/value pairs like the Teensy's
//
void PrintStatus()
{
  char wifi[64];
  if (WiFi.status() == WL_CONNECTED)
  {
    snprintf(wifi, sizeof(wifi), "%s %d dBm", WiFi.SSID().c_str(), WiFi.RSSI());
  }
  else
  {
    snprintf(wifi, sizeof(wifi), savedNetworks ? "searching" : "no network saved");
  }
  char age[16];
  if (ntripState == NTRIP_STREAMING)
  {
    snprintf(age, sizeof(age), "%.1f s", (millis() - lastData) / 1000.0);
  }
  else
  {
    snprintf(age, sizeof(age), "-");
  }
  bool fallback = HasFallbackPosition();
  const char *gga;
  if (latestGga.length() && millis() - latestGgaMs < GGA_FRESH_MS)
  {
    gga = "F9P";
  }
  else if (lastAnyGgaMs != 0 && millis() - lastAnyGgaMs < GGA_FRESH_MS)
  {
    gga = fallback ? "saved position (F9P no fix)" : "F9P no fix";
  }
  else
  {
    gga = fallback ? "saved position (nothing from F9P)" : "nothing from F9P";
  }
  Serial.printf("Status\twifi\t%s\tntrip\t%s\tRTCM\t%lu B/s\tframes\t%u\tage\t%s\tGGA\t%s\tF9P in\t%lu B/s\tbad frames\t%lu\n",
                wifi, StateText(), (unsigned long)rtcmBytesThisSecond, framesThisSecond, age, gga,
                (unsigned long)f9pBytesThisSecond, (unsigned long)badFrames);
}

const char *StateText()
{
  switch (ntripState)
  {
    case NTRIP_NO_WIFI:   return "no wifi";
    case NTRIP_NO_LOGIN:  return "no login";
    case NTRIP_WAIT_GGA:  return "waiting for position";
    case NTRIP_HEADER:    return "logging in";
    case NTRIP_STREAMING: return "streaming";
    case NTRIP_RETRY:     return "retrying";
    case NTRIP_REFUSED:   return "refused";
  }
  return "?";
}

void UpdateLed()
{
  bool on;
  if (ntripState == NTRIP_STREAMING)
  {
    on = true;
  }
  else if (WiFi.status() == WL_CONNECTED)
  {
    on = (millis() / 500) % 2;
  }
  else
  {
    on = (millis() / 125) % 2;
  }
  digitalWrite(LED_PIN, on ? LED_ON : !LED_ON);
}

//
// settings
//
void LoadSettings()
{
  // builds before v3 kept USB console settings in namespace "ntrip": there is no console now,
  // so they must not linger unseen
  prefs.begin("ntrip", false);
  prefs.clear();
  prefs.end();

  prefs.begin("hub", true);
  hubText = prefs.getString("text", "");
  prefs.end();
  hubCrc = RtkSettingsCrc(hubText.c_str(), hubText.length());
  String error;
  if (hubText.length() && !ParseSettings(hubText.c_str(), hubText.length(), hub, error))
  {
    // only saved after a good parse, so this is a damaged NVS: run on secrets.h and report no
    // hub settings, so the hub sends them again
    Log("Saved hub settings unreadable (%s) - using secrets.h only", error.c_str());
    hub = HubSettings();
    hubText = "";
    hubCrc = RtkSettingsCrc("", 0);
  }
}

// "key=value" lines. Keys:
//   wifi1_ssid, wifi1_password ... wifi3_ssid, wifi3_password
//   caster_name, caster_host, caster_port, caster_mount, ntrip_user, ntrip_password
//   position = lat, lon[, height]    (decimal degrees, m)
// The value is everything after the first '=' (the hub has already trimmed it).
bool ParseSettings(const char *text, size_t length, HubSettings &out, String &error)
{
  out = HubSettings();
  size_t start = 0;
  while (start < length)
  {
    size_t end = start;
    while (end < length && text[end] != '\n')
    {
      end++;
    }
    String line;
    for (size_t i = start; i < end; i++)
    {
      line += text[i];
    }
    start = end + 1;
    if (line.length() == 0)
    {
      continue;
    }
    int eq = line.indexOf('=');
    if (eq <= 0)
    {
      error = "a line without key=value";
      return false;
    }
    String key = line.substring(0, eq);
    String val = line.substring(eq + 1);
    if (key.length() == 11 && key.startsWith("wifi") && key.endsWith("_ssid") &&
        key[4] >= '1' && key[4] < '1' + MAX_WIFI)
    {
      out.ssid[key[4] - '1'] = val;
    }
    else if (key.length() == 15 && key.startsWith("wifi") && key.endsWith("_password") &&
             key[4] >= '1' && key[4] < '1' + MAX_WIFI)
    {
      out.pass[key[4] - '1'] = val;
    }
    else if (key == "caster_name")    out.casterName = val;
    else if (key == "caster_host")    out.host = val;
    else if (key == "caster_mount")   out.mount = val;
    else if (key == "ntrip_user")     out.user = val;
    else if (key == "ntrip_password") out.password = val;
    else if (key == "caster_port")
    {
      long port = val.toInt();
      if (port < 1 || port > 65535)
      {
        error = "caster_port not 1-65535";
        return false;
      }
      out.port = (uint16_t)port;
    }
    else if (key == "position")
    {
      double lat = 0, lon = 0;
      float height = 0;
      int fields = sscanf(val.c_str(), "%lf , %lf , %f", &lat, &lon, &height);
      if (fields < 2 || lat < -90 || lat > 90 || lon < -180 || lon > 180)
      {
        error = "position is not lat, lon[, height] in decimal degrees";
        return false;
      }
      out.hasPosition = true;
      out.lat = lat;
      out.lon = lon;
      out.height = fields >= 3 ? height : 0;
    }
    else
    {
      error = "unknown key " + key;
      return false;
    }
  }
  for (int i = 0; i < MAX_WIFI; i++)
  {
    if (out.ssid[i].length() == 0 && out.pass[i].length())
    {
      error = "wifi" + String(i + 1) + "_password without wifi" + String(i + 1) + "_ssid";
      return false;
    }
  }
  if ((out.port || out.mount.length()) && out.host.length() == 0)
  {
    error = "caster_port / caster_mount without caster_host";
    return false;
  }
  if (out.password.length() && out.user.length() == 0)
  {
    error = "ntrip_password without ntrip_user";
    return false;
  }
  return true;
}

// at start-up: where each setting comes from - never the passwords
void PrintSettings()
{
  Serial.println("WiFi networks:");
  int networks = 0;
  for (int i = 0; i < MAX_WIFI; i++)
  {
    if (hub.ssid[i].length())
    {
      Serial.printf("  \"%s\" (%s, hub)\n", hub.ssid[i].c_str(), hub.pass[i].length() ? "password set" : "open");
      networks++;
    }
  }
  for (int i = 0; i < MAX_WIFI; i++)
  {
    if (strlen(secretSsid[i]))
    {
      Serial.printf("  \"%s\" (%s, secrets.h)\n", secretSsid[i], strlen(secretPass[i]) ? "password set" : "open");
      networks++;
    }
  }
  if (networks == 0)
  {
    Serial.println("  none");
  }
  Serial.printf("Caster: %s, %s:%u  mount %s  (%s)\n", CasterName().c_str(), CasterHost().c_str(), CasterPort(),
                CasterMount().c_str(), hub.host.length() || hub.mount.length() ? "hub" : "secrets.h");
  if (LoginUser().length())
  {
    Serial.printf("Login: %s (password set, %s)\n", LoginUser().c_str(), hub.user.length() ? "hub" : "secrets.h");
  }
  else
  {
    Serial.println("Login: not set");
  }
  double lat, lon;
  float height;
  if (FallbackPosition(lat, lon, height))
  {
    Serial.printf("Fallback position: %.6f, %.6f, %.1f m (%s)\n", lat, lon, height, hub.hasPosition ? "hub" : "secrets.h");
  }
  else
  {
    Serial.println("Fallback position: none (waits for an F9P fix)");
  }
  if (hubText.length())
  {
    Serial.printf("Hub settings: %u bytes, CRC %04X\n", (unsigned)hubText.length(), hubCrc);
  }
  else
  {
    Serial.println("Hub settings: none (secrets.h only)");
  }
}
