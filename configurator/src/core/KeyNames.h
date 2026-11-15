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

// Folds right-hand modifier bits onto their left-hand twins (bits 0-3).
uint8_t leftHandModifiers(uint8_t modifiers);

// The modifiers wanted (left-hand bits), each on the side it already had in
// before if it was held there, else on the left.
uint8_t keepModifierSides(uint8_t before, uint8_t wanted);

// A Shortcut in words: modifiers in Ctrl, Shift, Alt, Win order, then the
// key, joined by '+', e.g. "Ctrl+Shift+M". Right-hand modifiers read the same.
QString describeShortcut(uint8_t modifiers, uint8_t key);

struct MediaKeyName {
  uint16_t usage;  // consumer-control usage
  QString name;
};

// The Media Keys the Controller supports, in display order.
const QList<MediaKeyName>& mediaKeys();

// The Media Key's name ("Play/Pause"), or "Media Key 0xNNNN" for another usage.
QString mediaKeyName(uint16_t usage);
