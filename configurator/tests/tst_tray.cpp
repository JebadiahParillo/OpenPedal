// What keeps the Configurator useful from the tray: staying connected to
// the Pedal (AutoConnect) and warning of a low battery (LowBatteryAlert).
#include <QSignalSpy>
#include <QTest>

#include "AutoConnect.h"
#include "Base64.h"
#include "Config.h"
#include "FakePedalLink.h"
#include "FakeSessionTimer.h"
#include "LowBatteryAlert.h"
#include "PedalSession.h"

using namespace macropedal;

namespace {

Config oneProfile() {
  Config config;
  Profile desktop;
  desktop.name = "Desktop";
  config.profiles.push_back(desktop);
  return config;
}

QByteArray base64(const Config& config) {
  const std::vector<uint8_t> bytes = encodeConfig(config);
  return QByteArray::fromStdString(base64Encode(bytes.data(), bytes.size()));
}

QByteArray statusWithBattery(int battery) {
  return "OK STATUS active=0 profiles=1 battery=" + QByteArray::number(battery) +
         " firmware=0.2.0";
}

// Answers an opening link's version check, read and status.
bool answerConnection(FakePedalLink& link, PedalSession& session, int battery = 87) {
  link.finishOpening();
  if (link.takeSent() != "VERSION") return false;
  link.receive("OK VERSION protocol=1 firmware=0.2.0");
  if (link.takeSent() != "GET CONFIG") return false;
  link.receive("OK CONFIG " + base64(oneProfile()));
  if (link.takeSent() != "STATUS") return false;
  link.receive(statusWithBattery(battery));
  return session.state() == PedalSession::State::Ready;
}

}  // namespace

class TrayTest : public QObject {
  Q_OBJECT

 private slots:
  // --- AutoConnect -----------------------------------------------------------

  void aPedalConnectedLastTimeIsConnectedAtLaunch() {
    FakePedalLink link;
    FakeSessionTimer sessionTimer, retry;
    PedalSession session(link, sessionTimer);
    AutoConnect autoConnect(session, retry, /*enabled=*/true);

    autoConnect.start();

    QCOMPARE(link.openRequests, 1);
    QVERIFY(answerConnection(link, session));
  }

  void aPedalNeverConnectedIsLeftAloneAtLaunch() {
    FakePedalLink link;
    FakeSessionTimer sessionTimer, retry;
    PedalSession session(link, sessionTimer);
    AutoConnect autoConnect(session, retry, /*enabled=*/false);

    autoConnect.start();

    QCOMPARE(link.openRequests, 0);
  }

  void connectingSuccessfullyRemembersToStayConnected() {
    FakePedalLink link;
    FakeSessionTimer sessionTimer, retry;
    PedalSession session(link, sessionTimer);
    AutoConnect autoConnect(session, retry, false);
    QSignalSpy remembered(&autoConnect, &AutoConnect::enabledChanged);

    autoConnect.connectNow();
    QVERIFY(!autoConnect.enabled());  // not until it works
    QVERIFY(answerConnection(link, session));

    QVERIFY(autoConnect.enabled());
    QCOMPARE(remembered.count(), 1);
  }

  void aConnectionThatNeverWorkedIsNotRetried() {
    FakePedalLink link;
    FakeSessionTimer sessionTimer, retry;
    PedalSession session(link, sessionTimer);
    AutoConnect autoConnect(session, retry, false);

    autoConnect.connectNow();
    link.failOpening("No such port");

    QVERIFY(!retry.running);
  }

  void aDroppedLinkIsRetriedUntilThePedalAnswers() {
    FakePedalLink link;
    FakeSessionTimer sessionTimer, retry;
    PedalSession session(link, sessionTimer);
    AutoConnect autoConnect(session, retry, false);
    autoConnect.connectNow();
    QVERIFY(answerConnection(link, session));

    link.drop();  // the Pedal went to Sleep
    QVERIFY(retry.running);
    QCOMPARE(retry.interval, AutoConnect::kRetryMs);
    QCOMPARE(link.openRequests, 1);

    retry.expire();
    QCOMPARE(link.openRequests, 2);
    link.failOpening("Not found");  // still asleep
    QVERIFY(retry.running);

    retry.expire();
    QCOMPARE(link.openRequests, 3);
    QVERIFY(answerConnection(link, session));
    QVERIFY(!retry.running);
  }

  void disconnectingByHandStopsReconnecting() {
    FakePedalLink link;
    FakeSessionTimer sessionTimer, retry;
    PedalSession session(link, sessionTimer);
    AutoConnect autoConnect(session, retry, false);
    autoConnect.connectNow();
    QVERIFY(answerConnection(link, session));

    autoConnect.disconnectNow();

    QCOMPARE(session.state(), PedalSession::State::Disconnected);
    QVERIFY(!autoConnect.enabled());
    QVERIFY(!retry.running);
  }

  // Over Bluetooth the Controller drops the link after a FORGET, and no
  // longer knows this PC: retrying would only fail every minute.
  void theDropAfterForgettingPairingIsNotRetried() {
    FakePedalLink link;
    FakeSessionTimer sessionTimer, retry;
    PedalSession session(link, sessionTimer);
    AutoConnect autoConnect(session, retry, false);
    autoConnect.connectNow();
    QVERIFY(answerConnection(link, session));

    QVERIFY(session.forgetPairing());
    QCOMPARE(link.takeSent(), QByteArray("FORGET"));
    link.receive("OK");
    link.drop();

    QVERIFY(!autoConnect.enabled());
    QVERIFY(!retry.running);
  }

  // Over USB the link stays up, and so does AutoConnect.
  void forgettingPairingOverAnOpenLinkStaysConnected() {
    FakePedalLink link;
    FakeSessionTimer sessionTimer, retry;
    PedalSession session(link, sessionTimer);
    AutoConnect autoConnect(session, retry, false);
    autoConnect.connectNow();
    QVERIFY(answerConnection(link, session));

    QVERIFY(session.forgetPairing());
    QCOMPARE(link.takeSent(), QByteArray("FORGET"));
    link.receive("OK");

    QCOMPARE(session.state(), PedalSession::State::Ready);
    QVERIFY(autoConnect.enabled());
  }

  void anIncompatibleControllerIsNotRetried() {
    FakePedalLink link;
    FakeSessionTimer sessionTimer, retry;
    PedalSession session(link, sessionTimer);
    AutoConnect autoConnect(session, retry, true);

    autoConnect.start();
    link.finishOpening();
    QCOMPARE(link.takeSent(), QByteArray("VERSION"));
    link.receive("OK VERSION protocol=99 firmware=9.0.0");

    QCOMPARE(session.state(), PedalSession::State::Disconnected);
    QVERIFY(!retry.running);
  }

  // --- LowBatteryAlert ---------------------------------------------------------

  void aLowBatteryIsReportedOnce() {
    FakePedalLink link;
    FakeSessionTimer sessionTimer;
    PedalSession session(link, sessionTimer);
    LowBatteryAlert alert(session);
    QSignalSpy low(&alert, &LowBatteryAlert::lowBattery);
    session.connectToPedal();
    QVERIFY(answerConnection(link, session, 25));
    QCOMPARE(low.count(), 0);

    session.refreshStatus();
    link.takeSent();
    link.receive(statusWithBattery(19));
    session.refreshStatus();
    link.takeSent();
    link.receive(statusWithBattery(17));

    QCOMPARE(low.count(), 1);
    QCOMPARE(low.at(0).at(0).toInt(), 19);
  }

  void reconnectingWithTheBatteryStillLowDoesNotWarnAgain() {
    FakePedalLink link;
    FakeSessionTimer sessionTimer;
    PedalSession session(link, sessionTimer);
    LowBatteryAlert alert(session);
    QSignalSpy low(&alert, &LowBatteryAlert::lowBattery);
    session.connectToPedal();
    QVERIFY(answerConnection(link, session, 15));
    QCOMPARE(low.count(), 1);

    link.drop();
    session.connectToPedal();
    QVERIFY(answerConnection(link, session, 14));

    QCOMPARE(low.count(), 1);
  }

  void aRechargedBatteryWarnsAgainWhenItRunsLowNextTime() {
    FakePedalLink link;
    FakeSessionTimer sessionTimer;
    PedalSession session(link, sessionTimer);
    LowBatteryAlert alert(session);
    QSignalSpy low(&alert, &LowBatteryAlert::lowBattery);
    session.connectToPedal();
    QVERIFY(answerConnection(link, session, 15));

    for (const int battery : {19, 22, 18, 100, 60, 10}) {
      session.refreshStatus();
      link.takeSent();
      link.receive(statusWithBattery(battery));
    }

    // 15 warns; 19, 22 and 18 hover around the line; charged to 100, 10 warns.
    QCOMPARE(low.count(), 2);
    QCOMPARE(low.at(1).at(0).toInt(), 10);
  }
};

QTEST_GUILESS_MAIN(TrayTest)
#include "tst_tray.moc"
