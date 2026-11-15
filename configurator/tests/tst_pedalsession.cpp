// The Configurator core against a scripted fake Pedal link: what it sends,
// how it reads replies, and how it copes when the Pedal misbehaves.
#include <QSignalSpy>
#include <QTest>

#include "Base64.h"
#include "Config.h"
#include "FakePedalLink.h"
#include "FakeSessionTimer.h"
#include "PedalSession.h"

using namespace macropedal;

namespace {

const uint8_t kKeyK = 0x0E;

Action shortcutAction(uint8_t modifiers, uint8_t key) {
  Action action;
  action.type = Action::kShortcut;
  action.shortcut.modifiers = modifiers;
  action.shortcut.key = key;
  return action;
}

Profile profile(const std::string& name, const Action& tap) {
  Profile p;
  p.name = name;
  p.actions[kTap] = tap;
  return p;
}

// Desktop taps Ctrl+Shift+M; Elden Ring (active) taps Alt+K.
Config twoProfiles() {
  Config config;
  config.profiles.push_back(
      profile("Desktop", shortcutAction(kModLeftCtrl | kModLeftShift, kKeyM)));
  config.profiles.push_back(profile("Elden Ring", shortcutAction(kModLeftAlt, kKeyK)));
  config.activeProfile = 1;
  return config;
}

QByteArray base64(const Config& config) {
  const std::vector<uint8_t> bytes = encodeConfig(config);
  return QByteArray::fromStdString(base64Encode(bytes.data(), bytes.size()));
}

QVariantMap tapAction(const PedalSession& session, int profile) {
  return session.action(profile, PedalSession::Tap);
}

Config decodePut(const QByteArray& line) {
  const QByteArray prefix = "PUT CONFIG ";
  Config config;
  std::vector<uint8_t> bytes;
  if (!line.startsWith(prefix) ||
      !base64Decode(line.mid(prefix.size()).toStdString(), bytes) ||
      !decodeConfig(bytes.data(), bytes.size(), config, nullptr))
    qWarning() << "not a valid PUT CONFIG:" << line.left(40);
  return config;
}

}  // namespace

class PedalSessionTest : public QObject {
  Q_OBJECT

 private:
  // Connects and answers the version check and the configuration read.
  void connectWith(FakePedalLink& link, PedalSession& session, const Config& config) {
    session.connectToPedal();
    link.finishOpening();
    QCOMPARE(link.takeSent(), QByteArray("VERSION"));
    link.receive("OK VERSION protocol=1 firmware=0.2.0");
    QCOMPARE(link.takeSent(), QByteArray("GET CONFIG"));
    link.receive("OK CONFIG " + base64(config));
    QCOMPARE(link.takeSent(), QByteArray("STATUS"));
    link.receive("OK STATUS active=" + QByteArray::number(config.activeProfile) +
                 " profiles=2 battery=87 firmware=0.2.0");
    QCOMPARE(session.state(), PedalSession::State::Ready);
  }

  // A save first asks which Profile is active, then sends the document.
  // Returns the PUT CONFIG line.
  QByteArray saveWith(FakePedalLink& link, PedalSession& session, int activeOnController) {
    session.save();
    const QByteArray status = link.takeSent();
    if (status != "STATUS") return "expected STATUS, got: " + status;
    link.receive("OK STATUS active=" + QByteArray::number(activeOnController) +
                 " profiles=2 battery=unknown firmware=0.2.0");
    return link.takeSent();
  }

 private slots:
  void connecting_checksVersionThenListsTheProfiles() {
    FakePedalLink link;
    PedalSession session(link);

    connectWith(link, session, twoProfiles());

    QCOMPARE(session.profileNames(), QStringList({"Desktop", "Elden Ring"}));
    QCOMPARE(session.activeProfile(), 1);
    QCOMPARE(session.firmwareVersion(), QString("0.2.0"));
    QVERIFY(!session.hasUnsavedChanges());
    QVERIFY(session.error().isEmpty());
  }

  void eachProfilesTapShortcutCanBeRead() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());

    QVERIFY((tapAction(session, 0).value("type").toInt() == PedalSession::ShortcutAction));
    QCOMPARE(tapAction(session, 0).value("modifiers").toInt(), PedalSession::Ctrl | PedalSession::Shift);
    QCOMPARE(tapAction(session, 0).value("key").toInt(), int(kKeyM));
    QCOMPARE(session.actionDescription(0, PedalSession::Tap), QString("Ctrl+Shift+M"));
    QCOMPARE(tapAction(session, 1).value("modifiers").toInt(), int(PedalSession::Alt));
    QCOMPARE(session.actionDescription(1, PedalSession::Tap), QString("Alt+K"));
  }

  void aTapThatIsNotAShortcutSaysWhatItIs() {
    Config config = twoProfiles();
    config.profiles[0].actions[kTap] = Action();  // nothing bound
    config.profiles[1].actions[kTap].type = Action::kMediaKey;
    config.profiles[1].actions[kTap].mediaKey = 0xCD;  // play/pause
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, config);

    QVERIFY(!(tapAction(session, 0).value("type").toInt() == PedalSession::ShortcutAction));
    QCOMPARE(session.actionDescription(0, PedalSession::Tap), QString("Nothing"));
    QVERIFY(!(tapAction(session, 1).value("type").toInt() == PedalSession::ShortcutAction));
    QCOMPARE(session.actionDescription(1, PedalSession::Tap), QString("Play/Pause"));
  }

  void rightHandModifiersReadAsTheirLeftHandTwins() {
    Config config = twoProfiles();
    config.profiles[0].actions[kTap] =
        shortcutAction(kModRightCtrl | kModRightGui, kKeyM);
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, config);

    QCOMPARE(tapAction(session, 0).value("modifiers").toInt(), PedalSession::Ctrl | PedalSession::Win);
    QCOMPARE(session.actionDescription(0, PedalSession::Tap), QString("Ctrl+Win+M"));
  }

  void anEditedTapShortcutIsWrittenToThePedal() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());
    QSignalSpy saved(&session, &PedalSession::saved);

    QVERIFY(session.setTapShortcut(
        1, PedalSession::Ctrl | PedalSession::Alt | PedalSession::Win, kKeyK));
    QVERIFY(session.hasUnsavedChanges());
    QCOMPARE(session.actionDescription(1, PedalSession::Tap), QString("Ctrl+Alt+Win+K"));
    const Config written = decodePut(saveWith(link, session, 1));
    QCOMPARE(session.state(), PedalSession::State::Saving);
    Config expected = twoProfiles();
    expected.profiles[1].actions[kTap] =
        shortcutAction(kModLeftCtrl | kModLeftAlt | kModLeftGui, kKeyK);
    QVERIFY(written == expected);

    link.receive("OK");
    QCOMPARE(session.state(), PedalSession::State::Ready);
    QCOMPARE(saved.count(), 1);
    QVERIFY(!session.hasUnsavedChanges());
  }

  void aShortcutCanReplaceATapThatWasNotOne() {
    Config config = twoProfiles();
    config.profiles[0].actions[kTap] = Action();
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, config);

    QVERIFY(session.setTapShortcut(0, 0, kKeyM));
    QVERIFY((tapAction(session, 0).value("type").toInt() == PedalSession::ShortcutAction));
    QCOMPARE(session.actionDescription(0, PedalSession::Tap), QString("M"));
  }

  void anEditTheControllerWouldRejectIsRefusedWithItsReason() {
    // A Profile with a Hold may bind no other Gesture.
    Config config = twoProfiles();
    config.profiles[1].actions[kTap] = Action();
    config.profiles[1].actions[kLongPress].type = Action::kHold;
    config.profiles[1].actions[kLongPress].shortcut.key = kKeyK;
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, config);

    QVERIFY(!session.setTapShortcut(1, PedalSession::Ctrl, kKeyM));

    QVERIFY(!(tapAction(session, 1).value("type").toInt() == PedalSession::ShortcutAction));
    QVERIFY(!session.hasUnsavedChanges());
    QVERIFY2(session.error().contains("Hold"), qPrintable(session.error()));
  }

  // --- Game Match --------------------------------------------------------

  void eachProfilesGameMatchCanBeRead() {
    Config config = twoProfiles();
    config.profiles[1].gameMatch = "eldenring.exe";
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, config);

    QCOMPARE(session.gameMatch(0), QString());
    QCOMPARE(session.gameMatch(1), QString("eldenring.exe"));
    QCOMPARE(session.gameMatch(2), QString());
  }

  void aPickedGameMatchIsWrittenToThePedal() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());
    QSignalSpy changed(&session, &PedalSession::configChanged);

    QVERIFY(session.setGameMatch(1, "eldenring.exe"));
    QCOMPARE(session.gameMatch(1), QString("eldenring.exe"));
    QVERIFY(session.hasUnsavedChanges());
    QCOMPARE(changed.count(), 1);
    const Config written = decodePut(saveWith(link, session, 1));
    Config expected = twoProfiles();
    expected.profiles[1].gameMatch = "eldenring.exe";
    QVERIFY(written == expected);
  }

  // Browse for .exe gives a whole path; the Game Match is its file name.
  void aGameMatchKeepsOnlyTheExecutablesName_data() {
    QTest::addColumn<QString>("chosen");
    QTest::addColumn<QString>("expected");
    QTest::newRow("Windows path") << "C:\\Games\\Hades II\\Hades2.exe" << "Hades2.exe";
    QTest::newRow("slashes") << "D:/Epic Games/Fortnite/FortniteClient-Win64-Shipping.exe"
                             << "FortniteClient-Win64-Shipping.exe";
    QTest::newRow("spaces kept") << "  Among Us.exe" << "Among Us.exe";
    QTest::newRow("Unicode") << "E:/ゲーム/ゲーム.exe" << "ゲーム.exe";
  }

  void aGameMatchKeepsOnlyTheExecutablesName() {
    QFETCH(QString, chosen);
    QFETCH(QString, expected);
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());

    QVERIFY(session.setGameMatch(0, chosen));
    QCOMPARE(session.gameMatch(0), expected);
  }

  void aGameMatchCanBeCleared() {
    Config config = twoProfiles();
    config.profiles[1].gameMatch = "eldenring.exe";
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, config);

    QVERIFY(session.setGameMatch(1, ""));
    QCOMPARE(session.gameMatch(1), QString());
    QVERIFY(session.hasUnsavedChanges());
  }

  void choosingTheSameGameMatchChangesNothing() {
    Config config = twoProfiles();
    config.profiles[1].gameMatch = "eldenring.exe";
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, config);

    QVERIFY(session.setGameMatch(1, "C:/Games/ELDEN RING/Game/eldenring.exe"));
    QVERIFY(!session.hasUnsavedChanges());
  }

  void aGameMatchTheControllerWouldRejectIsRefusedWithItsReason() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());

    QVERIFY(!session.setGameMatch(0, QString(300, 'a') + ".exe"));
    QCOMPARE(session.gameMatch(0), QString());
    QVERIFY(!session.hasUnsavedChanges());
    QVERIFY2(session.error().contains("255"), qPrintable(session.error()));
  }

  void aGameMatchNeedsAProfile() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());

    QVERIFY(!session.setGameMatch(5, "game.exe"));
    QVERIFY(!session.hasUnsavedChanges());
  }

  void choosingTheSameTapShortcutChangesNothing() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());
    QSignalSpy changed(&session, &PedalSession::configChanged);

    QVERIFY(session.setTapShortcut(1, PedalSession::Alt, kKeyK));
    QVERIFY(!session.hasUnsavedChanges());
    QCOMPARE(changed.count(), 0);
  }

  void aShortcutNeedsAKey() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());

    QVERIFY(!session.setTapShortcut(0, PedalSession::Ctrl, 0));
    QCOMPARE(tapAction(session, 0).value("key").toInt(), int(kKeyM));
    QVERIFY(!session.error().isEmpty());
  }

  void aSaveThePedalRejectsKeepsTheEditAndShowsItsReason() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());
    QSignalSpy saved(&session, &PedalSession::saved);
    QVERIFY(session.setTapShortcut(0, PedalSession::Shift, kKeyK));
    saveWith(link, session, 1);

    link.receive("ERR LIMIT configuration is larger than 8192 bytes");

    QCOMPARE(session.state(), PedalSession::State::Ready);
    QCOMPARE(saved.count(), 0);
    QVERIFY(session.hasUnsavedChanges());
    QCOMPARE(session.actionDescription(0, PedalSession::Tap), QString("Shift+K"));
    QVERIFY2(session.error().contains("configuration is larger than 8192 bytes"),
             qPrintable(session.error()));
  }

  void aSaveThePedalCannotStoreIsInUseButWarnsItWontLast() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());
    QSignalSpy saved(&session, &PedalSession::saved);
    QVERIFY(session.setTapShortcut(0, PedalSession::Shift, kKeyK));
    saveWith(link, session, 1);

    link.receive("ERR STORAGE the change is in use but could not be saved to flash");

    QCOMPARE(session.state(), PedalSession::State::Ready);
    QCOMPARE(saved.count(), 1);
    QVERIFY(!session.hasUnsavedChanges());
    QVERIFY2(session.error().contains("power"), qPrintable(session.error()));
  }

  void diagnosticLinesAreNotTakenForReplies() {
    FakePedalLink link;
    PedalSession session(link);
    session.connectToPedal();
    link.finishOpening();
    link.takeSent();

    link.receive("# MacroPedal ready");
    link.receive("# HID not connected; report dropped");
    QVERIFY(link.sent.isEmpty());  // still waiting for the VERSION reply
    link.receive("OK VERSION protocol=1 firmware=0.2.0");
    QCOMPARE(link.takeSent(), QByteArray("GET CONFIG"));
    link.receive("# MacroPedal ready");
    link.receive("OK CONFIG " + base64(twoProfiles()));
    QCOMPARE(link.takeSent(), QByteArray("STATUS"));
    link.receive("# Battery 3912 mV");
    link.receive("OK STATUS active=1 profiles=2 battery=87 firmware=0.2.0");

    QCOMPARE(session.state(), PedalSession::State::Ready);
    QCOMPARE(session.battery(), 87);
    QCOMPARE(session.profileNames().size(), 2);
  }

  void aPedalSpeakingAnotherProtocolVersionIsNotRead() {
    FakePedalLink link;
    PedalSession session(link);
    session.connectToPedal();
    link.finishOpening();
    link.takeSent();

    link.receive("OK VERSION protocol=2 firmware=1.0.0");

    QVERIFY(link.sent.isEmpty());  // no GET CONFIG
    QCOMPARE(session.state(), PedalSession::State::Disconnected);
    QCOMPARE(link.state(), PedalLink::State::Closed);
    QVERIFY2(session.protocolWarning().contains("protocol 2"),
             qPrintable(session.protocolWarning()));
    QVERIFY(session.error().isEmpty());  // said once, by the warning
    QVERIFY(session.profileNames().isEmpty());
  }

  void somethingThatIsNotAPedalIsNotRead() {
    FakePedalLink link;
    PedalSession session(link);
    session.connectToPedal();
    link.finishOpening();
    link.takeSent();

    link.receive("ERR UNKNOWN_COMMAND VERSION");

    QCOMPARE(session.state(), PedalSession::State::Disconnected);
    QCOMPARE(link.state(), PedalLink::State::Closed);
    QVERIFY(!session.error().isEmpty());
  }

  void aLinkThatFailsToOpenSaysWhy() {
    FakePedalLink link;
    PedalSession session(link);
    session.connectToPedal();

    link.failOpening("COM7: Access is denied.");

    QCOMPARE(session.state(), PedalSession::State::Disconnected);
    QVERIFY2(session.error().startsWith("Could not connect"), qPrintable(session.error()));
    QVERIFY2(session.error().contains("Access is denied"), qPrintable(session.error()));
  }

  void aLinkThatCannotStartOpeningSaysWhy() {
    FakePedalLink link;
    link.refuseToOpen = "Choose the Pedal's serial port first.";
    PedalSession session(link);

    session.connectToPedal();

    QCOMPARE(session.state(), PedalSession::State::Disconnected);
    QVERIFY2(session.error().contains("serial port"), qPrintable(session.error()));
  }

  void aGarbledConfigurationIsNotShown() {
    FakePedalLink link;
    PedalSession session(link);
    session.connectToPedal();
    link.finishOpening();
    link.takeSent();
    link.receive("OK VERSION protocol=1 firmware=0.2.0");
    link.takeSent();

    link.receive("OK CONFIG TVBDRgE=");  // "MPCF" + version, then truncated

    QCOMPARE(session.state(), PedalSession::State::Disconnected);
    QVERIFY(session.profileNames().isEmpty());
    QVERIFY(!session.error().isEmpty());
  }

  void editsSurviveALinkDropAndCanBeSavedAfterReconnecting() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());
    QVERIFY(session.setTapShortcut(0, PedalSession::Win, kKeyK));

    link.drop();

    QCOMPARE(session.state(), PedalSession::State::Disconnected);
    QVERIFY(!session.error().isEmpty());
    QVERIFY(session.hasUnsavedChanges());
    QCOMPARE(session.actionDescription(0, PedalSession::Tap), QString("Win+K"));
    session.save();  // nothing to save to
    QVERIFY(link.sent.isEmpty());

    // Reconnecting reads the Controller again; its configuration is as it
    // was, so the unsaved edit still applies and is kept.
    Config cycled = twoProfiles();
    cycled.activeProfile = 0;  // a Profile Cycle doesn't count as a change
    connectWith(link, session, cycled);
    QVERIFY(session.error().isEmpty());
    QVERIFY(session.hasUnsavedChanges());
    QCOMPARE(session.actionDescription(0, PedalSession::Tap), QString("Win+K"));

    QCOMPARE(decodePut(saveWith(link, session, 0)).profiles[0].actions[kTap].shortcut.modifiers,
             uint8_t(kModLeftGui));
  }

  void unsavedEditsAreDroppedIfTheControllerChangedMeanwhile() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());
    QVERIFY(session.setTapShortcut(0, PedalSession::Win, kKeyK));
    link.drop();

    Config changedElsewhere = twoProfiles();
    changedElsewhere.profiles[1].name = "Hades";
    connectWith(link, session, changedElsewhere);

    QVERIFY(!session.hasUnsavedChanges());
    QCOMPARE(session.profileNames(), QStringList({"Desktop", "Hades"}));
    QCOMPARE(session.actionDescription(0, PedalSession::Tap), QString("Ctrl+Shift+M"));
    QVERIFY2(session.error().contains("discarded"), qPrintable(session.error()));
  }

  void aSaveKeepsWhicheverProfileTheControllerHasActive() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());  // read with Profile 1 active
    QVERIFY(session.setTapShortcut(0, PedalSession::Win, kKeyK));

    // Since the read, a Profile Cycle made Profile 0 active.
    const Config written = decodePut(saveWith(link, session, 0));
    QCOMPARE(int(written.activeProfile), 0);
    link.receive("OK");
    QCOMPARE(session.activeProfile(), 0);
  }

  void editingKeepsTheSideOfModifiersThatStayHeld() {
    Config config = twoProfiles();
    config.profiles[0].actions[kTap] = shortcutAction(kModRightCtrl | kModLeftAlt, kKeyM);
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, config);

    // Keep Ctrl, drop Alt, add Shift.
    QVERIFY(session.setTapShortcut(0, PedalSession::Ctrl | PedalSession::Shift, kKeyM));

    const Config written = decodePut(saveWith(link, session, 1));
    QCOMPARE(int(written.profiles[0].actions[kTap].shortcut.modifiers),
             kModRightCtrl | kModLeftShift);
  }

  void aLinkDropDuringASaveLeavesTheChangeUnsaved() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());
    QSignalSpy saved(&session, &PedalSession::saved);
    QVERIFY(session.setTapShortcut(0, PedalSession::Win, kKeyK));
    session.save();

    link.drop();
    link.receive("OK");  // late, from nowhere: ignored

    QCOMPARE(session.state(), PedalSession::State::Disconnected);
    QCOMPARE(saved.count(), 0);
    QVERIFY(session.hasUnsavedChanges());
  }

  void disconnectingOnPurposeIsNotAnError() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());

    session.disconnectFromPedal();

    QCOMPARE(link.state(), PedalLink::State::Closed);
    QCOMPARE(session.state(), PedalSession::State::Disconnected);
    QVERIFY(session.error().isEmpty());
  }

  void reloadingDiscardsEditsAndReadsThePedalAgain() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());
    QVERIFY(session.setTapShortcut(0, PedalSession::Win, kKeyK));

    session.reload();
    QCOMPARE(link.takeSent(), QByteArray("GET CONFIG"));
    link.receive("OK CONFIG " + base64(twoProfiles()));

    QVERIFY(!session.hasUnsavedChanges());
    QCOMPARE(session.actionDescription(0, PedalSession::Tap), QString("Ctrl+Shift+M"));
  }
  // --- Status: battery, firmware, Active Profile ---------------------------

  void connectingShowsTheBatteryAndFirmwareVersion() {
    FakePedalLink link;
    PedalSession session(link);
    QCOMPARE(session.battery(), -1);  // unknown until connected

    connectWith(link, session, twoProfiles());

    QCOMPARE(session.battery(), 87);
    QCOMPARE(session.firmwareVersion(), QString("0.2.0"));
    QVERIFY(session.protocolWarning().isEmpty());
  }

  void aBatteryTheControllerHasNotMeasuredReadsAsUnknown() {
    FakePedalLink link;
    PedalSession session(link);
    session.connectToPedal();
    link.finishOpening();
    link.takeSent();
    link.receive("OK VERSION protocol=1 firmware=0.2.0");
    link.takeSent();
    link.receive("OK CONFIG " + base64(twoProfiles()));
    QCOMPARE(link.takeSent(), QByteArray("STATUS"));

    link.receive("OK STATUS active=1 profiles=2 battery=unknown firmware=0.2.0");

    QCOMPARE(session.state(), PedalSession::State::Ready);
    QCOMPARE(session.battery(), -1);
  }

  void aStatusTheControllerCannotGiveStillLetsTheProfilesBeEdited() {
    FakePedalLink link;
    PedalSession session(link);
    session.connectToPedal();
    link.finishOpening();
    link.takeSent();
    link.receive("OK VERSION protocol=1 firmware=0.2.0");
    link.takeSent();
    link.receive("OK CONFIG " + base64(twoProfiles()));
    link.takeSent();

    link.receive("ERR UNKNOWN_COMMAND STATUS");

    QCOMPARE(session.state(), PedalSession::State::Ready);
    QCOMPARE(session.battery(), -1);
    QCOMPARE(session.activeProfile(), 1);
  }

  void refreshingTheStatusFollowsTheBatteryAndActiveProfile() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());
    QVERIFY(session.setTapShortcut(0, PedalSession::Win, kKeyK));

    session.refreshStatus();
    QCOMPARE(link.takeSent(), QByteArray("STATUS"));
    // Since the read, the battery ran down and a Profile Cycle chose Profile 0.
    link.receive("OK STATUS active=0 profiles=2 battery=41 firmware=0.2.0");

    QCOMPARE(session.battery(), 41);
    QCOMPARE(session.activeProfile(), 0);
    QCOMPARE(session.state(), PedalSession::State::Ready);
    QCOMPARE(session.actionDescription(0, PedalSession::Tap), QString("Win+K"));  // the edit stays
    QVERIFY(session.hasUnsavedChanges());
  }

  void refreshingTheStatusWaitsForASaveToFinish() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());
    QVERIFY(session.setTapShortcut(0, PedalSession::Win, kKeyK));
    session.save();
    QCOMPARE(link.takeSent(), QByteArray("STATUS"));

    session.refreshStatus();  // mid-save: nothing more is sent

    QVERIFY(link.sent.isEmpty());
    QCOMPARE(session.state(), PedalSession::State::Saving);
  }

  void refreshingTheStatusWhileDisconnectedSendsNothing() {
    FakePedalLink link;
    PedalSession session(link);

    session.refreshStatus();

    QVERIFY(link.sent.isEmpty());
    QCOMPARE(session.state(), PedalSession::State::Disconnected);
  }

  void aDisconnectedPedalHasNoKnownBatteryOrFirmware() {
    FakePedalLink link;
    PedalSession session(link);
    connectWith(link, session, twoProfiles());

    link.drop();

    QCOMPARE(session.battery(), -1);
    QVERIFY(session.firmwareVersion().isEmpty());
  }

  void anIncompatibleControllerIsNamedInAWarningThatOutlastsTheConnection() {
    FakePedalLink link;
    PedalSession session(link);
    session.connectToPedal();
    link.finishOpening();
    link.takeSent();

    link.receive("OK VERSION protocol=2 firmware=1.0.0");

    QCOMPARE(session.state(), PedalSession::State::Disconnected);
    const QString warning = session.protocolWarning();
    QVERIFY2(warning.contains("1.0.0"), qPrintable(warning));
    QVERIFY2(warning.contains("protocol 2"), qPrintable(warning));
    QVERIFY2(warning.contains("protocol 1"), qPrintable(warning));

    // A compatible Controller clears it.
    connectWith(link, session, twoProfiles());
    QVERIFY(session.protocolWarning().isEmpty());
  }

  // --- Never hanging --------------------------------------------------------

  void aControllerThatStopsAnsweringIsDisconnected() {
    FakePedalLink link;
    FakeSessionTimer timer;
    PedalSession session(link, timer);
    session.connectToPedal();
    link.finishOpening();
    QCOMPARE(link.takeSent(), QByteArray("VERSION"));
    QCOMPARE(timer.interval, PedalSession::kReplyTimeoutMs);

    QVERIFY(timer.expire());  // no reply in time

    QCOMPARE(session.state(), PedalSession::State::Disconnected);
    QCOMPARE(link.state(), PedalLink::State::Closed);
    QVERIFY2(session.error().contains("did not answer"), qPrintable(session.error()));
  }

  void aSaveThatGetsNoAnswerLeavesTheEditUnsaved() {
    FakePedalLink link;
    FakeSessionTimer timer;
    PedalSession session(link, timer);
    connectWith(link, session, twoProfiles());
    QVERIFY(session.setTapShortcut(0, PedalSession::Win, kKeyK));
    saveWith(link, session, 1);

    QVERIFY(timer.expire());

    QCOMPARE(session.state(), PedalSession::State::Disconnected);
    QVERIFY(session.hasUnsavedChanges());
    QCOMPARE(session.actionDescription(0, PedalSession::Tap), QString("Win+K"));
  }

  void aLinkThatNeverOpensGivesUpAndSaysThePedalMayBeAsleep() {
    FakePedalLink link;
    FakeSessionTimer timer;
    PedalSession session(link, timer);

    session.connectToPedal();
    QCOMPARE(timer.interval, PedalSession::kOpenTimeoutMs);
    QVERIFY(timer.expire());

    QCOMPARE(session.state(), PedalSession::State::Disconnected);
    QCOMPARE(link.state(), PedalLink::State::Closed);
    QVERIFY2(session.error().contains("asleep"), qPrintable(session.error()));
  }

  void aSlowWriteThatKeepsProgressingKeepsWaiting() {
    FakePedalLink link;
    FakeSessionTimer timer;
    PedalSession session(link, timer);
    connectWith(link, session, twoProfiles());
    QVERIFY(session.setTapShortcut(0, PedalSession::Win, kKeyK));
    saveWith(link, session, 1);  // PUT CONFIG on its way
    const int starts = timer.starts;

    link.progress();  // a chunk of it reached the Controller

    QCOMPARE(timer.starts, starts + 1);  // the wait starts over
    QVERIFY(timer.running);
    QCOMPARE(session.state(), PedalSession::State::Saving);
  }

  void nothingTimesOutWhileTheUserIsEditing() {
    FakePedalLink link;
    FakeSessionTimer timer;
    PedalSession session(link, timer);
    connectWith(link, session, twoProfiles());

    QVERIFY(!timer.running);
    link.progress();  // stray progress with nothing in flight
    QVERIFY(!timer.running);
  }

  void aLateReplyAfterGivingUpIsIgnored() {
    FakePedalLink link;
    FakeSessionTimer timer;
    PedalSession session(link, timer);
    connectWith(link, session, twoProfiles());
    session.refreshStatus();
    QVERIFY(timer.expire());

    link.receive("OK STATUS active=0 profiles=2 battery=10 firmware=0.2.0");

    QCOMPARE(session.state(), PedalSession::State::Disconnected);
    QCOMPARE(session.battery(), -1);
  }
};

QTEST_GUILESS_MAIN(PedalSessionTest)
#include "tst_pedalsession.moc"
