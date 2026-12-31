# YamuraNode_GPSRTK — Teensy 4.1 + ZED-F9P

PlatformIO project for an RTK GPS node: a Teensy 4.1 with a SparkFun
GPS-RTK-SMA Breakout (u-blox ZED-F9P).

Each fix is packed into the same 38-byte extended GPS record that YamuraNode_GPS
sends, sent on CAN id 0x50 (record 0x51 in the hub log) and printed to USB
serial. Use this node or YamuraNode_GPS on a bus, not both: they share the id.

CAN FD on CAN3, as on the other nodes: Teensy **30 (CRX3)** and **31 (CTX3)** to
a CAN FD transceiver. Besides the fixes, the node takes the hub's heartbeat
(0x10), says hello on 0x750 every 5 s, takes the ESP32's settings from the
hub on 0x650 (see *Settings from the hub* below), and sends the NTRIP bridge's
status on 0x51 once a second (see *Status in the log* below).

Build and upload:

```bash
platformio run -e teensy41 --target upload
```

## Wiring

| Teensy 4.1 | ZED-F9P breakout |
|---|---|
| 3.3V | 3V3 |
| GND | GND |
| 18 (SDA) | SDA |
| 19 (SCL) | SCL |

A Qwiic cable to the breakout's Qwiic connector does the same. The correction
radio's TX goes to the breakout's **RX2** (UART2), and its ground to GND.

LEDs: pin 22 is on with a 3D fix. Pin 13 is off with no RTK, blinks with RTK
float, and stays on with RTK fixed.

## USB serial output (115200)

With `DEBUG_VERBOSE` defined, each fix prints one tab-separated line in the
format YamuraNode_Analyze uses for an extended GPS message, except that FIX and RTK
are words instead of numbers (GPS_Reader reads both forms):

```
00123456	0x50	GPS	22/11/2026 14:05:09	LAT	451234567	LONG	-931234567	COURSE	27012345	SPEED	15	SIV	22	TOW	345600100	HACC	14	FIX	3D	RTK	Fixed
```

The fields are millis, the CAN id, the date as DD/MM/YYYY and the UTC time, then:
LAT/LONG in degrees x 1e7, COURSE in degrees x 1e5, SPEED in mm/s, TOW in ms and HACC in mm.
FIX is `None`, `DR` (dead reckoning only), `2D`, `3D`, `GNSS+DR` or `Time` (time only).
RTK is `None`, `Float` or `Fixed`. (YamuraNode_Analyze and the hub print the numbers:
FIX 0-5 in that order, RTK 0 none, 1 float, 2 fixed.)
Once a second a status line follows:

```
Status	rate	10 Hz	fix	3	RTK	fixed	SIV	22	hAcc	14 mm	F9P corr age	<1 s	USB RTCM	512 B/s
```

`F9P corr age` is how old the F9P's latest correction is, from its own NAV-PVT (`none`: never had one since power-up). The F9P keeps an RTK solution going on its last corrections until they are 60 s old (its DGNSS timeout), so `RTK float` can last up to a minute after the corrections stop: this field shows when that's happening.

If a setting isn't acknowledged at boot, the F9P line names it, for example
`ZED-F9P setting failed: navigation rate`. The first boot after a constellation
change can report a few: the change restarts the GNSS and settings sent during
the restart time out. They are kept in battery-backed RAM, so the next boot is clean.

### Satellite diagnostics build

Uncomment `#define SAT_DIAGNOSTICS` in `src/main.cpp` (or build with
`PLATFORMIO_BUILD_FLAGS="-D SAT_DIAGNOSTICS"`) for a bench build that adds
satellites per constellation, used in the solution / tracked, to the status line:

```
Status	rate	1 Hz	fix	3	RTK	none	SIV	16	hAcc	4572 mm	F9P corr age	none	USB RTCM	0 B/s	GPS	7/8	GLO	4/5	GAL	5/6	BDS	0/0	L1	16/18	L1 C/N0	20 dBHz	L2	12/14	L2 C/N0	19 dBHz	CORR	0
```

- `GPS` / `GLO` / `GAL` / `BDS`: satellites used in the solution / tracked (NAV-SAT).
- `L1`, `L2`: signals used / tracked (code locked) on each band (NAV-SIG). L2 is
  the second frequency: GPS L2C, GLONASS L2OF, Galileo E5b, BeiDou B2I. No L2
  signals means a single-band antenna or one that isn't receiving L2.
- `L1 C/N0`, `L2 C/N0`: mean signal strength of the tracked signals. An open sky
  with a good antenna gives about 40-50 dBHz; RTK needs mid-30s or better.
  Around 20 dBHz means the antenna is indoors or blocked, has no ground plane,
  isn't powered, or has a bad cable or connector.
- `CORR`: signals using RTCM corrections. It stays 0 until corrections arrive.

It runs at **1 Hz**, because the F9P only sends NAV-SAT at a 1 Hz solution rate
(tested: nothing at 5 or 10 Hz), so don't use it for logging laps. The extra
fields are name/value pairs like the rest, so GPS_Reader ignores them. Flashing
the normal build afterwards turns NAV-SAT off again and goes back to 10 Hz.

## F9P settings

Set at every boot (RAM and battery-backed RAM):

- I2C: UBX out; UBX + RTCM3 in
- UART2: RTCM3 in at 57,600 baud (`RTCM_UART2_BAUD`); NMEA GGA out once a
  second (for the ESP32 NTRIP bridge), every other NMEA message off
- GPS + GLONASS + Galileo; BeiDou, SBAS and QZSS off
- Automotive dynamic model, 10 Hz (`NAV_RATE_HZ`), auto NAV-PVT

GPS and GLONASS are the constellations with corrections (the MDOT CORS stream,
below); Galileo only adds satellites to the standalone solution. BeiDou is off
because nothing sends corrections for it, and three constellations keep the
solution rate up. The once-a-second status line shows the measured rate. If it
stays under 10 Hz in RTK, disable Galileo as well.

## Corrections

- **In the car:** a radio, or the ESP32 NTRIP bridge (below), on UART2. The F9P
  reads it directly; the Teensy is not involved.
- **On the bench:** send RTCM3 to the Teensy's USB serial port and it is pushed to
  the F9P over I2C, or to the base radio's COM port to test the whole radio link.

### Bench corrections from Windows: `tools/ntrip2serial.py`

RTKLIB-EX's Windows build has no `str2str.exe` (only the `strsvr.exe` GUI), so
`tools/ntrip2serial.py` does the same job. It needs Python 3 and pyserial:
- it logs in to the caster (MDOT by default) and sends a GGA position;
- it writes the RTCM to a serial port;
- it prints each epoch's size and message types, and flags epochs over the
  radio's 450-byte limit.

`--lat` and `--lon` are required: they are the base's position, sent to the
caster as a GGA line on connect and every 10 s. `NEAREST_RTCM3-GG` picks the
station from it, so at the track use the track's position, not home's.

The password comes only from the `NTRIP_PASSWORD` environment variable:

```powershell
$env:NTRIP_USER = 'name'; $env:NTRIP_PASSWORD = 'secret'
# report only - check the stream and its epoch sizes
python tools/ntrip2serial.py --mount NEAREST_RTCM3-GG --lat LAT --lon LON --height HEIGHT
# through the base radio (rover radio on the F9P's RX2)
python tools/ntrip2serial.py --mount NEAREST_RTCM3-GG --lat LAT --lon LON --height HEIGHT --serial COM20
# straight into the Teensy's USB port (no radio)
python tools/ntrip2serial.py --mount NEAREST_RTCM3-GG --lat LAT --lon LON --height HEIGHT --serial COM17 --baud 115200
```

Other options: `--host`, `--port`, `--gga-interval` (default 10 s), `--limit`
(default 450), `--quiet` (only over-limit epochs and a summary each minute),
`--status` (print the rover's `Status` lines read back from `--serial`, for the
Teensy's USB port: the script holds the port, so nothing else can read it), and
`--log FILE` (also append all output to a file). It
reconnects if the stream drops. Ctrl+C prints a summary: epochs, largest
epoch, how many were over the limit, and the count of each message type.

On the Pi, `sudo apt install rtklib` gives the real `str2str` (commands under
*Base*). Only one program can hold a COM port, so close the serial monitor or
GPS_Reader on that port first.

### Corrections over a phone hotspot: ESP32 NTRIP bridge (`esp32/`)

An ESP32 in the car replaces the Pi + LoRa pair. It joins a phone's hotspot,
logs in to the caster itself, and writes the RTCM straight to the F9P's RX2:
no radio, no 455-byte limit, no base box in the paddock. The F9P sends its own
GGA back on TX2 once a second and the ESP32 passes it to the caster every 10 s,
so `NEAREST_RTCM3-GG` follows the car to whichever track it's at.

Phases: 1, the ESP32 alone with the F9P (done); 2, a link to the Teensy
(done): the ESP32's status and event lines reach the Teensy's USB serial;
**3, settings from the hub (written, untested):** WiFi and correction service
from `[gpsrtk]` in the hub's config.ini, over CAN and the link; **4, a CAN status
message for the hub and viewer (written, untested).**

Wiring (all 3.3 V logic). Take the LoRa radio's TX off RX2 first: two outputs
on one input garble both. The whole bench setup (Teensy, F9P breakout and ESP32)
is drawn in [docs/wiring.svg](docs/wiring.svg):

![Bench wiring: Teensy 4.1, ZED-F9P breakout and ESP32](docs/wiring.svg)

| ESP32 DevKit | XIAO ESP32-S3 | Connects to | |
|---|---|---|---|
| GPIO17 (TX2) | D3 | F9P breakout RX2 | RTCM3 in, 57,600 baud |
| GPIO16 (RX2) | D4 | F9P breakout TX2 | GGA out, 1 Hz |
| GPIO26 (TX1) | D5 | **1 kΩ** → Teensy 7 (RX2) | link to the Teensy, 115,200 baud |
| GPIO25 (RX1) | D10 | **1 kΩ** ← Teensy 8 (TX2) | link from the Teensy (settings from the hub) |
| GND | GND | breakout GND and Teensy GND | |

The XIAO column is the [GPS-RTK daughter board](../hardware/YamuraGPSRTKDaughter_T41/README.md), which has
these connections and the resistors on it.

Three wires go between the ESP32 and the Teensy: one data wire each way and
ground. Each data wire has a 1 kΩ resistor in series at its receiving end.
Neither board's pins may be driven while it's unpowered, and the other
board's idle-high TX would do exactly that if it powered up first (two USB
cables on the bench); the resistor keeps that current under about 1 mA. There is no reset line: the
ESP32 restarts itself if its loop stalls for 30 s (a task watchdog) and says so
in its first event line. In the car both boards come up together from the
node's one supply.

The ESP32 is flashed over its own USB, not through the Teensy: its bootloader
only listens on GPIO1/GPIO3, which the DevKit's USB chip uses.

On the bench the DevKit runs from its own USB. In the car give it its own 3.3 V
regulator from 5 V: WiFi draws 300-400 mA peaks, more than the Teensy's 3.3 V
pin can supply. A WROOM-32UE with an external antenna reaches the phone more
reliably if the node sits in a metal box or behind the seats.

**WiFi networks and the correction service: `esp32/include/secrets.h`.** Copy
`secrets.example.h` to `secrets.h` in the same folder (done once already on the
development PC) and fill in up to three networks and the MDOT user and password.
The caster's name, address, port and mount point are there too (MDOT is
filled in). They aren't secret, but keeping each service's address with its
account makes it simple to add other states' DOT networks for races elsewhere.
`secrets.h` is git-ignored, so the passwords stay on that computer; building
without it gives a warning and an empty login. SSIDs are exact: an iPhone's
default name has a curly apostrophe (`’`), so paste it from the phone or rename
the phone. Optional `SECRET_POSITION_LAT` / `_LON` / `_HEIGHT` give a position to
send while the F9P has no fix (the bench indoors); the F9P's own wins once it has one.

**Settings from the hub: `[gpsrtk]` in its config.ini.** The only other source
of settings: the ESP32 has no console (there's no way to set anything on it
in the car either). The hub sends the section over CAN, the Teensy passes it
on, and the ESP32 keeps it in its flash (NVS) and restarts with it:

```ini
[gpsrtk]
wifi1_ssid=Pit Phone          ; up to wifi3_ssid / wifi3_password
wifi1_password=...
caster_name=MDOT CORS
caster_host=148.149.0.87
caster_port=10001
caster_mount=NEAREST_RTCM3-GG
ntrip_user=...
ntrip_password=...
position=42.40, -83.37, 200   ; optional fallback position
```

(No inline `;` comments on real lines - the value is taken whole, because a
password may contain a `;`. The comments above are only for this page.)

- Its networks are **added** to `secrets.h`'s (the hub's entry wins for the
  same SSID); its caster, mount, login and position each **replace**
  `secrets.h`'s. A blank or missing key leaves `secrets.h`'s in use.
- An empty `[gpsrtk]` section clears the hub settings on the ESP32; no section
  at all leaves the ESP32 alone.
- The node's hello carries the CRC of the settings the ESP32 is running; the
  hub sends `[gpsrtk]` only when its CRC differs, never while logging, and not
  when no ESP32 is answering. It is never written to a log file, and no board
  prints the values (only lengths and CRCs).
- The ESP32 checks the text (known keys, port 1-65535, position range,
  passwords with their user/SSID) and refuses it with an `ESP32: Settings from
  the hub refused: ...` line on the Teensy's USB if anything is wrong.
- Builds before this one kept USB console settings in the ESP32's flash; the
  first boot of this build erases them.

**Status in the log.** Once a second the Teensy sends the bridge's state on
CAN 0x51: a 20-byte `RTK_Status_Structure` (YamuraLog_Common). It holds the hub
time, whether the ESP32 is answering, its WiFi state and RSSI, the NTRIP state,
the GGA source, RTCM frames and bytes per second, the correction age, F9P bytes
per second, bad RTCM frames and whether it runs hub settings. The hub logs it as
a length-prefixed record (0xE0, CAN id 0x51), not as record type 0x51, which is
the extended fix. YamuraView shows it as the `NTRIP` channels:

| Channel | |
|---|---|
| NTRIP-Bridge | ESP32 answering (0/1) |
| NTRIP-Rate | corrections from the caster, bytes/s |
| NTRIP-State | 0 no wifi, 1 no login, 2 waiting for position, 3 logging in, 4 streaming, 5 retrying, 6 refused |
| NTRIP-WiFi | 0 no network, 1 searching, 2 connected |
| NTRIP-RSSI | dBm, while connected |
| NTRIP-Age | age of the last correction, s (only while streaming) |
| NTRIP-GGA | position sent to the caster: 0 none, 1 F9P, 2 fallback |
| NTRIP-BadFrames | RTCM3 CRC failures since the ESP32 started |

The channels other than Bridge and Rate are only written while the ESP32 is
answering. Put NTRIP-Age next to GPS-RTK to see whether a drop from fixed to
float lines up with the corrections stopping.

Build and upload from `esp32/`:

```bash
pio run -t upload               # ESP32 DevKit
pio run -e xiao_s3 -t upload    # Seeed XIAO ESP32-S3 (compiled, not yet run on one)
```

The first XIAO build downloads the ESP32-S3 compiler. If the XIAO's port doesn't appear or the upload
fails, hold its BOOT button while plugging in the USB cable, then upload again. At start-up the ESP32
prints where each setting comes from (hub or secrets.h - never a password) on
its own USB (115200), and once a second a status line:

```
Status	wifi	iPhone -58 dBm	ntrip	streaming	RTCM	392 B/s	frames	6	age	0.2 s	GGA	F9P	F9P in	72 B/s	bad frames	0
```

- `ntrip`: `no wifi`, `no login`, `waiting for position` (no F9P fix and no saved
  position: a NEAREST mount needs one), `logging in`, `streaming`, `retrying`, or
  `refused` (bad login, or an unknown mount - the `ESP32: NTRIP refused: ...` event
  line gives the caster's answer).
- `RTCM` / `frames`: bytes and complete RTCM3 frames per second from the caster;
  `bad frames` counts CRC failures since start (should stay 0 over TCP).
- `age`: time since the last byte from the caster.
- `GGA`: where the position sent to the caster comes from. `nothing from F9P`
  means TX2 isn't wired, or the Teensy firmware that turns GGA on hasn't run.
- `F9P in`: bytes per second arriving from the F9P's TX2, about 70-80 with GGA on.
  0 means no GGA output (Teensy not reflashed), the wire on the wrong pin
  (breakout TX2 → GPIO16), or no common ground.

**On the Teensy's USB serial** (the port that's plugged in, in the car), the
ESP32's event lines show up as `ESP32: ...` (start-up, WiFi connected or lost,
caster connected, refused, retrying), and its status is added to the Teensy's
status line once the bridge has been heard from:

```
Status	rate	10 Hz	fix	3	RTK	float	SIV	23	hAcc	412 mm	F9P corr age	<1 s	USB RTCM	0 B/s	NTRIP	streaming	caster	392 B/s	corr age	0.2 s	WiFi	-58 dBm	GGA	F9P	settings	hub
```

`settings` is `hub` when the ESP32 runs `[gpsrtk]` from the hub, `secrets.h`
otherwise. Settings arriving from the hub print `Settings from the hub (N bytes,
CRC xxxx) passed to the ESP32`, then the ESP32's `Settings from the hub saved
... restarting` and its start-up line.

`NTRIP bridge silent` means no frame from the ESP32 for 3 s; the Teensy also
prints `ESP32 NTRIP bridge silent` once, and `... back` when frames return.
With no ESP32 at all (radio setup) nothing is added.

It recovers by itself: no corrections for 10 s → reconnect to the caster
(backing off 5, 10, then 30 s); refused → retry after 60 s; WiFi down 30 s →
restart WiFi. The DevKit's blue LED (the XIAO's user LED) is on while streaming, blinks slowly with
WiFi up but no stream, and fast with no WiFi.

Phone hotspot notes:

- The ESP32 is **2.4 GHz only**. iPhone: Settings > Personal Hotspot >
  *Maximize Compatibility* on. Android: hotspot band 2.4 GHz.
- An iPhone hotspot is only visible while its Personal Hotspot screen is open;
  keep it open until the ESP32 connects, after which it stays up.
- Android turns an idle hotspot off: turn off its *turn off automatically* option.
- No cell signal means no corrections. The F9P keeps RTK until its differential
  timeout runs out, then falls back to a standalone fix; the ESP32 reconnects
  when the signal comes back.

Bench check: the Teensy's status line should go to `RTK float` (or `fixed`)
with the bridge streaming, as it did with `ntrip2serial.py`. The antenna still
limits RTK here (C/N0 ~20 dBHz) until it's tested outdoors on a ground plane.

### MDOT stations near the tracks

Distance from the car to the correction station (the baseline) decides how
quickly and reliably the F9P reaches RTK fixed. Every track so far is within
about 27 km of an MDOT station, including Ohio partner sites the MDOT caster
relays:

| Track | Nearest stations (mount name without `_RTCM3-GG`) |
|---|---|
| Schoolcraft College Public Safety Training Complex | MILI 7 km, WAYNE 11 km, WILLOWRUN 20 km |
| Toledo Express Airport | FULTON 27 km, TOLEDO 27 km (Ohio), ADRIAN 41 km |
| Barstow Airport (Midland) | MIDLAND 5 km, BAYCITY 25 km, COLEMAN 27 km |
| Oscoda-Wurtsmith Airport | MITW (Tawas City) 24 km, then 61 km and more |
| Michigan International Speedway | MANCHESTER 19 km, ADRIAN 24 km, HUDSON 26 km |

Distances use approximate track coordinates (checked 2026-11-30). For a new
track, the caster's source table lists every station with its latitude and
longitude, and needs no login:

```powershell
curl.exe -s -H "Ntrip-Version: Ntrip/2.0" http://148.149.0.87:10001/
```

Each `STR;` line has the mount name, constellations, and latitude and longitude
in fields 10 and 11. `NEAREST_RTCM3-GG` picks the closest station from the GGA
position, as long as `--lat`/`--lon` is the track's position.

**What to expect:**
- **Fixed accuracy:** about 1 cm + 1 mm per km of baseline, so 1-4 cm
  horizontally at these tracks. Standalone GPS is 1-2 m.
- **Time to fix:** under about 10 km (Schoolcraft, Midland) the F9P fixes
  quickly and re-fixes within seconds after a dropout. At 20-27 km (MIS, Oscoda,
  Toledo) expect longer fix times and some float, especially after dropouts and
  when solar activity is high. Over about 50 km it is mostly float.
- **GPS + GLONASS only:** every MDOT mount is GPS & GLO, so Galileo can't be
  used for RTK. Fewer corrected satellites means slower fixes on the longer
  baselines.
- **Datum:** MDOT coordinates are NAD83(2011), about 1-1.5 m from the WGS84 used
  by satellite imagery. Record track maps and laps with RTK so both use the same
  datum.

**What RTK gives:** lap-to-lap and session-to-session line comparison (standalone
GPS wanders 1-2 m sideways, the size of line differences), and crossing times
well under 1 ms at start/finish and sector lines (1 m of GPS noise is about
22 ms at 45 m/s). A constant offset already cancels out of lap times.

**Antenna first:** bench tests reached only about 20 dBHz signal strength on L1
and L2 (good is 40-50), which gives float at best at any distance. Mount the
antenna with clear sky on a metal ground plane, and check with the satellite
diagnostics build that signal strength reaches 35-40 dBHz or more, before
judging RTK at a track.

**If a track is mostly float:** an F9P base on a tripod at the track gives a
baseline under 2 km. Measure its position once with MDOT RTK and reuse that
coordinate on every visit, so track maps stay in the same place between
sessions.

## Correction radio (DX-SMART LoRa UART module, 915 MHz)

A pair of DX-SMART LoRa serial modules (SX1262, AT-command firmware V1.2.4)
carry the corrections: one at the base on a Raspberry Pi, one in the car on
the F9P's UART2. Each module sits on a small USB-serial adapter board wired
VCC, GND, TX, RX. M0, M1 and AUX are left unconnected.

The module is a transparent serial link: bytes into its RX go out over the air,
and received packets come out of its TX unchanged, so binary RTCM is fine. RTCM
has its own CRC-24 and the radio drops packets that fail its own CRC.

### Settings (both modules must match)

| Setting | Value | Command |
|---|---|---|
| Mode | 0, transparent | `AT+MODE0` (default) |
| Air rate | level 5, 18,230 bps | `AT+LEVEL5` |
| Serial | 57,600 baud, 8N1 (matches `RTCM_UART2_BAUD`) | `AT+BAUD6` |
| Frequency | 915.15 MHz (channel 41) | default |
| Power | 22 dBm | default |
| Address | ff,ff (broadcast) | default |

The first module is already set. To set the second, plug its adapter into a PC
and open the port at its current baud (factory default 9600) in a serial
terminal that sends CR+LF:

1. `+++` → `Entry AT` (command mode)
2. `AT+LEVEL5` → `+LEVEL=5 OK`
3. `AT+BAUD6` → `+BAUD=6 OK`
4. `AT+HELP` lists the settings; check `LEVEL:5 >> 18230bps`
5. `+++` → `Exit AT`, `Power on`. The module restarts at the new baud and keeps
   its settings.

`+++` toggles command mode at any time, so the base software must never send
`+++` followed by CR+LF (RTCM won't).

Air-rate levels (`AT+LEVELn`; a lower level reaches farther):

| Level | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| bps | 336 | 1,075 | 2,149 | 6,250 | 10,417 | 18,230 | 37,500 | 62,500 |

Baud codes (`AT+BAUDn`), as this firmware reports them: 3 = 9600, 6 = 57600,
7 = 115200.

### The 455-byte limit

Tested with both modules on a PC (2026-11-24): the module passes at most
**455 bytes per burst** and silently drops the rest, at every air rate
(levels 5, 6 and 7 gave identical results). Bursts of up to 450 bytes once a
second arrived 100% intact; 600-byte bursts lost 24% and 900-byte bursts 49%.
A base sends each epoch's RTCM as one burst, so **the base must send under
about 450 bytes per epoch**.

Splitting bursts also works, but needs a pacing script on the Pi (not written).
The module sends about 225 bytes per radio packet and drops anything that
arrives before it's ready for the next one. 900-byte epochs as four 225-byte
pieces were 100% intact with pieces at least 250 ms apart at level 5, 150 ms at
level 6 and 120 ms at level 7, and lost data at 200 / 120 / 100 ms. So an
epoch of 600-900 bytes would need level 6 with about 200 ms spacing; level 5
has no margin. Keeping each epoch under 450 bytes avoids that.

The correction set is **GPS + GLONASS**, which is what the MDOT CORS
subscription (RTCM 3.1) provides. Approximate sizes per epoch:

| Message | Rate | Bytes |
|---|---|---|
| 1004 GPS L1/L2 (RTCM 3.1) | 1 Hz | about 14 + 16 per satellite (12 satellites: about 200) |
| 1012 GLONASS L1/L2 (RTCM 3.1) | 1 Hz | about 14 + 16 per satellite (8 satellites: about 145) |
| 1005 or 1006 base position | every 10 s or so | 25-27 |
| 1007 / 1008 antenna, 1033 receiver and antenna | if the caster sends them | 20-80 each |
| Galileo, BeiDou | none | (not in the MDOT subscription) |

That is about 350 bytes per epoch, so it fits, but extra descriptor messages
sent in the same epoch can push it toward the limit. The F9P doesn't need
1007 / 1008 / 1033, so `str2str` can drop them (see *Base*). The MSM
equivalents from a base F9P (1074 GPS, 1084 GLONASS, 1230 GLONASS biases) are
about the same size. If fixes drop out under a full sky, send fewer satellites
(a higher elevation mask on a base F9P) or the position message less often.

Level 5 (18,230 bps) moves 450 bytes in about 0.2 s, well inside a second, and
keeps more range than levels 6 and 7, which don't help with the limit. If the
link drops out at the far end of the track, try level 4.

### Rover (in the car)

The radio feeds the SparkFun GPS-RTK-SMA breakout's UART2, which the firmware
sets to RTCM3 in at 57,600 baud on every boot. The Teensy-to-breakout wiring
(I2C or Qwiic, see *Wiring*) doesn't change.

| Radio module | Connects to | Notes |
|---|---|---|
| TX | breakout **RX2** | corrections into the F9P's UART2 |
| RX | not connected | the F9P's TX2 sends nothing |
| GND | breakout **GND** | common ground with the Teensy and breakout |
| VCC | Teensy **VIN** (5 V) | not the Teensy's 3.3 V pin |
| M0, M1, AUX | not connected | as on the bench, where the link was tested |

- **Power:** the Teensy's 3.3 V pin already feeds the Teensy and the F9P, and the
  radio draws about 100 mA in bursts at 22 dBm. The breakout's own 5V pin is
  only live when its USB-C is plugged in, so don't use it. On the bench the
  module ran from its USB adapter's VCC; check the voltage marked on the
  module. If it's 3.3 V only, give it its own 3.3 V regulator.
- **Logic levels:** the radio's TX is 3.3 V logic, matching RX2. The F9P's
  inputs are not 5 V tolerant.
- **Adapter:** take the module off its USB adapter in the car, or at least
  leave the adapter's USB unplugged, so the CH340 doesn't drive the TX line too.
- **Antennas:** keep the LoRa antenna at least 30 cm from the GNSS antenna if
  you can. 22 dBm at 915 MHz that close can desensitize the GNSS receiver.

First power-up check: with the base sending, the rover radio's TX shows
activity once a second, and the status line goes from `RTK none` to `float`,
then `fixed`. The pin 13 LED goes from off to blinking (float) to on (fixed).

### Base (Raspberry Pi)

Plug the USB-serial adapter into a Pi USB port. It shows up as `/dev/ttyUSB0`
(Linux includes the CH340 driver). Send corrections with RTKLIB's `str2str`.
Either way, keep each epoch under 450 bytes (see *The 455-byte limit*).

**From a base F9P** plugged into the Pi by USB, set the base's RTCM output
(u-center: Configuration View → Generation 9 Advanced Configuration, or
`ubxtool -z KEY,VALUE`), saved to RAM and flash:

| Key | Value |
|---|---|
| CFG-RATE-MEAS | 1000 (1 Hz; message rates below count epochs) |
| CFG-MSGOUT-RTCM_3X_TYPE1074_USB | 1 |
| CFG-MSGOUT-RTCM_3X_TYPE1084_USB | 1 |
| CFG-MSGOUT-RTCM_3X_TYPE1230_USB | 10 |
| CFG-MSGOUT-RTCM_3X_TYPE1005_USB | 10 |
| CFG-MSGOUT-RTCM_3X_TYPE1094_USB | 0 |
| CFG-MSGOUT-RTCM_3X_TYPE1124_USB | 0 |
| CFG-MSGOUT-RTCM_3X_TYPE4072_0_USB | 0 |
| CFG-MSGOUT-UBX_NAV_PVT_USB (and other UBX/NMEA on USB) | 0, so only RTCM reaches the radio |

The base also needs its position, from a survey-in or a fixed position
(CFG-TMODE-*). Then:

```bash
str2str -in serial://ttyACM0:115200 -out serial://ttyUSB0:57600
```

**From the MDOT CORS network (MSRN)**, the planned source: the subscription
(2026-11-24) is "GPS and GLONASS Corrections", RTCM 3.1, unlimited. Details from
MDOT's port list (`Documents/MDOT connection info.pdf`, effective 04/15/2021) and
the caster's sourcetable (checked 2026-11-24):

- **Caster:** `148.149.0.87` (Leica GNSS Spider). This is not the website's
  host, which only answers on port 443.
- **Login:** the MDOT CORS portal username and password; both are case sensitive.
- **Coordinates:** RTK positions come out in **NAD83(2011)**, not WGS84, about
  1-1.5 m apart in Michigan. Lap timing against a track map made from the same
  corrections is unaffected; the satellite imagery (WGS84) will look shifted by
  about that much.

| Port | Mount point | What it is | Needs GGA |
|---|---|---|---|
| **10001** | **`NEAREST_RTCM3-GG`** | nearest single station, GPS + GLONASS, RTCM 3 | yes |
| 10001 | `<SITE>_RTCM3-GG` (121 stations, e.g. `MILI_RTCM3-GG` Livonia, `ANNARBOR_RTCM3-GG`) | one named station, GPS + GLONASS | no |
| 10000 | `NETWORK_SOLUTION_RTCM3-GG` | network solution (AMC), GPS + GLONASS | yes |
| 10011 | `NEAREST_MSM4`, `<CODE>-MSM4` | MSM4, GPS + GLONASS + Galileo + BeiDou; may not be in this subscription | nearest: yes |

**Use port 10001.** A single-station stream sends only that station's
observations, so it stays under the radio's 450-byte limit. A network
solution adds network correction messages and would likely go over it.
`NEAREST_RTCM3-GG` picks the station for you from the GGA position. Or name
the station closest to the track, ideally within about 20 km (the sourcetable
lists each station's position: `curl http://148.149.0.87:10001/`). A named
station doesn't need GGA, but MDOT's notes say all products expect it, so send
it anyway.

`str2str` sends the GGA from a fixed position with `-p` (latitude, longitude,
ellipsoidal height) every `-n` seconds:

```bash
str2str -in ntrip://USER:PASSWORD@148.149.0.87:10001/NEAREST_RTCM3-GG \
        -out serial://ttyUSB0:57600 -p LAT LON HEIGHT -n 10
```

If the epochs
come out over 450 bytes (for example because of 1007 / 1008 / 1033 descriptor
messages), let `str2str` decode and re-encode just what the F9P needs; both
ends need the `#rtcm3` format for it to convert:

```bash
str2str -in ntrip://USER:PASSWORD@148.149.0.87:10001/NEAREST_RTCM3-GG#rtcm3 \
        -out serial://ttyUSB0:57600#rtcm3 -msg "1004,1012,1006(10)" -p LAT LON HEIGHT -n 10
```

None of this has been tested yet. Check that the rover gets RTK float or fixed.

Or wire the module to the Pi's header UART instead of the adapter:

| Pi header pin | Pi signal | Module |
|---|---|---|
| 8 | GPIO14 / TXD | RX |
| 10 | GPIO15 / RXD | TX |
| 6 | GND | GND |
| 2 or 4 (5 V) | 5 V | VCC |

TX and RX cross. For the header UART: in `sudo raspi-config` → Interface Options
→ Serial Port, set login shell **No** and serial hardware **Yes**. On a Pi 3 / 4 /
Zero W add `dtoverlay=disable-bt` to `/boot/firmware/config.txt` (Pi 5:
`dtparam=uart0=on`), reboot, and use `serial0` (Pi 5: `ttyAMA0`) in place of
`ttyUSB0` above.

### Bench test

With the rover module on the F9P and the base module on a PC, run the same
`str2str` command with `serial://COMn:57600` as the output. The once-a-second
status line should go to RTK float, then fixed. GPS_Reader can compare this
stream with the uncorrected one.
