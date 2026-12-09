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
// Phase 2: a link to the Teensy (common/RTK_Link.h) - a status frame once a second and the
// event lines (connects, refusals, retries) for the Teensy's USB serial and status line.
// The ESP32 looks after itself: a 30 s watchdog restarts it if loop() ever hangs, so the
// Teensy needs no reset line - and no wire from the ESP32's 3.3 V side can drive a Teensy
// that's still unpowered.
//
// Wiring, all 3.3 V logic:
//   GPIO17 (TX2) -> F9P breakout RX2   RTCM3 in (take the LoRa radio's TX off RX2 first)
//   GPIO16 (RX2) <- F9P breakout TX2   NMEA GGA out (the Teensy firmware turns it on)
//   GPIO26 (TX1) -> 1k -> Teensy 7     link to the Teensy; the series 1k (at the Teensy end)
//                                      keeps an unpowered Teensy's pin under ~1 mA
//   GPIO25 (RX1)                       unwired - nothing comes from the Teensy yet
//   GND          -- GND (breakout and Teensy)
//
// WiFi networks and the caster login: include/secrets.h (git-ignored; copy secrets.example.h),
// plus anything saved with the USB console (115200, type "help"), kept in the ESP32's NVS.
// Passwords are never printed back, and never go in the hub's config.ini: its lines are copied
// into every log file.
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

#define FIRMWARE_VERSION   2
#define F9P_RX_PIN         16        // ESP32 RX  <- F9P TX2 (GGA)
#define F9P_TX_PIN         17        // ESP32 TX  -> F9P RX2 (RTCM3)
#define F9P_BAUD           57600     // the F9P's UART2 baud (RTCM_UART2_BAUD in the Teensy firmware)
#define TEENSY_SERIAL      Serial1
#define TEENSY_RX_PIN      25        // ESP32 RX  <- Teensy 8 (TX2) - unwired for now
#define WATCHDOG_S         30        // loop() silent this long: restart. Its longest blocking
                                     // calls (WiFi scan + connect, caster connect, "wifi scan"
                                     // waiting on a scan) stay well under this
#define TEENSY_TX_PIN      26        // ESP32 TX  -> Teensy 7 (RX2)
#define LED_PIN            2         // DevKit blue LED: on streaming, slow blink WiFi up, fast blink no WiFi

#define MAX_WIFI           3         // saved networks (e.g. two phones and the shop)
#define MAX_SCAN           20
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
// settings (NVS namespace "ntrip")
//
struct Settings
{
  String ssid[MAX_WIFI];
  String pass[MAX_WIFI];
  String host;           // console caster - replaces the secrets.h one when set ("" / 0 = secrets.h)
  uint16_t port;
  String mount;          // console mount - replaces the secrets.h one when set
  String user;           // console login - replaces the secrets.h one when set
  String password;
  bool hasPosition;     // fallback position for GGA while the F9P has no fix (bench indoors)
  double lat;
  double lon;
  float height;
} settings;
Preferences prefs;

void LoadSettings();
void SaveSettings();

// networks and login built in from secrets.h ("" = not set)
const char *const secretSsid[MAX_WIFI] = { SECRET_WIFI_SSID_1, SECRET_WIFI_SSID_2, SECRET_WIFI_SSID_3 };
const char *const secretPass[MAX_WIFI] = { SECRET_WIFI_PASSWORD_1, SECRET_WIFI_PASSWORD_2, SECRET_WIFI_PASSWORD_3 };

// the login in use: the console's if one was saved, else secrets.h's
String LoginUser()
{
  return settings.user.length() ? settings.user : String(SECRET_NTRIP_USER);
}
String LoginPassword()
{
  return settings.user.length() ? settings.password : String(SECRET_NTRIP_PASSWORD);
}
// the caster in use, the same way: the console's if set, else secrets.h's
String CasterHost()
{
  return settings.host.length() ? settings.host : String(SECRET_NTRIP_HOST);
}
uint16_t CasterPort()
{
  return settings.host.length() ? settings.port : (uint16_t)SECRET_NTRIP_PORT;
}
String CasterMount()
{
  return settings.mount.length() ? settings.mount : String(SECRET_NTRIP_MOUNT);
}

//
// state
//
WiFiMulti wifiMulti;
WiFiClient client;
int savedNetworks = 0;           // networks given to wifiMulti at start-up (secrets.h + console)
bool wifiWasUp = false;
uint32_t wifiDownSince = 0;
uint32_t lastWifiTry = 0;
String scanNames[MAX_SCAN];
int scanCount = 0;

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
bool statusLines = true;

// RTCM3 frame scanner - only for the status line (the bytes go to the F9P as they arrive)
uint8_t frame[3 + 1023 + 3];
size_t frameLen = 0;
size_t frameNeed = 0;

// console
char consoleLine[200];
size_t consoleLen = 0;

// link to the Teensy
RtkLinkParser linkParser;        // nothing comes from the Teensy yet - read and dropped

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
void ReadConsole();
void RunCommand(char *line);
void PrintStatus();
void UpdateLed();
const char *StateText();

//
//
//
void setup()
{
  pinMode(LED_PIN, OUTPUT);
  Serial.begin(115200);
  delay(500);
  Serial.printf("\nYamuraLog GPS-RTK NTRIP bridge (ESP32) v%d - type \"help\"\n", FIRMWARE_VERSION);

  Serial2.setRxBufferSize(1024);
  Serial2.setTxBufferSize(2048);
  Serial2.begin(F9P_BAUD, SERIAL_8N1, F9P_RX_PIN, F9P_TX_PIN);
  TEENSY_SERIAL.begin(RTK_LINK_BAUD, SERIAL_8N1, TEENSY_RX_PIN, TEENSY_TX_PIN);
  gpio_pullup_en((gpio_num_t)TEENSY_RX_PIN);   // unwired for now: idle high, not floating noise
  RtkLinkHello hello = { FIRMWARE_VERSION };
  RtkLinkSend(TEENSY_SERIAL, RTK_LINK_HELLO, &hello, sizeof(hello));
  if (esp_reset_reason() == ESP_RST_TASK_WDT || esp_reset_reason() == ESP_RST_INT_WDT)
  {
    Log("ESP32 restarted by its watchdog (loop stalled for %d s)", WATCHDOG_S);
  }
  // watchdog on loop(): re-initialising the task watchdog the core already started just
  // sets the new timeout (and keeps it panicking - i.e. restarting - when it fires)
  esp_task_wdt_init(WATCHDOG_S, true);
  esp_task_wdt_add(NULL);

  LoadSettings();
  WiFi.persistent(false);        // our own NVS keeps the networks, not the WiFi driver's
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("yamura-gpsrtk");
  WiFi.setSleep(false);          // modem sleep adds 100+ ms latency to the stream
  // secrets.h networks, then the console's (a console entry for the same SSID wins)
  for (int i = 0; i < MAX_WIFI; i++)
  {
    bool inConsole = false;
    for (int j = 0; j < MAX_WIFI; j++)
    {
      inConsole |= settings.ssid[j] == secretSsid[i];
    }
    if (strlen(secretSsid[i]) && !inConsole)
    {
      wifiMulti.addAP(secretSsid[i], secretPass[i]);
      savedNetworks++;
    }
  }
  for (int i = 0; i < MAX_WIFI; i++)
  {
    if (settings.ssid[i].length())
    {
      wifiMulti.addAP(settings.ssid[i].c_str(), settings.pass[i].c_str());
      savedNetworks++;
    }
  }
  if (savedNetworks == 0)
  {
    Log("No WiFi network: set one in secrets.h, or \"wifi scan\" then \"wifi add #n <password>\" on the ESP32's USB");
  }
  if (LoginUser().length() == 0)
  {
    Log("No caster login: set it in secrets.h, or \"login <user> <password>\" on the ESP32's USB");
  }
  lastStatus = millis();
}

void loop()
{
  esp_task_wdt_reset();
  ReadConsole();
  ReadF9P();
  ServiceWifi();
  ServiceNtrip();
  UpdateLed();
  // nothing comes from the Teensy yet: keep its receive buffer drained
  while (TEENSY_SERIAL.available())
  {
    linkParser.Feed((uint8_t)TEENSY_SERIAL.read());
  }
  if (millis() - lastStatus >= 1000)
  {
    lastStatus += 1000;
    SendLinkStatus();
    if (statusLines)
    {
      PrintStatus();
    }
    rtcmBytesThisSecond = 0;
    framesThisSecond = 0;
    f9pBytesThisSecond = 0;
  }
}

//
// WiFi: WiFiMulti picks the strongest saved network in range. Its run() blocks while it
// scans and connects, so it's only called every WIFI_RETRY_MS while WiFi is down - and not
// at all with no network saved: its scans would only collide with "wifi scan" (when its
// blocking scan fails it leaves an async one running, and ours then fails).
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

// the F9P's position if it's current, else the saved fallback position, else nothing
String GgaToSend()
{
  if (latestGga.length() && millis() - latestGgaMs < GGA_FRESH_MS)
  {
    return latestGga;
  }
  if (!settings.hasPosition)
  {
    return "";
  }
  // casters only use it to pick a station: fix quality 1, 12 satellites, HDOP 1.0, and the
  // ellipsoidal height all in the MSL field with geoid separation 0
  double latA = fabs(settings.lat);
  double lonA = fabs(settings.lon);
  char body[100];
  snprintf(body, sizeof(body), "GPGGA,%s,%02d%08.5f,%c,%03d%08.5f,%c,1,12,1.0,%.1f,M,0.0,M,,",
           latestGgaTime.c_str(),
           (int)latA, (latA - (int)latA) * 60.0, settings.lat >= 0 ? 'N' : 'S',
           (int)lonA, (lonA - (int)lonA) * 60.0, settings.lon >= 0 ? 'E' : 'W',
           settings.height);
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
    s.ggaSource = settings.hasPosition ? RTK_GGA_SAVED : RTK_GGA_NONE;
  }
  s.rtcmBytesPerSec = (uint16_t)min(rtcmBytesThisSecond, (uint32_t)0xFFFF);
  uint32_t age = millis() - lastData;
  s.correctionAgeMs = (ntripState == NTRIP_STREAMING && age < RTK_AGE_NONE) ? (uint16_t)age : RTK_AGE_NONE;
  s.framesPerSec = (uint8_t)min(framesThisSecond, (uint16_t)255);
  s.f9pBytesPerSec = (uint16_t)min(f9pBytesThisSecond, (uint32_t)0xFFFF);
  s.badFrames = (uint16_t)min(badFrames, (uint32_t)0xFFFF);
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
  const char *gga;
  if (latestGga.length() && millis() - latestGgaMs < GGA_FRESH_MS)
  {
    gga = "F9P";
  }
  else if (lastAnyGgaMs != 0 && millis() - lastAnyGgaMs < GGA_FRESH_MS)
  {
    gga = settings.hasPosition ? "saved position (F9P no fix)" : "F9P no fix";
  }
  else
  {
    gga = settings.hasPosition ? "saved position (nothing from F9P)" : "nothing from F9P";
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
  digitalWrite(LED_PIN, on ? HIGH : LOW);
}

//
// settings in NVS
//
void LoadSettings()
{
  prefs.begin("ntrip", true);
  for (int i = 0; i < MAX_WIFI; i++)
  {
    settings.ssid[i] = prefs.getString(("ssid" + String(i)).c_str(), "");
    settings.pass[i] = prefs.getString(("pass" + String(i)).c_str(), "");
  }
  // new key names: builds before secrets.h held the caster saved the MDOT defaults under
  // "host"/"port"/"mount" on every save, which would now hide a secrets.h change
  settings.host = prefs.getString("casterHost", "");
  settings.port = prefs.getUShort("casterPort", 0);
  settings.mount = prefs.getString("casterMount", "");
  settings.user = prefs.getString("user", "");
  settings.password = prefs.getString("password", "");
  settings.hasPosition = prefs.getBool("hasPos", false);
  settings.lat = prefs.getDouble("lat", 0);
  settings.lon = prefs.getDouble("lon", 0);
  settings.height = prefs.getFloat("height", 0);
  prefs.end();
}

void SaveSettings()
{
  prefs.begin("ntrip", false);
  for (int i = 0; i < MAX_WIFI; i++)
  {
    prefs.putString(("ssid" + String(i)).c_str(), settings.ssid[i]);
    prefs.putString(("pass" + String(i)).c_str(), settings.pass[i]);
  }
  prefs.putString("casterHost", settings.host);
  prefs.putUShort("casterPort", settings.port);
  prefs.putString("casterMount", settings.mount);
  prefs.putString("user", settings.user);
  prefs.putString("password", settings.password);
  prefs.putBool("hasPos", settings.hasPosition);
  prefs.putDouble("lat", settings.lat);
  prefs.putDouble("lon", settings.lon);
  prefs.putFloat("height", settings.height);
  prefs.end();
}

//
// USB serial console
//
// A command ends at CR or LF - or, for monitors that send a line with no line ending
// (VS Code's Serial Monitor with "Line ending: None"), when the whole line arrived in one
// burst and then nothing more for 300 ms. A terminal that sends each key as it's typed has
// gaps between characters, so it still needs Enter and a pause mid-word doesn't cut it.
#define CONSOLE_BURST_MS 50
#define CONSOLE_IDLE_MS  300
uint32_t consoleFirstMs = 0;
uint32_t consoleLastMs = 0;

static void RunConsoleLine()
{
  consoleLine[consoleLen] = 0;
  consoleLen = 0;
  RunCommand(consoleLine);
}

void ReadConsole()
{
  while (Serial.available())
  {
    char c = Serial.read();
    if (c == '\r' || c == '\n')
    {
      if (consoleLen > 0)
      {
        RunConsoleLine();
      }
      continue;
    }
    uint32_t now = millis();
    if (consoleLen == 0)
    {
      consoleFirstMs = now;
    }
    consoleLastMs = now;
    if (consoleLen < sizeof(consoleLine) - 1)
    {
      consoleLine[consoleLen++] = c;
    }
  }
  if (consoleLen > 0 && consoleLastMs - consoleFirstMs <= CONSOLE_BURST_MS && millis() - consoleLastMs >= CONSOLE_IDLE_MS)
  {
    RunConsoleLine();
  }
}

// splits a line into words; "double quotes" keep spaces (SSIDs like "Pit Lane WiFi")
static int Tokenize(char *line, char *words[], int maxWords)
{
  int count = 0;
  char *p = line;
  while (*p && count < maxWords)
  {
    while (*p == ' ' || *p == '\t')
    {
      p++;
    }
    if (!*p)
    {
      break;
    }
    if (*p == '"')
    {
      p++;
      words[count++] = p;
      while (*p && *p != '"')
      {
        p++;
      }
    }
    else
    {
      words[count++] = p;
      while (*p && *p != ' ' && *p != '\t')
      {
        p++;
      }
    }
    if (*p)
    {
      *p++ = 0;
    }
  }
  return count;
}

static void PrintHelp()
{
  Serial.println(
    "Commands (settings are saved in flash, on top of secrets.h; passwords are never shown):\n"
    "  show                          settings and state\n"
    "  wifi scan                     list networks in range, numbered\n"
    "  wifi add #n <password>        save network n from the scan (best for iPhone names)\n"
    "  wifi add \"<ssid>\" <password>  save a network by name (no password: open network)\n"
    "  wifi remove \"<ssid>\"          forget a console network (secrets.h ones stay)\n"
    "  wifi clear                    forget all console networks\n"
    "  login <user> <password>       caster login (replaces the secrets.h one)\n"
    "  login clear                   back to the secrets.h login\n"
    "  caster <host> [port]          replaces the secrets.h caster (" SECRET_NTRIP_NAME ")\n"
    "  mount <name>                  replaces the secrets.h mount point\n"
    "  caster clear                  back to the secrets.h caster and mount point\n"
    "  position <lat> <lon> [height] GGA to send while the F9P has no fix (bench indoors)\n"
    "  position clear\n"
    "  status on | off               the once-a-second status line\n"
    "  restart                       restart (WiFi changes take effect)");
}

static void PrintSettings()
{
  Serial.printf("WiFi networks:\n");
  int networks = 0;
  for (int i = 0; i < MAX_WIFI; i++)
  {
    if (strlen(secretSsid[i]))
    {
      Serial.printf("  \"%s\" (%s, secrets.h)\n", secretSsid[i], strlen(secretPass[i]) ? "password set" : "open");
      networks++;
    }
  }
  for (int i = 0; i < MAX_WIFI; i++)
  {
    if (settings.ssid[i].length())
    {
      Serial.printf("  \"%s\" (%s, console)\n", settings.ssid[i].c_str(), settings.pass[i].length() ? "password set" : "open");
      networks++;
    }
  }
  if (networks == 0)
  {
    Serial.println("  none");
  }
  Serial.printf("Caster: %s:%u  mount %s  (%s)\n", CasterHost().c_str(), CasterPort(), CasterMount().c_str(),
                settings.host.length() || settings.mount.length() ? "console" : "secrets.h - " SECRET_NTRIP_NAME);
  if (settings.user.length())
  {
    Serial.printf("Login: %s (password set, from the console)\n", settings.user.c_str());
  }
  else if (strlen(SECRET_NTRIP_USER))
  {
    Serial.printf("Login: %s (password set, from secrets.h)\n", SECRET_NTRIP_USER);
  }
  else
  {
    Serial.println("Login: not set");
  }
  if (settings.hasPosition)
  {
    Serial.printf("Fallback position: %.6f, %.6f, %.1f m\n", settings.lat, settings.lon, settings.height);
  }
  else
  {
    Serial.println("Fallback position: none (waits for an F9P fix)");
  }
  Serial.printf("State: %s%s%s, %lu bytes since start, %lu bad frames\n", StateText(),
                lastRefusal.length() ? " - last refusal: " : "", lastRefusal.c_str(),
                (unsigned long)totalBytes, (unsigned long)badFrames);
}

// a caster change takes effect now: drop the connection and log in again
static void Reconnect()
{
  client.stop();
  failures = 0;
  ntripState = NTRIP_RETRY;
  retryAt = millis();
}

void RunCommand(char *line)
{
  char *w[6];
  int n = Tokenize(line, w, 6);
  if (n == 0)
  {
    return;
  }
  String cmd = String(w[0]);
  cmd.toLowerCase();
  // echo the command, so a monitor without local echo still shows it arrived - passwords
  // (login's 3rd word, wifi add's 4th) as ****
  int secret = cmd == "login" ? 2 : (cmd == "wifi" && n >= 2 && strcmp(w[1], "add") == 0) ? 3 : -1;
  Serial.print(">");
  for (int i = 0; i < n; i++)
  {
    Serial.print(' ');
    Serial.print(i == secret ? "****" : w[i]);
  }
  Serial.println();
  if (cmd == "help" || cmd == "?")
  {
    PrintHelp();
  }
  else if (cmd == "show")
  {
    PrintSettings();
  }
  else if (cmd == "wifi" && n >= 2 && strcmp(w[1], "scan") == 0)
  {
    Serial.println("Scanning (a few seconds)...");
    // a background scan still running (WiFiMulti's) makes a new one fail: let it finish
    uint32_t waitStart = millis();
    while (WiFi.scanComplete() == WIFI_SCAN_RUNNING && millis() - waitStart < 10000)
    {
      delay(50);
    }
    WiFi.scanDelete();
    if (WiFi.getMode() != WIFI_STA)
    {
      WiFi.mode(WIFI_STA);
    }
    int found = WiFi.scanNetworks();
    if (found < 0)
    {
      Serial.printf("  scan failed (%d) - try again\n", found);
      return;
    }
    scanCount = 0;
    for (int i = 0; i < found && scanCount < MAX_SCAN; i++)
    {
      scanNames[scanCount] = WiFi.SSID(i);
      Serial.printf("  #%d  %-32s %4d dBm  %s\n", scanCount + 1, WiFi.SSID(i).c_str(), WiFi.RSSI(i),
                    WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "open" : "");
      scanCount++;
    }
    if (found == 0)
    {
      Serial.println("  none found (an iPhone hotspot only shows while its Personal Hotspot screen is open)");
    }
    WiFi.scanDelete();
  }
  else if (cmd == "wifi" && n >= 3 && strcmp(w[1], "add") == 0)
  {
    String ssid = String(w[2]);
    if (ssid.startsWith("#"))
    {
      int index = ssid.substring(1).toInt();
      if (index < 1 || index > scanCount)
      {
        Serial.println("No such network - run \"wifi scan\" first");
        return;
      }
      ssid = scanNames[index - 1];
    }
    String pass = n >= 4 ? String(w[3]) : String("");
    int slot = -1;
    for (int i = 0; i < MAX_WIFI && slot < 0; i++)
    {
      if (settings.ssid[i] == ssid)
      {
        slot = i;
      }
    }
    for (int i = 0; i < MAX_WIFI && slot < 0; i++)
    {
      if (settings.ssid[i].length() == 0)
      {
        slot = i;
      }
    }
    if (slot < 0)
    {
      Serial.printf("Already %d networks saved - \"wifi remove\" one first\n", MAX_WIFI);
      return;
    }
    settings.ssid[slot] = ssid;
    settings.pass[slot] = pass;
    SaveSettings();
    Serial.printf("Saved \"%s\" - \"restart\" to use it\n", ssid.c_str());
  }
  else if (cmd == "wifi" && n >= 3 && strcmp(w[1], "remove") == 0)
  {
    bool removed = false;
    for (int i = 0; i < MAX_WIFI; i++)
    {
      if (settings.ssid[i] == w[2])
      {
        settings.ssid[i] = "";
        settings.pass[i] = "";
        removed = true;
      }
    }
    SaveSettings();
    Serial.println(removed ? "Removed - \"restart\" to apply" : "Not saved");
  }
  else if (cmd == "wifi" && n >= 2 && strcmp(w[1], "clear") == 0)
  {
    for (int i = 0; i < MAX_WIFI; i++)
    {
      settings.ssid[i] = "";
      settings.pass[i] = "";
    }
    SaveSettings();
    Serial.println("All networks forgotten - \"restart\" to apply");
  }
  else if (cmd == "login" && n == 2 && strcmp(w[1], "clear") == 0)
  {
    settings.user = "";
    settings.password = "";
    SaveSettings();
    Serial.println(strlen(SECRET_NTRIP_USER) ? "Console login cleared - using the secrets.h login" : "Login cleared (none in secrets.h)");
    Reconnect();
  }
  else if (cmd == "login" && n >= 3)
  {
    settings.user = w[1];
    settings.password = w[2];
    SaveSettings();
    Serial.printf("Login saved for %s\n", settings.user.c_str());
    Reconnect();
  }
  else if (cmd == "caster" && n == 2 && strcmp(w[1], "clear") == 0)
  {
    settings.host = "";
    settings.port = 0;
    settings.mount = "";
    SaveSettings();
    Serial.printf("Using the secrets.h caster: %s, %s:%u/%s\n", SECRET_NTRIP_NAME, CasterHost().c_str(), CasterPort(), CasterMount().c_str());
    Reconnect();
  }
  else if (cmd == "caster" && n >= 2)
  {
    settings.host = w[1];
    settings.port = n >= 3 ? (uint16_t)atoi(w[2]) : (uint16_t)SECRET_NTRIP_PORT;
    SaveSettings();
    Serial.printf("Caster %s:%u\n", CasterHost().c_str(), CasterPort());
    Reconnect();
  }
  else if (cmd == "mount" && n >= 2)
  {
    settings.mount = w[1];
    SaveSettings();
    Serial.printf("Mount %s\n", CasterMount().c_str());
    Reconnect();
  }
  else if (cmd == "position" && n >= 2 && strcmp(w[1], "clear") == 0)
  {
    settings.hasPosition = false;
    SaveSettings();
    Serial.println("Fallback position cleared");
  }
  else if (cmd == "position" && n >= 3)
  {
    double lat = atof(w[1]);
    double lon = atof(w[2]);
    if (lat < -90 || lat > 90 || lon < -180 || lon > 180)
    {
      Serial.println("Latitude -90..90, longitude -180..180, decimal degrees");
      return;
    }
    settings.hasPosition = true;
    settings.lat = lat;
    settings.lon = lon;
    settings.height = n >= 4 ? atof(w[3]) : 0;
    SaveSettings();
    Serial.printf("Fallback position %.6f, %.6f\n", lat, lon);
  }
  else if (cmd == "status" && n >= 2)
  {
    statusLines = strcmp(w[1], "off") != 0;
  }
  else if (cmd == "restart")
  {
    Serial.println("Restarting");
    delay(100);
    ESP.restart();
  }
  else
  {
    Serial.println("Unknown command - \"help\" lists them");
  }
}
