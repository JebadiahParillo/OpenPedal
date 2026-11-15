import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MacroPedal

// The Action one Gesture of a Profile triggers. Every change is handed to the
// Configurator core whole; it refuses what the Controller would reject (the
// reason shows in the window's error line) and this editor shows the core's
// Action again.
Frame {
    id: editor

    required property PedalSession session
    required property var keyChoices
    required property int profile
    required property int gesture
    required property string gestureName
    // Which Action types this Gesture may hold now (Competitive Profiles hold
    // no Sequences; a Hold must be a Profile's only Gesture).
    property bool sequenceAllowed: true
    property bool holdAllowed: true

    // The Action as the core holds it.
    property var action: ({ type: PedalSession.NoAction, modifiers: 0, key: 0, sides: 0, mediaKey: 0, steps: [] })
    // A Shortcut or Hold chosen but not given a key yet: shown, not applied.
    property var draft: null
    readonly property var shown: draft !== null ? draft : action
    readonly property int type: shown.type

    readonly property var types: [
        { value: PedalSession.NoAction, text: qsTr("Nothing") },
        { value: PedalSession.ShortcutAction, text: qsTr("Shortcut") },
        { value: PedalSession.SequenceAction, text: qsTr("Sequence") },
        { value: PedalSession.HoldAction, text: qsTr("Hold") },
        { value: PedalSession.MediaKeyAction, text: qsTr("Media Key") }
    ]

    function typeAllowed(value) {
        if (value === PedalSession.SequenceAction)
            return sequenceAllowed || type === value
        if (value === PedalSession.HoldAction)
            return holdAllowed || type === value
        return true
    }

    // Shows the core's Action; force redraws even if it looks unchanged
    // (after a refused edit the controls show what was refused).
    function refresh(force) {
        const current = session.action(profile, gesture)
        if (!current.hasOwnProperty("type"))
            return
        if (force || JSON.stringify(current) !== JSON.stringify(action))
            action = current
    }

    // The core's words for the Action (passed in so bindings redraw with it).
    function describe(current) {
        return current.type === undefined ? "" : session.actionDescription(profile, gesture)
    }

    function edited() { return JSON.parse(JSON.stringify(shown)) }

    // Applies an edit; refused or not, the controls then show the core's
    // Action (a refused draft is dropped too).
    function apply(next) {
        session.setAction(profile, gesture, next)
        draft = null
        refresh(true)
    }

    function typeIndex(shownAction) { return typeBox.indexOfValue(shownAction.type) }

    function chooseType(value) {
        if (value === type)
            return
        const next = edited()
        next.type = value
        if (value === PedalSession.SequenceAction)
            next.steps = []
        if (value === PedalSession.MediaKeyAction)
            next.mediaKey = session.mediaKeyChoices[0].usage
        const needsKey = value === PedalSession.ShortcutAction || value === PedalSession.HoldAction
        if (needsKey && next.key === 0) {
            draft = next  // applied once a key is chosen
            return
        }
        draft = null
        apply(next)
    }

    onProfileChanged: { draft = null; refresh(true) }
    // A Gesture another one's Hold blocks shows what it holds, not a draft.
    onEnabledChanged: if (!enabled) draft = null
    Component.onCompleted: refresh(true)

    Connections {
        target: editor.session
        function onConfigChanged() { editor.refresh(false) }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Label {
                Layout.preferredWidth: 100
                text: editor.gestureName
                font.bold: true
            }
            ComboBox {
                id: typeBox
                Layout.preferredWidth: 130
                model: editor.types
                textRole: "text"
                valueRole: "value"
                // Reads the shown map, so every refresh redraws it, even after
                // a refused choice of the same type it already showed.
                currentIndex: editor.typeIndex(editor.shown)
                onActivated: editor.chooseType(currentValue)

                delegate: ItemDelegate {
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    text: modelData.text
                    enabled: editor.typeAllowed(modelData.value)
                    highlighted: typeBox.highlightedIndex === index
                }
            }
            Label {
                Layout.fillWidth: true
                elide: Text.ElideRight
                opacity: 0.7
                text: editor.draft !== null ? qsTr("Choose a key") : editor.describe(editor.action)
            }
        }

        ShortcutPicker {
            visible: editor.type === PedalSession.ShortcutAction || editor.type === PedalSession.HoldAction
            keyChoices: editor.keyChoices
            shortcut: editor.shown
            onEdited: (modifiers, key) => {
                const next = editor.edited()
                next.modifiers = modifiers
                next.key = key
                if (key === 0)
                    editor.draft = next
                else
                    editor.apply(next)
            }
        }

        Label {
            visible: editor.type === PedalSession.HoldAction
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            opacity: 0.7
            text: qsTr("Held down for exactly as long as your foot is, e.g. for push-to-talk.")
        }

        ComboBox {
            visible: editor.type === PedalSession.MediaKeyAction
            Layout.preferredWidth: 200
            model: editor.session.mediaKeyChoices
            textRole: "name"
            valueRole: "usage"
            currentIndex: indexOfValue(editor.shown.mediaKey)
            displayText: currentIndex < 0 ? qsTr("Unknown Media Key") : currentText
            onActivated: {
                const next = editor.edited()
                next.mediaKey = currentValue
                editor.apply(next)
            }
        }

        SequenceEditor {
            visible: editor.type === PedalSession.SequenceAction
            Layout.fillWidth: true
            session: editor.session
            keyChoices: editor.keyChoices
            steps: editor.shown.steps
            onStepsEdited: (steps) => {
                const next = editor.edited()
                next.steps = steps
                editor.apply(next)
            }
        }
    }
}
