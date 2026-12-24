import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import OpenPedal

// Ctrl, Shift, Alt and Win plus one key. Shows `shortcut` (any map with
// modifiers and key) and reports each change; the owner applies it.
RowLayout {
    id: picker

    required property var keyChoices
    property var shortcut: ({ modifiers: 0, key: 0 })

    signal edited(int modifiers, int key)

    function report() {
        const modifiers = (ctrl.checked ? PedalSession.Ctrl : 0)
                        | (shift.checked ? PedalSession.Shift : 0)
                        | (alt.checked ? PedalSession.Alt : 0)
                        | (win.checked ? PedalSession.Win : 0)
        picker.edited(modifiers, key.currentIndex < 0 ? 0 : key.currentValue)
    }

    spacing: 4

    CheckBox {
        id: ctrl
        text: qsTr("Ctrl")
        checked: (picker.shortcut.modifiers & PedalSession.Ctrl) !== 0
        onToggled: picker.report()
    }
    CheckBox {
        id: shift
        text: qsTr("Shift")
        checked: (picker.shortcut.modifiers & PedalSession.Shift) !== 0
        onToggled: picker.report()
    }
    CheckBox {
        id: alt
        text: qsTr("Alt")
        checked: (picker.shortcut.modifiers & PedalSession.Alt) !== 0
        onToggled: picker.report()
    }
    CheckBox {
        id: win
        text: qsTr("Win")
        checked: (picker.shortcut.modifiers & PedalSession.Win) !== 0
        onToggled: picker.report()
    }
    Label { text: "+" }
    ComboBox {
        id: key
        Layout.preferredWidth: 150
        model: picker.keyChoices
        textRole: "name"
        valueRole: "usage"
        // Looked up in keyChoices: indexOfValue() finds nothing until the
        // dropdown is complete, too late for a Sequence step's one lookup.
        currentIndex: picker.keyChoices.findIndex(choice => choice.usage === picker.shortcut.key)
        displayText: currentIndex < 0 ? qsTr("Choose a key") : currentText
        onActivated: picker.report()
    }
}
