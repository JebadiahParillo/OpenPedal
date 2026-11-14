// Gesture recognition: Tap, Long Press, Double Press and Triple Press, the
// Multi-press Window and its per-Profile override.
#include "test_framework.h"
#include "test_support.h"

using namespace macropedal;
using namespace testsupport;

namespace {

// Distinct keys, so each test can tell which Gesture's Action was sent.
const uint8_t kKeyT = 0x17;  // Tap
const uint8_t kKeyL = 0x0F;  // Long Press
const uint8_t kKeyD = 0x07;  // Double Press
const uint8_t kKeyR = 0x15;  // Triple Press

const uint32_t kWindow = Controller::kDefaultMultiPressWindowMs;
const uint32_t kLong = Controller::kLongPressMs;

// A one-Profile configuration binding the Gestures whose keys are non-zero.
Config gestureConfig(uint8_t tapKey, uint8_t longKey, uint8_t doubleKey,
                     uint8_t tripleKey, uint16_t windowOverrideMs = 0) {
  Profile profile;
  profile.name = "Gestures";
  profile.multiPressWindowMs = windowOverrideMs;
  const uint8_t keys[kGestureCount] = {tapKey, longKey, doubleKey, tripleKey};
  for (int g = 0; g < kGestureCount; ++g)
    if (keys[g] != 0) profile.actions[g] = shortcutAction(0, keys[g]);
  Config config;
  config.profiles.push_back(profile);
  return config;
}

struct Rig {
  RecordingOutput sink;
  Controller controller;
  uint32_t now;  // the last time the Controller was ticked

  explicit Rig(const Config& config) : controller(sink), now(1000) {
    CHECK_EQ(controller.execute(putCommand(config)), std::string("OK"));
  }

  // Ticks every millisecond after `now`, up to and including atMs, as the
  // board adapter does.
  void runTo(uint32_t atMs) {
    while (now < atMs) controller.tick(++now);
  }
  void press(uint32_t atMs) { edge(true, atMs); }
  void release(uint32_t atMs) { edge(false, atMs); }
  // The edge arrives at atMs, followed by that millisecond's tick. Several
  // edges may share one millisecond.
  void edge(bool down, uint32_t atMs) {
    runTo(atMs - 1);
    now = atMs;
    controller.pedalChanged(down, atMs);
    controller.tick(atMs);
  }

  // The key of every non-release report sent so far, in order.
  std::vector<uint8_t> keysSent() const {
    std::vector<uint8_t> keys;
    for (const KeyboardReport& report : sink.keyboard)
      if (!isRelease(report)) keys.push_back(report.keys[0]);
    return keys;
  }
  size_t sentCount() const { return keysSent().size(); }
};

std::vector<uint8_t> keys(uint8_t a) { return std::vector<uint8_t>(1, a); }
std::vector<uint8_t> keys(uint8_t a, uint8_t b) {
  std::vector<uint8_t> v(1, a);
  v.push_back(b);
  return v;
}

void checkKeys(const std::vector<uint8_t>& actual,
               const std::vector<uint8_t>& expected) {
  CHECK_EQ(actual.size(), expected.size());
  for (size_t i = 0; i < actual.size() && i < expected.size(); ++i)
    CHECK_EQ(actual[i], expected[i]);
}

}  // namespace

// --- Tap ------------------------------------------------------------------

TEST("A Tap fires on the press itself when the Profile binds only Tap") {
  Rig rig(gestureConfig(kKeyT, 0, 0, 0));
  rig.controller.pedalChanged(true, 2000);  // no tick needed
  checkKeys(rig.keysSent(), keys(kKeyT));
}

TEST("With Double Press bound, a Tap fires when the Multi-press Window after its release closes, not before") {
  Rig rig(gestureConfig(kKeyT, 0, kKeyD, 0));
  rig.press(2000);
  rig.release(2080);
  rig.runTo(2080 + kWindow - 1);
  CHECK_EQ(rig.sentCount(), 0u);
  rig.runTo(2080 + kWindow);
  checkKeys(rig.keysSent(), keys(kKeyT));
}

TEST("With Triple Press bound and nothing else multi, a Tap still waits for the window") {
  Rig rig(gestureConfig(kKeyT, 0, 0, kKeyR));
  rig.press(2000);
  rig.release(2080);
  rig.runTo(2080 + kWindow - 1);
  CHECK_EQ(rig.sentCount(), 0u);
  rig.runTo(2080 + kWindow);
  checkKeys(rig.keysSent(), keys(kKeyT));
}

TEST("A Tap on an unbound Tap Gesture sends nothing") {
  Rig rig(gestureConfig(0, 0, kKeyD, 0));
  rig.press(2000);
  rig.release(2080);
  rig.runTo(4000);
  CHECK_EQ(rig.sentCount(), 0u);
}

// --- Double Press -----------------------------------------------------------

TEST("Two presses within the window send only the Double Press Action, on the second press") {
  Rig rig(gestureConfig(kKeyT, 0, kKeyD, 0));
  rig.press(2000);
  rig.release(2080);
  rig.press(2080 + kWindow - 1);  // last moment inside the window
  checkKeys(rig.keysSent(), keys(kKeyD));
  rig.release(2080 + kWindow + 80);
  rig.runTo(5000);
  checkKeys(rig.keysSent(), keys(kKeyD));
}

TEST("A second press exactly when the window closes is too late: Tap, then a new Gesture") {
  Rig rig(gestureConfig(kKeyT, 0, kKeyD, 0));
  rig.press(2000);
  rig.release(2080);
  rig.press(2080 + kWindow);
  rig.release(2080 + kWindow + 80);
  rig.runTo(5000);
  checkKeys(rig.keysSent(), keys(kKeyT, kKeyT));
}

TEST("With Triple Press bound, two presses send Double Press once the window closes") {
  Rig rig(gestureConfig(kKeyT, 0, kKeyD, kKeyR));
  rig.press(2000);
  rig.release(2080);
  rig.press(2200);
  rig.release(2280);
  rig.runTo(2280 + kWindow - 1);
  CHECK_EQ(rig.sentCount(), 0u);
  rig.runTo(2280 + kWindow);
  checkKeys(rig.keysSent(), keys(kKeyD));
}

TEST("Two presses on a Profile binding Triple but not Double Press send nothing") {
  Rig rig(gestureConfig(kKeyT, 0, 0, kKeyR));
  rig.press(2000);
  rig.release(2080);
  rig.press(2200);
  rig.release(2280);
  rig.runTo(5000);
  CHECK_EQ(rig.sentCount(), 0u);
}

// --- Triple Press -----------------------------------------------------------

TEST("Three presses, each within the window, send the Triple Press Action on the third press") {
  Rig rig(gestureConfig(kKeyT, 0, kKeyD, kKeyR));
  rig.press(2000);
  rig.release(2080);
  rig.press(2200);
  rig.release(2280);
  rig.press(2280 + kWindow - 1);
  checkKeys(rig.keysSent(), keys(kKeyR));
  rig.release(2280 + kWindow + 80);
  rig.runTo(5000);
  checkKeys(rig.keysSent(), keys(kKeyR));
}

TEST("A third press after the window closes ends the Double Press and starts a Tap") {
  Rig rig(gestureConfig(kKeyT, 0, kKeyD, kKeyR));
  rig.press(2000);
  rig.release(2080);
  rig.press(2200);
  rig.release(2280);
  rig.press(2280 + kWindow);
  rig.release(2280 + kWindow + 80);
  rig.runTo(5000);
  checkKeys(rig.keysSent(), keys(kKeyD, kKeyT));
}

TEST("Four quick presses send Triple Press, then begin a new Gesture") {
  Rig rig(gestureConfig(kKeyT, 0, kKeyD, kKeyR));
  rig.press(2000);
  rig.release(2080);
  rig.press(2200);
  rig.release(2280);
  rig.press(2400);
  rig.release(2480);
  rig.press(2600);
  rig.release(2680);
  rig.runTo(5000);
  checkKeys(rig.keysSent(), keys(kKeyR, kKeyT));
}

// --- Long Press -------------------------------------------------------------

TEST("Holding the Pedal for the Long Press threshold sends the Long Press Action while still held") {
  Rig rig(gestureConfig(kKeyT, kKeyL, 0, 0));
  rig.press(2000);
  rig.runTo(2000 + kLong - 1);
  CHECK_EQ(rig.sentCount(), 0u);
  rig.runTo(2000 + kLong);
  checkKeys(rig.keysSent(), keys(kKeyL));
  rig.release(2000 + kLong + 300);
  rig.runTo(5000);
  checkKeys(rig.keysSent(), keys(kKeyL));
}

TEST("Releasing just before the Long Press threshold is a Tap, sent on release") {
  Rig rig(gestureConfig(kKeyT, kKeyL, 0, 0));
  rig.press(2000);
  rig.release(2000 + kLong - 1);
  checkKeys(rig.keysSent(), keys(kKeyT));
  rig.runTo(5000);
  checkKeys(rig.keysSent(), keys(kKeyT));
}

TEST("With Long and Double Press bound, a long first press sends Long Press and no Tap") {
  Rig rig(gestureConfig(kKeyT, kKeyL, kKeyD, 0));
  rig.press(2000);
  rig.release(2000 + kLong + 100);
  rig.runTo(5000);
  checkKeys(rig.keysSent(), keys(kKeyL));
}

TEST("With Long and Double Press bound, a quick press then release is a Tap after the window") {
  Rig rig(gestureConfig(kKeyT, kKeyL, kKeyD, 0));
  rig.press(2000);
  rig.release(2080);
  rig.runTo(2080 + kWindow - 1);
  CHECK_EQ(rig.sentCount(), 0u);
  rig.runTo(2080 + kWindow);
  checkKeys(rig.keysSent(), keys(kKeyT));
}

TEST("Without Long Press bound, a long press is just a Tap") {
  Rig rig(gestureConfig(kKeyT, 0, kKeyD, 0));
  rig.press(2000);
  rig.release(2000 + kLong + 500);
  rig.runTo(5000);
  checkKeys(rig.keysSent(), keys(kKeyT));
}

TEST("A long press does not make a Double Press when it is the second press") {
  Rig rig(gestureConfig(kKeyT, kKeyL, kKeyD, kKeyR));
  rig.press(2000);
  rig.release(2080);
  rig.press(2200);
  rig.release(2200 + kLong + 200);  // second press held long
  rig.runTo(6000);
  checkKeys(rig.keysSent(), keys(kKeyD));
}

// --- Multi-press Window override ---------------------------------------------

TEST("A Profile's Multi-press Window override replaces the default window") {
  const uint16_t longWindow = static_cast<uint16_t>(kWindow + 200);
  Rig rig(gestureConfig(kKeyT, 0, kKeyD, 0, longWindow));
  rig.press(2000);
  rig.release(2080);
  rig.press(2080 + kWindow + 100);  // outside the default, inside the override
  rig.release(2080 + kWindow + 180);
  rig.runTo(6000);
  checkKeys(rig.keysSent(), keys(kKeyD));
}

TEST("A shorter Multi-press Window override sends a Tap sooner") {
  Rig rig(gestureConfig(kKeyT, 0, kKeyD, 0, 120));
  rig.press(2000);
  rig.release(2080);
  rig.runTo(2080 + 119);
  CHECK_EQ(rig.sentCount(), 0u);
  rig.runTo(2080 + 120);
  checkKeys(rig.keysSent(), keys(kKeyT));
}

TEST("Switching the Active Profile applies the new Profile's Gestures and window") {
  Config config = gestureConfig(kKeyT, 0, 0, 0);
  config.profiles.push_back(gestureConfig(kKeyT, 0, kKeyD, 0, 150).profiles[0]);
  Rig rig(config);
  rig.press(2000);  // Profile 0: instant Tap
  checkKeys(rig.keysSent(), keys(kKeyT));
  rig.release(2080);
  rig.runTo(2500);
  CHECK_EQ(rig.controller.execute("SET ACTIVE 1"), std::string("OK"));
  rig.press(3000);
  rig.release(3080);
  rig.press(3080 + 149);
  rig.release(3080 + 229);
  rig.runTo(6000);
  checkKeys(rig.keysSent(), keys(kKeyT, kKeyD));
}

TEST("Switching Profile while a Gesture is undecided drops it rather than sending it late") {
  Config config = gestureConfig(kKeyT, 0, kKeyD, 0);
  config.profiles.push_back(gestureConfig(kKeyR, 0, 0, 0).profiles[0]);
  Rig rig(config);
  rig.press(2000);
  rig.release(2080);
  CHECK_EQ(rig.controller.execute("SET ACTIVE 1"), std::string("OK"));
  rig.runTo(5000);
  CHECK_EQ(rig.sentCount(), 0u);
}

// --- Debounce ---------------------------------------------------------------

TEST("One bouncy stomp is never counted as a Double Press") {
  Rig rig(gestureConfig(kKeyT, 0, kKeyD, 0));
  // Bounce on the way down and on the way up, all within the debounce time.
  const uint32_t d = Controller::kDebounceMs;
  rig.press(2000);
  rig.release(2002);
  rig.press(2005);
  rig.release(2000 + d - 1);
  rig.press(2000 + d - 1);  // settles down
  rig.release(2200);
  rig.press(2203);
  rig.release(2206);
  rig.press(2200 + d - 1);
  rig.release(2200 + d - 1);  // settles up
  rig.runTo(5000);
  checkKeys(rig.keysSent(), keys(kKeyT));
}

TEST("Two genuine presses just past the debounce time do make a Double Press") {
  Rig rig(gestureConfig(kKeyT, 0, kKeyD, 0));
  const uint32_t d = Controller::kDebounceMs;
  rig.press(2000);
  rig.release(2000 + d);
  rig.press(2000 + 2 * d);
  rig.release(2000 + 3 * d);
  rig.runTo(5000);
  checkKeys(rig.keysSent(), keys(kKeyD));
}
