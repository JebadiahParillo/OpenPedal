// The Controller validates every PUT CONFIG against the limits and Profile
// rules, and rejects it with a clear reply, keeping its configuration.
#include <string>

#include "test_framework.h"
#include "test_support.h"

using namespace macropedal;
using namespace testsupport;

namespace {

std::string errorCode(const std::string& reply) {
  // "ERR <CODE> <message>"
  if (reply.compare(0, 4, "ERR ") != 0) return reply;
  return reply.substr(4, reply.find(' ', 4) - 4);
}

bool mentions(const std::string& reply, const std::string& text) {
  return reply.find(text) != std::string::npos;
}

Action sequenceOf(size_t steps, const std::string& text) {
  Action action;
  action.type = Action::kSequence;
  for (size_t i = 0; i < steps; ++i) action.steps.push_back(textStep(text));
  return action;
}

// PUTs config into a Controller that already holds twoProfileConfig(), and
// checks a rejection leaves that configuration in place.
std::string putExpectingRejection(const Config& config) {
  RecordingOutput output;
  Controller controller(output);
  controller.execute(putCommand(twoProfileConfig()));
  const std::string before = controller.execute("GET CONFIG");

  const std::string reply = controller.execute(putCommand(config));
  CHECK_EQ(controller.execute("GET CONFIG"), before);
  return reply;
}

}  // namespace

TEST("33 Profiles are rejected; 32 are accepted") {
  Config config;
  for (int i = 0; i < 33; ++i)
    config.profiles.push_back(profileWithTap("P", Action()));
  const std::string reply = putExpectingRejection(config);
  CHECK_EQ(errorCode(reply), std::string("LIMIT"));
  CHECK(mentions(reply, "33 Profiles"));

  config.profiles.pop_back();
  RecordingOutput output;
  Controller controller(output);
  CHECK_EQ(controller.execute(putCommand(config)), std::string("OK"));
}

TEST("A Sequence of 65 steps is rejected; 64 are accepted") {
  Config config = twoProfileConfig();
  config.profiles[1].actions[kDoublePress] = sequenceOf(65, "x");
  const std::string reply = putExpectingRejection(config);
  CHECK_EQ(errorCode(reply), std::string("LIMIT"));
  CHECK(mentions(reply, "Profile 1"));
  CHECK(mentions(reply, "Double Press"));
  CHECK(mentions(reply, "65 steps"));

  config.profiles[1].actions[kDoublePress] = sequenceOf(64, "x");
  CHECK(validateConfig(config, nullptr));
}

TEST("A text step of 129 characters is rejected; 128 are accepted") {
  Config config = twoProfileConfig();
  config.profiles[0].actions[kTap] = sequenceOf(1, std::string(129, 'a'));
  const std::string reply = putExpectingRejection(config);
  CHECK_EQ(errorCode(reply), std::string("LIMIT"));
  CHECK(mentions(reply, "129 characters"));

  config.profiles[0].actions[kTap] = sequenceOf(1, std::string(128, 'a'));
  CHECK(validateConfig(config, nullptr));
}

TEST("A Competitive Profile may not contain a Sequence") {
  Config config = twoProfileConfig();
  config.profiles[1].competitive = true;
  config.profiles[1].actions[kLongPress] = sequenceOf(2, "gg");
  const std::string reply = putExpectingRejection(config);
  CHECK_EQ(errorCode(reply), std::string("RULE"));
  CHECK(mentions(reply, "Competitive"));
}

TEST("A Profile with a Hold may bind no other Gesture") {
  Config config = twoProfileConfig();
  Action hold;
  hold.type = Action::kHold;
  hold.shortcut = shortcut(kModLeftCtrl, kKeyM);
  config.profiles[0].actions[kTap] = hold;
  config.profiles[0].actions[kDoublePress] = shortcutAction(0, kKeyK);
  const std::string reply = putExpectingRejection(config);
  CHECK_EQ(errorCode(reply), std::string("RULE"));
  CHECK(mentions(reply, "Hold"));

  config.profiles[0].actions[kDoublePress] = Action();
  CHECK(validateConfig(config, nullptr));
}

TEST("The Default Profile must exist") {
  Config config = twoProfileConfig();
  config.settings.defaultProfile = 2;
  CHECK_EQ(errorCode(putExpectingRejection(config)), std::string("RULE"));
}

TEST("The Active Profile must exist") {
  Config config = twoProfileConfig();
  config.activeProfile = 5;
  CHECK_EQ(errorCode(putExpectingRejection(config)), std::string("RULE"));
}

TEST("A configuration with no Profiles is rejected") {
  CHECK_EQ(errorCode(putExpectingRejection(Config())), std::string("RULE"));
}

TEST("A configuration from a different protocol version is rejected") {
  std::vector<uint8_t> blob = encodeConfig(twoProfileConfig());
  blob[4] = kProtocolVersion + 1;  // the format version byte follows "MPCF"

  RecordingOutput output;
  Controller controller(output);
  const std::string reply = controller.execute(
      "PUT CONFIG " + base64Encode(blob.data(), blob.size()));
  CHECK_EQ(errorCode(reply), std::string("VERSION"));
  CHECK(mentions(reply, "version 2"));
}

TEST("Malformed payloads are rejected as FORMAT errors") {
  RecordingOutput output;
  Controller controller(output);
  CHECK_EQ(errorCode(controller.execute("PUT CONFIG not*base64")),
           std::string("FORMAT"));

  std::vector<uint8_t> blob = encodeConfig(twoProfileConfig());
  blob.pop_back();  // truncated
  CHECK_EQ(errorCode(controller.execute(
               "PUT CONFIG " + base64Encode(blob.data(), blob.size()))),
           std::string("FORMAT"));

  blob = encodeConfig(twoProfileConfig());
  blob.push_back(0);  // trailing garbage
  CHECK_EQ(errorCode(controller.execute(
               "PUT CONFIG " + base64Encode(blob.data(), blob.size()))),
           std::string("FORMAT"));
}

TEST("A configuration over the size limit is rejected") {
  Config config;
  for (size_t i = 0; i < kMaxProfiles; ++i) {
    Profile profile = profileWithTap("P", sequenceOf(64, std::string(128, 'a')));
    config.profiles.push_back(profile);
  }
  ConfigError error;
  CHECK(!validateConfig(config, &error));
  CHECK_EQ(errorCodeName(error.code), std::string("LIMIT"));
  CHECK(mentions(error.message, "bytes"));
}

TEST("The Configurator's check rejects strings too long to store") {
  // validateConfig is what the Configurator runs before a put; it must not
  // pass something that would change when stored.
  Config config = twoProfileConfig();
  config.profiles[0].name = std::string(256, 'n');
  ConfigError error;
  CHECK(!validateConfig(config, &error));
  CHECK_EQ(errorCodeName(error.code), std::string("LIMIT"));
  CHECK(mentions(error.message, "name"));

  config = twoProfileConfig();
  config.profiles[1].gameMatch = std::string(300, 'g');
  CHECK(!validateConfig(config, &error));
  CHECK(mentions(error.message, "Game Match"));

  config = twoProfileConfig();
  config.profiles[0].name = std::string(255, 'n');
  CHECK(validateConfig(config, nullptr));
}

TEST("The Configurator's check reports the real length of long text") {
  Config config = twoProfileConfig();
  config.profiles[0].actions[kTap] = sequenceOf(1, std::string(300, 'a'));
  ConfigError error;
  CHECK(!validateConfig(config, &error));
  CHECK(mentions(error.message, "300 characters"));

  config.profiles[0].actions[kTap] = sequenceOf(300, "a");
  CHECK(!validateConfig(config, &error));
  CHECK(mentions(error.message, "300 steps"));
}
