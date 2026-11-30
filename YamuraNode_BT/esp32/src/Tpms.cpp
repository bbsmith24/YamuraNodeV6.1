//
// BLE scan - passive, continuous
//   - configured TPMS sensors: decode their advertisements and queue LINK_TPMS frames
//   - no sensors configured: discovery mode, log every advertiser with manufacturer data
//   - BLE OBD dongle connected by name: report its address to the OBD task
//
#include "Tpms.h"
#include "Obd.h"
#include "Shared.h"
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>

#define SCAN_INTERVAL 100          // 0.625 ms units - scan 50% of the time so the OBD link keeps its share
#define SCAN_WINDOW 50
#define DISCOVERY_REPEAT_MS 5000   // log each advertiser at most this often in discovery mode
#define CLEAR_RESULTS_MS 10000     // the library keeps every device it has seen - clear it now and then
#define MAX_DISCOVERY 32

static BLEScan *scan = nullptr;
static volatile bool scanRunning = false;
static uint32_t lastClearMs = 0;
// discovery mode - when each address was last logged
static uint8_t discoveryMac[MAX_DISCOVERY][6];
static uint32_t discoveryLogged[MAX_DISCOVERY];
static int discoveryCount = 0;

static const char *wheelNames[4] = { "FL", "FR", "RL", "RR" };

static void HexString(const uint8_t *data, size_t length, char *out, size_t outSize)
{
  size_t used = 0;
  for(size_t idx = 0; idx < length && used + 3 < outSize; idx++)
  {
    used += snprintf(out + used, outSize - used, "%02X", data[idx]);
  }
  out[used] = '\0';
}

//
// decode one sensor's manufacturer data. Each sensor brand has its own layout - capture a sensor's
// advertisements with TPMS_FORMAT_LOG_ONLY (or nRF Connect) while changing its pressure, work out
// where pressure, temperature and battery are, then add a TPMS_FORMAT_xx case here.
// Returns false if the data isn't a reading (or the format only logs)
//
static bool DecodeTpms(uint8_t format, const uint8_t *data, size_t length, LinkTpms &reading)
{
  switch(format)
  {
    // case TPMS_FORMAT_xxx:
    //   if(length < n) return false;
    //   reading.pressure = ...;      // 0.1 kPa
    //   reading.temperature = ...;   // 0.1 deg C
    //   reading.battery = ...;       // percent
    //   return true;
    default:
      return false;
  }
}

class ScanCallbacks : public BLEAdvertisedDeviceCallbacks
{
  void onResult(BLEAdvertisedDevice device) override
  {
    // BLE OBD dongle, found by name
    if(obdConfig.transport == LINK_OBD_BLE && !obdConfig.useMac && device.haveName() &&
       strcmp(device.getName().c_str(), obdConfig.name) == 0)
    {
      ObdBleDeviceFound(device.getAddress(), device.getAddressType());
    }
    if(!device.haveManufacturerData())
    {
      return;
    }
    uint8_t *mac = *device.getAddress().getNative();
    auto mfg = device.getManufacturerData();
    const uint8_t *data = (const uint8_t *)mfg.c_str();
    size_t length = mfg.length();
    // configured sensor?
    for(int idx = 0; idx < tpmsCount; idx++)
    {
      if(memcmp(mac, tpmsConfig[idx].mac, 6) != 0)
      {
        continue;
      }
      uint8_t wheel = tpmsConfig[idx].wheel;
      tpmsLastSeen[wheel] = millis();
      LinkTpms reading = {};
      reading.wheel = wheel;
      reading.rssi = (int8_t)device.getRSSI();
      if(DecodeTpms(tpmsConfig[idx].format, data, length, reading))
      {
        QueueFrame(LINK_TPMS, &reading, sizeof(reading), millis());
      }
      else
      {
        char hex[2 * 31 + 1];
        HexString(data, length, hex, sizeof(hex));
        LogToTeensy("TPMS %s %s rssi %d mfg %s", wheelNames[wheel & 3],
                    device.getAddress().toString().c_str(), device.getRSSI(), hex);
      }
      return;
    }
    // discovery mode - nothing configured, log every advertiser (rate limited per address)
    if(tpmsCount == 0)
    {
      int slot = -1;
      for(int idx = 0; idx < discoveryCount; idx++)
      {
        if(memcmp(discoveryMac[idx], mac, 6) == 0)
        {
          slot = idx;
          break;
        }
      }
      if(slot >= 0 && millis() - discoveryLogged[slot] < DISCOVERY_REPEAT_MS)
      {
        return;
      }
      if(slot < 0)
      {
        slot = (discoveryCount < MAX_DISCOVERY) ? discoveryCount++ : (int)(millis() % MAX_DISCOVERY);
        memcpy(discoveryMac[slot], mac, 6);
      }
      discoveryLogged[slot] = millis();
      char hex[2 * 31 + 1];
      HexString(data, length, hex, sizeof(hex));
      LogToTeensy("BLE %s rssi %d name '%s' mfg %s", device.getAddress().toString().c_str(), device.getRSSI(),
                  device.haveName() ? device.getName().c_str() : "", hex);
    }
  }
};

void TpmsStart()
{
  scan = BLEDevice::getScan();
  // wantDuplicates = true - TPMS sensors repeat the same advertisement with new readings
  scan->setAdvertisedDeviceCallbacks(new ScanCallbacks(), true);
  scan->setActiveScan(false);
  scan->setInterval(SCAN_INTERVAL);
  scan->setWindow(SCAN_WINDOW);
  scanRunning = scan->start(0, nullptr, false);   // 0 = scan until stopped, non-blocking
  lastClearMs = millis();
  if(tpmsCount == 0)
  {
    LogToTeensy("TPMS: no sensors configured - discovery mode, logging BLE advertisers");
  }
}

void TpmsService()
{
  if(!scan)
  {
    return;
  }
  if(millis() - lastClearMs > CLEAR_RESULTS_MS)
  {
    lastClearMs = millis();
    scan->clearResults();
  }
  // the OBD task stops the scan while it connects over BLE - restart it afterwards
  if(!obdBleConnecting && !scanRunning)
  {
    scanRunning = scan->start(0, nullptr, false);
  }
}

void TpmsPauseScan()
{
  if(scan)
  {
    scan->stop();
  }
  scanRunning = false;
}
