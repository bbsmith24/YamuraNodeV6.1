//
// OBD-II through an ELM327-compatible Bluetooth dongle
//
#include "Obd.h"
#include "Shared.h"
#include "Tpms.h"
#include <BluetoothSerial.h>
#include <freertos/stream_buffer.h>

#define ELM_PROMPT '>'
#define ELM_TIMEOUT_MS 1000        // normal command
#define ELM_RESET_TIMEOUT_MS 3000  // ATZ
#define ELM_SEARCH_TIMEOUT_MS 8000 // first request after ATSP0 - the ELM327 searches for the protocol
#define RECONNECT_DELAY_MS 5000
#define MAX_NO_REPLY 10            // consecutive requests without a reply before re-initializing

volatile bool obdBleConnecting = false;

//
// transport - the byte stream to and from the dongle
//
class ObdTransport
{
public:
  virtual ~ObdTransport() {}
  virtual bool Connect() = 0;
  virtual bool Connected() = 0;
  virtual void Disconnect() = 0;
  virtual void Write(const char *text) = 0;
  virtual int Read() = 0;           // -1 if nothing waiting
  virtual int8_t Rssi() { return 0; }
};

//
// Bluetooth Classic serial port profile
//
class ClassicTransport : public ObdTransport
{
public:
  bool Connect() override
  {
    if(!started)
    {
      started = serialBt.begin("YamuraBT", true);   // true = master, we connect to the dongle
      if(!started)
      {
        LogToTeensy("OBD: Bluetooth Classic failed to start");
        return false;
      }
    }
    // blocking - this runs in the OBD task
    if(obdConfig.useMac)
    {
      return serialBt.connect(obdConfig.mac);
    }
    return serialBt.connect(String(obdConfig.name));
  }
  bool Connected() override { return serialBt.connected(); }
  void Disconnect() override { serialBt.disconnect(); }
  void Write(const char *text) override { serialBt.print(text); }
  int Read() override { return serialBt.available() ? serialBt.read() : -1; }
private:
  BluetoothSerial serialBt;
  bool started = false;
};

//
// BLE serial service - replies arrive as notifications, commands are written to a characteristic
//
static StreamBufferHandle_t bleRxBuffer = nullptr;
static uint8_t noAddress[6] = { 0, 0, 0, 0, 0, 0 };
static BLEAddress bleAddress(noAddress);
static esp_ble_addr_type_t bleAddressType = BLE_ADDR_TYPE_PUBLIC;
static volatile bool bleAddressKnown = false;

static void BleNotify(BLERemoteCharacteristic *characteristic, uint8_t *data, size_t length, bool isNotify)
{
  if(bleRxBuffer)
  {
    xStreamBufferSend(bleRxBuffer, data, length, 0);
  }
}

class BleTransport : public ObdTransport
{
public:
  bool Connect() override
  {
    if(!bleRxBuffer)
    {
      bleRxBuffer = xStreamBufferCreate(1024, 1);
    }
    if(obdConfig.useMac)
    {
      bleAddress = BLEAddress(obdConfig.mac);
      bleAddressKnown = true;
    }
    if(!bleAddressKnown)
    {
      return false;       // waiting for the scan to see the dongle's name
    }
    if(!client)
    {
      client = BLEDevice::createClient();
    }
    obdBleConnecting = true;
    TpmsPauseScan();
    bool ok = client->connect(bleAddress, bleAddressType);
    obdBleConnecting = false;
    if(!ok)
    {
      return false;
    }
    BLERemoteService *service = client->getService(BLEUUID(obdConfig.bleService));
    if(!service)
    {
      LogToTeensy("OBD: dongle has no service %04X", obdConfig.bleService);
      client->disconnect();
      return false;
    }
    BLERemoteCharacteristic *notifyChar = service->getCharacteristic(BLEUUID(obdConfig.bleNotify));
    writeChar = service->getCharacteristic(BLEUUID(obdConfig.bleWrite));
    if(!notifyChar || !writeChar || !notifyChar->canNotify())
    {
      LogToTeensy("OBD: characteristics %04X / %04X not found", obdConfig.bleNotify, obdConfig.bleWrite);
      client->disconnect();
      return false;
    }
    notifyChar->registerForNotify(BleNotify);
    xStreamBufferReset(bleRxBuffer);
    return true;
  }
  bool Connected() override { return client && client->isConnected(); }
  void Disconnect() override
  {
    if(client)
    {
      client->disconnect();
    }
  }
  void Write(const char *text) override
  {
    if(writeChar)
    {
      writeChar->writeValue((uint8_t *)text, strlen(text), false);
    }
  }
  int Read() override
  {
    uint8_t value;
    return (xStreamBufferReceive(bleRxBuffer, &value, 1, 0) == 1) ? value : -1;
  }
  int8_t Rssi() override { return Connected() ? (int8_t)client->getRssi() : 0; }
private:
  BLEClient *client = nullptr;
  BLERemoteCharacteristic *writeChar = nullptr;
};

void ObdBleDeviceFound(BLEAddress address, esp_ble_addr_type_t addressType)
{
  if(!bleAddressKnown)
  {
    bleAddress = address;
    bleAddressType = addressType;
    bleAddressKnown = true;
    LogToTeensy("OBD: found '%s' at %s", obdConfig.name, address.toString().c_str());
  }
}

//
// ELM327 commands
//
static ObdTransport *transport = nullptr;

// send a command and collect the reply up to the '>' prompt, without spaces or line breaks
// (lines are separated by '|'). Returns false on timeout
static bool ElmCommand(const char *command, String &reply, uint32_t timeoutMs)
{
  while(transport->Read() >= 0)
  {
    // drop anything left over
  }
  transport->Write(command);
  transport->Write("\r");
  reply = "";
  uint32_t start = millis();
  while(millis() - start < timeoutMs)
  {
    int value = transport->Read();
    if(value < 0)
    {
      vTaskDelay(1);
      continue;
    }
    if(value == ELM_PROMPT)
    {
      reply.trim();
      return true;
    }
    if(value == '\r' || value == '\n')
    {
      if(reply.length() && !reply.endsWith("|"))
      {
        reply += '|';
      }
    }
    else if(value != ' ' && value != 0)
    {
      reply += (char)value;
    }
  }
  return false;
}

static bool ElmInit()
{
  String reply;
  const char *setup[] = { "ATE0", "ATL0", "ATS0", "ATH0", "ATSP0" };
  if(!ElmCommand("ATZ", reply, ELM_RESET_TIMEOUT_MS))
  {
    LogToTeensy("OBD: no reply to ATZ");
    return false;
  }
  LogToTeensy("OBD: %s", reply.c_str());
  for(const char *command : setup)
  {
    if(!ElmCommand(command, reply, ELM_TIMEOUT_MS) || reply.indexOf("OK") < 0)
    {
      LogToTeensy("OBD: %s failed (%s)", command, reply.c_str());
      return false;
    }
  }
  // first request - the ELM327 searches for the car's protocol
  if(!ElmCommand("0100", reply, ELM_SEARCH_TIMEOUT_MS) || reply.indexOf("4100") < 0)
  {
    LogToTeensy("OBD: car not answering (%s) - ignition on?", reply.c_str());
    return false;
  }
  return true;
}

static int HexValue(char value)
{
  if(value >= '0' && value <= '9') return value - '0';
  if(value >= 'A' && value <= 'F') return value - 'A' + 10;
  if(value >= 'a' && value <= 'f') return value - 'a' + 10;
  return -1;
}

// request one PID and queue the reply. Returns true if the car answered
static bool PollPid(const LinkCfgPid &pid)
{
  char command[8];
  snprintf(command, sizeof(command), "%02X%02X", pid.mode, pid.pid);
  String reply;
  obdRequestCount++;
  if(!ElmCommand(command, reply, ELM_TIMEOUT_MS))
  {
    return false;
  }
  uint32_t receivedMs = millis();
  // reply is "41" + PID + data, e.g. "410C1AF8"; with several ECUs answering, take the first
  char expect[5];
  snprintf(expect, sizeof(expect), "%02X%02X", pid.mode + 0x40, pid.pid);
  int at = reply.indexOf(expect);
  if(at < 0)
  {
    return false;
  }
  LinkObd obd = {};
  obd.mode = pid.mode;
  obd.pid = pid.pid;
  for(int idx = at + 4; idx + 1 < (int)reply.length() && obd.byteCount < 4; idx += 2)
  {
    int high = HexValue(reply[idx]);
    int low = HexValue(reply[idx + 1]);
    if(high < 0 || low < 0)
    {
      break;
    }
    obd.data[obd.byteCount++] = (uint8_t)((high << 4) | low);
  }
  if(obd.byteCount == 0)
  {
    return false;
  }
  obdReplyCount++;
  QueueFrame(LINK_OBD, &obd, sizeof(obd), receivedMs);
  return true;
}

//
// OBD task - connect, initialize, poll; start over if the link drops or the car stops answering
//
static void ObdTask(void *parameter)
{
  uint32_t lastRequest[MAX_PIDS] = {};
  while(true)
  {
    obdState = LINK_OBD_STATE_SEARCHING;
    obdRssi = 0;
    if(!transport->Connect())
    {
      vTaskDelay(pdMS_TO_TICKS(RECONNECT_DELAY_MS));
      continue;
    }
    LogToTeensy("OBD: connected to '%s'", obdConfig.name);
    obdState = LINK_OBD_STATE_INIT;
    if(!ElmInit())
    {
      obdState = LINK_OBD_STATE_NO_REPLY;
      transport->Disconnect();
      vTaskDelay(pdMS_TO_TICKS(RECONNECT_DELAY_MS));
      continue;
    }
    obdState = LINK_OBD_STATE_POLLING;
    int noReply = 0;
    while(transport->Connected() && noReply < MAX_NO_REPLY)
    {
      // request the PID that is most overdue
      int next = -1;
      uint32_t mostOverdue = 0;
      uint32_t now = millis();
      for(int idx = 0; idx < pidCount; idx++)
      {
        uint32_t since = now - lastRequest[idx];
        if(since >= pidConfig[idx].intervalMs && since - pidConfig[idx].intervalMs >= mostOverdue)
        {
          mostOverdue = since - pidConfig[idx].intervalMs;
          next = idx;
        }
      }
      if(next < 0)
      {
        vTaskDelay(pdMS_TO_TICKS(5));
        continue;
      }
      lastRequest[next] = now;
      noReply = PollPid(pidConfig[next]) ? 0 : noReply + 1;
      obdRssi = transport->Rssi();
    }
    LogToTeensy("OBD: %s", transport->Connected() ? "car stopped answering" : "disconnected");
    obdState = transport->Connected() ? LINK_OBD_STATE_NO_REPLY : LINK_OBD_STATE_SEARCHING;
    transport->Disconnect();
    vTaskDelay(pdMS_TO_TICKS(RECONNECT_DELAY_MS));
  }
}

void ObdStart()
{
  if(obdConfig.transport == LINK_OBD_CLASSIC)
  {
    transport = new ClassicTransport();
  }
  else if(obdConfig.transport == LINK_OBD_BLE)
  {
    transport = new BleTransport();
  }
  else
  {
    obdState = LINK_OBD_STATE_OFF;
    return;
  }
  if(pidCount == 0)
  {
    LogToTeensy("OBD: no PIDs configured");
  }
  xTaskCreatePinnedToCore(ObdTask, "obd", 8192, nullptr, 1, nullptr, 1);
}
