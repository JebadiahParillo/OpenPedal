// Choosing between Pedal links (Bluetooth, or USB as the fallback): the
// session talks through whichever is chosen, and only that one.
#include <QSignalSpy>
#include <QTest>

#include "FakePedalLink.h"
#include "SwitchablePedalLink.h"

class SwitchableLinkTest : public QObject {
  Q_OBJECT

 private slots:
  void itTalksThroughTheChosenLink() {
    FakePedalLink bluetooth, usb;
    SwitchablePedalLink link;
    link.setLink(&usb);
    QSignalSpy lines(&link, &PedalLink::lineReceived);

    link.open();
    QCOMPARE(usb.openRequests, 1);
    QCOMPARE(bluetooth.openRequests, 0);
    usb.finishOpening();
    QCOMPARE(link.state(), PedalLink::State::Open);
    link.sendLine("VERSION");
    usb.receive("OK VERSION protocol=1 firmware=0.2.0");

    QCOMPARE(usb.sent, QByteArrayList({"VERSION"}));
    QCOMPARE(lines.count(), 1);
  }

  void theOtherLinkIsNotHeard() {
    FakePedalLink bluetooth, usb;
    SwitchablePedalLink link;
    link.setLink(&bluetooth);
    link.setLink(&usb);
    QSignalSpy lines(&link, &PedalLink::lineReceived);
    QSignalSpy states(&link, &PedalLink::stateChanged);
    QSignalSpy errors(&link, &PedalLink::errorOccurred);

    bluetooth.open();
    bluetooth.finishOpening();
    bluetooth.receive("OK");
    bluetooth.failOpening("gone");

    QCOMPARE(lines.count(), 0);
    QCOMPARE(states.count(), 0);
    QCOMPARE(errors.count(), 0);
  }

  void progressAndErrorsComeThrough() {
    FakePedalLink usb;
    SwitchablePedalLink link;
    link.setLink(&usb);
    QSignalSpy progress(&link, &PedalLink::transferProgress);
    QSignalSpy errors(&link, &PedalLink::errorOccurred);

    link.open();
    usb.progress();
    usb.failOpening("COM7: Access is denied.");

    QCOMPARE(progress.count(), 1);
    QCOMPARE(errors.count(), 1);
    QCOMPARE(link.state(), PedalLink::State::Closed);
  }

  void theLinkCannotBeSwitchedWhileInUse() {
    FakePedalLink bluetooth, usb;
    SwitchablePedalLink link;
    link.setLink(&bluetooth);
    link.open();

    QVERIFY(!link.setLink(&usb));

    QCOMPARE(link.current(), &bluetooth);
    link.close();
    QVERIFY(link.setLink(&usb));
    QCOMPARE(link.current(), &usb);
  }

  void withNoLinkChosenOpeningFailsAtOnce() {
    SwitchablePedalLink link;
    QSignalSpy errors(&link, &PedalLink::errorOccurred);

    link.open();
    link.sendLine("VERSION");

    QCOMPARE(errors.count(), 1);
    QCOMPARE(link.state(), PedalLink::State::Closed);
  }
};

QTEST_GUILESS_MAIN(SwitchableLinkTest)
#include "tst_switchablelink.moc"
