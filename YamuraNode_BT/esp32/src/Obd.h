#ifndef BT_OBD_H
#define BT_OBD_H
//
// OBD-II through an ELM327-compatible Bluetooth dongle, in its own FreeRTOS task:
// connect (Classic or BLE) -> initialize the ELM327 -> poll the configured PIDs -> queue LINK_OBD frames
//
#include <Arduino.h>
#include <BLEDevice.h>

void ObdStart();
// the BLE scan (Tpms.cpp) reports the dongle's address when it sees the configured name
void ObdBleDeviceFound(BLEAddress address, esp_ble_addr_type_t addressType);
// true while connecting over BLE - the scan pauses then, Bluedroid connects more reliably without it
extern volatile bool obdBleConnecting;

#endif
