#include "ActionMaps.h"

#include <QCoreApplication>
#include <QStringList>
#include <QVariantList>

#include "KeyNames.h"
#include "UsLayout.h"

using namespace macropedal;

namespace {

const uint8_t kAllModifiers = kModLeftCtrl | kModLeftShift | kModLeftAlt | kModLeftGui;
const int kMaxPauseMs = 0xFFFF;

QString tr(const char* text) {
  return QCoreApplication::translate("PedalSession", text);
}

void putShortcut(QVariantMap& map, const Shortcut& shortcut) {
  map.insert(QStringLiteral("modifiers"), leftHandModifiers(shortcut.modifiers));
  map.insert(QStringLiteral("key"), shortcut.key);
  map.insert(QStringLiteral("sides"), shortcut.modifiers);
}

bool takeShortcut(const QVariantMap& map, Shortcut& out, QString& error) {
  const int key = map.value(QStringLiteral("key")).toInt();
  const int modifiers = map.value(QStringLiteral("modifiers")).toInt();
  const int sides = map.value(QStringLiteral("sides")).toInt();
  if (key <= 0 || key > 0xFF) {
    error = tr("A Shortcut needs one key.");
    return false;
  }
  if (modifiers < 0 || modifiers > kAllModifiers) {
    error = tr("A Shortcut's modifiers are Ctrl, Shift, Alt and Win.");
    return false;
  }
  out.key = static_cast<uint8_t>(key);
  out.modifiers = keepModifierSides(static_cast<uint8_t>(sides & 0xFF),
                                    static_cast<uint8_t>(modifiers));
  return true;
}

// Text the Controller can type: ASCII it maps on a US layout.
bool takeText(const QString& text, std::string& out, QString& error) {
  for (const QChar c : text) {
    Shortcut ignored;
    if (c.unicode() > 0x7F || !usLayoutKey(static_cast<char>(c.unicode()), ignored)) {
      error = tr("“%1” can't be typed: text is typed as on a US keyboard layout.")
                  .arg(c);
      return false;
    }
  }
  out = text.toStdString();
  return true;
}

QVariantMap stepToMap(const SequenceStep& step) {
  QVariantMap map{{QStringLiteral("type"), step.type},
                  {QStringLiteral("text"), QString::fromStdString(step.text)},
                  {QStringLiteral("pauseMs"), step.pauseMs}};
  putShortcut(map, step.type == SequenceStep::kShortcut ? step.shortcut : Shortcut());
  return map;
}

bool stepFromMap(const QVariantMap& map, SequenceStep& out, QString& error) {
  out = SequenceStep();
  switch (map.value(QStringLiteral("type")).toInt()) {
    case SequenceStep::kShortcut:
      out.type = SequenceStep::kShortcut;
      return takeShortcut(map, out.shortcut, error);
    case SequenceStep::kText:
      out.type = SequenceStep::kText;
      return takeText(map.value(QStringLiteral("text")).toString(), out.text, error);
    case SequenceStep::kPause: {
      const int ms = map.value(QStringLiteral("pauseMs")).toInt();
      if (ms < 0 || ms > kMaxPauseMs) {
        error = tr("A Pause can be at most 65535 ms.");
        return false;
      }
      out.type = SequenceStep::kPause;
      out.pauseMs = static_cast<uint16_t>(ms);
      return true;
    }
  }
  error = tr("A Sequence step is a Shortcut, text or a Pause.");
  return false;
}

QString describeStep(const SequenceStep& step) {
  switch (step.type) {
    case SequenceStep::kShortcut:
      return describeShortcut(step.shortcut.modifiers, step.shortcut.key);
    case SequenceStep::kText:
      return QStringLiteral("“%1”").arg(QString::fromStdString(step.text));
    case SequenceStep::kPause:
      return tr("pause %1 ms").arg(step.pauseMs);
  }
  return {};
}

}  // namespace

QVariantMap actionToMap(const Action& action) {
  const bool hasShortcut = action.type == Action::kShortcut || action.type == Action::kHold;
  QVariantMap map{{QStringLiteral("type"), action.type},
                  {QStringLiteral("mediaKey"),
                   action.type == Action::kMediaKey ? action.mediaKey : 0}};
  putShortcut(map, hasShortcut ? action.shortcut : Shortcut());
  QVariantList steps;
  if (action.type == Action::kSequence)
    for (const SequenceStep& step : action.steps) steps.append(stepToMap(step));
  map.insert(QStringLiteral("steps"), steps);
  return map;
}

bool actionFromMap(const QVariantMap& map, Action& out, QString& error) {
  Action action;
  switch (map.value(QStringLiteral("type")).toInt()) {
    case Action::kNone:
      break;
    case Action::kShortcut:
    case Action::kHold:
      action.type = static_cast<Action::Type>(map.value(QStringLiteral("type")).toInt());
      if (!takeShortcut(map, action.shortcut, error)) return false;
      break;
    case Action::kMediaKey: {
      const int usage = map.value(QStringLiteral("mediaKey")).toInt();
      if (usage < 0 || usage > 0xFFFF) {
        error = tr("That is not a Media Key.");
        return false;
      }
      action.type = Action::kMediaKey;
      action.mediaKey = static_cast<uint16_t>(usage);
      break;
    }
    case Action::kSequence:
      action.type = Action::kSequence;
      for (const QVariant& step : map.value(QStringLiteral("steps")).toList()) {
        action.steps.emplace_back();
        if (!stepFromMap(step.toMap(), action.steps.back(), error)) return false;
      }
      break;
    default:
      error = tr("An Action is a Shortcut, Sequence, Hold or Media Key.");
      return false;
  }
  out = action;
  return true;
}

QString describeAction(const Action& action) {
  switch (action.type) {
    case Action::kShortcut:
      return describeShortcut(action.shortcut.modifiers, action.shortcut.key);
    case Action::kHold:
      return tr("Hold %1").arg(describeShortcut(action.shortcut.modifiers, action.shortcut.key));
    case Action::kMediaKey:
      return mediaKeyName(action.mediaKey);
    case Action::kSequence: {
      if (action.steps.empty()) return tr("An empty Sequence");
      QStringList steps;
      for (const SequenceStep& step : action.steps) steps << describeStep(step);
      return steps.join(QStringLiteral(", "));
    }
    case Action::kNone:
      break;
  }
  return tr("Nothing");
}
