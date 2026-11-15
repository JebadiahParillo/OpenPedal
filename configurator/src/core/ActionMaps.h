// Actions as the QML editor reads and writes them: plain maps, so the UI can
// copy one, change a field and hand it back whole.
//
// An Action map has:
//   type       Action::Type (PedalSession::ActionType)
//   modifiers  Shortcut and Hold: Ctrl, Shift, Alt and Win as left-hand bits
//   key        Shortcut and Hold: the HID key usage
//   sides      Shortcut and Hold: the modifier byte as stored, so a modifier
//              that stays held keeps its side (Right Ctrl, say); optional
//   mediaKey   Media Key: the consumer-control usage
//   steps      Sequence: a list of step maps, each with
//                type (SequenceStep::Type), and for a Shortcut step
//                modifiers, key and sides; for a text step text; for a Pause
//                step pauseMs
// Every field is present when read, with zeros for those the type ignores.
#pragma once

#include <QString>
#include <QVariantMap>

#include "Config.h"

QVariantMap actionToMap(const macropedal::Action& action);

// Builds an Action from a map. Refuses, saying why in error, anything the
// configuration document can't hold or the Controller couldn't type: a
// Shortcut without a key, a Pause outside 0-65535 ms, text a US layout can't
// type. The Controller's own limits and rules are left to validateConfig.
bool actionFromMap(const QVariantMap& map, macropedal::Action& out, QString& error);

// What the Action does, in words: "Ctrl+Shift+M", "Hold K", "Play/Pause",
// "Enter, “/dance”, pause 250 ms, Enter" or "Nothing".
QString describeAction(const macropedal::Action& action);
