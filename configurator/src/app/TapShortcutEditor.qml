import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Frame {
    id: editor

    required property PedalSession session
    required property var keyChoices
    required property int profile

    readonly property bool hasProfile: profile >= 0 && profile < session.profileNames.length
    readonly property bool editable: hasProfile && session.state !== PedalSession.Saving

    // Shows the Profile's Tap as the Configurator core holds it.
    function refresh() {
        if (!hasProfile)
            return
        const modifiers = session.tapModifiers(profile)
        ctrl.checked = modifiers & PedalSession.Ctrl
        shift.checked = modifiers & PedalSession.Shift
        alt.checked = modifiers & PedalSession.Alt
        win.checked = modifiers & PedalSession.Win
        key.currentIndex = session.tapIsShortcut(profile) ? key.indexOfValue(session.tapKey(profile)) : -1
        current.text = session.tapDescription(profile)
    }

    // Binds what the controls show; the core refuses edits the Controller would reject.
    function apply() {
        if (key.currentIndex < 0)
            return
        const modifiers = (ctrl.checked ? PedalSession.Ctrl : 0)
                        | (shift.checked ? PedalSession.Shift : 0)
                        | (alt.checked ? PedalSession.Alt : 0)
                        | (win.checked ? PedalSession.Win : 0)
        if (!session.setTapShortcut(profile, modifiers, key.currentValue))
            refresh()
    }

    onProfileChanged: refresh()
    Component.onCompleted: refresh()

    Connections {
        target: editor.session
        function onConfigChanged() { editor.refresh() }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12
        enabled: editor.editable

        Label {
            text: editor.hasProfile
                  ? qsTr("Tap in “%1”").arg(editor.session.profileNames[editor.profile])
                  : qsTr("No Profile selected")
            font.bold: true
        }

        Label {
            id: current
            Layout.fillWidth: true
            visible: editor.hasProfile
            wrapMode: Text.Wrap
        }

        RowLayout {
            visible: editor.hasProfile
            CheckBox { id: ctrl; text: qsTr("Ctrl"); onToggled: editor.apply() }
            CheckBox { id: shift; text: qsTr("Shift"); onToggled: editor.apply() }
            CheckBox { id: alt; text: qsTr("Alt"); onToggled: editor.apply() }
            CheckBox { id: win; text: qsTr("Win"); onToggled: editor.apply() }
            Label { text: qsTr("+") }
            ComboBox {
                id: key
                Layout.preferredWidth: 160
                model: editor.keyChoices
                textRole: "name"
                valueRole: "usage"
                displayText: currentIndex < 0 ? qsTr("Choose a key") : currentText
                onActivated: editor.apply()
            }
        }

        Item { Layout.fillHeight: true }

        RowLayout {
            Button {
                text: qsTr("Save to Controller")
                highlighted: true
                enabled: editor.session.state === PedalSession.Ready
                         && editor.session.hasUnsavedChanges
                onClicked: editor.session.save()
            }
            Button {
                text: qsTr("Discard changes")
                enabled: editor.session.state === PedalSession.Ready
                         && editor.session.hasUnsavedChanges
                onClicked: editor.session.reload()
            }
        }
    }
}
