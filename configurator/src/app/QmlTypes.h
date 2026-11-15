// Exposes the core and adapter types to QML without making the core depend
// on Qt QML: the app creates the objects and hands them to Main.qml.
#pragma once

#include <QtQml/qqmlregistration.h>

#include "BluetoothLink.h"
#include "AutoConnect.h"
#include "PedalConnection.h"
#include "ProfileSwitcher.h"
#include "PedalSession.h"
#include "StartWithWindows.h"
#include "UsbSerialLink.h"

struct PedalSessionForeign {
  Q_GADGET
  QML_FOREIGN(PedalSession)
  QML_NAMED_ELEMENT(PedalSession)
  QML_UNCREATABLE("Created by the app")
};

struct UsbSerialLinkForeign {
  Q_GADGET
  QML_FOREIGN(UsbSerialLink)
  QML_NAMED_ELEMENT(UsbSerialLink)
  QML_UNCREATABLE("Created by the app")
};

struct BluetoothLinkForeign {
  Q_GADGET
  QML_FOREIGN(BluetoothLink)
  QML_NAMED_ELEMENT(BluetoothLink)
  QML_UNCREATABLE("Created by the app")
};

struct PedalConnectionForeign {
  Q_GADGET
  QML_FOREIGN(PedalConnection)
  QML_NAMED_ELEMENT(PedalConnection)
  QML_UNCREATABLE("Created by the app")
};

struct AutoConnectForeign {
  Q_GADGET
  QML_FOREIGN(AutoConnect)
  QML_NAMED_ELEMENT(AutoConnect)
  QML_UNCREATABLE("Created by the app")
};

struct StartWithWindowsForeign {
  Q_GADGET
  QML_FOREIGN(StartWithWindows)
  QML_NAMED_ELEMENT(StartWithWindows)
  QML_UNCREATABLE("Created by the app")
};

struct ProfileSwitcherForeign {
  Q_GADGET
  QML_FOREIGN(ProfileSwitcher)
  QML_NAMED_ELEMENT(ProfileSwitcher)
  QML_UNCREATABLE("Created by the app")
};
