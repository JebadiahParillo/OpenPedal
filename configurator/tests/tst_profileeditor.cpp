// The Profile and Action editor against the real Controller core, through an
// in-memory link: every Action type on every Gesture is written, read back
// and played by the Controller, and every edit the Configurator refuses is
// one the Controller rejects, for the same reason.
#include <QSignalSpy>
#include <QTest>

#include "Base64.h"
#include "Config.h"
#include "ControllerLink.h"
#include "PedalSession.h"

using namespace macropedal;

namespace {

const uint8_t kKeyA = 0x04;
const uint8_t kKeyC = 0x06;
const uint8_t kKeyD = 0x07;
const uint8_t kKeyE = 0x08;
const uint8_t kKeyK = 0x0E;
const uint8_t kKeyN = 0x11;
const uint8_t kKeyEnter = 0x28;
const uint8_t kKeySlash = 0x38;
const uint8_t kKeyF13 = 0x68;

// Actions as the QML editor builds them.
QVariantMap shortcut(int modifiers, int key, int type = PedalSession::ShortcutAction) {
  return {{"type", type}, {"modifiers", modifiers}, {"key", key}};
}
QVariantMap hold(int modifiers, int key) {
  return shortcut(modifiers, key, PedalSession::HoldAction);
}
QVariantMap mediaKey(int usage) {
  return {{"type", PedalSession::MediaKeyAction}, {"mediaKey", usage}};
}
QVariantMap nothing() { return {{"type", PedalSession::NoAction}}; }
QVariantMap shortcutStep(int modifiers, int key) {
  return {{"type", PedalSession::ShortcutStep}, {"modifiers", modifiers}, {"key", key}};
}
QVariantMap textStep(const QString& text) {
  return {{"type", PedalSession::TextStep}, {"text", text}};
}
QVariantMap pauseStep(int ms) {
  return {{"type", PedalSession::PauseStep}, {"pauseMs", ms}};
}
QVariantMap sequence(const QVariantList& steps) {
  return {{"type", PedalSession::SequenceAction}, {"steps", steps}};
}

Profile named(const std::string& name) {
  Profile p;
  p.name = name;
  return p;
}

Profile tapping(const std::string& name, uint8_t key) {
  Profile p = named(name);
  p.actions[kTap].type = Action::kShortcut;
  p.actions[kTap].shortcut.key = key;
  return p;
}

std::string putCommand(const Config& config) {
  const std::vector<uint8_t> bytes = encodeConfig(config);
  return "PUT CONFIG " + base64Encode(bytes.data(), bytes.size());
}

// The keys pressed, in order, ignoring releases.
QList<int> keysPressed(const std::vector<KeyboardReport>& reports) {
  QList<int> keys;
  for (const KeyboardReport& report : reports)
    if (report.keys[0] != 0) keys << report.keys[0];
  return keys;
}

}  // namespace

class ProfileEditorTest : public QObject {
  Q_OBJECT

 private:
  // Loads config onto the Controller.
  static void put(ControllerLink& pedal, const Config& config) {
    const QByteArray reply =
        QByteArray::fromStdString(pedal.controller.execute(putCommand(config)));
    QVERIFY2(reply == "OK", reply.constData());
  }

  static bool connectAndRead(PedalSession& session) {
    session.connectToPedal();
    return QTest::qWaitFor(
        [&] { return session.state() == PedalSession::State::Ready; }, 2000);
  }

  static bool saveAndWait(PedalSession& session) {
    QSignalSpy saved(&session, &PedalSession::saved);
    session.save();
    return saved.wait(2000) || saved.count() == 1;
  }

  // What the Controller says when it is sent forced anyway: the message of
  // its "ERR <CODE> <message>" reply, or the whole reply if it accepted.
  static QString controllerRefusal(const Config& forced) {
    ControllerLink fresh;
    const QString reply =
        QString::fromStdString(fresh.controller.execute(putCommand(forced)));
    if (!reply.startsWith("ERR ")) return reply;
    return reply.section(' ', 2);
  }

  // A session connected to a Controller holding config.
  struct Editor {
    ControllerLink pedal;
    PedalSession session{pedal};
  };
  static void open(Editor& editor, const Config& config) {
    put(editor.pedal, config);
    QVERIFY(connectAndRead(editor.session));
  }

  static Config oneEmptyProfile() {
    Config config;
    config.profiles.push_back(named("Game"));
    return config;
  }

 private slots:
  // --- Actions ------------------------------------------------------------

  void everyActionTypeOnEveryGestureIsSavedAndReadsBackTheSame_data() {
    QTest::addColumn<int>("gesture");
    QTest::addColumn<QVariantMap>("action");
    const char* gestures[] = {"Tap", "Long Press", "Double Press", "Triple Press"};
    for (int g = 0; g < 4; ++g) {
      QTest::addRow("%s Shortcut", gestures[g])
          << g << shortcut(PedalSession::Ctrl | PedalSession::Shift, kKeyF13);
      QTest::addRow("%s Sequence", gestures[g])
          << g << sequence({shortcutStep(0, kKeyEnter), textStep("/dance"),
                            pauseStep(250), shortcutStep(PedalSession::Alt, kKeyK)});
      QTest::addRow("%s Hold", gestures[g]) << g << hold(PedalSession::Win, kKeyK);
      QTest::addRow("%s Media Key", gestures[g]) << g << mediaKey(kMediaVolumeDown);
    }
  }

  void everyActionTypeOnEveryGestureIsSavedAndReadsBackTheSame() {
    QFETCH(int, gesture);
    QFETCH(QVariantMap, action);
    Editor editor;
    open(editor, oneEmptyProfile());

    QVERIFY2(editor.session.setAction(0, gesture, action),
             qPrintable(editor.session.error()));
    QVERIFY(editor.session.hasUnsavedChanges());
    QVERIFY(saveAndWait(editor.session));
    QVERIFY2(editor.session.error().isEmpty(), qPrintable(editor.session.error()));

    PedalSession reader(editor.pedal);
    QVERIFY(connectAndRead(reader));
    const QVariantMap readBack = reader.action(0, gesture);
    QCOMPARE(readBack.value("type").toInt(), action.value("type").toInt());
    // Re-applying what was read changes nothing: the round trip is exact.
    QVERIFY(reader.setAction(0, gesture, readBack));
    QVERIFY(!reader.hasUnsavedChanges());
    QVERIFY(reader.config() == editor.session.config());
    for (int g = 0; g < 4; ++g)
      if (g != gesture)
        QCOMPARE(reader.action(0, g).value("type").toInt(), int(PedalSession::NoAction));
  }

  void aSavedSequenceIsTypedStepByStep() {
    Editor editor;
    open(editor, oneEmptyProfile());

    QVERIFY(editor.session.setAction(
        0, PedalSession::Tap,
        sequence({shortcutStep(0, kKeyEnter), textStep("/dance"), pauseStep(100),
                  shortcutStep(0, kKeyEnter)})));
    QVERIFY(editor.session.setPauseVariation(0, false));
    QVERIFY(saveAndWait(editor.session));

    const std::vector<KeyboardReport> reports = editor.pedal.press(80, 1500);
    QCOMPARE(keysPressed(reports),
             QList<int>({kKeyEnter, kKeySlash, kKeyD, kKeyA, kKeyN, kKeyC, kKeyE,
                         kKeyEnter}));
  }

  void aSavedHoldKeepsItsShortcutDownExactlyAsLongAsThePedal() {
    Editor editor;
    open(editor, oneEmptyProfile());

    QVERIFY(editor.session.setAction(0, PedalSession::Tap,
                                     hold(PedalSession::Ctrl, kKeyK)));
    QVERIFY(saveAndWait(editor.session));

    const std::vector<KeyboardReport> reports = editor.pedal.press(700, 900);
    QCOMPARE(editor.pedal.keyboardWhileDown.size(), size_t(1));  // down at once
    QCOMPARE(int(editor.pedal.keyboardWhileDown[0].modifiers), int(kModLeftCtrl));
    QCOMPARE(editor.pedal.keyboardWhileDown[0].keys[0], kKeyK);
    QCOMPARE(reports.size(), size_t(2));  // released with the Pedal
    QCOMPARE(reports[1].keys[0], uint8_t(0));
  }

  void aSavedMediaKeySendsItsConsumerUsage_data() {
    QTest::addColumn<int>("usage");
    for (const QVariant& choice : PedalSession::mediaKeyChoices()) {
      const QVariantMap key = choice.toMap();
      QTest::addRow("%s", qPrintable(key.value("name").toString()))
          << key.value("usage").toInt();
    }
  }

  void aSavedMediaKeySendsItsConsumerUsage() {
    QFETCH(int, usage);
    Editor editor;
    open(editor, oneEmptyProfile());

    QVERIFY(editor.session.setAction(0, PedalSession::Tap, mediaKey(usage)));
    QVERIFY(saveAndWait(editor.session));

    editor.pedal.tap();
    QCOMPARE(editor.pedal.consumer, std::vector<uint16_t>({uint16_t(usage), 0}));
  }

  void theSixMediaKeysAreOffered() {
    QStringList names;
    for (const QVariant& choice : PedalSession::mediaKeyChoices())
      names << choice.toMap().value("name").toString();
    QCOMPARE(names, QStringList({"Play/Pause", "Next Track", "Previous Track",
                                 "Volume Up", "Volume Down", "Mute"}));
  }

  void anActionCanBeCleared() {
    Editor editor;
    open(editor, defaultConfig());

    QVERIFY(editor.session.setAction(0, PedalSession::DoublePress, nothing()));
    QCOMPARE(editor.session.actionDescription(0, PedalSession::DoublePress),
             QString("Nothing"));
    QVERIFY(saveAndWait(editor.session));
    QCOMPARE(editor.pedal.controller.execute("GET CONFIG"),
             "OK CONFIG " + base64Encode(encodeConfig(editor.session.config()).data(),
                                         encodeConfig(editor.session.config()).size()));
  }

  void eachActionIsDescribedInWords_data() {
    QTest::addColumn<QVariantMap>("action");
    QTest::addColumn<QString>("description");
    QTest::newRow("nothing") << nothing() << "Nothing";
    QTest::newRow("shortcut") << shortcut(PedalSession::Ctrl | PedalSession::Shift, kKeyF13)
                              << "Ctrl+Shift+F13";
    QTest::newRow("hold") << hold(0, kKeyK) << "Hold K";
    QTest::newRow("media key") << mediaKey(kMediaPlayPause) << "Play/Pause";
    QTest::newRow("sequence")
        << sequence({shortcutStep(0, kKeyEnter), textStep("/dance"), pauseStep(250),
                     shortcutStep(PedalSession::Alt, kKeyK)})
        << "Enter, “/dance”, pause 250 ms, Alt+K";
    QTest::newRow("empty sequence") << sequence({}) << "An empty Sequence";
  }

  void eachActionIsDescribedInWords() {
    QFETCH(QVariantMap, action);
    QFETCH(QString, description);
    Editor editor;
    open(editor, oneEmptyProfile());

    QVERIFY2(editor.session.setAction(0, PedalSession::LongPress, action),
             qPrintable(editor.session.error()));
    QCOMPARE(editor.session.actionDescription(0, PedalSession::LongPress), description);
  }

  void aShortcutKeepsTheSideOfModifiersThatStayHeld() {
    Config config = oneEmptyProfile();
    config.profiles[0].actions[kLongPress].type = Action::kSequence;
    SequenceStep step;
    step.shortcut.modifiers = kModRightCtrl;
    step.shortcut.key = kKeyK;
    config.profiles[0].actions[kLongPress].steps.push_back(step);
    Editor editor;
    open(editor, config);

    // The UI shows Right Ctrl as Ctrl, and adds Shift.
    QVariantMap action = editor.session.action(0, PedalSession::LongPress);
    QVariantList steps = action.value("steps").toList();
    QVariantMap first = steps[0].toMap();
    QCOMPARE(first.value("modifiers").toInt(), int(PedalSession::Ctrl));
    first["modifiers"] = PedalSession::Ctrl | PedalSession::Shift;
    steps[0] = first;
    action["steps"] = steps;
    QVERIFY(editor.session.setAction(0, PedalSession::LongPress, action));

    QCOMPARE(int(editor.session.config().profiles[0].actions[kLongPress].steps[0]
                     .shortcut.modifiers),
             kModRightCtrl | kModLeftShift);
  }

  // --- Configurator-side input checks --------------------------------------

  void malformedActionsAreRefusedWithAReason_data() {
    QTest::addColumn<QVariantMap>("action");
    QTest::addColumn<QString>("reason");
    QTest::newRow("shortcut without a key") << shortcut(PedalSession::Ctrl, 0)
                                            << "A Shortcut needs one key.";
    QTest::newRow("hold without a key") << hold(PedalSession::Ctrl, 0)
                                        << "A Shortcut needs one key.";
    QTest::newRow("sequence step without a key")
        << sequence({shortcutStep(PedalSession::Ctrl, 0)}) << "A Shortcut needs one key.";
    QTest::newRow("pause too long")
        << sequence({pauseStep(65536)}) << "A Pause can be at most 65535 ms.";
    QTest::newRow("negative pause")
        << sequence({pauseStep(-1)}) << "A Pause can be at most 65535 ms.";
    QTest::newRow("text a US layout can't type")
        << sequence({textStep("café")})
        << "“é” can't be typed: text is typed as on a US keyboard layout.";
  }

  void malformedActionsAreRefusedWithAReason() {
    QFETCH(QVariantMap, action);
    QFETCH(QString, reason);
    Editor editor;
    open(editor, oneEmptyProfile());

    QVERIFY(!editor.session.setAction(0, PedalSession::Tap, action));
    QCOMPARE(editor.session.error(), reason);
    QVERIFY(!editor.session.hasUnsavedChanges());
  }

  void textMayUseNewlinesAndTabs() {
    Editor editor;
    open(editor, oneEmptyProfile());
    QVERIFY2(editor.session.setAction(0, PedalSession::Tap,
                                      sequence({textStep("a\tb\nc")})),
             qPrintable(editor.session.error()));
  }

  // --- Parity: refused here exactly when the Controller rejects -----------

  void aSequenceInACompetitiveProfileIsRefusedLikeTheController() {
    Config config = oneEmptyProfile();
    config.profiles[0].competitive = true;
    Editor editor;
    open(editor, config);
    const QVariantMap seq = sequence({textStep("gg")});

    QVERIFY(!editor.session.setAction(0, PedalSession::DoublePress, seq));

    Config forced = editor.session.config();
    forced.profiles[0].actions[kDoublePress].type = Action::kSequence;
    SequenceStep step;
    step.type = SequenceStep::kText;
    step.text = "gg";
    forced.profiles[0].actions[kDoublePress].steps.push_back(step);
    QCOMPARE(editor.session.error(), controllerRefusal(forced));
    QVERIFY(editor.session.error().contains("Competitive"));
  }

  void makingAProfileWithASequenceCompetitiveIsRefusedLikeTheController() {
    Editor editor;
    open(editor, oneEmptyProfile());
    QVERIFY(editor.session.setAction(0, PedalSession::Tap, sequence({textStep("gg")})));

    QVERIFY(!editor.session.setCompetitive(0, true));
    QVERIFY(!editor.session.competitive(0));

    Config forced = editor.session.config();
    forced.profiles[0].competitive = true;
    QCOMPARE(editor.session.error(), controllerRefusal(forced));
  }

  void competitiveProfilesMayHoldShortcutsHoldsAndMediaKeys() {
    Editor editor;
    open(editor, oneEmptyProfile());
    QVERIFY(editor.session.setCompetitive(0, true));

    QVERIFY(editor.session.setAction(0, PedalSession::Tap, shortcut(0, kKeyK)));
    QVERIFY(editor.session.setAction(0, PedalSession::DoublePress, mediaKey(kMediaMute)));
    QVERIFY(editor.session.setAction(0, PedalSession::Tap, nothing()));
    QVERIFY(editor.session.setAction(0, PedalSession::DoublePress, nothing()));
    QVERIFY(editor.session.setAction(0, PedalSession::LongPress, hold(0, kKeyK)));
    QVERIFY(saveAndWait(editor.session));
    QVERIFY(editor.session.error().isEmpty());
  }

  void competitiveRulesWarningNamesTheGames() {
    const QString warning = PedalSession::competitiveWarning();
    QVERIFY(warning.contains("CS2"));
    QVERIFY(warning.contains("FACEIT"));
    QVERIFY(warning.contains("Blizzard"));
  }

  void aHoldBesideAnotherGestureIsRefusedLikeTheController_data() {
    QTest::addColumn<bool>("holdFirst");
    QTest::newRow("hold, then another Gesture") << true;
    QTest::newRow("another Gesture, then a hold") << false;
  }

  void aHoldBesideAnotherGestureIsRefusedLikeTheController() {
    QFETCH(bool, holdFirst);
    Config config = oneEmptyProfile();
    Action& first = config.profiles[0].actions[kTap];
    first.type = holdFirst ? Action::kHold : Action::kShortcut;
    first.shortcut.key = kKeyK;
    Editor editor;
    open(editor, config);

    const QVariantMap second = holdFirst ? mediaKey(kMediaMute) : hold(0, kKeyF13);
    QVERIFY(!editor.session.setAction(0, PedalSession::LongPress, second));

    Config forced = editor.session.config();
    Action& added = forced.profiles[0].actions[kLongPress];
    if (holdFirst) {
      added.type = Action::kMediaKey;
      added.mediaKey = kMediaMute;
    } else {
      added.type = Action::kHold;
      added.shortcut.key = kKeyF13;
    }
    QCOMPARE(editor.session.error(), controllerRefusal(forced));
    QVERIFY(editor.session.error().contains("Hold"));
  }

  void aSequenceOverTheStepLimitIsRefusedLikeTheController() {
    Editor editor;
    open(editor, oneEmptyProfile());
    QVariantList steps;
    for (size_t i = 0; i < kMaxSequenceSteps; ++i) steps << shortcutStep(0, kKeyK);
    QVERIFY(editor.session.setAction(0, PedalSession::Tap, sequence(steps)));

    steps << shortcutStep(0, kKeyK);
    QVERIFY(!editor.session.setAction(0, PedalSession::Tap, sequence(steps)));

    Config forced = editor.session.config();
    forced.profiles[0].actions[kTap].steps.push_back(
        forced.profiles[0].actions[kTap].steps.back());
    QCOMPARE(editor.session.error(), controllerRefusal(forced));
  }

  void textOverTheCharacterLimitIsRefusedLikeTheController() {
    Editor editor;
    open(editor, oneEmptyProfile());
    const QString limit(int(kMaxTextStepChars), 'x');
    QVERIFY(editor.session.setAction(0, PedalSession::Tap, sequence({textStep(limit)})));

    QVERIFY(!editor.session.setAction(0, PedalSession::Tap,
                                      sequence({textStep(limit + "x")})));

    Config forced = editor.session.config();
    forced.profiles[0].actions[kTap].steps[0].text += "x";
    QCOMPARE(editor.session.error(), controllerRefusal(forced));
  }

  void aMediaKeyTheControllerDoesNotSupportIsRefusedLikeTheController() {
    Editor editor;
    open(editor, oneEmptyProfile());

    QVERIFY(!editor.session.setAction(0, PedalSession::Tap, mediaKey(0x0030)));

    Config forced = editor.session.config();
    forced.profiles[0].actions[kTap].type = Action::kMediaKey;
    forced.profiles[0].actions[kTap].mediaKey = 0x0030;
    QCOMPARE(editor.session.error(), controllerRefusal(forced));
  }

  void aProfileOverTheLimitIsRefusedLikeTheController() {
    Config config;
    for (size_t i = 0; i < kMaxProfiles; ++i)
      config.profiles.push_back(named("P" + std::to_string(i)));
    Editor editor;
    open(editor, config);

    QCOMPARE(editor.session.addProfile(), -1);
    Config forced = editor.session.config();
    forced.profiles.push_back(named("New Profile"));
    QCOMPARE(editor.session.error(), controllerRefusal(forced));

    QCOMPARE(editor.session.duplicateProfile(0), -1);
    QCOMPARE(editor.session.error(), controllerRefusal(forced));
    QCOMPARE(editor.session.profileNames().size(), int(kMaxProfiles));
  }

  void theLastProfileCannotBeDeletedLikeTheController() {
    Editor editor;
    open(editor, oneEmptyProfile());

    QVERIFY(!editor.session.removeProfile(0));

    Config forced = editor.session.config();
    forced.profiles.clear();
    QCOMPARE(editor.session.error(), controllerRefusal(forced));
    QCOMPARE(editor.session.profileNames(), QStringList({"Game"}));
  }

  // The document stores a name's length in one byte, so a longer one could
  // only reach the Controller cut short: the shared rules refuse it first.
  void aNameLongerThanTheDocumentStoresIsRefused() {
    Editor editor;
    open(editor, oneEmptyProfile());
    const QString name(int(kMaxStringBytes) + 1, 'n');

    QVERIFY(editor.session.renameProfile(0, name.left(int(kMaxStringBytes))));
    QVERIFY(!editor.session.renameProfile(0, name));

    QCOMPARE(editor.session.error(),
             QString("Profile 0 name is 256 bytes; the limit is 255"));
  }

  // --- Profile fields -----------------------------------------------------

  void profileFieldsAreSavedAndReadBack() {
    Editor editor;
    open(editor, oneEmptyProfile());

    QVERIFY(editor.session.renameProfile(0, "  Elden Ring  "));
    QVERIFY(editor.session.setCompetitive(0, true));
    QVERIFY(editor.session.setPauseVariation(0, false));
    QVERIFY(editor.session.setMultiPressWindow(0, 450));
    QVERIFY(saveAndWait(editor.session));

    PedalSession reader(editor.pedal);
    QVERIFY(connectAndRead(reader));
    QCOMPARE(reader.profileNames(), QStringList({"Elden Ring"}));
    QVERIFY(reader.competitive(0));
    QVERIFY(!reader.pauseVariation(0));
    QCOMPARE(reader.multiPressWindow(0), 450);
  }

  void theMultiPressWindowDefaultsToTheControllers() {
    Editor editor;
    open(editor, oneEmptyProfile());

    QCOMPARE(editor.session.multiPressWindow(0), 0);  // the Controller's own
    QCOMPARE(PedalSession::defaultMultiPressWindow(), 300);
    QVERIFY(editor.session.pauseVariation(0));        // on by default
    QVERIFY(!editor.session.competitive(0));
  }

  void anOverriddenMultiPressWindowChangesWhenADoublePressIsRecognised() {
    Editor editor;
    open(editor, oneEmptyProfile());
    QVERIFY(editor.session.setAction(0, PedalSession::Tap, shortcut(0, kKeyK)));
    QVERIFY(editor.session.setAction(0, PedalSession::DoublePress, shortcut(0, kKeyF13)));
    QVERIFY(editor.session.setMultiPressWindow(0, 600));
    QVERIFY(saveAndWait(editor.session));

    // 400 ms after the release, the default window would have closed.
    QVERIFY(editor.pedal.press(80, 480).empty());
  }

  void aMultiPressWindowOutsideWhatTheControllerStoresIsRefused() {
    Editor editor;
    open(editor, oneEmptyProfile());

    QVERIFY(!editor.session.setMultiPressWindow(0, 65536));
    QVERIFY(!editor.session.setMultiPressWindow(0, -1));
    QVERIFY(!editor.session.error().isEmpty());
    QCOMPARE(editor.session.multiPressWindow(0), 0);
  }

  void aProfileNeedsAName() {
    Editor editor;
    open(editor, oneEmptyProfile());

    QVERIFY(!editor.session.renameProfile(0, "   "));
    QCOMPARE(editor.session.error(), QString("A Profile needs a name."));
    QCOMPARE(editor.session.profileNames(), QStringList({"Game"}));
  }

  // --- Profile list -------------------------------------------------------

  void aNewProfileIsAddedAtTheEndWithNothingBound() {
    Editor editor;
    open(editor, oneEmptyProfile());

    QCOMPARE(editor.session.addProfile(), 1);

    QCOMPARE(editor.session.profileNames(), QStringList({"Game", "New Profile"}));
    for (int g = 0; g < 4; ++g)
      QCOMPARE(editor.session.action(1, g).value("type").toInt(), int(PedalSession::NoAction));
    QVERIFY(editor.session.hasUnsavedChanges());
  }

  void aDuplicateFollowsItsOriginalWithoutItsGameMatch() {
    Config config;
    config.profiles.push_back(tapping("Elden Ring", kKeyK));
    config.profiles[0].gameMatch = "eldenring.exe";
    config.profiles[0].competitive = true;
    config.profiles.push_back(named("Desktop"));
    Editor editor;
    open(editor, config);

    QCOMPARE(editor.session.duplicateProfile(0), 1);

    QCOMPARE(editor.session.profileNames(),
             QStringList({"Elden Ring", "Elden Ring copy", "Desktop"}));
    const Profile& copy = editor.session.config().profiles[1];
    QVERIFY(copy.actions[kTap] == config.profiles[0].actions[kTap]);
    QVERIFY(copy.competitive);
    // Two Profiles matching one game would never both be used.
    QCOMPARE(editor.session.gameMatch(1), QString());
  }

  void deletingAProfileKeepsTheActiveAndDefaultProfilesOnTheirProfiles() {
    Config config;
    config.profiles = {named("A"), named("B"), named("C")};
    config.activeProfile = 2;
    config.settings.defaultProfile = 1;
    Editor editor;
    open(editor, config);

    QVERIFY(editor.session.removeProfile(0));

    QCOMPARE(editor.session.profileNames(), QStringList({"B", "C"}));
    QCOMPARE(editor.session.activeProfile(), 1);   // still C
    QCOMPARE(editor.session.defaultProfile(), 0);  // still B
  }

  void deletingTheActiveProfileMakesTheDefaultProfileActive() {
    Config config;
    config.profiles = {named("A"), named("B"), named("C")};
    config.activeProfile = 2;
    config.settings.defaultProfile = 1;
    Editor editor;
    open(editor, config);

    QVERIFY(editor.session.removeProfile(2));

    QCOMPARE(editor.session.activeProfile(), 1);
    QVERIFY(saveAndWait(editor.session));
    QVERIFY(QByteArray::fromStdString(editor.pedal.controller.execute("STATUS"))
                .startsWith("OK STATUS active=1 "));
  }

  void deletingTheDefaultProfileMakesTheFirstOneTheDefault() {
    Config config;
    config.profiles = {named("A"), named("B"), named("C")};
    config.settings.defaultProfile = 1;
    Editor editor;
    open(editor, config);

    QVERIFY(editor.session.removeProfile(1));

    QCOMPARE(editor.session.defaultProfile(), 0);
  }

  void movingAProfileKeepsTheActiveAndDefaultProfilesOnTheirProfiles_data() {
    QTest::addColumn<int>("from");
    QTest::addColumn<int>("to");
    QTest::addColumn<QStringList>("order");
    QTest::addColumn<int>("active");  // was C
    QTest::addColumn<int>("defaultProfile");  // was A
    QTest::newRow("down") << 0 << 2 << QStringList({"B", "C", "A"}) << 1 << 2;
    QTest::newRow("up") << 2 << 0 << QStringList({"C", "A", "B"}) << 0 << 1;
    QTest::newRow("one step") << 1 << 2 << QStringList({"A", "C", "B"}) << 1 << 0;
  }

  void movingAProfileKeepsTheActiveAndDefaultProfilesOnTheirProfiles() {
    QFETCH(int, from);
    QFETCH(int, to);
    QFETCH(QStringList, order);
    QFETCH(int, active);
    QFETCH(int, defaultProfile);
    Config config;
    config.profiles = {named("A"), named("B"), named("C")};
    config.activeProfile = 2;
    Editor editor;
    open(editor, config);

    QVERIFY(editor.session.moveProfile(from, to));

    QCOMPARE(editor.session.profileNames(), order);
    QCOMPARE(editor.session.activeProfile(), active);
    QCOMPARE(editor.session.defaultProfile(), defaultProfile);
  }

  void movingAProfileOutOfRangeDoesNothing() {
    Editor editor;
    Config config;
    config.profiles = {named("A"), named("B")};
    open(editor, config);

    QVERIFY(!editor.session.moveProfile(0, 2));
    QVERIFY(!editor.session.moveProfile(-1, 0));
    QVERIFY(!editor.session.hasUnsavedChanges());
  }

  void aSaveAfterReorderingKeepsTheProfileTheControllerSwitchedTo() {
    Config config;
    config.profiles = {tapping("A", kKeyA), tapping("B", kKeyD), tapping("C", kKeyC)};
    Editor editor;
    open(editor, config);
    QVERIFY(editor.session.moveProfile(2, 0));  // C, A, B
    QVERIFY(editor.session.removeProfile(1));   // C, B

    // Meanwhile a Profile Cycle on the Pedal activates B (index 1 there).
    QCOMPARE(QByteArray::fromStdString(editor.pedal.controller.execute("SET ACTIVE 1")),
             QByteArray("OK"));
    QVERIFY(saveAndWait(editor.session));

    QCOMPARE(editor.session.activeProfile(), 1);  // B, in the new order
    QCOMPARE(keysPressed(editor.pedal.tap()), QList<int>({kKeyD}));
  }

  void switchingProfileWhileReorderedFollowsTheProfileNotItsOldPlace() {
    Config config;
    config.profiles = {named("A"), named("B"), named("C")};
    Editor editor;
    open(editor, config);
    QVERIFY(editor.session.moveProfile(0, 2));  // B, C, A (unsaved)

    // Automatic switching works on the Controller's order: C is 2 there.
    QVERIFY(editor.session.setActiveProfile(2));
    QVERIFY(QTest::qWaitFor([&] { return editor.session.activeProfile() == 1; }, 2000));
    QCOMPARE(editor.session.controllerConfig().activeProfile, uint8_t(2));
  }

  void editsToAProfileThatDoesNotExistAreIgnored() {
    Editor editor;
    open(editor, oneEmptyProfile());

    QVERIFY(!editor.session.setAction(1, PedalSession::Tap, shortcut(0, kKeyK)));
    QVERIFY(!editor.session.setAction(0, 4, shortcut(0, kKeyK)));
    QVERIFY(!editor.session.renameProfile(3, "X"));
    QVERIFY(!editor.session.removeProfile(1));
    QCOMPARE(editor.session.duplicateProfile(-1), -1);
    QVERIFY(!editor.session.hasUnsavedChanges());
  }
};

QTEST_GUILESS_MAIN(ProfileEditorTest)
#include "tst_profileeditor.moc"
