// MacroPedal board adapter for the Seeed XIAO nRF52840.
//
// This sketch is deliberately thin. It reads the Pedal and feeds timestamped
// edges and ticks into the portable Controller core (src/core). It sends the
// core's reports over Bluefruit BLE HID, carries configuration commands over
// USB serial, and keeps the core's configuration in LittleFS. All behaviour
// lives in the core, which is tested on the host (see firmware/test).
//
// USB serial protocol: one command per line, one reply line per command
// (OK ... or ERR <code> <message>). Lines starting with '#' are diagnostics
// and are not replies.
//
// BLE configuration service: the same commands and replies, carried over a
// custom GATT service as length-prefixed messages split into chunks (see
// docs/configuration-protocol.md and src/core/ChunkFramer.h). Writes arrive
// on the Bluefruit callback task; they are queued and run here, in loop(),
// like USB commands, so the core is only ever used from one task.
//
// Power: the core asks for Sleep after the Idle Timeout. Sleep is the
// nRF52840's System OFF, woken by the Pedal pin; waking restarts the sketch
// from setup(), where the still-held waking press is handed to the core as
// the starting Pedal level, so it is dropped. Sleep is declined while USB
// power is present, so the Configurator's serial port is never cut off.

#include <bluefruit.h>
#include <InternalFileSystem.h>
#include <nrf_soc.h>  // sd_rand_application_vector_get

#include <vector>

#include "src/core/ChunkFramer.h"
#include "src/core/Controller.h"
#include "src/core/LineFramer.h"

using namespace Adafruit_LittleFS_Namespace;
using macropedal::ChunkFramer;
using macropedal::Controller;
using macropedal::ControllerOutput;
using macropedal::KeyboardReport;
using macropedal::LineFramer;
using macropedal::RandomSource;
using macropedal::XorShiftRandom;

// The Pedal switches D0 to GND; the internal pull-up holds it high otherwise.
const int PEDAL_PIN = D0;

// The configuration is written to a temporary file, then renamed over the
// real one (LittleFS renames atomically). A temporary file found at boot is
// therefore newer than the real one, if it is complete.
const char* CONFIG_FILE = "/config.bin";
const char* CONFIG_TEMP_FILE = "/config.tmp";
// The prototype firmware's "MODIFIER,key" file, migrated on first boot.
const char* LEGACY_CONFIG_FILE = "/macro_config.txt";

// Battery sense on the XIAO nRF52840: the battery reaches the ADC on P0.31
// (AIN7) through a divider, enabled by driving P0.14 LOW. Seeed warns that
// P0.14 HIGH can put about 3.6 V on P0.31 (its limit) while charging, so the
// enable pin is held LOW at all times. The divider then draws a few uA,
// including in Sleep. Macro names are from the Seeed nRF52 (Adafruit-based)
// variant; the numbers are the same pins as Arduino indexes.
#ifdef PIN_VBAT
const int BATTERY_SENSE_PIN = PIN_VBAT;
#else
const int BATTERY_SENSE_PIN = 32;  // P0.31
#endif
#if defined(VBAT_ENABLE)
const int BATTERY_ENABLE_PIN = VBAT_ENABLE;
#elif defined(PIN_VBAT_ENABLE)
const int BATTERY_ENABLE_PIN = PIN_VBAT_ENABLE;
#else
const int BATTERY_ENABLE_PIN = 14;  // P0.14
#endif
// Divider: 1 Mohm from the battery, 510 kohm to the enable pin, so the ADC
// sees 510 / 1510 of the battery voltage.
const uint32_t BATTERY_DIVIDER_TOP_KOHM = 1000;
const uint32_t BATTERY_DIVIDER_BOTTOM_KOHM = 510;
// The internal 2.4 V reference covers a full 4.2 V cell (1.42 V at the pin).
const uint32_t ADC_REFERENCE_MV = 2400;
const uint32_t ADC_FULL_SCALE = 4096;  // 12-bit
const uint32_t BATTERY_SAMPLE_INTERVAL_MS = 60000;

// Low-power connection parameters. Keystrokes still go out at the next
// connection event (7.5 to 15 ms); with nothing to send, slave latency lets
// the Controller skip up to 30 events (about 0.5 s) to save power. Units:
// interval 1.25 ms, supervision timeout 10 ms. The timeout must exceed
// (1 + latency) x interval x 2 = 930 ms.
const uint16_t CONN_INTERVAL_MIN = 6;
const uint16_t CONN_INTERVAL_MAX = 12;
const uint16_t CONN_SLAVE_LATENCY = 30;
const uint16_t CONN_SUPERVISION_TIMEOUT = 400;

// Configuration service UUIDs (random, MacroPedal's own), in the little-endian
// byte order Bluefruit takes. Keep in step with docs/configuration-protocol.md.
// Service 979b09a5-916e-47ea-98fe-139533006b52
const uint8_t CONFIG_SERVICE_UUID[16] = {
    0x52, 0x6B, 0x00, 0x33, 0x95, 0x13, 0xFE, 0x98,
    0xEA, 0x47, 0x6E, 0x91, 0xA5, 0x09, 0x9B, 0x97};
// Command characteristic (the host writes) 5d64ef6b-eb4e-44a2-a818-e85625bfe0c3
const uint8_t CONFIG_COMMAND_UUID[16] = {
    0xC3, 0xE0, 0xBF, 0x25, 0x56, 0xE8, 0x18, 0xA8,
    0xA2, 0x44, 0x4E, 0xEB, 0x6B, 0xEF, 0x64, 0x5D};
// Reply characteristic (the Controller notifies)
// 6ac8bfea-67a3-4911-a4b9-e248c6b6ee18
const uint8_t CONFIG_REPLY_UUID[16] = {
    0x18, 0xEE, 0xB6, 0xC6, 0x48, 0xE2, 0xB9, 0xA4,
    0x11, 0x49, 0xA3, 0x67, 0xEA, 0xBF, 0xC8, 0x6A};

// The largest ATT MTU offered (BANDWIDTH_MAX); a chunk is at most MTU - 3.
const uint16_t BLE_MAX_MTU = 247;
const uint16_t BLE_MAX_CHUNK = BLE_MAX_MTU - 3;
// Received chunk bytes waiting for loop(). Writes without response have no
// flow control, so allow two of the largest commands before giving up.
const size_t BLE_INBOX_CAPACITY = 2 * (Controller::kMaxCommandLength + 2);
// While configuration traffic flows, slave latency is turned off so writes
// aren't held up for up to half a second each; it returns this long after
// the last one.
const uint32_t CONFIG_FAST_LINK_HOLD_MS = 5000;
// Before FORGET drops the link, time for its queued OK notification to go
// out (many connection events at 7.5 to 15 ms).
const uint32_t FORGET_REPLY_DRAIN_MS = 300;

BLEDis bledis;
BLEHidAdafruit blehid;
BLEBas blebas;
BLEService configService(CONFIG_SERVICE_UUID);
BLECharacteristic configCommand(CONFIG_COMMAND_UUID);
BLECharacteristic configReply(CONFIG_REPLY_UUID);

// Command chunk bytes written by the host, handed from the Bluefruit callback
// task to loop() under a mutex.
class BleInbox {
 public:
  struct Batch {
    std::vector<uint8_t> bytes;  // intact, in order, up to any overrun
    uint16_t connHandle;
    bool overrun;      // chunks after `bytes` were lost
    bool linkDropped;  // the link went down since the last batch
  };

  void begin() { mutex_ = xSemaphoreCreateMutex(); }

  // Callback task. After an overrun, later chunks are dropped too until
  // loop() has taken the batch, so the bytes it gets are never torn.
  void chunkWritten(uint16_t connHandle, const uint8_t* data, uint16_t length) {
    xSemaphoreTake(mutex_, portMAX_DELAY);
    if (overrun_ || bytes_.size() + length > BLE_INBOX_CAPACITY) {
      overrun_ = true;
    } else {
      bytes_.insert(bytes_.end(), data, data + length);
    }
    connHandle_ = connHandle;
    xSemaphoreGive(mutex_);
  }

  // Callback task.
  void linkDropped() {
    xSemaphoreTake(mutex_, portMAX_DELAY);
    bytes_.clear();
    overrun_ = false;
    linkDropped_ = true;
    xSemaphoreGive(mutex_);
  }

  // loop().
  Batch take() {
    Batch batch;
    xSemaphoreTake(mutex_, portMAX_DELAY);
    batch.bytes.swap(bytes_);
    batch.connHandle = connHandle_;
    batch.overrun = overrun_;
    batch.linkDropped = linkDropped_;
    overrun_ = false;
    linkDropped_ = false;
    xSemaphoreGive(mutex_);
    return batch;
  }

 private:
  SemaphoreHandle_t mutex_ = nullptr;
  std::vector<uint8_t> bytes_;
  uint16_t connHandle_ = BLE_CONN_HANDLE_INVALID;
  bool overrun_ = false;
  bool linkDropped_ = false;
};

BleInbox bleInbox;

// FORGET ran; the bonds are cleared once its reply has been sent.
bool forgetPending = false;

// True while the USB port has power (a computer or charger is attached).
bool usbPowered() {
  uint32_t status = 0;
  sd_power_usbregstatus_get(&status);
  return (status & POWER_USBREGSTATUS_VBUSDETECT_Msk) != 0;
}

#ifdef LED_STATE_ON
const int LED_ON_LEVEL = LED_STATE_ON;
#else
const int LED_ON_LEVEL = LOW;  // the XIAO's LEDs are active-low
#endif
const int LED_OFF_LEVEL = !LED_ON_LEVEL;

// Blinks the green LED a Profile's number of times after a Profile Cycle,
// from loop(), without blocking. Green, because Bluefruit drives the blue
// LED to show the connection.
class ProfileBlinker {
 public:
  static const uint32_t ON_MS = 200;
  static const uint32_t OFF_MS = 300;

  void begin() {
    pinMode(LED_GREEN, OUTPUT);
    digitalWrite(LED_GREEN, LED_OFF_LEVEL);
  }

  // Starts over, cutting short any blink in progress.
  void start(uint8_t count, uint32_t now) {
    remaining_ = count;
    lit_ = false;
    nextMs_ = now;
    digitalWrite(LED_GREEN, LED_OFF_LEVEL);
  }

  void update(uint32_t now) {
    if (!lit_ && remaining_ == 0) return;
    if (static_cast<int32_t>(now - nextMs_) < 0) return;
    if (lit_) {
      lit_ = false;
      digitalWrite(LED_GREEN, LED_OFF_LEVEL);
      nextMs_ = now + OFF_MS;
    } else {
      --remaining_;
      lit_ = true;
      digitalWrite(LED_GREEN, LED_ON_LEVEL);
      nextMs_ = now + ON_MS;
    }
  }

 private:
  uint8_t remaining_ = 0;  // blinks not yet started
  bool lit_ = false;
  uint32_t nextMs_ = 0;
};

ProfileBlinker profileBlinker;

void turnOffLeds() {
  Bluefruit.autoConnLed(false);
  const int off = LED_OFF_LEVEL;
  const int leds[] = {LED_RED, LED_GREEN, LED_BLUE};
  for (int led : leds) {
    pinMode(led, OUTPUT);
    digitalWrite(led, off);
  }
}

// System OFF until the Pedal pulls its pin LOW. Never returns: waking resets
// the Controller. GPIO levels are kept in System OFF, so the LEDs are turned
// off first and the battery enable pin stays LOW.
void enterSleep() {
  Serial.println("# Sleep");
  Serial.flush();
  Bluefruit.Advertising.restartOnDisconnect(false);
  Bluefruit.Advertising.stop();
  if (Bluefruit.connected()) {
    // Tell the computer, rather than leaving it to time the link out.
    Bluefruit.disconnect(Bluefruit.connHandle());
    for (int i = 0; i < 50 && Bluefruit.connected(); ++i) delay(10);
  }
  turnOffLeds();
  systemOff(PEDAL_PIN, LOW);
}

bool readFile(const char* path, std::vector<uint8_t>& out) {
  File file(path, FILE_O_READ, InternalFS);
  if (!file) return false;
  out.resize(file.size());
  const int read = out.empty() ? 0 : file.read(out.data(), out.size());
  file.close();
  return read == static_cast<int>(out.size());
}

class BoardOutput : public ControllerOutput {
 public:
  void sendKeyboardReport(const KeyboardReport& report) override {
    if (!Bluefruit.connected()) {
      Serial.println("# HID not connected; report dropped");
      return;
    }
    uint8_t keys[6];
    memcpy(keys, report.keys, sizeof(keys));
    blehid.keyboardReport(report.modifiers, keys);
  }

  // Media Keys. BLEHidAdafruit's report map has always carried a consumer
  // control report (alongside keyboard and mouse), so using it does not
  // change the HID descriptor.
  void sendConsumerReport(uint16_t usage) override {
    if (!Bluefruit.connected()) {
      Serial.println("# HID not connected; consumer report dropped");
      return;
    }
    blehid.consumerReport(usage);
  }

  bool saveConfig(const uint8_t* data, size_t length) override {
    // FILE_O_WRITE appends, so start from an empty file.
    InternalFS.remove(CONFIG_TEMP_FILE);
    File file(CONFIG_TEMP_FILE, FILE_O_WRITE, InternalFS);
    if (!file) return false;
    const size_t written = file.write(data, length);
    file.close();
    return written == length && InternalFS.rename(CONFIG_TEMP_FILE, CONFIG_FILE);
  }

  bool requestSleep() override {
    if (usbPowered()) return false;  // the core asks again on later ticks
    enterSleep();
    return true;  // not reached
  }

  void reportBatteryLevel(uint8_t percent) override {
    // Updates the Battery Level characteristic, notifying a subscribed host.
    blebas.write(percent);
  }

  void forgetPairing() override { forgetPending = true; }

  void blinkProfileNumber(uint8_t number) override {
    Serial.print("# Profile Cycle: Profile ");
    Serial.println(number);
    profileBlinker.start(number, millis());
  }
};

// Random numbers for Pause variation, from the nRF52840's hardware RNG. The
// SoftDevice owns the RNG peripheral, so the bytes come from its pool. When
// the pool is empty, a xorshift generator reseeded from the last hardware
// value fills in. The core only asks while a Sequence plays, from loop(), so
// the SoftDevice is always enabled by then.
class HardwareRandom : public RandomSource {
 public:
  uint32_t next() override {
    uint32_t fresh = 0;
    if (sd_rand_application_vector_get(reinterpret_cast<uint8_t*>(&fresh),
                                       sizeof(fresh)) == NRF_SUCCESS) {
      fallback_ = XorShiftRandom(fresh);
      return fresh;
    }
    return fallback_.next();
  }

 private:
  XorShiftRandom fallback_{0x4D50u};
};

BoardOutput boardOutput;
HardwareRandom boardRandom;
Controller controller(boardOutput, boardRandom);
LineFramer usbCommands(Controller::kMaxCommandLength);
ChunkFramer bleCommands(Controller::kMaxCommandLength);
// loop()'s view of the BLE configuration link.
struct ConfigLink {
  uint16_t connHandle = BLE_CONN_HANDLE_INVALID;  // where commands last came
  bool fast = false;           // slave latency turned off for them
  uint32_t lastTrafficMs = 0;  // when the last command bytes arrived
  bool resyncing = false;      // after an overrun: discarding until quiet
};
ConfigLink configLink;

bool lastPedalDown = false;
uint32_t lastBatterySampleMs = 0;

uint16_t readBatteryMillivolts() {
  uint32_t total = 0;
  const int kSamples = 8;
  for (int i = 0; i < kSamples; ++i) total += analogRead(BATTERY_SENSE_PIN);
  const uint32_t raw = total / kSamples;
  const uint32_t pinMv = raw * ADC_REFERENCE_MV / ADC_FULL_SCALE;
  return static_cast<uint16_t>(
      pinMv * (BATTERY_DIVIDER_TOP_KOHM + BATTERY_DIVIDER_BOTTOM_KOHM) /
      BATTERY_DIVIDER_BOTTOM_KOHM);
}

void sampleBattery(uint32_t now) {
  lastBatterySampleMs = now;
  controller.batteryMeasured(readBatteryMillivolts());
}

void setupBatterySense() {
  pinMode(BATTERY_ENABLE_PIN, OUTPUT);
  digitalWrite(BATTERY_ENABLE_PIN, LOW);
  analogReference(AR_INTERNAL_2_4);
  analogReadResolution(12);
  // The divider is high-impedance (about 340 kohm), so give the ADC its
  // longest acquisition time for an accurate reading.
  analogSampleTime(40);
}

void onConnect(uint16_t connHandle) {
  BLEConnection* connection = Bluefruit.Connection(connHandle);
  if (connection == nullptr) return;
  connection->requestConnectionParameter(CONN_INTERVAL_MAX, CONN_SLAVE_LATENCY,
                                         CONN_SUPERVISION_TIMEOUT);
  // Offer a larger MTU so replies go out in fewer, bigger chunks. Windows
  // usually starts the exchange itself; either way getMtu() has the result.
  connection->requestMtuExchange(BLE_MAX_MTU);
  connection->requestDataLengthUpdate();
}

void onDisconnect(uint16_t connHandle, uint8_t reason) {
  (void)connHandle;
  (void)reason;
  bleInbox.linkDropped();
}

void onConfigCommandWrite(uint16_t connHandle, BLECharacteristic* characteristic,
                          uint8_t* data, uint16_t length) {
  (void)characteristic;
  bleInbox.chunkWritten(connHandle, data, length);
}

void setupConfigService() {
  bleInbox.begin();

  configService.begin();

  // Only a paired (encrypted) link may configure the Pedal or FORGET it.
  configCommand.setProperties(CHR_PROPS_WRITE | CHR_PROPS_WRITE_WO_RESP);
  configCommand.setPermission(SECMODE_NO_ACCESS, SECMODE_ENC_NO_MITM);
  configCommand.setMaxLen(BLE_MAX_CHUNK);
  configCommand.setWriteCallback(onConfigCommandWrite);
  configCommand.begin();

  // Bluefruit gives the CCCD the characteristic's read permission, so
  // subscribing needs an encrypted link too.
  configReply.setProperties(CHR_PROPS_NOTIFY);
  configReply.setPermission(SECMODE_ENC_NO_MITM, SECMODE_NO_ACCESS);
  configReply.setMaxLen(BLE_MAX_CHUNK);
  configReply.begin();
}

// Sends a reply as notifications of at most MTU - 3 bytes each. Gives up if
// the host has gone or isn't subscribed; it will have to ask again.
void sendBleReply(uint16_t connHandle, const std::string& reply) {
  BLEConnection* connection = Bluefruit.Connection(connHandle);
  if (connection == nullptr || !configReply.notifyEnabled(connHandle)) return;
  const size_t chunkSize = connection->getMtu() - 3;
  for (const std::string& chunk :
       macropedal::frameIntoChunks(reply, chunkSize)) {
    // Blocks briefly while the SoftDevice's notification queue is full.
    if (!configReply.notify(connHandle, chunk.data(), chunk.size())) return;
  }
}

// Slave latency off while the Configurator is talking, back on afterwards.
void setConfigLinkFast(bool fast) {
  configLink.fast = fast;
  BLEConnection* connection = Bluefruit.Connection(configLink.connHandle);
  if (connection == nullptr) return;
  connection->requestConnectionParameter(
      CONN_INTERVAL_MAX, fast ? 0 : CONN_SLAVE_LATENCY, CONN_SUPERVISION_TIMEOUT);
}

// FORGET: delete every bond. The link is dropped first, with advertising
// stopped, so the old computer can't reconnect in between, and Bluefruit's
// save of the link's CCCDs at disconnect can't land after the clear.
void clearBonds() {
  forgetPending = false;
  Serial.println("# Forgetting all Bluetooth pairings");
  Bluefruit.Advertising.restartOnDisconnect(false);
  Bluefruit.Advertising.stop();
  if (Bluefruit.connected()) {
    delay(FORGET_REPLY_DRAIN_MS);  // a FORGET over BLE still gets its OK
    Bluefruit.disconnect(Bluefruit.connHandle());
    for (int i = 0; i < 50 && Bluefruit.connected(); ++i) delay(10);
  }
  delay(100);  // let the deferred bond writes from the disconnect finish
  Bluefruit.Periph.clearBonds();
  Bluefruit.Advertising.restartOnDisconnect(true);
  Bluefruit.Advertising.start(0);
}

// Runs one complete command from either transport, or answers an over-long
// one, and returns the reply.
std::string runCommand(bool overlong, const std::string& command) {
  if (overlong) return Controller::kCommandTooLongReply;
  return controller.execute(command);
}

void handleBleCommands(uint32_t now) {
  BleInbox::Batch batch = bleInbox.take();

  if (batch.linkDropped) {
    // The computer lets go of held keys when the link drops; end any Hold
    // so the Controller agrees.
    controller.linkLost();
    bleCommands.reset();
    configLink.fast = false;  // a new connection starts with the defaults
    configLink.resyncing = false;
  }
  const bool traffic = !batch.bytes.empty() || batch.overrun;
  if (traffic) {
    configLink.connHandle = batch.connHandle;
    configLink.lastTrafficMs = now;
    if (!configLink.fast) setConfigLinkFast(true);
  } else if (configLink.fast &&
             now - configLink.lastTrafficMs >= CONFIG_FAST_LINK_HOLD_MS) {
    setConfigLinkFast(false);
  }

  if (configLink.resyncing) {
    // Chunks were lost, so the framing can't be trusted. Throw everything
    // away until the client goes quiet, then answer the broken command once.
    if (traffic ||
        now - configLink.lastTrafficMs <= ChunkFramer::kStallTimeoutMs)
      return;
    configLink.resyncing = false;
    bleCommands.reset();
    sendBleReply(configLink.connHandle, Controller::kCommandTooLongReply);
    return;
  }

  // The bytes up to an overrun are intact, so complete commands among them
  // still run.
  for (uint8_t byte : batch.bytes) {
    if (!bleCommands.push(byte, now)) continue;
    sendBleReply(batch.connHandle,
                 runCommand(bleCommands.overflowed(), bleCommands.message()));
    if (forgetPending) {
      clearBonds();
      return;  // the link is gone, and anything else it sent with it
    }
  }
  if (batch.overrun) configLink.resyncing = true;
}

bool readPedalDown() { return digitalRead(PEDAL_PIN) == LOW; }

bool loadConfigFrom(const char* path) {
  std::vector<uint8_t> blob;
  return readFile(path, blob) &&
         controller.loadSavedConfig(blob.data(), blob.size());
}

// Returns true once a saved or migrated configuration is safely in flash.
bool restoreConfig() {
  if (loadConfigFrom(CONFIG_TEMP_FILE)) {
    // A save was cut short after writing; finish it.
    InternalFS.rename(CONFIG_TEMP_FILE, CONFIG_FILE);
    return true;
  }
  if (loadConfigFrom(CONFIG_FILE)) return true;

  std::vector<uint8_t> legacy;
  return readFile(LEGACY_CONFIG_FILE, legacy) &&
         controller.migrateLegacyConfig(
             std::string(legacy.begin(), legacy.end()));
}

void startAdvertising() {
  Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
  Bluefruit.Advertising.addTxPower();
  Bluefruit.Advertising.addAppearance(BLE_APPEARANCE_HID_KEYBOARD);
  Bluefruit.Advertising.addService(blehid);
  // The configuration service's UUID (18 bytes) and the name (12) just fit
  // the 31-byte scan response, so the Configurator can find the Pedal.
  Bluefruit.ScanResponse.addService(configService);
  Bluefruit.ScanResponse.addName();

  Bluefruit.Advertising.restartOnDisconnect(true);
  Bluefruit.Advertising.setInterval(32, 244);
  Bluefruit.Advertising.setFastTimeout(30);
  Bluefruit.Advertising.start(0);
}

void handleUsbCommands() {
  while (Serial.available() > 0) {
    if (!usbCommands.push(static_cast<char>(Serial.read()))) continue;
    Serial.println(
        runCommand(usbCommands.overflowed(), usbCommands.line()).c_str());
    if (forgetPending) clearBonds();
  }
}

void setup() {
  // Read the Pedal first. A wake from Sleep (System OFF ended by the Pedal
  // pin) counts as a held press even if the switch reads up by now, or is
  // bouncing, so the waking press can never be seen as a new one later.
  pinMode(PEDAL_PIN, INPUT_PULLUP);
  delayMicroseconds(100);  // let the pull-up charge the Pedal wiring
  const bool wokeFromSleep = (readResetReason() & POWER_RESETREAS_OFF_Msk) != 0;
  const bool pedalDownAtBoot = wokeFromSleep || readPedalDown();
  Serial.begin(115200);
  setupBatterySense();
  profileBlinker.begin();

  if (!InternalFS.begin()) Serial.println("# ERROR flash filesystem unavailable");
  // The legacy file is only removed once its setting (or a newer
  // configuration) is safely saved.
  if (restoreConfig()) InternalFS.remove(LEGACY_CONFIG_FILE);

  // A 247-byte ATT MTU and longer connection events, for the configuration
  // service. Must come before begin().
  Bluefruit.configPrphBandwidth(BANDWIDTH_MAX);
  Bluefruit.begin();
  Bluefruit.setTxPower(4);
  // Advertise honestly as MacroPedal, without impersonating another vendor.
  Bluefruit.setName("MacroPedal");
  Bluefruit.Periph.setConnInterval(CONN_INTERVAL_MIN, CONN_INTERVAL_MAX);
  Bluefruit.Periph.setConnSupervisionTimeout(CONN_SUPERVISION_TIMEOUT);
  Bluefruit.Periph.setConnectCallback(onConnect);
  Bluefruit.Periph.setDisconnectCallback(onDisconnect);

  bledis.setManufacturer("MacroPedal project");
  bledis.setModel("MacroPedal");
  bledis.begin();

  blehid.begin();
  blebas.begin();
  setupConfigService();
  startAdvertising();

  // A Pedal held at boot (the press that woke the Controller from Sleep, or
  // one held at power-up) is not a press; only later edges count.
  lastPedalDown = pedalDownAtBoot;
  const uint32_t now = millis();
  controller.start(pedalDownAtBoot, now);
  sampleBattery(now);
  if (wokeFromSleep) Serial.println("# Woke from Sleep; waking press dropped");
  Serial.println("# MacroPedal ready");
}

void loop() {
  handleUsbCommands();
  handleBleCommands(millis());

  // Read after the commands, which may block (flash writes, notifications).
  const uint32_t now = millis();
  const bool pedalDown = readPedalDown();
  if (pedalDown != lastPedalDown) {
    lastPedalDown = pedalDown;
    controller.pedalChanged(pedalDown, now);
  }
  if (now - lastBatterySampleMs >= BATTERY_SAMPLE_INTERVAL_MS)
    sampleBattery(now);
  controller.tick(now);  // may enter Sleep, which does not return
  profileBlinker.update(millis());
  delay(1);
}
