// Names for the keys a Shortcut can use (HID keyboard usages, US layout).
#pragma once

#include <QList>
#include <QString>

#include <stdint.h>

struct KeyName {
  uint8_t usage;
  QString name;
};

// Every key the Configurator offers for a Shortcut, in display order.
const QList<KeyName>& shortcutKeys();

// The key's name ("M", "F13", "Enter"), or "Key 0xNN" for one without a name.
QString keyName(uint8_t usage);

// A Shortcut in words: modifiers in Ctrl, Shift, Alt, Win order, then the
// key, joined by '+', e.g. "Ctrl+Shift+M". Right-hand modifiers read the same.
QString describeShortcut(uint8_t modifiers, uint8_t key);
