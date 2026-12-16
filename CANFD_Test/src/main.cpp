// CANFD_Test - simple CAN FD send and receive test for two Teensy 4.1s
// Teensy 4.1/CAN FD (CAN3, pins 30 RX / 31 TX), same bus settings as the YamuraLog hub and nodes
//
// Brian B. Smith
// Part of the YamuraLog project
//
// Set NODE_ID below to a different number for each board, flash both, connect each one's CAN3 pins
// through its transceiver, join the two transceivers' CANH-CANH and CANL-CANL (120 ohm termination
// at each end), and open a serial monitor on each. Each board sends a 64 byte CAN FD frame every
// SEND_INTERVAL_MS and checks every frame it receives from the other one. Once a second each prints
// a status line (counts are for that second):
//
//   1000  node 1  id 0x601 FD  send on  print off  sent 100  TX busy 0  recv 100 from node 2  lost 0  bad 0
//         error active (OK)  TX err 0  RX err 0  errors: none
//
// What the numbers say:
//   sent ~100 here, recv ~100 on the other board, no errors       - the link works in that direction
//   TX busy ~100, sent 0 (after the first 2, one per TX mailbox)  - this board's frames are never ACKed:
//        no other node on the bus, or this board's transmit path (CTX pin, transceiver standby/Rs, 3.3 V)
//   recv 0 here while the other board's sent climbs               - nothing reaches this board's RX pin,
//        or its transceiver isn't driving CRX (standby, power)
//   BIT0/BIT1/ACK errors, error passive or BUS OFF               - this board can't drive the bus as it
//        sends (CANH/CANL swapped or open, missing termination, transceiver fault)
//   FD-xxx errors only, classic mode (C) works                   - data phase problem: bit rate or timing
//   lost > 0                                                      - frames went missing between two good ones
//   bad > 0                                                       - frame arrived with the wrong contents
//
// Serial keys (each key the board receives is echoed, so you can tell whether keys get through):
//   S  start/stop sending            C  CAN FD 64 bytes <-> classic CAN 8 bytes
//   V  print every frame sent, failed and received
//   R  reset the counters            M  mailbox status          H  help
//
#include <FlexCAN_T4.h>

// ===== change for each board =====
#define NODE_ID 2                  // 0-255, different on each board - shown on every line, sets the CAN id

// bus settings - match the hub and nodes (YamuraHubV6.1 main.h)
#define ARB_BAUD 500000
#define FD_BAUD  500000
#define SEND_INTERVAL_MS 10        // 100 frames a second, like the nodes
#define STATUS_INTERVAL_MS 1000
#define TEST_ID_BASE 0x600         // not used by any YamuraLog node (nodes 0x10-0xBF, hellos 0x700-0x7FF)
// transceiver standby (Rs/S) pin, if it is wired to the Teensy: held LOW = normal mode. -1 = not wired
#define STANDBY_PIN -1
#define LED_PIN 13

#if (NODE_ID < 0) || (NODE_ID > 255)
  #error "NODE_ID must be 0-255"
#endif

FlexCAN_T4FD<CAN3, RX_SIZE_256, TX_SIZE_16> canFD;  // can3 port
CANFD_timings_t config;

const uint32_t myId = TEST_ID_BASE + NODE_ID;   // this board's CAN id
uint32_t myBoard = 0;         // low 24 bits of this board's MAC address - tells two boards apart even with the same NODE_ID
bool sending = true;
bool fdMode = true;           // true = 64 byte CAN FD frames with bit rate switch, false = classic 8 byte frames
bool verbose = false;

// counters, cleared each second except where noted
uint32_t sentOk = 0;          // frames handed to a TX mailbox
uint32_t txBusy = 0;          // no free TX mailbox - earlier frames still waiting for an ACK
uint32_t received = 0;        // frames received from the other board
uint32_t lost = 0;            // gaps in the other board's sequence numbers
uint32_t bad = 0;             // frames with the wrong contents
uint32_t sendSeq = 0;         // never cleared
// last board heard from (never cleared, except by R) and its next expected sequence number
bool havePeer = false;
uint8_t peerNode = 0;
uint32_t peerBoard = 0;
uint32_t peerNextSeq = 0;
uint32_t lastSendMs = 0;
uint32_t lastStatusMs = 0;

// controller error flags (ESR1) - they clear when read, so they're collected every pass
struct ErrorType { uint8_t bit; const char *name; };
const ErrorType errorTypes[] =
{
  {10, "STUFF"}, {11, "FORM"}, {12, "CRC"}, {13, "ACK"}, {14, "BIT0"}, {15, "BIT1"},
  {26, "FD-STUFF"}, {27, "FD-FORM"}, {28, "FD-CRC"}, {30, "FD-BIT0"}, {31, "FD-BIT1"},
  {21, "OVERRUN"},
};
#define ERROR_TYPE_COUNT (sizeof(errorTypes) / sizeof(errorTypes[0]))
uint32_t errorCounts[ERROR_TYPE_COUNT] = {0};
#define ESR1_ERROVR (1UL << 21)

void SendFrame();
void CheckFrame(const CANFD_message_t &msg);
void HandleKey(char c);
uint32_t CollectErrors();
void PrintStatus();
void PrintHelp();
uint8_t PatternByte(uint32_t seq, int idx) { return (uint8_t)(seq * 7 + idx); }
void PutU32(uint8_t *buf, uint32_t value) { memcpy(buf, &value, 4); }
uint32_t GetU32(const uint8_t *buf) { uint32_t value; memcpy(&value, buf, 4); return value; }

void setup()
{
  pinMode(LED_PIN, OUTPUT);
  #if STANDBY_PIN >= 0
    pinMode(STANDBY_PIN, OUTPUT);
    digitalWrite(STANDBY_PIN, LOW);   // transceiver in normal (not standby) mode
  #endif
  Serial.begin(115200);
  uint32_t waitStart = millis();
  while (!Serial && (millis() - waitStart < 3000)) {}   // give the serial monitor a moment, don't need it

  myBoard = HW_OCOTP_MAC0 & 0xFFFFFF;

  canFD.begin();
  config.clock = CLK_24MHz;
  config.baudrate = ARB_BAUD;
  config.baudrateFD = FD_BAUD;
  config.propdelay = 190;
  config.bus_length = 1;
  config.sample = 75;
  canFD.setRegions(64);
  canFD.setBaudRateAdvanced(config, 1, 1, TX);
  // receive everything in mailboxes 0-11 (setRegions(64) gives 14: 0-11 receive, 12-13 transmit).
  // No mailbox interrupts - loop() polls with read()
  for (int mb = 0; mb <= 11; mb++)
  {
    canFD.setMB((FLEXCAN_MAILBOX)mb, RX, STD);
  }
  canFD.setMBFilter(ACCEPT_ALL);

  Serial.println("CANFD_Test - CAN FD send/receive test (CAN3, pins 30 RX / 31 TX)");
  Serial.printf("%lu\tnode %d\tboard 0x%06lX, id 0x%03lX, %lu / %lu bit/s\n", (unsigned long)millis(), NODE_ID,
                (unsigned long)myBoard, (unsigned long)myId, (unsigned long)ARB_BAUD, (unsigned long)FD_BAUD);
  PrintHelp();
  lastSendMs = millis();
  lastStatusMs = millis();
}

void loop()
{
  uint32_t now = millis();
  if (sending && (now - lastSendMs >= SEND_INTERVAL_MS))
  {
    lastSendMs += SEND_INTERVAL_MS;
    if (now - lastSendMs >= SEND_INTERVAL_MS)
    {
      lastSendMs = now;   // fell behind (serial output) - don't burst to catch up
    }
    SendFrame();
  }

  CANFD_message_t msg;
  while (canFD.read(msg))
  {
    CheckFrame(msg);
  }

  CollectErrors();

  if (now - lastStatusMs >= STATUS_INTERVAL_MS)
  {
    lastStatusMs = now;
    PrintStatus();
  }

  while (Serial.available())
  {
    HandleKey((char)Serial.read());
  }
}
//
// serial keys - every key is echoed first, so a key that seems to do nothing can be told apart
// from one that never arrived (no "key" line)
//
void HandleKey(char c)
{
  if (c == '\r' || c == '\n' || c == ' ')
  {
    return;   // line endings from monitors that send a line at a time
  }
  Serial.printf("%lu\tnode %d\tkey '%c': ", (unsigned long)millis(), NODE_ID, c);
  switch (toupper(c))
  {
    case 'S':
      sending = !sending;
      lastSendMs = millis();
      Serial.println(sending ? "sending ON" : "sending OFF");
      break;
    case 'C':
      fdMode = !fdMode;
      Serial.println(fdMode ? "CAN FD 64 byte frames" : "classic CAN 8 byte frames");
      break;
    case 'V':
      verbose = !verbose;
      Serial.println(verbose ? "printing every frame ON" : "printing every frame OFF");
      break;
    case 'M':
      // every mailbox's state - shows whether received frames are sitting in RX mailboxes unread
      Serial.println("mailbox status:");
      canFD.mailboxStatus();
      break;
    case 'R':
      sentOk = txBusy = received = lost = bad = 0;
      memset(errorCounts, 0, sizeof(errorCounts));
      havePeer = false;
      Serial.println("counters reset");
      break;
    default:
      Serial.println("not a command");
      PrintHelp();
      break;
  }
}
//
// frame contents: byte 0 sender's NODE_ID, 1-3 sender's board number, 4-7 sequence number,
// FD only: 8-11 sender's millis(), the rest a pattern computed from the sequence number so the
// receiver can check every byte
//
void SendFrame()
{
  CANFD_message_t msg;
  msg.id = myId;
  msg.seq = 0;            // fail rather than queue when no TX mailbox is free - that's the TX busy count
  msg.edl = fdMode;
  msg.brs = fdMode;
  msg.len = fdMode ? 64 : 8;
  PutU32(&msg.buf[0], ((uint32_t)myBoard << 8) | NODE_ID);
  PutU32(&msg.buf[4], sendSeq);
  if (fdMode)
  {
    PutU32(&msg.buf[8], millis());
    for (int idx = 12; idx < msg.len; idx++)
    {
      msg.buf[idx] = PatternByte(sendSeq, idx);
    }
  }
  if (canFD.write(msg))
  {
    sentOk++;
    if (verbose)
    {
      Serial.printf("%lu\tnode %d\tTX id 0x%03lX %s len %d seq %lu\n", (unsigned long)millis(), NODE_ID,
                    (unsigned long)myId, fdMode ? "FD+BRS" : "classic", msg.len, (unsigned long)sendSeq);
    }
    sendSeq++;
  }
  else
  {
    txBusy++;
    if (verbose)
    {
      Serial.printf("%lu\tnode %d\tTX FAILED seq %lu - both TX mailboxes still waiting for an ACK\n",
                    (unsigned long)millis(), NODE_ID, (unsigned long)sendSeq);
    }
  }
}
//
// check a received frame: from the other board, sequence follows on, pattern intact
//
void CheckFrame(const CANFD_message_t &msg)
{
  digitalToggle(LED_PIN);
  if (msg.len < 8)
  {
    bad++;
    if (verbose)
    {
      Serial.printf("%lu\tnode %d\tRX id 0x%03lX len %d - too short for a test frame\n", (unsigned long)millis(),
                    NODE_ID, (unsigned long)msg.id, msg.len);
    }
    return;
  }
  uint32_t word0 = GetU32(&msg.buf[0]);
  uint8_t node = word0 & 0xFF;
  uint32_t board = word0 >> 8;
  uint32_t seq = GetU32(&msg.buf[4]);
  if (msg.id == myId)
  {
    Serial.printf("%lu\tnode %d\tthe other board also has NODE_ID %d (CAN id 0x%03lX) - give it a different NODE_ID\n",
                  (unsigned long)millis(), NODE_ID, node, (unsigned long)myId);
  }
  bool ok = true;
  for (int idx = 12; idx < msg.len; idx++)
  {
    if (msg.buf[idx] != PatternByte(seq, idx))
    {
      ok = false;
      break;
    }
  }
  if (!ok)
  {
    bad++;
  }
  // a new board, or the other board restarted/reset - start following its sequence again
  if (!havePeer || node != peerNode || board != peerBoard || seq < peerNextSeq)
  {
    havePeer = true;
    peerNode = node;
    peerBoard = board;
  }
  else if (seq > peerNextSeq)
  {
    lost += seq - peerNextSeq;
  }
  peerNextSeq = seq + 1;
  received++;
  if (verbose)
  {
    Serial.printf("%lu\tnode %d\tRX id 0x%03lX %s len %d seq %lu from node %d%s\n", (unsigned long)millis(), NODE_ID,
                  (unsigned long)msg.id, msg.edl ? (msg.brs ? "FD+BRS" : "FD") : "classic", msg.len,
                  (unsigned long)seq, node, ok ? "" : "  BAD CONTENTS");
  }
}
//
// read ESR1 (which clears its error flags) and count each error type flagged. The overrun flag stays
// set until a 1 is written to it, so it's cleared here
//
uint32_t CollectErrors()
{
  uint32_t esr1 = FLEXCANb_ESR1(CAN3);
  if (esr1 & ESR1_ERROVR)
  {
    FLEXCANb_ESR1(CAN3) = ESR1_ERROVR;
  }
  for (uint32_t idx = 0; idx < ERROR_TYPE_COUNT; idx++)
  {
    if (esr1 & (1UL << errorTypes[idx].bit))
    {
      errorCounts[idx]++;
    }
  }
  return esr1;
}

void PrintStatus()
{
  uint32_t esr1 = CollectErrors();
  uint32_t ecr = FLEXCANb_ECR(CAN3);
  const char *state;
  switch ((esr1 >> 4) & 3)   // fault confinement state
  {
    case 0:  state = "error active (OK)"; break;
    case 1:  state = "ERROR PASSIVE";     break;
    default: state = "BUS OFF";           break;
  }
  char peer[16] = "";
  if (havePeer)
  {
    snprintf(peer, sizeof(peer), " from node %d", peerNode);
  }
  char line[384];
  int pos = snprintf(line, sizeof(line),
                     "%lu\tnode %d\tid 0x%03lX %s\tsend %s\tprint %s\tsent %lu\tTX busy %lu\trecv %lu%s\tlost %lu\tbad %lu\t%s\tTX err %lu\tRX err %lu\terrors:",
                     (unsigned long)millis(), NODE_ID, (unsigned long)myId, fdMode ? "FD" : "classic",
                     sending ? "on" : "OFF", verbose ? "ON" : "off",
                     (unsigned long)sentOk, (unsigned long)txBusy, (unsigned long)received, peer,
                     (unsigned long)lost, (unsigned long)bad, state,
                     (unsigned long)(ecr & 0xFF), (unsigned long)((ecr >> 8) & 0xFF));
  uint32_t total = 0;
  for (uint32_t idx = 0; idx < ERROR_TYPE_COUNT; idx++)
  {
    if (errorCounts[idx] > 0 && pos < (int)sizeof(line))
    {
      pos += snprintf(&line[pos], sizeof(line) - pos, " %s %lu", errorTypes[idx].name, (unsigned long)errorCounts[idx]);
      total += errorCounts[idx];
    }
    errorCounts[idx] = 0;
  }
  if (total == 0 && pos < (int)sizeof(line))
  {
    snprintf(&line[pos], sizeof(line) - pos, " none");
  }
  Serial.println(line);
  sentOk = txBusy = received = lost = bad = 0;
}

void PrintHelp()
{
  Serial.printf("%lu\tnode %d\tkeys: S send on/off, C FD/classic, V print every frame, R reset, M mailboxes, H help\n",
                (unsigned long)millis(), NODE_ID);
}
