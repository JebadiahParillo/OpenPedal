#include "TrayIcon.h"

#include <QApplication>
#include <QPainter>
#include <QPainterPath>
#include <QSettings>
#include <QWindow>

#include "LowBatteryAlert.h"
#include "PedalSession.h"
#include "StartWithWindows.h"

namespace {

// A pedal: a slanted plate on a base, drawn so no image files are needed.
QIcon pedalIcon(const QColor& color) {
  QIcon icon;
  for (const int size : {16, 20, 24, 32, 48, 64}) {
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(size / 32.0, size / 32.0);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawRoundedRect(QRectF(3, 24, 26, 6), 2, 2);  // base
    QPainterPath plate;
    plate.moveTo(6, 22);
    plate.lineTo(26, 22);
    plate.lineTo(23, 4);
    plate.lineTo(11, 4);
    plate.closeSubpath();
    painter.drawPath(plate);
    pixmap.setDevicePixelRatio(1);
    icon.addPixmap(pixmap);
  }
  return icon;
}

bool connected(const PedalSession& session) {
  return session.state() == PedalSession::State::Ready ||
         session.state() == PedalSession::State::Saving;
}

}  // namespace

TrayIcon::TrayIcon(PedalSession& session, LowBatteryAlert& lowBattery,
                   StartWithWindows& autostart, QObject* parent)
    : QObject(parent),
      session_(session),
      autostart_(autostart),
      connectedIcon_(pedalIcon(QColor(0x2e, 0x9e, 0x5b))),
      disconnectedIcon_(pedalIcon(QColor(0x8a, 0x8a, 0x8a))) {
  QAction* open = menu_.addAction(tr("Open MacroPedal Configurator"));
  connect(open, &QAction::triggered, this, &TrayIcon::showWindow);
  menu_.setDefaultAction(open);
  menu_.addSeparator();
  startWithWindows_ = menu_.addAction(tr("Start with Windows"));
  startWithWindows_->setCheckable(true);
  startWithWindows_->setChecked(autostart_.enabled());
  connect(startWithWindows_, &QAction::toggled, &autostart_, &StartWithWindows::setEnabled);
  connect(&autostart_, &StartWithWindows::enabledChanged, this,
          [this] { startWithWindows_->setChecked(autostart_.enabled()); });
  menu_.addSeparator();
  connect(menu_.addAction(tr("Quit")), &QAction::triggered, qApp, &QApplication::quit);
  tray_.setContextMenu(&menu_);

  connect(&tray_, &QSystemTrayIcon::activated, this,
          [this](QSystemTrayIcon::ActivationReason reason) {
            if (reason == QSystemTrayIcon::Trigger ||
                reason == QSystemTrayIcon::DoubleClick)
              showWindow();
          });
  connect(&tray_, &QSystemTrayIcon::messageClicked, this, &TrayIcon::showWindow);

  connect(&session_, &PedalSession::stateChanged, this, &TrayIcon::update);
  connect(&session_, &PedalSession::statusChanged, this, &TrayIcon::update);
  connect(&session_, &PedalSession::configChanged, this, &TrayIcon::update);
  connect(&lowBattery, &LowBatteryAlert::lowBattery, this, [this](int percent) {
    tray_.showMessage(tr("MacroPedal battery low"),
                      tr("The Pedal's battery is at %1 %. Charge it over USB-C soon.")
                          .arg(percent),
                      QSystemTrayIcon::Warning);
  });

  update();
  tray_.show();
}

void TrayIcon::setWindow(QWindow* window) {
  window_ = window;
  if (window_)
    connect(window_, &QWindow::visibleChanged, this, &TrayIcon::onWindowVisibleChanged);
}

void TrayIcon::showWindow() {
  if (!window_) return;
  window_->show();
  if (window_->windowStates() & Qt::WindowMinimized)
    window_->setWindowStates(window_->windowStates() & ~Qt::WindowMinimized);
  window_->raise();
  window_->requestActivate();
}

QString TrayIcon::toolTip() const {
  const QString title = tr("MacroPedal");
  if (!connected(session_)) return tr("%1: not connected").arg(title);
  const int active = session_.activeProfile();
  const QStringList names = session_.profileNames();
  QString profile = active >= 0 && active < names.size() ? names.at(active) : tr("unknown");
  // Windows cuts tray tooltips at 127 characters; a long Profile name is
  // shortened rather than the battery lost.
  if (profile.size() > 60) profile = profile.left(59) + QChar(0x2026);
  const int battery = session_.battery();
  const QString charge = battery < 0 ? tr("Battery unknown")
                                     : tr("Battery %1 %").arg(battery);
  return tr("%1\nActive Profile: %2\n%3").arg(title, profile, charge);
}

void TrayIcon::update() {
  tray_.setIcon(connected(session_) ? connectedIcon_ : disconnectedIcon_);
  tray_.setToolTip(toolTip());
}

// The first time the window closes, say that the Configurator is still
// there; after that, quietly.
void TrayIcon::onWindowVisibleChanged(bool visible) {
  if (visible) return;
  QSettings settings;
  const QString key = QStringLiteral("tray/toldStillRunning");
  if (settings.value(key).toBool()) return;
  settings.setValue(key, true);
  tray_.showMessage(tr("MacroPedal keeps running"),
                    tr("The Configurator is still switching Profiles from the tray. "
                       "Right-click its icon to quit."),
                    QSystemTrayIcon::Information);
}
