// The Configurator in the system tray: its icon shows whether the Pedal is
// connected, its tooltip the Active Profile and battery, and it warns when
// the battery runs low. Its menu reopens the window, turns Start with
// Windows on and off, and quits.
#pragma once

#include <QAction>
#include <QMenu>
#include <QObject>
#include <QSystemTrayIcon>

class PedalSession;
class StartWithWindows;
class LowBatteryAlert;
class QWindow;

class TrayIcon : public QObject {
  Q_OBJECT

 public:
  TrayIcon(PedalSession& session, LowBatteryAlert& lowBattery,
           StartWithWindows& autostart, QObject* parent = nullptr);

  // The window the tray reopens; the first time it is closed, the tray
  // says it keeps running.
  void setWindow(QWindow* window);
  void showWindow();

  // The tooltip text: the Active Profile and battery, or why they're unknown.
  QString toolTip() const;

 private:
  void update();
  void onWindowVisibleChanged(bool visible);

  PedalSession& session_;
  StartWithWindows& autostart_;
  QMenu menu_;  // before tray_, which shows it
  QSystemTrayIcon tray_;
  QAction* startWithWindows_ = nullptr;
  QWindow* window_ = nullptr;
  QIcon connectedIcon_;
  QIcon disconnectedIcon_;
};
