#ifndef BT_TPMS_H
#define BT_TPMS_H
//
// BLE scan: TPMS sensor advertisements, discovery logging, and finding a BLE OBD dongle by name
//
void TpmsStart();
void TpmsService();   // call from loop() - restarts the scan after a pause, clears old results
void TpmsPauseScan(); // stop scanning while the OBD task connects over BLE - TpmsService() restarts it

#endif
