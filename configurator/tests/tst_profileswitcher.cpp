// Automatic switching: the Configurator core follows a scripted Foreground
// program and sets the Active Profile over a fake Pedal link.
#include <QSignalSpy>
#include <QTest>

#include "Base64.h"
#include "Config.h"
#include "FakePedalLink.h"
#include "FakeSessionTimer.h"
#include "GameMatch.h"
#include "PedalSession.h"
#include "ProfileSwitcher.h"
#include "ScriptedForegroundProgram.h"

using namespace macropedal;

namespace {

Profile profile(const std::string& name, const std::string& gameMatch) {
  Profile p;
  p.name = name;
  p.gameMatch = gameMatch;
  return p;
}

// Desktop (the Default Profile, active), Elden Ring and Counter-Strike 2.
Config threeProfiles() {
  Config config;
  config.profiles.push_back(profile("Desktop", ""));
  config.profiles.push_back(profile("Elden Ring", "eldenring.exe"));
  config.profiles.push_back(profile("CS2", "cs2.exe"));
  config.settings.defaultProfile = 0;
  config.activeProfile = 0;
  return config;
}

QByteArray base64(const Config& config) {
  const std::vector<uint8_t> bytes = encodeConfig(config);
  return QByteArray::fromStdString(base64Encode(bytes.data(), bytes.size()));
}

QByteArray statusReply(int active) {
  return "OK STATUS active=" + QByteArray::number(active) +
         " profiles=3 battery=87 firmware=0.2.0";
}

// A connected Configurator: a Pedal link, the session and the switcher,
// with time run by hand.
struct Rig {
  FakePedalLink link;
  FakeSessionTimer sessionTimer;
  FakeSessionTimer debounce;
  ScriptedForegroundProgram foreground;
  PedalSession session{link, sessionTimer};
  ProfileSwitcher switcher{session, foreground, debounce};

  // Connects and answers the version check, the read and the status.
  // Returns false if the session didn't get there.
  bool connect(const Config& config) {
    session.connectToPedal();
    link.finishOpening();
    if (link.takeSent() != "VERSION") return false;
    link.receive("OK VERSION protocol=1 firmware=0.2.0");
    if (link.takeSent() != "GET CONFIG") return false;
    link.receive("OK CONFIG " + base64(config));
    if (link.takeSent() != "STATUS") return false;
    link.receive(statusReply(config.activeProfile));
    return session.state() == PedalSession::State::Ready;
  }

  // A program comes to the front and stays there past the debounce.
  void settleOn(const QString& executable) {
    foreground.bringToFront(executable);
    debounce.expire();
  }
};

}  // namespace

class ProfileSwitcherTest : public QObject {
  Q_OBJECT

 private slots:
  // --- Game Match resolution ----------------------------------------------

  void aProgramResolvesToTheProfileWhoseGameMatchItIs() {
    const Config config = threeProfiles();
    QCOMPARE(resolveProfile(config, "eldenring.exe"), 1);
    QCOMPARE(resolveProfile(config, "cs2.exe"), 2);
  }

  void gameMatchIgnoresLetterCase() {
    const Config config = threeProfiles();
    QCOMPARE(resolveProfile(config, "EldenRing.EXE"), 1);
  }

  void aProgramNoProfileMatchesResolvesToTheDefaultProfile() {
    Config config = threeProfiles();
    QCOMPARE(resolveProfile(config, "notepad.exe"), 0);
    config.settings.defaultProfile = 2;
    QCOMPARE(resolveProfile(config, "notepad.exe"), 2);
  }

  void aProfileWithoutAGameMatchMatchesNothing() {
    Config config = threeProfiles();
    config.settings.defaultProfile = 2;
    QCOMPARE(resolveProfile(config, ""), 2);
  }

  void theFirstMatchingProfileWins() {
    Config config = threeProfiles();
    config.profiles.push_back(profile("Elden Ring (Competitive)", "eldenring.exe"));
    QCOMPARE(resolveProfile(config, "eldenring.exe"), 1);
  }

  // --- Switching -----------------------------------------------------------

  void aMatchedGameInFrontBecomesTheActiveProfile() {
    Rig rig;
    QVERIFY(rig.connect(threeProfiles()));

    rig.settleOn("eldenring.exe");

    QCOMPARE(rig.link.takeSent(), QByteArray("SET ACTIVE 1"));
    rig.link.receive("OK");
    QCOMPARE(rig.session.activeProfile(), 1);
    QVERIFY(rig.session.error().isEmpty());
  }

  void anUnmatchedProgramInFrontActivatesTheDefaultProfile() {
    Config config = threeProfiles();
    config.settings.defaultProfile = 2;
    config.activeProfile = 1;
    Rig rig;
    QVERIFY(rig.connect(config));

    rig.settleOn("notepad.exe");

    QCOMPARE(rig.link.takeSent(), QByteArray("SET ACTIVE 2"));
    rig.link.receive("OK");
    QCOMPARE(rig.session.activeProfile(), 2);
  }

  void switchingWaitsForFocusToSettle() {
    Rig rig;
    QVERIFY(rig.connect(threeProfiles()));

    rig.foreground.bringToFront("eldenring.exe");

    QVERIFY(rig.link.sent.isEmpty());
    QVERIFY(rig.debounce.running);
    QCOMPARE(rig.debounce.interval, ProfileSwitcher::kDebounceMs);
  }

  void rapidFocusChangesSwitchOnceToWhereFocusSettles() {
    Rig rig;
    QVERIFY(rig.connect(threeProfiles()));

    rig.foreground.bringToFront("eldenring.exe");
    rig.foreground.bringToFront("explorer.exe");
    rig.foreground.bringToFront("cs2.exe");
    QCOMPARE(rig.debounce.starts, 3);  // each change starts the wait again
    rig.debounce.expire();

    QCOMPARE(rig.link.sent, QByteArrayList({"SET ACTIVE 2"}));
  }

  void altTabbingAwayAndBackWithinTheDebounceWritesNothing() {
    Config config = threeProfiles();
    config.activeProfile = 1;
    Rig rig;
    QVERIFY(rig.connect(config));
    rig.settleOn("eldenring.exe");
    QVERIFY(rig.link.sent.isEmpty());  // already active

    rig.foreground.bringToFront("explorer.exe");
    rig.foreground.bringToFront("eldenring.exe");
    rig.debounce.expire();

    QVERIFY(rig.link.sent.isEmpty());
  }

  void movingBetweenUnmatchedProgramsWritesNothing() {
    Rig rig;
    QVERIFY(rig.connect(threeProfiles()));  // the Default Profile is active

    rig.settleOn("notepad.exe");
    rig.settleOn("explorer.exe");

    QVERIFY(rig.link.sent.isEmpty());
  }

  void aSwitchStillInFlightIsNotSentAgain() {
    Rig rig;
    QVERIFY(rig.connect(threeProfiles()));
    rig.settleOn("cs2.exe");
    QCOMPARE(rig.link.takeSent(), QByteArray("SET ACTIVE 2"));

    // Focus leaves and comes back before the Controller answers.
    rig.settleOn("CS2.exe");
    rig.foreground.bringToFront("explorer.exe");
    rig.foreground.bringToFront("cs2.exe");
    rig.debounce.expire();

    rig.link.receive("OK");
    QCOMPARE(rig.session.activeProfile(), 2);
    QVERIFY(rig.link.sent.isEmpty());  // nothing was queued behind it either
  }

  void aSwitchQueuedBehindAnotherIsNotSentAgain() {
    Rig rig;
    QVERIFY(rig.connect(threeProfiles()));
    rig.settleOn("eldenring.exe");
    rig.settleOn("cs2.exe");  // queued behind SET ACTIVE 1
    QCOMPARE(rig.link.takeSent(), QByteArray("SET ACTIVE 1"));
    rig.link.receive("OK");
    QCOMPARE(rig.link.takeSent(), QByteArray("SET ACTIVE 2"));

    // CS2 is still on its way when the same game is reported again.
    rig.settleOn("CS2.exe");
    rig.link.receive("OK");

    QCOMPARE(rig.session.activeProfile(), 2);
    QVERIFY(rig.link.sent.isEmpty());
  }

  void aProfileCycleOnThePedalIsNotUndoneWhileFocusStays() {
    Rig rig;
    QVERIFY(rig.connect(threeProfiles()));
    rig.settleOn("notepad.exe");

    // The user steps to CS2 on the Pedal itself; the status poll learns it.
    rig.session.refreshStatus();
    QCOMPARE(rig.link.takeSent(), QByteArray("STATUS"));
    rig.link.receive(statusReply(2));

    QCOMPARE(rig.session.activeProfile(), 2);
    QVERIFY(rig.link.sent.isEmpty());
  }

  void anUnknownForegroundProgramLeavesTheActiveProfileAlone() {
    Config config = threeProfiles();
    config.activeProfile = 1;
    Rig rig;
    QVERIFY(rig.connect(config));

    rig.settleOn("");

    QVERIFY(rig.link.sent.isEmpty());
  }

  void matchingUsesTheGameMatchesTheControllerHoldsNotUnsavedEdits() {
    Rig rig;
    QVERIFY(rig.connect(threeProfiles()));
    QVERIFY(rig.session.setGameMatch(2, "notepad.exe"));  // not saved

    rig.settleOn("notepad.exe");
    rig.settleOn("cs2.exe");

    QCOMPARE(rig.link.sent, QByteArrayList({"SET ACTIVE 2"}));
  }

  // --- The link being down ---------------------------------------------------

  void nothingIsSentWhileThePedalIsDisconnected() {
    Rig rig;

    rig.settleOn("eldenring.exe");

    QVERIFY(rig.link.sent.isEmpty());
    QCOMPARE(rig.session.state(), PedalSession::State::Disconnected);
  }

  void onConnectingTheGameInFrontIsActivatedAtOnce() {
    Rig rig;
    rig.settleOn("eldenring.exe");

    QVERIFY(rig.connect(threeProfiles()));

    QCOMPARE(rig.link.takeSent(), QByteArray("SET ACTIVE 1"));
  }

  void aFocusChangeWhileTheLinkIsDownIsAppliedOnReconnecting() {
    Rig rig;
    QVERIFY(rig.connect(threeProfiles()));
    rig.link.drop();

    rig.settleOn("cs2.exe");
    QVERIFY(rig.link.sent.isEmpty());
    QVERIFY(rig.connect(threeProfiles()));

    QCOMPARE(rig.link.sent, QByteArrayList({"SET ACTIVE 2"}));
  }

  void aSwitchLostWithTheLinkIsSentAgainOnReconnecting() {
    Rig rig;
    QVERIFY(rig.connect(threeProfiles()));
    rig.settleOn("cs2.exe");
    QCOMPARE(rig.link.takeSent(), QByteArray("SET ACTIVE 2"));

    rig.link.drop();  // before the Controller answered
    QVERIFY(rig.connect(threeProfiles()));

    QCOMPARE(rig.link.sent, QByteArrayList({"SET ACTIVE 2"}));
  }

  void aSwitchDuringASaveWaitsForTheSaveToFinish() {
    Rig rig;
    QVERIFY(rig.connect(threeProfiles()));
    QVERIFY(rig.session.setGameMatch(1, "eldenring2.exe"));
    rig.session.save();
    QCOMPARE(rig.link.takeSent(), QByteArray("STATUS"));

    rig.settleOn("cs2.exe");
    QVERIFY(rig.link.sent.isEmpty());  // a save is not interrupted

    rig.link.receive(statusReply(0));
    QVERIFY(rig.link.takeSent().startsWith("PUT CONFIG "));
    rig.link.receive("OK");
    QCOMPARE(rig.link.sent, QByteArrayList({"SET ACTIVE 2"}));
  }

  // --- The Controller's answer ---------------------------------------------

  void aRefusedSwitchKeepsTheActiveProfileAndSaysWhy() {
    Rig rig;
    QVERIFY(rig.connect(threeProfiles()));
    rig.settleOn("cs2.exe");
    QCOMPARE(rig.link.takeSent(), QByteArray("SET ACTIVE 2"));

    rig.link.receive("ERR RANGE no such Profile");

    QCOMPARE(rig.session.activeProfile(), 0);
    QVERIFY(rig.session.error().contains("no such Profile"));
  }

  void aSwitchTheControllerCouldNotStoreIsStillInUse() {
    Rig rig;
    QVERIFY(rig.connect(threeProfiles()));
    rig.settleOn("cs2.exe");
    QCOMPARE(rig.link.takeSent(), QByteArray("SET ACTIVE 2"));

    rig.link.receive("ERR STORAGE flash write failed");

    QCOMPARE(rig.session.activeProfile(), 2);
    QVERIFY(!rig.session.hasUnsavedChanges());
  }

  void switchingIsNotAnEdit() {
    Rig rig;
    QVERIFY(rig.connect(threeProfiles()));
    rig.settleOn("cs2.exe");
    rig.link.receive("OK");

    QVERIFY(!rig.session.hasUnsavedChanges());
  }
};

QTEST_GUILESS_MAIN(ProfileSwitcherTest)
#include "tst_profileswitcher.moc"
