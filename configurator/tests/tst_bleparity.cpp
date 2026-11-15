// The Configurator core against the real Controller core over an in-memory
// BLE link: the Configurator's chunk framing against the Controller's own
// (ChunkFramer), end to end, at the default and the largest MTU, including
// the link dropping part-way through a command or a reply. The session's
// timer is run by hand and never runs out: a test that waits on it would
// fail on the wait instead.
#include <QSignalSpy>
#include <QTest>

#include "Base64.h"
#include "Battery.h"
#include "BleControllerLink.h"
#include "Config.h"
#include "FakeSessionTimer.h"
#include "PedalSession.h"

using namespace macropedal;

namespace {

const uint8_t kKeyK = 0x0E;
const uint8_t kKeyF13 = 0x68;

std::string putCommand(const Config& config) {
  const std::vector<uint8_t> bytes = encodeConfig(config);
  return "PUT CONFIG " + base64Encode(bytes.data(), bytes.size());
}

// Many Profiles with long names and Game Matches: a document of several KB,
// hundreds of chunks at the default MTU.
Config largeConfig() {
  Config config;
  for (int i = 0; i < 24; ++i) {
    Profile p;
    p.name = "Profile " + std::to_string(i) + " " + std::string(100, 'n');
    p.gameMatch = "game" + std::to_string(i) + std::string(80, 'g') + ".exe";
    p.actions[kTap].type = Action::kShortcut;
    p.actions[kTap].shortcut.modifiers = kModLeftCtrl;
    p.actions[kTap].shortcut.key = kKeyF13;
    config.profiles.push_back(p);
  }
  return config;
}

}  // namespace

class BleParityTest : public QObject {
  Q_OBJECT

 private:
  static bool connectAndRead(PedalSession& session) {
    session.connectToPedal();
    return QTest::qWaitFor(
        [&] { return session.state() == PedalSession::State::Ready; }, 5000);
  }

  static bool saveAndWait(PedalSession& session) {
    QSignalSpy saved(&session, &PedalSession::saved);
    session.save();
    return saved.wait(5000) || saved.count() == 1;
  }

  static bool waitUntilDisconnected(PedalSession& session) {
    return QTest::qWaitFor(
        [&] { return session.state() == PedalSession::State::Disconnected; }, 5000);
  }

 private slots:
  void mtu_data() {
    QTest::addColumn<int>("chunkSize");
    QTest::newRow("MTU 23") << 20;
    QTest::newRow("MTU 247") << 244;
  }

  void readsEditsAndWritesProfilesOverBluetooth_data() { mtu_data(); }
  void readsEditsAndWritesProfilesOverBluetooth() {
    QFETCH(int, chunkSize);
    BleControllerLink pedal;
    pedal.chunkSize = chunkSize;
    FakeSessionTimer sessionTimer;
    PedalSession session(pedal, sessionTimer);

    QVERIFY(connectAndRead(session));
    QCOMPARE(session.profileNames(), QStringList({"Default"}));
    QCOMPARE(session.firmwareVersion(), QString(kFirmwareVersion));

    QVERIFY(session.setTapShortcut(0, PedalSession::Ctrl | PedalSession::Alt, kKeyK));
    QVERIFY2(saveAndWait(session), qPrintable(session.error()));
    QVERIFY2(session.error().isEmpty(), qPrintable(session.error()));

    const std::vector<KeyboardReport> reports = pedal.tap();
    QVERIFY(!reports.empty());
    QCOMPARE(int(reports[0].modifiers), kModLeftCtrl | kModLeftAlt);
    QCOMPARE(reports[0].keys[0], kKeyK);
  }

  void theStatusShowsTheControllersBatteryLevel() {
    BleControllerLink pedal;
    pedal.controller.batteryMeasured(3900);
    FakeSessionTimer sessionTimer;
    PedalSession session(pedal, sessionTimer);

    QVERIFY(connectAndRead(session));

    QCOMPARE(session.battery(), int(batteryPercent(3900)));
    QVERIFY(session.battery() > 0);

    pedal.controller.batteryMeasured(3500);
    session.refreshStatus();
    QVERIFY(QTest::qWaitFor(
        [&] { return session.battery() == int(batteryPercent(3500)); }, 5000));
  }

  void aLargeConfigurationSurvivesTheTripBothWays_data() { mtu_data(); }
  void aLargeConfigurationSurvivesTheTripBothWays() {
    QFETCH(int, chunkSize);
    BleControllerLink pedal;
    pedal.chunkSize = chunkSize;
    QCOMPARE(QByteArray::fromStdString(pedal.controller.execute(putCommand(largeConfig()))),
             QByteArray("OK"));
    FakeSessionTimer editorTimer;
    PedalSession editor(pedal, editorTimer);
    QVERIFY(connectAndRead(editor));
    QVERIFY(editor.config() == largeConfig());

    QVERIFY(editor.setGameMatch(23, "C:/Games/Last/last.exe"));
    pedal.commandChunks = 0;
    QVERIFY2(saveAndWait(editor), qPrintable(editor.error()));
    if (chunkSize == 20) QVERIFY(pedal.commandChunks > 100);  // many chunks
    editor.disconnectFromPedal();

    FakeSessionTimer readerTimer;
    PedalSession reader(pedal, readerTimer);
    QVERIFY(connectAndRead(reader));
    QCOMPARE(reader.gameMatch(23), QString("last.exe"));
    QVERIFY(reader.config() == editor.config());
  }

  void aLinkDropMidSaveLeavesTheEditUnsavedAndTheControllerUnchanged() {
    BleControllerLink pedal;
    QCOMPARE(QByteArray::fromStdString(pedal.controller.execute(putCommand(largeConfig()))),
             QByteArray("OK"));
    FakeSessionTimer sessionTimer;
    PedalSession session(pedal, sessionTimer);
    QVERIFY(connectAndRead(session));
    QVERIFY(session.setTapShortcut(0, PedalSession::Win, kKeyK));
    const std::string before = pedal.controller.execute("GET CONFIG");

    // STATUS takes 1 chunk; the PUT CONFIG is cut off after a few.
    pedal.dropAfterCommandChunks = 6;
    session.save();
    QVERIFY(waitUntilDisconnected(session));

    QVERIFY(!session.error().isEmpty());
    QVERIFY(session.hasUnsavedChanges());
    QCOMPARE(session.actionDescription(0, PedalSession::Tap), QString("Win+K"));
    QCOMPARE(pedal.controller.execute("GET CONFIG"), before);  // nothing half-applied

    // Back in range: the edit still applies and saves.
    pedal.dropAfterCommandChunks = -1;
    QVERIFY(connectAndRead(session));
    QVERIFY(session.hasUnsavedChanges());
    QVERIFY2(saveAndWait(session), qPrintable(session.error()));
    const std::vector<KeyboardReport> reports = pedal.tap();
    QVERIFY(!reports.empty());
    QCOMPARE(int(reports[0].modifiers), int(kModLeftGui));
    QCOMPARE(reports[0].keys[0], kKeyK);
  }

  void aLinkDropMidReplyDisconnectsCleanlyAndReconnects() {
    BleControllerLink pedal;
    QCOMPARE(QByteArray::fromStdString(pedal.controller.execute(putCommand(largeConfig()))),
             QByteArray("OK"));
    FakeSessionTimer sessionTimer;
    PedalSession session(pedal, sessionTimer);

    // The reply to GET CONFIG is cut off part-way.
    pedal.dropAfterReplyChunks = 10;
    session.connectToPedal();
    QVERIFY(waitUntilDisconnected(session));
    QVERIFY(!session.error().isEmpty());
    QVERIFY(session.profileNames().isEmpty());

    pedal.dropAfterReplyChunks = -1;
    QVERIFY(connectAndRead(session));
    QVERIFY(session.config() == largeConfig());
  }

  void aPedalThatSleepsMidEditKeepsTheEdits() {
    BleControllerLink pedal;
    FakeSessionTimer sessionTimer;
    PedalSession session(pedal, sessionTimer);
    QVERIFY(connectAndRead(session));
    QVERIFY(session.setTapShortcut(0, PedalSession::Shift, kKeyF13));

    // The Pedal goes to sleep mid-edit: its next reply never arrives.
    pedal.dropAfterReplyChunks = 0;
    session.refreshStatus();
    QVERIFY(waitUntilDisconnected(session));
    QVERIFY(session.setTapShortcut(0, PedalSession::Shift | PedalSession::Ctrl, kKeyF13));

    pedal.dropAfterReplyChunks = -1;
    QVERIFY(connectAndRead(session));
    QVERIFY2(saveAndWait(session), qPrintable(session.error()));
    const std::vector<KeyboardReport> reports = pedal.tap();
    QVERIFY(!reports.empty());
    QCOMPARE(int(reports[0].modifiers), kModLeftShift | kModLeftCtrl);
  }
};

QTEST_GUILESS_MAIN(BleParityTest)
#include "tst_bleparity.moc"
