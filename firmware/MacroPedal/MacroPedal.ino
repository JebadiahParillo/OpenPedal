// MacroPedal board adapter for the Seeed XIAO nRF52840.
//
// This sketch is deliberately thin: it reads the Pedal, feeds timestamped
// edges and ticks into the portable Controller core (src/core), and sends the
// reports the core produces over Bluefruit BLE HID. All behaviour lives in the
// core, which is tested on the host (see firmware/test).

#include <bluefruit.h>

#include "src/core/Controller.h"

using macropedal::Controller;
using macropedal::KeyboardReport;
using macropedal::ReportSink;
using macropedal::Shortcut;

// The Pedal switches D0 to GND; the internal pull-up holds it high otherwise.
const int PEDAL_PIN = D0;

BLEDis bledis;
BLEHidAdafruit blehid;

// Sends the core's keyboard reports to the paired computer.
class BluefruitReportSink : public ReportSink {
 public:
  void sendKeyboardReport(const KeyboardReport& report) override {
    if (!Bluefruit.connected()) {
      Serial.println("[HID] Not connected; report dropped.");
      return;
    }
    uint8_t keys[6];
    memcpy(keys, report.keys, sizeof(keys));
    blehid.keyboardReport(report.modifiers, keys);
  }
};

BluefruitReportSink reportSink;

// Until Profiles arrive, a Tap sends a fixed Ctrl+Shift+M.
const Shortcut kTapShortcut = {
    macropedal::kModLeftCtrl | macropedal::kModLeftShift, macropedal::kKeyM};
Controller controller(reportSink, kTapShortcut);

bool lastPedalDown = false;

bool readPedalDown() { return digitalRead(PEDAL_PIN) == LOW; }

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

void setup() {
  Serial.begin(115200);
  pinMode(PEDAL_PIN, INPUT_PULLUP);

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
  Serial.println("[System] MacroPedal ready.");
}

void loop() {
  const uint32_t now = millis();
  const bool pedalDown = readPedalDown();
  if (pedalDown != lastPedalDown) {
    lastPedalDown = pedalDown;
    controller.pedalChanged(pedalDown, now);
  }
  controller.tick(now);
  delay(1);
}
