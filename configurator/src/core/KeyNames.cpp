#include "KeyNames.h"

#include "Hid.h"

using namespace macropedal;

namespace {

QList<KeyName> buildKeys() {
  QList<KeyName> keys;
  // Letters A–Z: usages 0x04–0x1D.
  for (int i = 0; i < 26; ++i)
    keys.append({uint8_t(0x04 + i), QString(QChar('A' + i))});
  // Digits 1–9 then 0: usages 0x1E–0x27.
  for (int i = 0; i < 10; ++i)
    keys.append({uint8_t(0x1E + i), QString::number((i + 1) % 10)});
  // F1–F12: 0x3A–0x45; F13–F24: 0x68–0x73.
  for (int i = 0; i < 12; ++i)
    keys.append({uint8_t(0x3A + i), QStringLiteral("F%1").arg(i + 1)});
  for (int i = 0; i < 12; ++i)
    keys.append({uint8_t(0x68 + i), QStringLiteral("F%1").arg(i + 13)});

  const KeyName named[] = {
      {0x28, "Enter"},       {0x29, "Escape"},      {0x2A, "Backspace"},
      {0x2B, "Tab"},         {0x2C, "Space"},       {0x2D, "-"},
      {0x2E, "="},           {0x2F, "["},           {0x30, "]"},
      {0x31, "\\"},          {0x33, ";"},           {0x34, "'"},
      {0x35, "`"},           {0x36, ","},           {0x37, "."},
      {0x38, "/"},           {0x39, "Caps Lock"},   {0x46, "Print Screen"},
      {0x47, "Scroll Lock"}, {0x48, "Pause"},       {0x49, "Insert"},
      {0x4A, "Home"},        {0x4B, "Page Up"},     {0x4C, "Delete"},
      {0x4D, "End"},         {0x4E, "Page Down"},   {0x4F, "Right"},
      {0x50, "Left"},        {0x51, "Down"},        {0x52, "Up"},
      {0x53, "Num Lock"},    {0x54, "Keypad /"},    {0x55, "Keypad *"},
      {0x56, "Keypad -"},    {0x57, "Keypad +"},    {0x58, "Keypad Enter"},
      {0x59, "Keypad 1"},    {0x5A, "Keypad 2"},    {0x5B, "Keypad 3"},
      {0x5C, "Keypad 4"},    {0x5D, "Keypad 5"},    {0x5E, "Keypad 6"},
      {0x5F, "Keypad 7"},    {0x60, "Keypad 8"},    {0x61, "Keypad 9"},
      {0x62, "Keypad 0"},    {0x63, "Keypad ."},    {0x65, "Menu"},
  };
  for (const KeyName& key : named) keys.append(key);
  return keys;
}

}  // namespace

const QList<KeyName>& shortcutKeys() {
  static const QList<KeyName> keys = buildKeys();
  return keys;
}

QString keyName(uint8_t usage) {
  for (const KeyName& key : shortcutKeys())
    if (key.usage == usage) return key.name;
  return QStringLiteral("Key 0x") +
         QString::number(usage, 16).rightJustified(2, '0').toUpper();
}

uint8_t leftHandModifiers(uint8_t modifiers) {
  // The right-hand bits are the left-hand ones shifted up by four.
  return (modifiers | (modifiers >> 4)) & 0x0F;
}

uint8_t keepModifierSides(uint8_t before, uint8_t wanted) {
  uint8_t result = 0;
  for (uint8_t left : {kModLeftCtrl, kModLeftShift, kModLeftAlt, kModLeftGui}) {
    if (!(wanted & left)) continue;
    const uint8_t right = static_cast<uint8_t>(left << 4);
    result |= (before & right) && !(before & left) ? right : left;
  }
  return result;
}

QString describeShortcut(uint8_t modifiers, uint8_t key) {
  const uint8_t held = leftHandModifiers(modifiers);
  QStringList parts;
  if (held & kModLeftCtrl) parts << QStringLiteral("Ctrl");
  if (held & kModLeftShift) parts << QStringLiteral("Shift");
  if (held & kModLeftAlt) parts << QStringLiteral("Alt");
  if (held & kModLeftGui) parts << QStringLiteral("Win");
  parts << keyName(key);
  return parts.join('+');
}

const QList<MediaKeyName>& mediaKeys() {
  static const QList<MediaKeyName> keys = {
      {kMediaPlayPause, QStringLiteral("Play/Pause")},
      {kMediaNextTrack, QStringLiteral("Next Track")},
      {kMediaPreviousTrack, QStringLiteral("Previous Track")},
      {kMediaVolumeUp, QStringLiteral("Volume Up")},
      {kMediaVolumeDown, QStringLiteral("Volume Down")},
      {kMediaMute, QStringLiteral("Mute")},
  };
  return keys;
}

QString mediaKeyName(uint16_t usage) {
  for (const MediaKeyName& key : mediaKeys())
    if (key.usage == usage) return key.name;
  return QStringLiteral("Media Key 0x") +
         QString::number(usage, 16).rightJustified(4, '0').toUpper();
}
