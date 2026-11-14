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

#include <bluefruit.h>
#include <InternalFileSystem.h>

#include <vector>

#include "src/core/Controller.h"
#include "src/core/LineFramer.h"

using namespace Adafruit_LittleFS_Namespace;
using macropedal::Controller;
using macropedal::ControllerOutput;
using macropedal::KeyboardReport;
using macropedal::LineFramer;

// The Pedal switches D0 to GND; the internal pull-up holds it high otherwise.
const int PEDAL_PIN = D0;

// The configuration is written to a temporary file, then renamed over the
// real one (LittleFS renames atomically). A temporary file found at boot is
// therefore newer than the real one, if it is complete.
const char* CONFIG_FILE = "/config.bin";
const char* CONFIG_TEMP_FILE = "/config.tmp";
// The prototype firmware's "MODIFIER,key" file, migrated on first boot.
const char* LEGACY_CONFIG_FILE = "/macro_config.txt";

BLEDis bledis;
BLEHidAdafruit blehid;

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

  bool saveConfig(const uint8_t* data, size_t length) override {
    // FILE_O_WRITE appends, so start from an empty file.
    InternalFS.remove(CONFIG_TEMP_FILE);
    File file(CONFIG_TEMP_FILE, FILE_O_WRITE, InternalFS);
    if (!file) return false;
    const size_t written = file.write(data, length);
    file.close();
    return written == length && InternalFS.rename(CONFIG_TEMP_FILE, CONFIG_FILE);
  }
};

BoardOutput boardOutput;
Controller controller(boardOutput);
LineFramer usbCommands(Controller::kMaxCommandLength);

bool lastPedalDown = false;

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
  Bluefruit.ScanResponse.addName();

  Bluefruit.Advertising.restartOnDisconnect(true);
  Bluefruit.Advertising.setInterval(32, 244);
  Bluefruit.Advertising.setFastTimeout(30);
  Bluefruit.Advertising.start(0);
}

void handleUsbCommands() {
  while (Serial.available() > 0) {
    if (!usbCommands.push(static_cast<char>(Serial.read()))) continue;
    if (usbCommands.overflowed()) {
      Serial.println("ERR LIMIT command line is too long");
    } else {
      Serial.println(controller.execute(usbCommands.line()).c_str());
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PEDAL_PIN, INPUT_PULLUP);

  if (!InternalFS.begin()) Serial.println("# ERROR flash filesystem unavailable");
  // The legacy file is only removed once its setting (or a newer
  // configuration) is safely saved.
  if (restoreConfig()) InternalFS.remove(LEGACY_CONFIG_FILE);

  Bluefruit.begin();
  Bluefruit.setTxPower(4);
  // Advertise honestly as MacroPedal, without impersonating another vendor.
  Bluefruit.setName("MacroPedal");

  bledis.setManufacturer("MacroPedal project");
  bledis.setModel("MacroPedal");
  bledis.begin();

  blehid.begin();
  startAdvertising();

  // A Pedal already held at power-up is not a press; only later edges count.
  lastPedalDown = readPedalDown();
  Serial.println("# MacroPedal ready");
}

void loop() {
  handleUsbCommands();

  const uint32_t now = millis();
  const bool pedalDown = readPedalDown();
  if (pedalDown != lastPedalDown) {
    lastPedalDown = pedalDown;
    controller.pedalChanged(pedalDown, now);
  }
  controller.tick(now);
  delay(1);
}
