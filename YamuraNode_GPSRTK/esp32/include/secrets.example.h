#ifndef SECRETS_H
#define SECRETS_H
//
// YamuraNode_GPSRTK ESP32 NTRIP bridge - WiFi networks and the correction service (caster
// address, mount point and login), built into the firmware.
//
// Copy this file to secrets.h (same folder) and fill it in. secrets.h is git-ignored, so the
// passwords stay on this computer; this example is what's committed. The caster address isn't
// secret - it's here to keep each service's address and account together (MDOT today; other
// states' DOT networks later, for races elsewhere).
//
// Leave a value "" to leave it out. The [gpsrtk] section of the hub's config.ini (sent over CAN
// and kept in the ESP32's flash) is used as well: its networks are added to these, and its
// caster, mount, login and position each replace the one here. See the README.
//
// The ESP32 is 2.4 GHz only: iPhone hotspot needs "Maximize Compatibility" on, Android 2.4 GHz.
// SSIDs are exact, case and punctuation included - an iPhone's default name has a curly
// apostrophe (U+2019, "Name’s iPhone"), so paste it from the phone or rename the phone.
//

// WiFi networks, up to three (e.g. two phones and the shop). Strongest one in range wins.
#define SECRET_WIFI_SSID_1     ""
#define SECRET_WIFI_PASSWORD_1 ""
#define SECRET_WIFI_SSID_2     ""
#define SECRET_WIFI_PASSWORD_2 ""
#define SECRET_WIFI_SSID_3     ""
#define SECRET_WIFI_PASSWORD_3 ""

// Correction service (NTRIP caster): MDOT CORS (MSRN), RTCM 3.1 GPS + GLONASS.
// Port 10001 is the single-station product; NEAREST_RTCM3-GG picks the station nearest the
// position the ESP32 sends (the F9P's own), or name one: <SITE>_RTCM3-GG, e.g. MILI_RTCM3-GG.
#define SECRET_NTRIP_NAME      "MDOT CORS"
#define SECRET_NTRIP_HOST      "148.149.0.87"
#define SECRET_NTRIP_PORT      10001
#define SECRET_NTRIP_MOUNT     "NEAREST_RTCM3-GG"
#define SECRET_NTRIP_USER      ""
#define SECRET_NTRIP_PASSWORD  ""

// Optional: a position (decimal degrees, height in m) sent to the caster while the F9P has no
// fix - for the bench indoors, where a NEAREST mount would otherwise wait. Leave these out (or
// commented) for none.
// #define SECRET_POSITION_LAT    42.40
// #define SECRET_POSITION_LON    -83.37
// #define SECRET_POSITION_HEIGHT 200.0

#endif
