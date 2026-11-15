// Sequence Actions: Shortcuts, US-layout text and Pauses played in order by
// the Controller without blocking, with Pause variation.
#include "test_framework.h"
#include "test_support.h"

using namespace macropedal;
using namespace testsupport;

namespace {

const uint32_t kHoldMs = Controller::kShortcutHoldMs;
const uint32_t kGapMs = Controller::kKeyGapMs;

// A report and the tick at which the Controller sent it.
struct TimedReport {
  uint32_t atMs;
  KeyboardReport report;
};

// Like play(), but records when each keyboard report was sent.
template <size_t N>
std::vector<TimedReport> playTimed(Controller& controller,
                                   RecordingOutput& sink,
                                   const PedalEdge (&edges)[N],
                                   uint32_t startMs, uint32_t endMs) {
  std::vector<TimedReport> timed;
  size_t next = 0;
  for (uint32_t t = startMs; t <= endMs; ++t) {
    const size_t before = sink.keyboard.size();
    while (next < N && edges[next].atMs == t) {
      controller.pedalChanged(edges[next].down, t);
      ++next;
    }
    controller.tick(t);
    for (size_t i = before; i < sink.keyboard.size(); ++i) {
      TimedReport r = {t, sink.keyboard[i]};
      timed.push_back(r);
    }
  }
  return timed;
}

std::vector<TimedReport> tapAndRun(Controller& controller,
                                   RecordingOutput& sink, uint32_t atMs,
                                   uint32_t untilMs) {
  const PedalEdge tap[] = {{true, atMs}, {false, atMs + 80}};
  return playTimed(controller, sink, tap, atMs, untilMs);
}

SequenceStep shortcutStep(uint8_t modifiers, uint8_t key) {
  SequenceStep step;
  step.type = SequenceStep::kShortcut;
  step.shortcut = shortcut(modifiers, key);
  return step;
}

SequenceStep pauseStep(uint16_t ms) {
  SequenceStep step;
  step.type = SequenceStep::kPause;
  step.pauseMs = ms;
  return step;
}

Action sequence(const std::vector<SequenceStep>& steps) {
  Action action;
  action.type = Action::kSequence;
  action.steps = steps;
  return action;
}

// Puts a configuration whose active Profile ("Chat") taps the given Action,
// plus a second Profile ("Other") that taps Enter.
void configure(Controller& controller, const Action& tap, bool variation,
               uint32_t idleTimeoutMs = Settings().idleTimeoutMs) {
  Config config;
  config.profiles.push_back(profileWithTap("Chat", tap));
  config.profiles[0].pauseVariation = variation;
  config.profiles.push_back(
      profileWithTap("Other", shortcutAction(0, kKeyEnter)));
  config.settings.idleTimeoutMs = idleTimeoutMs;
  CHECK_EQ(controller.execute(putCommand(config)), std::string("OK"));
}

// Enter, Pause, Enter.
Action enterPauseEnter(uint16_t pauseMs) {
  std::vector<SequenceStep> steps;
  steps.push_back(shortcutStep(0, kKeyEnter));
  steps.push_back(pauseStep(pauseMs));
  steps.push_back(shortcutStep(0, kKeyEnter));
  return sequence(steps);
}

Action textSequence(const std::string& text) {
  std::vector<SequenceStep> steps;
  steps.push_back(textStep(text));
  return sequence(steps);
}

// The key-down reports, in order, as (modifiers, key) Shortcuts.
std::vector<Shortcut> keyDowns(const std::vector<TimedReport>& reports) {
  std::vector<Shortcut> downs;
  for (const TimedReport& r : reports)
    if (!isRelease(r.report))
      downs.push_back(shortcut(r.report.modifiers, r.report.keys[0]));
  return downs;
}

std::vector<uint32_t> keyDownTimes(const std::vector<TimedReport>& reports) {
  std::vector<uint32_t> times;
  for (const TimedReport& r : reports)
    if (!isRelease(r.report)) times.push_back(r.atMs);
  return times;
}

const uint8_t kShift = kModLeftShift;

}  // namespace

TEST("A Sequence sends its Shortcut and text steps in order, each key pressed then released") {
  RecordingOutput sink;
  Controller controller(sink);
  std::vector<SequenceStep> steps;
  steps.push_back(shortcutStep(0, kKeyEnter));
  steps.push_back(textStep("/dance"));
  steps.push_back(shortcutStep(0, kKeyEnter));
  configure(controller, sequence(steps), false);

  const std::vector<TimedReport> reports = tapAndRun(controller, sink, 1000, 3000);

  const Shortcut expected[] = {
      shortcut(0, kKeyEnter), shortcut(0, 0x38) /* / */,
      shortcut(0, 0x07) /* d */, shortcut(0, 0x04) /* a */,
      shortcut(0, 0x11) /* n */, shortcut(0, 0x06) /* c */,
      shortcut(0, 0x08) /* e */, shortcut(0, kKeyEnter)};
  const std::vector<Shortcut> downs = keyDowns(reports);
  CHECK_EQ(downs.size(), 8u);
  for (size_t i = 0; i < 8 && i < downs.size(); ++i) {
    CHECK_EQ(downs[i].modifiers, expected[i].modifiers);
    CHECK_EQ(downs[i].key, expected[i].key);
  }
  // Every key down is followed by a release, so repeated keys register.
  CHECK_EQ(reports.size(), 16u);
  for (size_t i = 1; i < reports.size(); i += 2) CHECK(isRelease(reports[i].report));
}

TEST("With Pause variation off, keys and Pauses follow exact timing") {
  RecordingOutput sink;
  Controller controller(sink);
  configure(controller, enterPauseEnter(500), false);

  const std::vector<TimedReport> reports = tapAndRun(controller, sink, 1000, 3000);

  // Enter down at the Tap, up kShortcutHoldMs later; the Pause starts
  // kKeyGapMs after that and lasts exactly 500 ms.
  CHECK_EQ(reports.size(), 4u);
  if (reports.size() != 4) return;
  CHECK_EQ(reports[0].atMs, 1000u);
  CHECK_EQ(reports[1].atMs, 1000u + kHoldMs);
  CHECK(isRelease(reports[1].report));
  CHECK_EQ(reports[2].atMs, 1000u + kHoldMs + kGapMs + 500);
  CHECK_EQ(reports[3].atMs, 1000u + kHoldMs + kGapMs + 500 + kHoldMs);
  CHECK(isRelease(reports[3].report));
}

TEST("Each typed key stays down, and then up, for at least 40 ms, so a game polling once per frame sees both") {
  RecordingOutput sink;
  Controller controller(sink);
  configure(controller, textSequence("/dd"), false);

  const std::vector<TimedReport> reports = tapAndRun(controller, sink, 1000, 3000);

  // 40 ms covers one frame at 25 fps and above.
  CHECK_EQ(reports.size(), 6u);
  for (size_t i = 1; i < reports.size(); ++i)
    CHECK(reports[i].atMs - reports[i - 1].atMs >= 40u);
}

TEST("A Long Press during playback stops the Sequence without running its own Action") {
  RecordingOutput sink;
  Controller controller(sink);
  Config config;
  config.profiles.push_back(profileWithTap("Chat", enterPauseEnter(5000)));
  config.profiles[0].pauseVariation = false;
  config.profiles[0].actions[kLongPress] = shortcutAction(0, kKeyK);
  CHECK_EQ(controller.execute(putCommand(config)), std::string("OK"));

  // With Long Press bound, the Tap fires on its release at 1080. The Pedal
  // is then held from 2000 to 2700, a Long Press at 2500, mid-Pause.
  const PedalEdge edges[] = {
      {true, 1000}, {false, 1080}, {true, 2000}, {false, 2700}};
  const std::vector<Shortcut> downs =
      keyDowns(playTimed(controller, sink, edges, 1000, 9000));

  CHECK_EQ(downs.size(), 1u);  // only the first Enter
  CHECK(!downs.empty() && downs[0].key == kKeyEnter);
}

TEST("Pauses vary within +-15% by default, and do vary") {
  uint32_t shortest = 0xFFFFFFFFu, longest = 0;
  for (uint32_t seed = 1; seed <= 300; ++seed) {
    RecordingOutput sink;
    XorShiftRandom random(seed * 2654435761u);
    Controller controller(sink, random);
    configure(controller, enterPauseEnter(1000), true);

    const std::vector<uint32_t> downs =
        keyDownTimes(tapAndRun(controller, sink, 1000, 3000));
    CHECK_EQ(downs.size(), 2u);
    if (downs.size() != 2) return;
    const uint32_t pause = downs[1] - downs[0] - kHoldMs - kGapMs;
    CHECK(pause >= 850u);
    CHECK(pause <= 1150u);
    if (pause < shortest) shortest = pause;
    if (pause > longest) longest = pause;
  }
  // Spread over most of the range, not stuck at one value.
  CHECK(shortest < 880u);
  CHECK(longest > 1120u);
}

TEST("Text is typed with the US layout: letters, digits, shifted symbols, space, slash and Enter") {
  RecordingOutput sink;
  Controller controller(sink);
  configure(controller, textSequence("aZ09!@? /:\n"), false);

  const std::vector<Shortcut> downs =
      keyDowns(tapAndRun(controller, sink, 1000, 3000));
  const Shortcut expected[] = {
      shortcut(0, 0x04),       // a
      shortcut(kShift, 0x1D),  // Z
      shortcut(0, 0x27),       // 0
      shortcut(0, 0x26),       // 9
      shortcut(kShift, 0x1E),  // !
      shortcut(kShift, 0x1F),  // @
      shortcut(kShift, 0x38),  // ?
      shortcut(0, 0x2C),       // space
      shortcut(0, 0x38),       // /
      shortcut(kShift, 0x33),  // :
      shortcut(0, 0x28),       // newline types Enter
  };
  const size_t count = sizeof(expected) / sizeof(expected[0]);
  CHECK_EQ(downs.size(), count);
  for (size_t i = 0; i < count && i < downs.size(); ++i) {
    CHECK_EQ(downs[i].modifiers, expected[i].modifiers);
    CHECK_EQ(downs[i].key, expected[i].key);
  }
}

TEST("Characters a US layout cannot type are skipped") {
  RecordingOutput sink;
  Controller controller(sink);
  configure(controller, textSequence("a\xC3\xA9" "b"), false);  // a, e-acute, b

  const std::vector<Shortcut> downs =
      keyDowns(tapAndRun(controller, sink, 1000, 3000));
  CHECK_EQ(downs.size(), 2u);
  if (downs.size() != 2) return;
  CHECK_EQ(downs[0].key, 0x04);
  CHECK_EQ(downs[1].key, 0x05);
}

TEST("The Pedal stays responsive during playback: a Gesture stops the Sequence, and the next one starts it again") {
  RecordingOutput sink;
  Controller controller(sink);
  configure(controller, enterPauseEnter(5000), false);

  // A Tap at 1 s starts it; a Tap at 2 s (mid-Pause) stops it; a Tap at 8 s
  // starts it again.
  const PedalEdge taps[] = {{true, 1000}, {false, 1080}, {true, 2000},
                            {false, 2080}, {true, 8000}, {false, 8080}};
  const std::vector<uint32_t> downs =
      keyDownTimes(playTimed(controller, sink, taps, 1000, 9000));

  CHECK_EQ(downs.size(), 2u);
  if (downs.size() != 2) return;
  CHECK_EQ(downs[0], 1000u);
  CHECK_EQ(downs[1], 8000u);
}

TEST("A Gesture while a Sequence key is down releases it") {
  RecordingOutput sink;
  Controller controller(sink);
  configure(controller, textSequence("aaaa"), false);

  // The second Tap lands while the second 'a' is down (80..120 ms in).
  const PedalEdge taps[] = {
      {true, 1000}, {false, 1050}, {true, 1100}, {false, 1150}};
  const std::vector<TimedReport> reports =
      playTimed(controller, sink, taps, 1000, 2000);

  CHECK_EQ(keyDowns(reports).size(), 2u);
  CHECK(!reports.empty() && isRelease(reports.back().report));
  CHECK(!reports.empty() && reports.back().atMs == 1100u);
}

TEST("Sleep waits for a playing Sequence, then follows at once if the Idle Timeout has passed") {
  RecordingOutput sink;
  Controller controller(sink);
  configure(controller, enterPauseEnter(5000), false, 1000);
  controller.start(false, 0);

  const PedalEdge tap[] = {{true, 100}, {false, 180}};
  play(controller, tap, 0, 5100);
  CHECK_EQ(sink.sleepRequests, 0u);
  CHECK_EQ(sink.keyboard.size(), 2u);  // the first Enter; now in the Pause

  // The last Enter is released at 100 + 40 + 40 + 5000 + 40 = 5220.
  for (uint32_t t = 5101; t < 5220; ++t) controller.tick(t);
  CHECK_EQ(sink.sleepRequests, 0u);
  controller.tick(5220);
  CHECK_EQ(sink.keyboard.size(), 4u);
  CHECK_EQ(sink.sleepRequests, 1u);
}

TEST("Changing the Active Profile mid-Sequence stops it and releases the key that is down") {
  RecordingOutput sink;
  Controller controller(sink);
  configure(controller, textSequence("aaaa"), false);

  const PedalEdge tap[] = {{true, 1000}, {false, 1080}};
  play(controller, tap, 1000, 1010);  // the first 'a' is down
  CHECK_EQ(controller.execute("SET ACTIVE 1"), std::string("OK"));
  CHECK_EQ(sink.keyboard.size(), 2u);
  CHECK(sink.keyboard.size() == 2 && isRelease(sink.keyboard[1]));

  for (uint32_t t = 1011; t <= 2000; ++t) controller.tick(t);
  CHECK_EQ(sink.keyboard.size(), 2u);  // nothing more from the Sequence
}
