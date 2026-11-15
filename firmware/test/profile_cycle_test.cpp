// Profile Cycle: when enabled in settings, holding the Pedal for 3 s or more
// steps the Active Profile to the next one (wrapping), asks the board to
// blink the new Profile's number on the LED, and saves the change. A press
// that cycles never runs a Long Press Action.
#include <stdlib.h>

#include <string>

#include "test_framework.h"
#include "test_support.h"

using namespace macropedal;
using namespace testsupport;

namespace {

// Three Profiles. Profile 0 taps Ctrl+Shift+M and mutes on Long Press;
// Profile 1 taps Alt+K; Profile 2 taps Enter. Profile Cycle is on.
Config cycleConfig(uint8_t active = 0) {
  Config config = twoProfileConfig();
  config.profiles[0].actions[kLongPress] = mediaKeyAction(kMediaMute);
  config.profiles.push_back(
      profileWithTap("Chat", shortcutAction(0, kKeyEnter)));
  config.settings.profileCycleEnabled = true;
  config.activeProfile = active;
  return config;
}

void load(Controller& controller, RecordingOutput& sink, const Config& config) {
  CHECK_EQ(controller.execute(putCommand(config)), std::string("OK"));
  sink.saves.clear();
}

int activeProfile(Controller& controller) {
  const std::string status = controller.execute("STATUS");
  const size_t at = status.find("active=");
  if (at == std::string::npos) return -1;
  return atoi(status.c_str() + at + 7);
}

// Holds the Pedal from 1000 ms for heldMs, then runs on to 1000 ms after the
// release, ticking every millisecond.
void holdFor(Controller& controller, uint32_t heldMs) {
  const PedalEdge hold[] = {{true, 1000}, {false, 1000 + heldMs}};
  play(controller, hold, 1000, 2000 + heldMs);
}

}  // namespace

TEST("Profile Cycle is off by default") {
  CHECK(!Settings().profileCycleEnabled);
  CHECK(!defaultConfig().settings.profileCycleEnabled);

  RecordingOutput sink;
  Controller controller(sink);
  Config config = cycleConfig();
  config.settings.profileCycleEnabled = false;
  load(controller, sink, config);

  holdFor(controller, 5000);
  CHECK_EQ(activeProfile(controller), 0);
  CHECK(sink.blinks.empty());
  CHECK(sink.saves.empty());
  // Long Press behaves as before: mute at 500 ms, while the Pedal is down.
  CHECK_EQ(sink.consumer.size(), 2u);
  if (!sink.consumer.empty()) CHECK_EQ(sink.consumer[0], kMediaMute);
}

TEST("A 3 s hold steps to the next Profile and blinks its number") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, sink, cycleConfig());

  controller.pedalChanged(true, 1000);
  for (uint32_t t = 1000; t < 4000; ++t) controller.tick(t);
  CHECK_EQ(activeProfile(controller), 0);  // 2999 ms is not enough
  CHECK(sink.blinks.empty());

  controller.tick(4000);
  CHECK_EQ(activeProfile(controller), 1);
  CHECK_EQ(sink.blinks.size(), 1u);
  if (!sink.blinks.empty()) CHECK_EQ(sink.blinks[0], 2);  // 1-based number
}

TEST("Profile Cycle wraps from the last Profile to the first") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, sink, cycleConfig(2));

  holdFor(controller, 3000);
  CHECK_EQ(activeProfile(controller), 0);
  CHECK_EQ(sink.blinks.size(), 1u);
  if (!sink.blinks.empty()) CHECK_EQ(sink.blinks[0], 1);
}

TEST("A Profile Cycle fires no Long Press Action") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, sink, cycleConfig());

  holdFor(controller, 3500);
  CHECK_EQ(activeProfile(controller), 1);
  CHECK(sink.consumer.empty());
  CHECK(sink.keyboard.empty());
}

TEST("With Profile Cycle on, a Long Press runs on the release") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, sink, cycleConfig());

  controller.pedalChanged(true, 1000);
  for (uint32_t t = 1000; t <= 2500; ++t) controller.tick(t);
  CHECK(sink.consumer.empty());  // not at 500 ms: this may become a Cycle

  controller.pedalChanged(false, 2500);
  CHECK_EQ(sink.consumer.size(), 1u);
  if (!sink.consumer.empty()) CHECK_EQ(sink.consumer[0], kMediaMute);
  CHECK_EQ(activeProfile(controller), 0);
  CHECK(sink.blinks.empty());
}

TEST("A Tap still works with Profile Cycle on") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, sink, cycleConfig());

  const std::vector<KeyboardReport> reports = tapOnce(controller, sink, 1000);
  CHECK_EQ(reports.size(), 2u);
  if (!reports.empty()) CHECK_EQ(reports[0].keys[0], kKeyM);
  CHECK_EQ(activeProfile(controller), 0);
}

TEST("The new Active Profile is saved") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, sink, cycleConfig());

  holdFor(controller, 3000);
  CHECK_EQ(sink.saves.size(), 1u);
  if (sink.saves.empty()) return;
  Config saved;
  CHECK(decodeConfig(sink.saves[0].data(), sink.saves[0].size(), saved,
                     nullptr));
  CHECK_EQ(saved.activeProfile, 1);

  // And it survives a reboot.
  RecordingOutput rebootSink;
  Controller rebooted(rebootSink);
  CHECK(rebooted.loadSavedConfig(sink.saves[0].data(), sink.saves[0].size()));
  CHECK_EQ(activeProfile(rebooted), 1);
}

TEST("A failed save still leaves the new Profile active") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, sink, cycleConfig());
  sink.flashBroken = true;

  holdFor(controller, 3000);
  CHECK_EQ(activeProfile(controller), 1);
  CHECK_EQ(sink.blinks.size(), 1u);
}

TEST("One hold steps one Profile, however long it lasts") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, sink, cycleConfig());

  holdFor(controller, 10000);
  CHECK_EQ(activeProfile(controller), 1);
  CHECK_EQ(sink.blinks.size(), 1u);
}

TEST("The release that ends a Profile Cycle is not a Gesture") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, sink, cycleConfig());

  holdFor(controller, 3000);
  CHECK_EQ(activeProfile(controller), 1);
  CHECK(sink.keyboard.empty());  // Profile 1's Tap (Alt+K) was not sent

  // The next press is an ordinary Tap in the new Profile.
  const std::vector<KeyboardReport> reports = tapOnce(controller, sink, 6000);
  CHECK_EQ(reports.size(), 2u);
  if (!reports.empty()) CHECK_EQ(reports[0].keys[0], kKeyK);
}

TEST("Successive holds keep stepping through the Profiles") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, sink, cycleConfig());

  for (int i = 0; i < 3; ++i) {
    const uint32_t at = 1000 + i * 5000;
    const PedalEdge hold[] = {{true, at}, {false, at + 3200}};
    play(controller, hold, at, at + 4000);
  }
  CHECK_EQ(activeProfile(controller), 0);
  CHECK_EQ(sink.blinks.size(), 3u);
  if (sink.blinks.size() == 3) {
    CHECK_EQ(sink.blinks[0], 2);
    CHECK_EQ(sink.blinks[1], 3);
    CHECK_EQ(sink.blinks[2], 1);
  }
}

TEST("A 3 s hold released before any tick still cycles, with no Long Press") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, sink, cycleConfig());

  controller.pedalChanged(true, 1000);
  controller.pedalChanged(false, 4200);  // the loop stalled meanwhile
  for (uint32_t t = 4200; t <= 5000; ++t) controller.tick(t);
  CHECK_EQ(activeProfile(controller), 1);
  CHECK_EQ(sink.blinks.size(), 1u);
  CHECK(sink.consumer.empty());
}

TEST("With a single Profile, a Profile Cycle blinks 1 and saves nothing") {
  RecordingOutput sink;
  Controller controller(sink);
  Config config = cycleConfig();
  config.profiles.resize(1);
  load(controller, sink, config);

  holdFor(controller, 3000);
  CHECK_EQ(activeProfile(controller), 0);
  CHECK_EQ(sink.blinks.size(), 1u);
  if (!sink.blinks.empty()) CHECK_EQ(sink.blinks[0], 1);
  CHECK(sink.saves.empty());
  CHECK(sink.consumer.empty());  // still no Long Press
}

TEST("The wake press never cycles") {
  RecordingOutput sink;
  Controller controller(sink);
  load(controller, sink, cycleConfig());

  controller.start(true, 1000);
  for (uint32_t t = 1000; t <= 5000; ++t) controller.tick(t);
  controller.pedalChanged(false, 5000);
  controller.tick(5000);
  CHECK_EQ(activeProfile(controller), 0);
  CHECK(sink.blinks.empty());
}

TEST("A Hold Profile never cycles: a long push-to-talk stays put") {
  RecordingOutput sink;
  Controller controller(sink);
  Config config = cycleConfig();
  config.profiles[0].actions[kTap] = Action();
  config.profiles[0].actions[kLongPress] = Action();
  config.profiles[0].actions[kTap].type = Action::kHold;
  config.profiles[0].actions[kTap].shortcut = shortcut(kModLeftCtrl, kKeyM);
  load(controller, sink, config);

  holdFor(controller, 5000);
  CHECK_EQ(activeProfile(controller), 0);
  CHECK(sink.blinks.empty());
  CHECK_EQ(sink.keyboard.size(), 2u);  // down at the press, up at the release
}

TEST("Turning Profile Cycle on takes effect with the next PUT CONFIG") {
  RecordingOutput sink;
  Controller controller(sink);
  Config config = cycleConfig();
  config.settings.profileCycleEnabled = false;
  load(controller, sink, config);
  holdFor(controller, 3000);
  CHECK_EQ(activeProfile(controller), 0);

  load(controller, sink, cycleConfig());
  const PedalEdge hold[] = {{true, 10000}, {false, 13000}};
  play(controller, hold, 10000, 14000);
  CHECK_EQ(activeProfile(controller), 1);
}

TEST("A press held across a configuration change does not cycle") {
  const char* commands[] = {"SET ACTIVE 1", nullptr};
  for (int c = 0; c < 2; ++c) {
    RecordingOutput sink;
    Controller controller(sink);
    load(controller, sink, cycleConfig());

    controller.pedalChanged(true, 1000);
    for (uint32_t t = 1000; t <= 2000; ++t) controller.tick(t);
    const std::string reply = commands[c] != nullptr
                                  ? controller.execute(commands[c])
                                  : controller.execute(putCommand(cycleConfig()));
    CHECK_EQ(reply, std::string("OK"));
    const int active = activeProfile(controller);
    for (uint32_t t = 2001; t <= 6000; ++t) controller.tick(t);
    controller.pedalChanged(false, 6000);
    controller.tick(6000);
    CHECK_EQ(activeProfile(controller), active);
    CHECK(sink.blinks.empty());
  }
}
