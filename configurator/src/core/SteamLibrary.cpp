#include "SteamLibrary.h"

#include <QCoreApplication>
#include <QRegularExpression>

#include <algorithm>
#include <optional>

namespace {

QString tr(const char* text) {
  return QCoreApplication::translate("SteamLibrary", text);
}

// --- Valve KeyValues text (libraryfolders.vdf, appmanifest_*.acf) ----------
//
//   "key" "value"          a string value
//   "key" { ... }          a block of further keys
//
// Tokens may be unquoted; quoted strings use \\ \" \n \t escapes; "//" starts
// a comment; keys compare case-insensitively and may repeat.

struct KeyValue {
  QString key;
  QString value;
  QList<KeyValue> children;
  bool isBlock = false;

  const KeyValue* find(const QString& name) const {
    for (const KeyValue& child : children)
      if (child.key.compare(name, Qt::CaseInsensitive) == 0) return &child;
    return nullptr;
  }
  QString string(const QString& name) const {
    const KeyValue* child = find(name);
    return child && !child->isBlock ? child->value : QString();
  }
};

class KeyValueParser {
 public:
  explicit KeyValueParser(const QByteArray& text) : text_(QString::fromUtf8(text)) {}

  // The document's top-level keys, or nothing if the text is malformed.
  std::optional<KeyValue> parse() {
    KeyValue root;
    root.isBlock = true;
    if (!parseBlock(root, /*nested=*/false)) return std::nullopt;
    return root;
  }

 private:
  enum class Token { String, Open, Close, End, Bad };

  bool parseBlock(KeyValue& block, bool nested) {
    for (;;) {
      QString key;
      switch (next(key)) {
        case Token::End: return !nested;
        case Token::Close: return nested;
        case Token::String: break;
        default: return false;
      }
      KeyValue item;
      item.key = key;
      QString value;
      switch (next(value)) {
        case Token::String: item.value = value; break;
        case Token::Open:
          item.isBlock = true;
          if (!parseBlock(item, /*nested=*/true)) return false;
          break;
        default: return false;
      }
      block.children.append(item);
    }
  }

  Token next(QString& out) {
    skipSpaceAndComments();
    if (pos_ >= text_.size()) return Token::End;
    const QChar c = text_[pos_];
    if (c == '{') { ++pos_; return Token::Open; }
    if (c == '}') { ++pos_; return Token::Close; }
    if (c == '"') return quoted(out);
    // An unquoted token runs to whitespace, a brace or a quote.
    const qsizetype start = pos_;
    while (pos_ < text_.size() && !text_[pos_].isSpace() && text_[pos_] != '{' &&
           text_[pos_] != '}' && text_[pos_] != '"')
      ++pos_;
    out = text_.mid(start, pos_ - start);
    return Token::String;
  }

  Token quoted(QString& out) {
    ++pos_;  // the opening quote
    out.clear();
    while (pos_ < text_.size()) {
      const QChar c = text_[pos_++];
      if (c == '"') return Token::String;
      if (c == '\\' && pos_ < text_.size()) {
        const QChar escaped = text_[pos_++];
        out += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
      } else {
        out += c;
      }
    }
    return Token::Bad;  // unterminated
  }

  void skipSpaceAndComments() {
    for (;;) {
      while (pos_ < text_.size() && text_[pos_].isSpace()) ++pos_;
      if (!text_.mid(pos_, 2).startsWith(QLatin1String("//"))) return;
      while (pos_ < text_.size() && text_[pos_] != '\n') ++pos_;
    }
  }

  QString text_;
  qsizetype pos_ = 0;
};

// --- The scan ---------------------------------------------------------------

// A path with '/' separators and no trailing separator.
QString cleanPath(QString path) {
  path.replace(QLatin1Char('\\'), QLatin1Char('/'));
  while (path.size() > 1 && path.endsWith('/')) path.chop(1);
  return path;
}

// Whether an install folder name stays inside steamapps/common.
bool isPlainFolderName(const QString& name) {
  return !name.isEmpty() && name != QLatin1String(".") && name != QLatin1String("..") &&
         !name.contains('/') && !name.contains(QLatin1Char('\\')) && !name.contains(':');
}

class Scanner {
 public:
  Scanner(const FileSystem& files, SteamScan& scan) : files_(files), scan_(scan) {}

  void scan(const QString& steamRoot) {
    if (!files_.isDirectory(steamRoot)) {
      problem(tr("Steam was not found in %1.").arg(steamRoot));
      return;
    }
    for (const QString& library : libraryFolders(steamRoot)) scanLibrary(library);
    std::sort(scan_.games.begin(), scan_.games.end(),
              [](const SteamGame& a, const SteamGame& b) {
                return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
              });
  }

 private:
  using Words = QList<QLatin1String>;

  // The named top-level block of a KeyValues file, or nothing if the file is
  // missing, malformed or has no such block.
  std::optional<KeyValue> readBlock(const QString& path, const QString& name) const {
    const std::optional<QByteArray> text = files_.readFile(path);
    const std::optional<KeyValue> document =
        text ? KeyValueParser(*text).parse() : std::nullopt;
    const KeyValue* block = document ? document->find(name) : nullptr;
    if (!block || !block->isBlock) return std::nullopt;
    return *block;
  }

  // Every library folder: the Steam folder itself, then those listed in
  // steamapps/libraryfolders.vdf, each once.
  QStringList libraryFolders(const QString& steamRoot) {
    QStringList libraries{steamRoot};
    const QString listPath = steamRoot + QStringLiteral("/steamapps/libraryfolders.vdf");
    if (!files_.readFile(listPath)) return libraries;  // only the Steam folder, then
    const std::optional<KeyValue> list = readBlock(listPath, QStringLiteral("libraryfolders"));
    if (!list) {
      problem(tr("Could not read the list of Steam library folders, %1.").arg(listPath));
      return libraries;
    }
    for (const KeyValue& library : list->children) {
      // Current Steam: "0" { "path" "D:\\SteamLibrary" ... }. Before mid-2021:
      // "1" "D:\\SteamLibrary", beside other keys that aren't numbered.
      bool numbered = false;
      library.key.toInt(&numbered);
      const QString path = library.isBlock ? library.string(QStringLiteral("path"))
                           : numbered      ? library.value
                                           : QString();
      if (path.isEmpty()) continue;
      const QString clean = cleanPath(path);
      if (!libraries.contains(clean, Qt::CaseInsensitive)) libraries.append(clean);
    }
    return libraries;
  }

  void scanLibrary(const QString& library) {
    const QString steamapps = library + QStringLiteral("/steamapps");
    if (!files_.isDirectory(steamapps)) {
      problem(tr("The Steam library folder %1 was not found (is its drive connected?).")
                  .arg(library));
      return;
    }
    for (const FileSystem::Entry& entry : files_.list(steamapps)) {
      if (!entry.isDirectory && entry.name.startsWith(QLatin1String("appmanifest_"), Qt::CaseInsensitive) &&
          entry.name.endsWith(QLatin1String(".acf"), Qt::CaseInsensitive))
        readManifest(steamapps, entry.name);
    }
  }

  // appmanifest_<appid>.acf: "AppState" { "appid" "..." "name" "..."
  // "installdir" "<folder in steamapps/common>" ... }.
  void readManifest(const QString& steamapps, const QString& fileName) {
    const QString path = steamapps + '/' + fileName;
    const std::optional<KeyValue> app = readBlock(path, QStringLiteral("AppState"));
    const QString installDir = app ? app->string(QStringLiteral("installdir")) : QString();
    if (!app || !isPlainFolderName(installDir)) {
      problem(tr("Skipped a Steam game whose details could not be read, %1.").arg(path));
      return;
    }

    SteamGame game;
    game.appId = app->string(QStringLiteral("appid"));
    game.name = app->string(QStringLiteral("name"));
    if (game.name.isEmpty()) game.name = installDir;
    if (!game.appId.isEmpty() && seenAppIds_.contains(game.appId)) return;

    // A manifest without its folder: the game is (un)installing.
    const QString folder = steamapps + QStringLiteral("/common/") + installDir;
    if (!files_.isDirectory(folder)) return;
    game.executables = findExecutables(folder, {game.name, installDir});
    if (game.executables.isEmpty()) return;  // a redistributable, not a game
    if (!game.appId.isEmpty()) seenAppIds_.append(game.appId);
    scan_.games.append(game);
  }

  // The executables a game may run as, best guess first. App manifests don't
  // name them, so this searches the install folder (see the README, "How
  // the game picker finds executables").
  QStringList findExecutables(const QString& folder, const QStringList& gameNames) const {
    // A word that marks helper programs doesn't count for a game named with
    // it (UnityCrashHandler64.exe is a crash reporter, CrashBandicoot.exe isn't).
    QString gameText;
    for (const QString& name : gameNames) gameText += squeeze(name) + '|';
    const auto notInGameName = [&](const Words& words) {
      Words result;
      for (QLatin1String word : words)
        if (!gameText.contains(squeeze(word))) result.append(word);
      return result;
    };
    const Words helpers = notInGameName(helperPrograms());
    const Words sides = notInGameName(sidePrograms());

    QList<Candidate> candidates;
    collectExecutables(folder, 0, helpers, sides, candidates);
    const QStringList keys = nameKeys(gameNames);
    for (Candidate& candidate : candidates)
      candidate.namedLikeTheGame = isNamedLike(candidate.name.chopped(4), keys);
    std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
      if (a.demoted != b.demoted) return !a.demoted;
      if (a.namedLikeTheGame != b.namedLikeTheGame) return a.namedLikeTheGame;
      if (a.size != b.size) return a.size > b.size;
      return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    QStringList executables;
    for (const Candidate& candidate : candidates)
      if (!executables.contains(candidate.name, Qt::CaseInsensitive))
        executables.append(candidate.name);
    return executables;
  }

  struct Candidate {
    QString name;
    qint64 size = 0;
    bool demoted = false;
    bool namedLikeTheGame = false;
  };

  // Lower-case letters and digits only: "Half-Life 2" -> "halflife2".
  static QString squeeze(const QString& text) {
    QString result;
    for (const QChar c : text)
      if (c.isLetterOrNumber()) result += c.toLower();
    return result;
  }

  // What a game's executable is likely to be called: its name, its install
  // folder, and the initials of either ("Half-Life 2" -> "hl2",
  // "Counter-Strike Global Offensive" -> "csgo"). Keys under three
  // characters would match too much, so they are left out.
  static QStringList nameKeys(const QStringList& names) {
    static const QRegularExpression notAWord(QStringLiteral("[^\\p{L}\\p{N}]+"));
    QStringList keys;
    for (const QString& name : names) {
      keys.append(squeeze(name));
      QString initials;
      int words = 0;
      for (const QString& word : name.split(notAWord, Qt::SkipEmptyParts)) {
        ++words;
        // A number counts whole: "Left 4 Dead 2" -> "l4d2".
        initials += word.front().isDigit() ? word.toLower() : QString(word.front().toLower());
      }
      if (words > 1) keys.append(initials);
    }
    keys.removeIf([](const QString& key) { return key.size() < 3; });
    return keys;
  }

  // "ManorLords-Win64-Shipping" is named like "Manor Lords", "ICBM" like
  // "ICBM: Escalation" and "hl2" like "Half-Life 2".
  // Unreal Engine's build suffix ("-Win64-Shipping") isn't part of the name.
  static bool isNamedLike(QString baseName, const QStringList& keys) {
    static const QRegularExpression unrealBuild(
        QStringLiteral("-(Win64|WinGDK|Win32)-(Shipping|Test|Development).*$"),
        QRegularExpression::CaseInsensitiveOption);
    baseName.remove(unrealBuild);
    const QString name = squeeze(baseName);
    if (name.size() < 3) return false;
    for (const QString& key : keys)
      if (name.startsWith(key) || key.startsWith(name)) return true;
    return false;
  }

  void collectExecutables(const QString& folder, int depth, const Words& helpers,
                          const Words& sides, QList<Candidate>& found) const {
    for (const FileSystem::Entry& entry : files_.list(folder)) {
      if (entry.isDirectory) {
        if (depth < kMaxFolderDepth && !isAnyOf(entry.name, skippedFolders()))
          collectExecutables(folder + '/' + entry.name, depth + 1, helpers, sides, found);
      } else if (entry.name.endsWith(QLatin1String(".exe"), Qt::CaseInsensitive)) {
        const QString base = entry.name.chopped(4);
        if (!containsAnyOf(base, helpers))
          found.append({entry.name, entry.size, containsAnyOf(base, sides)});
      }
    }
  }

  // Executables up to this many folders below the install folder are found.
  // Unreal Engine games sit at <Project>/Binaries/Win64, three deep.
  static constexpr int kMaxFolderDepth = 4;

  // Folders that hold only engine helpers, installers and anti-cheat.
  static const Words& skippedFolders() {
    static const Words words{
        QLatin1String("_CommonRedist"), QLatin1String("CommonRedist"),
        QLatin1String("Redist"),        QLatin1String("Redistributables"),
        QLatin1String("__Installer"),   QLatin1String("Installer"),
        QLatin1String("Installers"),    QLatin1String("DirectX"),
        QLatin1String("DotNet"),        QLatin1String("vcredist"),
        QLatin1String("EasyAntiCheat"), QLatin1String("BattlEye"),
        QLatin1String("Engine")};
    return words;
  }
  // Parts of the names of programs that are never the game: installers,
  // crash reporters, anti-cheat bootstraps and embedded browsers.
  static const Words& helperPrograms() {
    static const Words words{
        QLatin1String("unins"),     QLatin1String("setup"),
        QLatin1String("install"),   QLatin1String("redist"),
        QLatin1String("prereq"),    QLatin1String("crash"),
        QLatin1String("bugreport"), QLatin1String("sendrpt"),
        QLatin1String("anticheat"), QLatin1String("_eac"),
        QLatin1String("battleye"),  QLatin1String("beservice"),
        QLatin1String("start_protected_game"), QLatin1String("webhelper"),
        QLatin1String("qtwebengineprocess"),   QLatin1String("cefprocess")};
    return words;
  }
  // Parts of the names of programs that ship with a game but usually aren't
  // what runs while it is played: offered, but after the rest.
  static const Words& sidePrograms() {
    static const Words words{
        QLatin1String("launcher"), QLatin1String("launchpad"), QLatin1String("console"),
        QLatin1String("uploader"), QLatin1String("editor"),    QLatin1String("tool"),
        QLatin1String("config"),   QLatin1String("settings"),  QLatin1String("server"),
        QLatin1String("benchmark")};
    return words;
  }

  static bool isAnyOf(const QString& name, const Words& words) {
    return std::any_of(words.begin(), words.end(), [&](QLatin1String word) {
      return name.compare(word, Qt::CaseInsensitive) == 0;
    });
  }
  static bool containsAnyOf(const QString& name, const Words& words) {
    return std::any_of(words.begin(), words.end(), [&](QLatin1String word) {
      return name.contains(word, Qt::CaseInsensitive);
    });
  }

  void problem(const QString& text) { scan_.problems.append(text); }

  const FileSystem& files_;
  SteamScan& scan_;
  QStringList seenAppIds_;
};

}  // namespace

SteamScan scanSteam(const FileSystem& files, const QString& steamRoot) {
  SteamScan scan;
  Scanner(files, scan).scan(cleanPath(steamRoot));
  return scan;
}
