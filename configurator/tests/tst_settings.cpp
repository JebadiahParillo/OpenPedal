// The global settings (Idle Timeout, Profile Cycle, Default Profile) and
// Forget pairing, against the real Controller core through an in-memory
// link: each setting is saved, read back and takes effect on the Controller,
// and each refusal is the Controller's own.
#include <QSignalSpy>
#include <QTest>

#include "Base64.h"
#include "Config.h"
#include "ControllerLink.h"
#include "FakePedalLink.h"
#include "FakeSessionTimer.h"
#include "PedalSession.h"

using namespace macropedal;

namespace {

Profile named(const std::string& name) {
  Profile p;
  p.name = name;
  return p;
}

Config profiles(int count) {
  Config config;
  for (int i = 0; i < count; ++i) config.profiles.push_back(named("P" + std::to_string(i + 1)));
  return config;
}

std::string putCommand(const Config& config) {
  const std::vector<uint8_t> bytes = encodeConfig(config);
  return "PUT CONFIG " + base64Encode(bytes.data(), bytes.size());
}

QByteArray base64(const Config& config) {
  const std::vector<uint8_t> bytes = encodeConfig(config);
  return QByteArray::fromStdString(base64Encode(bytes.data(), bytes.size()));
}

// The configuration the Controller holds now.
Config controllerConfig(ControllerLink& pedal) {
  const std::string reply = pedal.controller.execute("GET CONFIG");
  std::vector<uint8_t> bytes;
  Config config;
  if (!base64Decode(reply.substr(std::string("OK CONFIG ").size()), bytes) ||
      !decodeConfig(bytes.data(), bytes.size(), config, nullptr))
    return Config();
  return config;
}

// Answers an opening fake link's version check, read and status.
bool answerConnection(FakePedalLink& link, PedalSession& session) {
  session.connectToPedal();
  link.finishOpening();
  if (link.takeSent() != "VERSION") return false;
  link.receive("OK VERSION protocol=1 firmware=0.2.0");
  if (link.takeSent() != "GET CONFIG") return false;
  link.receive("OK CONFIG " + base64(profiles(1)));
  if (link.takeSent() != "STATUS") return false;
  link.receive("OK STATUS active=0 profiles=1 battery=80 firmware=0.2.0");
  return session.state() == PedalSession::State::Ready;
}

int controllerActiveProfile(ControllerLink& pedal) {
  return controllerConfig(pedal).activeProfile;
}

}  // namespace

class SettingsTest : public QObject {
  Q_OBJECT

 private:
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

  struct Editor {
    ControllerLink pedal;
    PedalSession session{pedal};
  };
  static void open(Editor& editor, const Config& config) {
    put(editor.pedal, config);
    QVERIFY(connectAndRead(editor.session));
  }

 private slots:
  // --- Idle Timeout ---------------------------------------------------------

  void theIdleTimeoutIsReadFromTheController() {
    Config config = profiles(1);
    config.settings.idleTimeoutMs = 90 * 1000;
    Editor editor;
    open(editor, config);
    QVERIFY(editor.session.loaded());
    QCOMPARE(editor.session.idleTimeoutSeconds(), 90);
  }

  void aShorterIdleTimeoutMakesTheControllerSleepSooner() {
    Editor editor;
    open(editor, profiles(1));  // out of the box: 10 minutes
    editor.pedal.idle(2 * 60 * 1000);
    QCOMPARE(editor.pedal.sleepRequests, 0);

    QVERIFY(editor.session.setIdleTimeoutSeconds(60));
    QVERIFY(editor.session.hasUnsavedChanges());
    QVERIFY(saveAndWait(editor.session));
    QCOMPARE(controllerConfig(editor.pedal).settings.idleTimeoutMs, uint32_t(60 * 1000));

    // Counted from the last press (a save is not one).
    editor.pedal.tap();
    editor.pedal.idle(58 * 1000);
    QCOMPARE(editor.pedal.sleepRequests, 0);
    editor.pedal.idle(3 * 1000);
    QVERIFY(editor.pedal.sleepRequests > 0);
  }

  void anIdleTimeoutOfZeroMeansNeverSleep() {
    Config config = profiles(1);
    config.settings.idleTimeoutMs = 60 * 1000;
    Editor editor;
    open(editor, config);
    QVERIFY(editor.session.setIdleTimeoutSeconds(0));
    QVERIFY(saveAndWait(editor.session));

    editor.pedal.idle(30 * 60 * 1000);
    QCOMPARE(editor.pedal.sleepRequests, 0);
  }

  void anIdleTimeoutTheDocumentCannotHoldIsRefused_data() {
    QTest::addColumn<int>("seconds");
    QTest::newRow("negative") << -1;
    QTest::newRow("over the limit") << PedalSession::maxIdleTimeoutSeconds() + 1;
  }
  void anIdleTimeoutTheDocumentCannotHoldIsRefused() {
    QFETCH(int, seconds);
    Editor editor;
    open(editor, profiles(1));
    QVERIFY(!editor.session.setIdleTimeoutSeconds(seconds));
    QVERIFY(!editor.session.error().isEmpty());
    QVERIFY(!editor.session.hasUnsavedChanges());
  }

  void theLongestIdleTimeoutFitsTheDocument() {
    Editor editor;
    open(editor, profiles(1));
    QVERIFY(editor.session.setIdleTimeoutSeconds(PedalSession::maxIdleTimeoutSeconds()));
    QVERIFY(saveAndWait(editor.session));
    QCOMPARE(controllerConfig(editor.pedal).settings.idleTimeoutMs,
             uint32_t(PedalSession::maxIdleTimeoutSeconds()) * 1000u);
  }

  // --- Profile Cycle --------------------------------------------------------

  void profileCycleIsOffOutOfTheBox() {
    Editor editor;
    open(editor, profiles(2));
    QVERIFY(!editor.session.profileCycleEnabled());
    editor.pedal.press(3200, 3500);
    QCOMPARE(controllerActiveProfile(editor.pedal), 0);
  }

  void turningProfileCycleOnLetsAThreeSecondHoldStepToTheNextProfile() {
    Editor editor;
    open(editor, profiles(2));
    QVERIFY(editor.session.setProfileCycleEnabled(true));
    QVERIFY(saveAndWait(editor.session));
    QVERIFY(controllerConfig(editor.pedal).settings.profileCycleEnabled);

    editor.pedal.press(3200, 3500);
    QCOMPARE(controllerActiveProfile(editor.pedal), 1);
    QCOMPARE(editor.pedal.blinks, std::vector<uint8_t>({2}));

    PedalSession reader(editor.pedal);
    QVERIFY(connectAndRead(reader));
    QVERIFY(reader.profileCycleEnabled());
  }

  void turningProfileCycleOffStopsIt() {
    Config config = profiles(2);
    config.settings.profileCycleEnabled = true;
    Editor editor;
    open(editor, config);
    QVERIFY(editor.session.profileCycleEnabled());
    QVERIFY(editor.session.setProfileCycleEnabled(false));
    QVERIFY(saveAndWait(editor.session));

    editor.pedal.press(3200, 3500);
    QCOMPARE(controllerActiveProfile(editor.pedal), 0);
  }

  // --- Default Profile ------------------------------------------------------

  void theDefaultProfileIsSavedAndReadBack() {
    Editor editor;
    open(editor, profiles(3));
    QSignalSpy changed(&editor.session, &PedalSession::configChanged);
    QVERIFY(editor.session.setDefaultProfile(2));
    QCOMPARE(editor.session.defaultProfile(), 2);
    QVERIFY(changed.count() > 0);
    QVERIFY(saveAndWait(editor.session));
    QCOMPARE(int(controllerConfig(editor.pedal).settings.defaultProfile), 2);

    PedalSession reader(editor.pedal);
    QVERIFY(connectAndRead(reader));
    QCOMPARE(reader.defaultProfile(), 2);
  }

  void aDefaultProfileThatDoesNotExistIsRefusedLikeTheController() {
    Editor editor;
    open(editor, profiles(2));
    QVERIFY(!editor.session.setDefaultProfile(2));
    QVERIFY(!editor.session.setDefaultProfile(-1));
    QCOMPARE(editor.session.defaultProfile(), 0);
    QVERIFY(!editor.session.hasUnsavedChanges());

    Config forced = profiles(2);
    forced.settings.defaultProfile = 2;
    const QString reply = QString::fromStdString(ControllerLink().controller.execute(putCommand(forced)));
    QVERIFY(reply.startsWith("ERR "));
  }

  void theDefaultProfileFollowsItsProfileWhenMoved() {
    Editor editor;
    open(editor, profiles(3));
    QVERIFY(editor.session.setDefaultProfile(0));
    QVERIFY(editor.session.moveProfile(0, 2));
    QCOMPARE(editor.session.defaultProfile(), 2);
  }

  void settingsCanBeDiscarded() {
    Editor editor;
    open(editor, profiles(2));
    QVERIFY(editor.session.setIdleTimeoutSeconds(30));
    QVERIFY(editor.session.setProfileCycleEnabled(true));
    QVERIFY(editor.session.setDefaultProfile(1));
    editor.session.reload();
    QVERIFY(QTest::qWaitFor(
        [&] { return editor.session.state() == PedalSession::State::Ready; }, 2000));
    QCOMPARE(editor.session.idleTimeoutSeconds(), 600);
    QVERIFY(!editor.session.profileCycleEnabled());
    QCOMPARE(editor.session.defaultProfile(), 0);
    QVERIFY(!editor.session.hasUnsavedChanges());
  }

  void settingsCannotBeEditedBeforeTheConfigurationIsRead() {
    FakePedalLink link;
    FakeSessionTimer timer;
    PedalSession session(link, timer);
    QVERIFY(!session.setIdleTimeoutSeconds(60));
    QVERIFY(!session.setProfileCycleEnabled(true));
    QVERIFY(!session.setDefaultProfile(0));
    QCOMPARE(session.idleTimeoutSeconds(), -1);
    QVERIFY(!session.loaded());
  }

  // --- Forget pairing -------------------------------------------------------

  // Over USB the link carries on: only Bluetooth used the pairings.
  void forgettingPairingTellsTheControllerAndLeavesTheConfiguration() {
    Editor editor;
    open(editor, profiles(2));
    QSignalSpy forgotten(&editor.session, &PedalSession::pairingForgotten);

    QVERIFY(editor.session.forgetPairing());

    QVERIFY(forgotten.wait(2000) || forgotten.count() == 1);
    QCOMPARE(editor.pedal.pairingsForgotten, 1);
    QCOMPARE(editor.session.state(), PedalSession::State::Ready);
    QVERIFY(editor.session.error().isEmpty());
    QCOMPARE(controllerConfig(editor.pedal).profiles.size(), size_t(2));
  }

  // Over Bluetooth the Controller then drops the link whose pairing it
  // deleted: expected, so not reported as a fault.
  void theLinkDroppingAfterAForgetIsNotAnError() {
    FakePedalLink link;
    FakeSessionTimer timer;
    PedalSession session(link, timer);
    QVERIFY(answerConnection(link, session));

    QVERIFY(session.forgetPairing());
    QCOMPARE(link.takeSent(), QByteArray("FORGET"));
    link.receive("OK");
    link.drop();

    QCOMPARE(session.state(), PedalSession::State::Disconnected);
    QVERIFY(session.error().isEmpty());
  }

  // Once the Controller has answered something else, a drop is news again.
  void aLaterDropIsReportedAgain() {
    FakePedalLink link;
    FakeSessionTimer timer;
    PedalSession session(link, timer);
    QVERIFY(answerConnection(link, session));
    QVERIFY(session.forgetPairing());
    QCOMPARE(link.takeSent(), QByteArray("FORGET"));
    link.receive("OK");
    session.refreshStatus();
    QCOMPARE(link.takeSent(), QByteArray("STATUS"));
    link.receive("OK STATUS active=0 profiles=1 battery=80 firmware=0.2.0");

    link.drop();

    QVERIFY(!session.error().isEmpty());
  }

  void forgettingPairingWaitsForTheConnection() {
    FakePedalLink link;
    FakeSessionTimer timer;
    PedalSession session(link, timer);
    QVERIFY(!session.forgetPairing());
    QVERIFY(link.sent.isEmpty());
  }

  void aRefusedForgetIsReportedAndKeepsTheConnection() {
    FakePedalLink link;
    FakeSessionTimer timer;
    PedalSession session(link, timer);
    QVERIFY(answerConnection(link, session));
    QSignalSpy forgotten(&session, &PedalSession::pairingForgotten);

    QVERIFY(session.forgetPairing());
    QCOMPARE(link.takeSent(), QByteArray("FORGET"));
    link.receive("ERR UNKNOWN_COMMAND FORGET");

    QCOMPARE(forgotten.count(), 0);
    QVERIFY(session.error().contains("FORGET"));
    QCOMPARE(session.state(), PedalSession::State::Ready);
  }
};

QTEST_MAIN(SettingsTest)
#include "tst_settings.moc"
