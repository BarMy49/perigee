import QtQuick 2.9
import QtQuick.Controls 2.2
import QtQuick.Controls.Material 2.2
import QtQuick.Layouts 1.2

FocusScope {
    id: shortcutRow
    objectName: "shortcutRow_" + actionName

    property var editor
    property string actionName

    readonly property var shortcut: editor.findShortcut(actionName)
    readonly property string shortcutKey: shortcut.key
    readonly property string description: editor.descriptions[actionName] || ""
    readonly property bool recording: editor.recordingAction === actionName
    readonly property string warning: {
        var users = shortcut.editable ? editor.otherUsers(shortcutKey, actionName) : []
        return actionName === "keyboardGrab" && users.length > 0 ? editor.usedByText(shortcutKey, users) : ""
    }

    implicitHeight: rowColumn.implicitHeight
    height: implicitHeight

    onActiveFocusChanged: {
        if (!activeFocus && recording) editor.stopRecording()
    }

    Keys.onPressed: function(event) {
        event.accepted = false
        if (recording) editor.handleKey(actionName, event)
    }

    AdwaitaPalette {
        id: adwaita
        dark: shortcutRow.Material.theme === Material.Dark
    }

    Rectangle {
        anchors.fill: parent
        anchors.leftMargin: -8
        anchors.rightMargin: -8
        radius: 8
        color: shortcutRow.recording ? adwaita.cardHover :
               rowButton.down ? adwaita.cardPressed :
               rowButton.hovered && rowButton.enabled ? adwaita.cardHover : "transparent"
        border.width: shortcutRow.recording || rowButton.visualFocus ? 2 : 0
        border.color: adwaita.accent
    }

    Column {
        id: rowColumn
        width: parent.width

        AbstractButton {
            id: rowButton
            objectName: "shortcutButton_" + shortcutRow.actionName
            width: parent.width
            topPadding: 7
            bottomPadding: 7
            focus: true
            enabled: shortcutRow.shortcut.editable
            hoverEnabled: true
            focusPolicy: Qt.StrongFocus
            text: shortcutRow.shortcut.label

            Accessible.name: text + ": " + (shortcutRow.shortcutKey === "" ? qsTranslate("ShortcutEditor", "Off") :
                                            "Ctrl+Alt+Shift+" + shortcutRow.shortcutKey.toUpperCase())
            Accessible.description: shortcutRow.description

            onClicked: {
                if (shortcutRow.recording) {
                    shortcutRow.editor.stopRecording()
                }
                else {
                    rowButton.forceActiveFocus(Qt.MouseFocusReason)
                    shortcutRow.editor.startRecording(shortcutRow.actionName)
                }
            }
            Keys.onReturnPressed: clicked()
            Keys.onEnterPressed: clicked()

            contentItem: RowLayout {
                spacing: 12

                Column {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 2

                    Label {
                        width: parent.width
                        text: rowButton.text
                        color: adwaita.windowForeground
                        font.pointSize: 12
                        wrapMode: Text.Wrap
                    }

                    Label {
                        width: parent.width
                        visible: text !== ""
                        text: shortcutRow.description
                        color: adwaita.dimForeground
                        font.pointSize: 10
                        wrapMode: Text.Wrap
                    }

                    Label {
                        width: parent.width
                        visible: text !== "" && !shortcutRow.recording
                        text: shortcutRow.warning
                        color: adwaita.warningForeground
                        font.pointSize: 10
                        wrapMode: Text.Wrap
                    }
                }

                Label {
                    Layout.alignment: Qt.AlignVCenter
                    visible: shortcutRow.recording
                    text: qsTranslate("ShortcutEditor", "Press a letter…")
                    color: adwaita.dark ? "#99c1f1" : "#1a5fb4"
                    font.pointSize: 11
                    font.bold: true
                }

                Label {
                    Layout.alignment: Qt.AlignVCenter
                    visible: !shortcutRow.recording && shortcutRow.shortcutKey === ""
                    text: qsTranslate("ShortcutEditor", "Off")
                    color: adwaita.dimForeground
                    font.pointSize: 11
                }

                Row {
                    Layout.alignment: Qt.AlignVCenter
                    visible: !shortcutRow.recording && shortcutRow.shortcutKey !== ""
                    spacing: 4

                    KeyCap { text: "Ctrl" }
                    KeyCap { text: "Alt" }
                    KeyCap { text: "Shift" }
                    KeyCap {
                        objectName: "shortcutKey_" + shortcutRow.actionName
                        text: shortcutRow.shortcutKey.toUpperCase()
                        emphasized: true
                    }
                }
            }
        }

        Label {
            objectName: "shortcutMessage_" + shortcutRow.actionName
            width: parent.width
            visible: shortcutRow.recording && text !== ""
            text: shortcutRow.editor.message
            color: adwaita.warningForeground
            font.pointSize: 11
            wrapMode: Text.Wrap
        }

        Flow {
            width: parent.width
            visible: shortcutRow.recording
            spacing: 8

            Button {
                id: conflictButton
                objectName: "shortcutConflict_" + shortcutRow.actionName
                visible: shortcutRow.recording && shortcutRow.editor.conflictingKey !== ""
                highlighted: true
                text: shortcutRow.editor.canSwap(shortcutRow.actionName) ? qsTranslate("ShortcutEditor", "Swap") :
                                                                           qsTranslate("ShortcutEditor", "Replace")
                onVisibleChanged: if (visible) forceActiveFocus(Qt.TabFocusReason)
                onClicked: {
                    rowButton.forceActiveFocus()
                    shortcutRow.editor.resolveConflict(shortcutRow.actionName)
                }
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
            }

            Button {
                objectName: "shortcutDefault_" + shortcutRow.actionName
                visible: shortcutRow.shortcutKey !== shortcutRow.shortcut.defaultKey
                text: qsTranslate("ShortcutEditor", "Reset to %1").arg(shortcutRow.shortcut.defaultKey.toUpperCase())
                onClicked: {
                    rowButton.forceActiveFocus()
                    shortcutRow.editor.requestKey(shortcutRow.actionName, shortcutRow.shortcut.defaultKey)
                }
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
            }

            Button {
                objectName: "shortcutOff_" + shortcutRow.actionName
                visible: shortcutRow.shortcutKey !== ""
                text: qsTranslate("ShortcutEditor", "Turn off")
                onClicked: {
                    var changes = {}
                    changes[shortcutRow.actionName] = ""
                    rowButton.forceActiveFocus()
                    shortcutRow.editor.saveKeys(changes)
                }
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
            }

            Button {
                flat: true
                text: qsTranslate("ShortcutEditor", "Cancel")
                onClicked: {
                    rowButton.forceActiveFocus()
                    shortcutRow.editor.stopRecording()
                }
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
            }
        }
    }
}
