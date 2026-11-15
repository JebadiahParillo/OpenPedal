// Hold Actions: the Shortcut is down exactly as long as the Pedal is
// (push-to-talk), with no Gesture recognition delay, and is always released:
// on the Pedal's release, when the Active Profile changes, and when the
// Bluetooth link drops.
#include "test_framework.h"
#include "test_support.h"

using namespace macropedal;
using namespace testsupport;

namespace {

const Shortcut kTalk = shortcut(kModLeftCtrl, kKeyM);

Action holdAction(const Shortcut& keys) {
  Action action;
  action.type = Action::kHold;
  action.shortcut = keys;
  return action;
}

// Profile 0 holds Ctrl+M (bound to `gesture`); Profile 1 taps Alt+K.
Config holdConfig(Gesture gesture = kTap) {
  Config config = twoProfileConfig();
  config.profiles[0].name = "Discord";
  config.profiles[0].actions[kTap] = Action();
  config.profiles[0].actions[gesture] = holdAction(kTalk);
  return config;
}

void load(Controller& controller, const Config& config) {
  CHECK_EQ(controller.execute(putCommand(config)), std::string("OK"));
}

bool isDown(const KeyboardReport& report, const Shortcut& keys) {
  return report.modifiers == keys.modifiers && report.keys[0] == keys.key;
}

// Ticks every millisecond over [fromMs, toMs].
void tickThrough(Controller& controller, uint32_t fromMs, uint32_t toMs) {
  for (uint32_t t = fromMs; t <= toMs; ++t) controller.tick(t);
}

}  // namespace

TEST("A Hold press sends the key-down at once, with no Gesture delay") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, holdConfig());

  controller.pedalChanged(true, 1000);
  CHECK_EQ(sink.keyboard.size(), 1u);
  CHECK(isDown(sink.keyboard[0], kTalk));
}

TEST("A Hold on any Gesture presses on the press itself") {
  const Gesture gestures[] = {kTap, kLongPress, kDoublePress, kTriplePress};
  for (Gesture gesture : gestures) {
    RecordingOutput sink;
    Controller controller(sink);
    load(controller, holdConfig(gesture));

    controller.pedalChanged(true, 1000);
    CHECK_EQ(sink.keyboard.size(), 1u);
    if (sink.keyboard.size() == 1) CHECK(isDown(sink.keyboard[0], kTalk));
  }
}

TEST("The key stays down while the Pedal is held and goes up on release") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, holdConfig(kLongPress));

  controller.pedalChanged(true, 1000);
  tickThrough(controller, 1000, 6000);  // well past Long Press and any window
  CHECK_EQ(sink.keyboard.size(), 1u);

  controller.pedalChanged(false, 6000);
  CHECK_EQ(sink.keyboard.size(), 2u);
  CHECK(isRelease(sink.keyboard[1]));
  tickThrough(controller, 6000, 7000);
  CHECK_EQ(sink.keyboard.size(), 2u);
}

TEST("Each press of a Hold is its own push, and bounce is ignored") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, holdConfig());

  const PedalEdge edges[] = {
      {true, 1000},  {false, 1005}, {true, 1010},  // bounce on the press
      {false, 1200}, {true, 1210},  {false, 1215},  // bounce on the release
      {true, 1400},  {false, 1500},
  };
  play(controller, edges, 1000, 2000);
  CHECK_EQ(sink.keyboard.size(), 4u);
  if (sink.keyboard.size() != 4) return;
  CHECK(isDown(sink.keyboard[0], kTalk));
  CHECK(isRelease(sink.keyboard[1]));
  CHECK(isDown(sink.keyboard[2], kTalk));
  CHECK(isRelease(sink.keyboard[3]));
}

TEST("SET ACTIVE during a Hold releases the key; the foot's release sends nothing") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, holdConfig());

  controller.pedalChanged(true, 1000);
  tickThrough(controller, 1000, 1500);
  CHECK_EQ(controller.execute("SET ACTIVE 1"), std::string("OK"));
  CHECK_EQ(sink.keyboard.size(), 2u);
  if (sink.keyboard.size() == 2) CHECK(isRelease(sink.keyboard[1]));

  controller.pedalChanged(false, 2000);
  tickThrough(controller, 2000, 2500);
  CHECK_EQ(sink.keyboard.size(), 2u);

  // The new Profile works normally from the next press.
  const std::vector<KeyboardReport> tap = tapOnce(controller, sink, 3000);
  CHECK_EQ(tap.size(), 2u);
  if (tap.size() == 2) CHECK(isDown(tap[0], shortcut(kModLeftAlt, kKeyK)));
}

TEST("PUT CONFIG during a Hold releases the key, even if the Hold is unchanged") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, holdConfig());

  controller.pedalChanged(true, 1000);
  load(controller, holdConfig());
  CHECK_EQ(sink.keyboard.size(), 2u);
  if (sink.keyboard.size() == 2) CHECK(isRelease(sink.keyboard[1]));

  controller.pedalChanged(false, 1500);
  CHECK_EQ(sink.keyboard.size(), 2u);
}

TEST("RESET during a Hold releases the key") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, holdConfig());

  controller.pedalChanged(true, 1000);
  CHECK_EQ(controller.execute("RESET"), std::string("OK"));
  CHECK_EQ(sink.keyboard.size(), 2u);
  if (sink.keyboard.size() == 2) CHECK(isRelease(sink.keyboard[1]));

  controller.pedalChanged(false, 1500);
  tickThrough(controller, 1500, 2000);
  CHECK_EQ(sink.keyboard.size(), 2u);
}

TEST("Switching to a Hold Profile while the Pedal is down presses nothing until the next press") {
  RecordingOutput sink;
  Controller controller(sink);
  Config config = holdConfig();
  config.activeProfile = 1;
  // Long Press on Profile 1, so its press is still undecided at the switch.
  config.profiles[1].actions[kLongPress] = shortcutAction(0, kKeyEnter);
  load(controller, config);

  controller.pedalChanged(true, 1000);
  tickThrough(controller, 1000, 1100);
  CHECK_EQ(controller.execute("SET ACTIVE 0"), std::string("OK"));
  tickThrough(controller, 1100, 2000);
  controller.pedalChanged(false, 2000);
  tickThrough(controller, 2000, 2500);
  CHECK(sink.keyboard.empty());

  controller.pedalChanged(true, 3000);
  CHECK_EQ(sink.keyboard.size(), 1u);
  if (sink.keyboard.size() == 1) CHECK(isDown(sink.keyboard[0], kTalk));
}

TEST("After using a Hold Profile, Gestures in the next Profile still work") {
  RecordingOutput sink;
  Controller controller(sink);
  Config config = holdConfig();
  config.profiles[1].actions[kLongPress] = shortcutAction(0, kKeyEnter);
  load(controller, config);

  // Press in the Gesture Profile, switch to the Hold Profile mid-press,
  // release there, then switch back.
  CHECK_EQ(controller.execute("SET ACTIVE 1"), std::string("OK"));
  controller.pedalChanged(true, 1000);
  CHECK_EQ(controller.execute("SET ACTIVE 0"), std::string("OK"));
  controller.pedalChanged(false, 1100);
  tickThrough(controller, 1100, 1500);
  CHECK_EQ(controller.execute("SET ACTIVE 1"), std::string("OK"));
  CHECK(sink.keyboard.empty());

  // A Long Press then fires as usual.
  const PedalEdge longPress[] = {{true, 2000}, {false, 2700}};
  play(controller, longPress, 2000, 3000);
  CHECK_EQ(sink.keyboard.size(), 2u);
  if (sink.keyboard.size() == 2)
    CHECK(isDown(sink.keyboard[0], shortcut(0, kKeyEnter)));
}

TEST("A Hold longer than the Idle Timeout keeps the key down and does not Sleep") {
  RecordingOutput sink;
  Controller controller(sink);
  Config config = holdConfig();
  config.settings.idleTimeoutMs = 1000;
  load(controller, config);
  controller.start(false, 0);

  controller.pedalChanged(true, 100);
  tickThrough(controller, 100, 5000);
  CHECK_EQ(sink.sleepRequests, 0u);
  CHECK_EQ(sink.keyboard.size(), 1u);

  controller.pedalChanged(false, 5000);
  tickThrough(controller, 5000, 5999);
  CHECK_EQ(sink.sleepRequests, 0u);
  controller.tick(6000);  // one Idle Timeout after the release
  CHECK_EQ(sink.sleepRequests, 1u);
  CHECK_EQ(sink.keyboard.size(), 2u);
  if (sink.keyboard.size() == 2) CHECK(isRelease(sink.keyboard[1]));
}

TEST("A dropped Bluetooth link ends the Hold; the foot's release sends nothing") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, holdConfig());

  controller.pedalChanged(true, 1000);
  controller.linkLost();
  CHECK_EQ(sink.keyboard.size(), 2u);
  if (sink.keyboard.size() == 2) CHECK(isRelease(sink.keyboard[1]));

  // Still held after reconnecting: the key is not pressed again.
  tickThrough(controller, 1000, 3000);
  controller.pedalChanged(false, 3000);
  CHECK_EQ(sink.keyboard.size(), 2u);

  controller.pedalChanged(true, 4000);
  CHECK_EQ(sink.keyboard.size(), 3u);
}

TEST("A dropped link with no Hold in progress sends nothing") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, holdConfig());
  controller.linkLost();
  CHECK(sink.keyboard.empty());
}

TEST("The press that wakes the Controller is dropped in a Hold Profile too") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, holdConfig());

  controller.start(true, 0);
  tickThrough(controller, 0, 500);
  controller.pedalChanged(false, 500);
  tickThrough(controller, 500, 600);
  CHECK(sink.keyboard.empty());

  controller.pedalChanged(true, 1000);
  CHECK_EQ(sink.keyboard.size(), 1u);
}
