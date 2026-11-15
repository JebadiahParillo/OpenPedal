import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MacroPedal

// One Profile: its name, Game Match, Competitive flag, Pause variation,
// Multi-press Window and the Action each Gesture triggers. Edits wait,
// unsaved, until "Save to Controller".
Frame {
    id: editor

    required property PedalSession session
    required property GameLibrary library
    required property var keyChoices
    required property int profile

    readonly property bool hasProfile: profile >= 0 && profile < session.profileNames.length
    readonly property var gestureNames: [qsTr("Tap"), qsTr("Long Press"), qsTr("Double Press"), qsTr("Triple Press")]

    // The Profile as the core holds it.
    property bool competitive: false
    property bool pauseVariation: true
    property int multiPressWindow: 0
    property var actionTypes: [0, 0, 0, 0]
    readonly property int holdGesture: actionTypes.indexOf(PedalSession.HoldAction)
    readonly property int boundCount: actionTypes.filter(t => t !== PedalSession.NoAction).length
    readonly property bool usesMultiPress: actionTypes[PedalSession.DoublePress] !== PedalSession.NoAction
                                           || actionTypes[PedalSession.TriplePress] !== PedalSession.NoAction

    function refresh() {
        if (!hasProfile)
            return
        name.text = session.profileNames[profile]
        competitive = session.competitive(profile)
        pauseVariation = session.pauseVariation(profile)
        multiPressWindow = session.multiPressWindow(profile)
        const types = []
        for (let g = 0; g < 4; ++g)
            types.push(session.action(profile, g).type)
        actionTypes = types
        // Controls the user toggled show the core's value again.
        competitiveBox.checked = competitive
        pauseBox.checked = pauseVariation
        windowBox.checked = multiPressWindow !== 0
        windowSpin.value = multiPressWindow !== 0 ? multiPressWindow : session.defaultMultiPressWindow
    }

    onProfileChanged: refresh()
    Component.onCompleted: refresh()

    Connections {
        target: editor.session
        function onConfigChanged() { editor.refresh() }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        Label {
            visible: !editor.hasProfile
            text: qsTr("No Profile selected")
        }

        ScrollView {
            id: scroll
            visible: editor.hasProfile
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            enabled: editor.session.state !== PedalSession.Saving

            ColumnLayout {
                width: scroll.availableWidth
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Name") }
                    TextField {
                        id: name
                        Layout.fillWidth: true
                        onEditingFinished: {
                            if (text !== editor.session.profileNames[editor.profile]
                                    && !editor.session.renameProfile(editor.profile, text))
                                editor.refresh()
                        }
                    }
                }

                GameMatchEditor {
                    Layout.fillWidth: true
                    session: editor.session
                    library: editor.library
                    profile: editor.profile
                }

                CheckBox {
                    id: competitiveBox
                    text: qsTr("Competitive Profile (Shortcuts, Holds and Media Keys only)")
                    onToggled: if (!editor.session.setCompetitive(editor.profile, checked)) editor.refresh()
                }
                Label {
                    Layout.fillWidth: true
                    Layout.leftMargin: 32
                    wrapMode: Text.Wrap
                    // Shown while deciding; highlighted once the Profile is Competitive.
                    color: editor.competitive ? palette.highlight : palette.windowText
                    opacity: editor.competitive ? 1 : 0.7
                    text: "⚠ " + editor.session.competitiveWarning
                }

                CheckBox {
                    id: pauseBox
                    text: qsTr("Vary Sequence Pauses by about ±15 % so they look human-timed")
                    onToggled: if (!editor.session.setPauseVariation(editor.profile, checked)) editor.refresh()
                }

                RowLayout {
                    CheckBox {
                        id: windowBox
                        text: qsTr("Multi-press Window")
                        onToggled: {
                            const ms = checked ? windowSpin.value : 0
                            if (!editor.session.setMultiPressWindow(editor.profile, ms))
                                editor.refresh()
                        }
                    }
                    SpinBox {
                        id: windowSpin
                        enabled: windowBox.checked
                        // Anything the Controller stores (0 means its default).
                        from: 1
                        to: 65535
                        stepSize: 25
                        editable: true
                        onValueModified: if (!editor.session.setMultiPressWindow(editor.profile, value)) editor.refresh()
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        opacity: 0.7
                        text: (windowBox.checked ? qsTr("ms") : qsTr("ms (default %1 ms)").arg(editor.session.defaultMultiPressWindow))
                              + (editor.usesMultiPress ? "" : qsTr(". Only used when Double or Triple Press is bound."))
                    }
                }

                Label {
                    visible: editor.holdGesture >= 0
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    opacity: 0.7
                    text: qsTr("This Profile's %1 is a Hold, so it binds no other Gesture: the key goes down the instant your foot does.")
                          .arg(editor.holdGesture >= 0 ? editor.gestureNames[editor.holdGesture] : "")
                }

                Repeater {
                    model: 4

                    delegate: ActionEditor {
                        required property int index

                        Layout.fillWidth: true
                        session: editor.session
                        keyChoices: editor.keyChoices
                        profile: editor.profile
                        gesture: index
                        gestureName: editor.gestureNames[index]
                        enabled: editor.holdGesture < 0 || editor.holdGesture === index
                        sequenceAllowed: !editor.competitive
                        holdAllowed: editor.boundCount === 0
                                     || (editor.boundCount === 1 && editor.actionTypes[index] !== PedalSession.NoAction)
                    }
                }
            }
        }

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
            Label {
                visible: editor.session.hasUnsavedChanges
                text: qsTr("Unsaved changes")
                opacity: 0.7
            }
        }
    }
}
