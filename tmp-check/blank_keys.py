"""Shows a two-step Sequence in the Configurator's real ActionEditor.qml with a
stand-in session, and prints what each key dropdown displays."""
import sys, os
from enum import IntEnum
from PySide6.QtCore import QObject, Property, Signal, Slot, QEnum, QUrl, QTimer, qVersion
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import qmlRegisterUncreatableType, QQmlComponent, QQmlEngine
from PySide6.QtQuick import QQuickView, QQuickItem
from PySide6.QtQuickControls2 import QQuickStyle

app_dir, shot = sys.argv[1], sys.argv[2]
KEYS = [{"usage": 4 + i, "name": chr(65 + i)} for i in range(26)] + [{"usage": 0x28, "name": "Enter"}]
def step(m, k): return {"type": 1, "modifiers": m, "key": k, "sides": m, "text": "", "pauseMs": 0}

class PedalSession(QObject):
    class ActionType(IntEnum):
        NoAction = 0; ShortcutAction = 1; SequenceAction = 2; HoldAction = 3; MediaKeyAction = 4
    QEnum(ActionType)
    class StepType(IntEnum):
        ShortcutStep = 1; TextStep = 2; PauseStep = 3
    QEnum(StepType)
    class Modifier(IntEnum):
        Ctrl = 1; Shift = 2; Alt = 4; Win = 8
    QEnum(Modifier)
    configChanged = Signal()
    def __init__(self, kind):
        super().__init__()
        self.refused = 0
        self.a = {"type": kind, "modifiers": 1, "key": 0x16, "sides": 1, "mediaKey": 0,
                  "steps": [step(1, 0x16), step(1, 0x05)] if kind == 2 else []}
    maxSequenceSteps = Property(int, lambda s: 16, constant=True)
    maxTextStepChars = Property(int, lambda s: 64, constant=True)
    mediaKeyChoices = Property("QVariantList", lambda s: [{"usage": 205, "name": "Play/Pause"}], constant=True)
    @Slot(int, int, result="QVariantMap")
    def action(self, p, g): return self.a
    @Slot(int, int, result=str)
    def actionDescription(self, p, g): return ""
    @Slot(int, int, "QVariantMap", result=bool)
    def setAction(self, p, g, a):
        for s in a["steps"]:
            if s["type"] == 1 and not s["key"]:      # as ActionMaps.cpp's takeShortcut
                self.refused += 1; print("  session refused: A Shortcut needs one key."); return False
        self.a = a; self.configChanged.emit(); return True

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
app = QGuiApplication(sys.argv[:1]); QQuickStyle.setStyle("Fusion")
qmlRegisterUncreatableType(PedalSession, "OpenPedal", 1, 0, "PedalSession", "app")

def walk(i):
    yield i
    for c in i.childItems(): yield from walk(c)
def pickers(root):
    return [i for i in walk(root) if i.metaObject().className().startswith("ShortcutPicker") and i.isVisible()]
def combo(p): return [c for c in p.childItems() if c.property("displayText") is not None][0]
def spin():
    for _ in range(20): app.processEvents()
def show(root, what):
    print(f"{what}:", [f'{combo(p).property("displayText")!r} (index {combo(p).property("currentIndex")})' for p in pickers(root)], flush=True)

print("Qt", qVersion(), sys.platform); keep = []
for kind, label in ((1, "Shortcut"), (2, "Sequence")):
    s = PedalSession(kind); keep.append(s)
    v = QQuickView(); keep.append(v); v.setResizeMode(QQuickView.SizeRootObjectToView); v.resize(760, 260)
    v.setInitialProperties({"session": s, "keyChoices": KEYS, "profile": 0, "gesture": 0, "gestureName": "Tap"})
    v.setSource(QUrl.fromLocalFile(os.path.join(os.path.abspath(app_dir), "ActionEditor.qml")))
    if v.status() != QQuickView.Ready: print(v.errors()); sys.exit(2)
    v.show(); spin(); root = v.rootObject()
    show(root, f"{label}, as loaded (S, B set)" if kind == 2 else f"{label}, as loaded (S set)")
    if kind == 2:
        v.grabWindow().save(shot)
        # tick Shift on step 1
        c = [c for c in pickers(root)[0].childItems() if c.property("text") == "Shift"][0]
        c.setProperty("checked", True); c.toggled.emit(); spin()
        print("  stored step 1:", s.a["steps"][0]["modifiers"], s.a["steps"][0]["key"])
        show(root, "after ticking Shift on step 1")
        # choose key A in step 1
        k = combo(pickers(root)[0]); k.setProperty("currentIndex", 0); k.activated.emit(0); spin()
        print("  stored step 1:", s.a["steps"][0]["modifiers"], s.a["steps"][0]["key"])
        show(root, "after choosing A in step 1")
