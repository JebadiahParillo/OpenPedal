// Configuration command protocol, exercised through the Controller core.
#include <string>

#include "LineFramer.h"
#include "test_framework.h"
#include "test_support.h"

using namespace macropedal;
using namespace testsupport;

namespace {

std::string startsWith(const std::string& text, size_t length) {
  return text.substr(0, length);
}

}  // namespace

TEST("VERSION reports the protocol and firmware versions") {
  RecordingOutput output;
  Controller controller(output);

  CHECK_EQ(controller.execute("VERSION"),
           std::string("OK VERSION protocol=1 firmware=") + kFirmwareVersion);
}

TEST("An unknown command gets a clear error reply") {
  RecordingOutput output;
  Controller controller(output);

  CHECK_EQ(startsWith(controller.execute("JUMP"), 19),
           std::string("ERR UNKNOWN_COMMAND"));
}

TEST("USB bytes are split into command lines, with or without CR") {
  LineFramer framer(64);
  std::vector<std::string> lines;
  const std::string bytes = "VERSION\r\nSTATUS\n";
  for (char c : bytes)
    if (framer.push(c)) lines.push_back(framer.line());

  CHECK_EQ(lines.size(), 2u);
  if (lines.size() != 2) return;
  CHECK_EQ(lines[0], std::string("VERSION"));
  CHECK_EQ(lines[1], std::string("STATUS"));
}

TEST("An over-long command line is discarded and reported, not truncated") {
  LineFramer framer(8);
  bool complete = false;
  for (char c : std::string("PUT CONFIG AAAAAAAA\n")) complete = framer.push(c);

  CHECK(complete);
  CHECK(framer.overflowed());

  // The next line is read normally.
  for (char c : std::string("VERSION\n")) complete = framer.push(c);
  CHECK(complete);
  CHECK(!framer.overflowed());
  CHECK_EQ(framer.line(), std::string("VERSION"));
}

TEST("PUT CONFIG then GET CONFIG returns the same configuration") {
  RecordingOutput output;
  Controller controller(output);

  // Exercise every kind of Action and Sequence step.
  Config config = twoProfileConfig();
  Profile& mmo = config.profiles[1];
  mmo.gameMatch = "eldenring.exe";
  mmo.pauseVariation = false;
  mmo.multiPressWindowMs = 250;
  Action sequence;
  sequence.type = Action::kSequence;
  SequenceStep enter;
  enter.type = SequenceStep::kShortcut;
  enter.shortcut = shortcut(0, kKeyEnter);
  SequenceStep pause;
  pause.type = SequenceStep::kPause;
  pause.pauseMs = 1200;
  sequence.steps.push_back(enter);
  sequence.steps.push_back(textStep("/dance"));
  sequence.steps.push_back(pause);
  sequence.steps.push_back(enter);
  mmo.actions[kDoublePress] = sequence;
  Action mute;
  mute.type = Action::kMediaKey;
  mute.mediaKey = 0x00E2;
  mmo.actions[kLongPress] = mute;
  Profile pushToTalk = profileWithTap("Discord", Action());
  pushToTalk.actions[kTap].type = Action::kHold;
  pushToTalk.actions[kTap].shortcut = shortcut(kModLeftCtrl, kKeyM);
  pushToTalk.competitive = true;
  config.profiles.push_back(pushToTalk);
  config.settings.idleTimeoutMs = 15 * 60 * 1000;
  config.settings.profileCycleEnabled = true;
  config.settings.defaultProfile = 0;
  config.activeProfile = 2;

  CHECK_EQ(controller.execute(putCommand(config)), std::string("OK"));
  const std::string reply = controller.execute("GET CONFIG");
  CHECK_EQ(reply.substr(0, 10), std::string("OK CONFIG "));

  std::vector<uint8_t> blob;
  CHECK(base64Decode(reply.substr(10), blob));
  Config back;
  CHECK(decodeConfig(blob.data(), blob.size(), back, nullptr));
  CHECK(back == config);
  CHECK_EQ(back.profiles.size(), 3u);
  if (back.profiles.size() != 3) return;
  CHECK_EQ(back.profiles[1].name, std::string("Elden Ring"));
  CHECK_EQ(back.profiles[1].gameMatch, std::string("eldenring.exe"));
  CHECK_EQ(back.profiles[1].actions[kDoublePress].steps[1].text,
           std::string("/dance"));
  CHECK_EQ(back.activeProfile, 2);
}

TEST("SET ACTIVE changes which Shortcut a Tap sends") {
  RecordingOutput output;
  Controller controller(output);
  CHECK_EQ(controller.execute(putCommand(twoProfileConfig())),
           std::string("OK"));

  std::vector<KeyboardReport> reports = tapOnce(controller, output, 1000);
  CHECK(!reports.empty() && reports[0].modifiers == kModLeftCtrl + kModLeftShift &&
        reports[0].keys[0] == kKeyM);

  CHECK_EQ(controller.execute("SET ACTIVE 1"), std::string("OK"));
  reports = tapOnce(controller, output, 2000);
  CHECK_EQ(reports.size(), 2u);
  if (reports.empty()) return;
  CHECK_EQ(reports[0].modifiers, kModLeftAlt);
  CHECK_EQ(reports[0].keys[0], kKeyK);
}

TEST("SET ACTIVE beyond the last Profile is rejected and changes nothing") {
  RecordingOutput output;
  Controller controller(output);
  controller.execute(putCommand(twoProfileConfig()));

  CHECK_EQ(controller.execute("SET ACTIVE 2").substr(0, 9),
           std::string("ERR RANGE"));
  const char* malformed[] = {"SET ACTIVE x", "SET ACTIVE ", "SET ACTIVE -1",
                             "SET ACTIVE +1", "SET ACTIVE  1", "SET ACTIVE 1x"};
  for (const char* command : malformed)
    CHECK_EQ(controller.execute(command).substr(0, 10),
             std::string("ERR FORMAT"));
  const std::vector<KeyboardReport> reports = tapOnce(controller, output, 1000);
  CHECK(!reports.empty() && reports[0].keys[0] == kKeyM);
}

TEST("A Profile whose Tap is unbound sends nothing on a Tap") {
  RecordingOutput output;
  Controller controller(output);
  Config config;
  config.profiles.push_back(profileWithTap("Empty", Action()));
  controller.execute(putCommand(config));

  CHECK(tapOnce(controller, output, 1000).empty());
}

TEST("FORGET asks the board to clear the Bluetooth pairing") {
  RecordingOutput output;
  Controller controller(output);

  CHECK_EQ(controller.execute("FORGET"), std::string("OK"));
  CHECK_EQ(output.forgetRequests, 1u);
}

TEST("FORGET leaves the configuration alone") {
  RecordingOutput output;
  Controller controller(output);
  controller.execute(putCommand(twoProfileConfig()));
  const std::string before = controller.execute("GET CONFIG");
  const size_t saves = output.saves.size();

  controller.execute("FORGET");

  CHECK_EQ(controller.execute("GET CONFIG"), before);
  CHECK_EQ(output.saves.size(), saves);
}
