// The Configurator core against the real Controller core, through an
// in-memory link framed like USB serial: protocol parity end to end. What the
// Configurator writes is what the Pedal then types.
#include <QSignalSpy>
#include <QTest>

#include "Base64.h"
#include "Config.h"
#include "ControllerLink.h"
#include "PedalSession.h"

using namespace macropedal;

namespace {

const uint8_t kKeyK = 0x0E;
const uint8_t kKeyF13 = 0x68;

Profile profileTapping(const std::string& name, uint8_t modifiers, uint8_t key) {
  Profile p;
  p.name = name;
  p.actions[kTap].type = Action::kShortcut;
  p.actions[kTap].shortcut.modifiers = modifiers;
  p.actions[kTap].shortcut.key = key;
  return p;
}

std::string putCommand(const Config& config) {
  const std::vector<uint8_t> bytes = encodeConfig(config);
  return "PUT CONFIG " + base64Encode(bytes.data(), bytes.size());
}

}  // namespace

class ControllerParityTest : public QObject {
  Q_OBJECT

 private:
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

 private slots:
  void readsTheOutOfBoxDefaultProfile() {
    ControllerLink pedal;
    PedalSession session(pedal);

    QVERIFY(connectAndRead(session));

    QCOMPARE(session.profileNames(), QStringList({"Default"}));
    QCOMPARE(session.activeProfile(), 0);
    QCOMPARE(session.actionDescription(0, PedalSession::Tap), QString("Play/Pause"));  // play/pause
    QCOMPARE(session.firmwareVersion(), QString(kFirmwareVersion));
  }

  void everyModifierCombinationIsTypedAsWritten() {
    ControllerLink pedal;
    PedalSession session(pedal);
    QVERIFY(connectAndRead(session));

    for (int modifiers = 0; modifiers < 16; ++modifiers) {
      QVERIFY(session.setTapShortcut(0, modifiers, kKeyF13));
      QVERIFY2(saveAndWait(session), qPrintable(session.error()));
      QVERIFY2(session.error().isEmpty(), qPrintable(session.error()));

      const std::vector<KeyboardReport> reports = pedal.tap();
      QCOMPARE(reports.size(), size_t(2));  // press, then release
      QCOMPARE(int(reports[0].modifiers), modifiers);  // the HID bitmask
      QCOMPARE(reports[0].keys[0], kKeyF13);
      QCOMPARE(int(reports[1].modifiers), 0);
      QCOMPARE(reports[1].keys[0], uint8_t(0));
    }
  }

  void aSavedEditIsStoredAndReadsBackTheSame() {
    ControllerLink pedal;
    Config config;
    config.profiles.push_back(profileTapping("Desktop", kModLeftCtrl, kKeyM));
    config.profiles.push_back(profileTapping("Elden Ring", kModLeftAlt, kKeyK));
    config.activeProfile = 1;
    QCOMPARE(QByteArray::fromStdString(pedal.controller.execute(putCommand(config))),
             QByteArray("OK"));

    PedalSession editor(pedal);
    QVERIFY(connectAndRead(editor));
    QCOMPARE(editor.profileNames(), QStringList({"Desktop", "Elden Ring"}));
    QCOMPARE(editor.activeProfile(), 1);
    QVERIFY(editor.setTapShortcut(0, PedalSession::Shift | PedalSession::Win, kKeyK));
    QVERIFY(saveAndWait(editor));
    editor.disconnectFromPedal();

    // A fresh Configurator reads back exactly what was written.
    PedalSession reader(pedal);
    QVERIFY(connectAndRead(reader));
    QVERIFY(reader.config() == editor.config());
    QCOMPARE(reader.actionDescription(0, PedalSession::Tap), QString("Shift+Win+K"));
    QCOMPARE(reader.actionDescription(1, PedalSession::Tap), QString("Alt+K"));

    // It survives a power cut: a Controller booting from the stored bytes
    // types the edited Shortcut once that Profile is active.
    QVERIFY(!pedal.flash.empty());
    ControllerLink rebooted;
    QVERIFY(rebooted.controller.loadSavedConfig(pedal.flash.back().data(),
                                                pedal.flash.back().size()));
    QCOMPARE(QByteArray::fromStdString(rebooted.controller.execute("SET ACTIVE 0")),
             QByteArray("OK"));
    const std::vector<KeyboardReport> reports = rebooted.tap();
    QVERIFY(!reports.empty());
    QCOMPARE(int(reports[0].modifiers), kModLeftShift | kModLeftGui);
    QCOMPARE(reports[0].keys[0], kKeyK);
  }

  void aSaveDoesNotUndoAProfileChangeMadeOnTheController() {
    ControllerLink pedal;
    Config config;
    config.profiles.push_back(profileTapping("Desktop", kModLeftCtrl, kKeyM));
    config.profiles.push_back(profileTapping("Elden Ring", kModLeftAlt, kKeyK));
    QCOMPARE(QByteArray::fromStdString(pedal.controller.execute(putCommand(config))),
             QByteArray("OK"));
    PedalSession session(pedal);
    QVERIFY(connectAndRead(session));

    // After the read, something else (a Profile Cycle) activates Profile 1.
    QCOMPARE(QByteArray::fromStdString(pedal.controller.execute("SET ACTIVE 1")),
             QByteArray("OK"));
    QVERIFY(session.setTapShortcut(0, PedalSession::Shift, kKeyF13));
    QVERIFY(saveAndWait(session));

    QVERIFY(QByteArray::fromStdString(pedal.controller.execute("STATUS"))
                .startsWith("OK STATUS active=1 "));
    QCOMPARE(session.activeProfile(), 1);
  }

  void theConfiguratorRefusesWhatTheControllerRejects_withTheSameReason() {
    // Profile 0 has a Hold on Long Press, so binding Tap breaks a rule.
    Config config;
    Profile holder;
    holder.name = "Push to talk";
    holder.actions[kLongPress].type = Action::kHold;
    holder.actions[kLongPress].shortcut.key = kKeyK;
    config.profiles.push_back(holder);
    ControllerLink pedal;
    QCOMPARE(QByteArray::fromStdString(pedal.controller.execute(putCommand(config))),
             QByteArray("OK"));
    PedalSession session(pedal);
    QVERIFY(connectAndRead(session));

    QVERIFY(!session.setTapShortcut(0, PedalSession::Ctrl, kKeyM));
    const QString refusal = session.error();

    // Sent anyway, the Controller rejects the same edit for the same reason.
    Config forced = session.config();
    forced.profiles[0].actions[kTap] = profileTapping("", kModLeftCtrl, kKeyM).actions[kTap];
    const QString reply =
        QString::fromStdString(pedal.controller.execute(putCommand(forced)));
    QVERIFY2(reply.startsWith("ERR RULE "), qPrintable(reply));
    QCOMPARE(reply.mid(QString("ERR RULE ").size()), refusal);
  }
};

QTEST_GUILESS_MAIN(ControllerParityTest)
#include "tst_controllerparity.moc"
