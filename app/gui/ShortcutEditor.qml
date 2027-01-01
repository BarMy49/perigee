import QtQuick 2.9
import QtQuick.Controls 2.2
import QtQuick.Controls.Material 2.2

import StreamingPreferences 1.0

PreferencesGroup {
    id: shortcutEditor
    objectName: "shortcutEditor"
    title: qsTranslate("SettingsView", "Keyboard shortcuts")
    padding: 16

    readonly property var shortcuts: StreamingPreferences.localShortcuts
    readonly property var groups: [
        {"title": qsTr("Mouse and keyboard"), "note": "",
         "actions": ["mouse", "cursor", "pointerLock", "keyboardGrab"]},
        {"title": qsTr("Display"), "note": "",
         "actions": ["fullscreen", "minimize", "stats"]},
        {"title": qsTr("Clipboard"), "note": "",
         "actions": ["paste", "clipboardSend", "clipboardReceive"]},
        {"title": qsTr("Always available"),
         "note": qsTr("These can't be changed, so you always have a way out of a stream."),
         "actions": ["controls", "ungrab", "quit", "quitAndExit"]}
    ]
    readonly property var descriptions: ({
        "mouse": qsTr("Switch between game and remote desktop mouse control"),
        "cursor": qsTr("Show or hide the local cursor in remote desktop mode"),
        "pointerLock": qsTr("Keep the pointer inside the stream window"),
        "keyboardGrab": qsTr("Send Alt+Tab and other system shortcuts to the host"),
        "stats": qsTr("Show or hide performance statistics"),
        "paste": qsTr("Type the text from your clipboard on the host"),
        "clipboardSend": qsTr("Copy your clipboard to the host"),
        "clipboardReceive": qsTr("Copy the host's clipboard to this PC"),
        "controls": qsTr("Open the control menu during a stream"),
        "ungrab": qsTr("Free your mouse and keyboard from the stream"),
        "quitAndExit": qsTr("Leave the stream and close Perigee")
    })
    readonly property bool customized: {
        for (var index = 0; index < shortcuts.length; index++) {
            if (shortcuts[index].key !== shortcuts[index].defaultKey) return true
        }
        return false
    }

    property string recordingAction: ""
    property string conflictingKey: ""
    property string message: ""

    function findShortcut(name) {
        for (var index = 0; index < shortcuts.length; index++) {
            if (shortcuts[index].name === name) return shortcuts[index]
        }
        return {"name": name, "label": "", "key": "", "defaultKey": "", "editable": false}
    }

    function otherUsers(key, name) {
        var users = []
        for (var index = 0; key !== "" && index < shortcuts.length; index++) {
            if (shortcuts[index].key === key && shortcuts[index].name !== name) users.push(shortcuts[index])
        }
        return users
    }

    function usedByText(key, users) {
        var labels = []
        for (var index = 0; index < users.length; index++) labels.push(users[index].label)
        return qsTr("%1 is already used for %2.").arg(key.toUpperCase()).arg(labels.join(", "))
    }

    function startRecording(name) {
        conflictingKey = ""
        message = ""
        recordingAction = name
    }

    function stopRecording() {
        recordingAction = ""
        conflictingKey = ""
        message = ""
    }

    function saveKeys(changes) {
        var keys = []
        for (var index = 0; index < shortcuts.length; index++) {
            var name = shortcuts[index].name
            keys.push(changes[name] !== undefined ? changes[name] : shortcuts[index].key)
        }
        if (StreamingPreferences.setLocalShortcuts(keys)) {
            stopRecording()
        }
        else {
            conflictingKey = ""
            message = qsTranslate("SettingsView", "Unable to save shortcuts")
        }
    }

    function requestKey(name, key) {
        if (key === findShortcut(name).key) {
            stopRecording()
            return
        }
        var users = otherUsers(key, name)
        for (var index = 0; index < users.length; index++) {
            if (!users[index].editable) {
                conflictingKey = ""
                message = qsTr("%1 is reserved for %2.").arg(key.toUpperCase()).arg(users[index].label)
                return
            }
        }
        if (users.length > 0) {
            message = usedByText(key, users)
            conflictingKey = key
            return
        }
        var changes = {}
        changes[name] = key
        saveKeys(changes)
    }

    function canSwap(name) {
        var key = findShortcut(name).key
        return key !== "" && otherUsers(key, name).length === 0 && otherUsers(conflictingKey, name).length === 1
    }

    function resolveConflict(name) {
        var users = otherUsers(conflictingKey, name)
        var releasedKey = canSwap(name) ? findShortcut(name).key : ""
        var changes = {}
        changes[name] = conflictingKey
        for (var index = 0; index < users.length; index++) changes[users[index].name] = releasedKey
        saveKeys(changes)
    }

    function letterFromEvent(event) {
        if (event.key >= Qt.Key_A && event.key <= Qt.Key_Z) {
            return String.fromCharCode(event.key).toLowerCase()
        }
        if (event.key > 0xFF && event.key < 0x01000000) {
            var position = event.nativeScanCode - (Qt.platform.os === "windows" ? 0 : 8)
            var rows = [[16, "qwertyuiop"], [30, "asdfghjkl"], [44, "zxcvbnm"]]
            for (var index = 0; index < rows.length; index++) {
                var letter = rows[index][1].charAt(position - rows[index][0])
                if (letter !== "") return letter
            }
        }
        return ""
    }

    function handleKey(name, event) {
        switch (event.key) {
        case Qt.Key_Escape:
        case Qt.Key_Back:
            stopRecording()
            break
        case Qt.Key_Backspace:
        case Qt.Key_Delete:
            var changes = {}
            changes[name] = ""
            saveKeys(changes)
            break
        case Qt.Key_Tab:
        case Qt.Key_Backtab:
        case Qt.Key_Up:
        case Qt.Key_Down:
        case Qt.Key_Left:
        case Qt.Key_Right:
        case Qt.Key_Return:
        case Qt.Key_Enter:
        case Qt.Key_Space:
            return
        case Qt.Key_Control:
        case Qt.Key_Alt:
        case Qt.Key_AltGr:
        case Qt.Key_Shift:
        case Qt.Key_Meta:
        case Qt.Key_Super_L:
        case Qt.Key_Super_R:
        case Qt.Key_CapsLock:
        case Qt.Key_NumLock:
            break
        default:
            var letter = letterFromEvent(event)
            if (letter !== "") {
                requestKey(name, letter)
            }
            else {
                conflictingKey = ""
                message = qsTr("Only the letters A–Z can be used.")
            }
        }
        event.accepted = true
    }

    AdwaitaPalette {
        id: adwaita
        dark: shortcutEditor.Material.theme === Material.Dark
    }

    Column {
        width: parent.width
        spacing: 16

        Label {
            width: parent.width
            text: qsTr("Select a shortcut, then press the letter you want to use with Ctrl+Alt+Shift. Changes apply to the next stream.")
            font.pointSize: 10
            color: adwaita.dimForeground
            wrapMode: Text.Wrap
        }

        Repeater {
            model: shortcutEditor.groups

            Column {
                id: shortcutGroup
                readonly property var group: modelData
                width: parent.width
                spacing: 2

                Label {
                    width: parent.width
                    text: shortcutGroup.group.title
                    font.pointSize: 10
                    font.bold: true
                    color: adwaita.dimForeground
                    bottomPadding: 2
                    wrapMode: Text.Wrap
                }

                Label {
                    width: parent.width
                    visible: text !== ""
                    text: shortcutGroup.group.note
                    font.pointSize: 10
                    color: adwaita.dimForeground
                    bottomPadding: 2
                    wrapMode: Text.Wrap
                }

                Repeater {
                    model: shortcutGroup.group.actions

                    ShortcutRow {
                        width: shortcutGroup.width
                        editor: shortcutEditor
                        actionName: modelData
                    }
                }
            }
        }

        Label {
            width: parent.width
            visible: shortcutEditor.recordingAction === "" && text !== ""
            text: shortcutEditor.message
            color: adwaita.warningForeground
            font.pointSize: 11
            wrapMode: Text.Wrap
        }

        Button {
            objectName: "resetShortcuts"
            text: qsTranslate("SettingsView", "Restore defaults")
            enabled: shortcutEditor.customized
            onClicked: {
                shortcutEditor.stopRecording()
                if (!StreamingPreferences.resetLocalShortcuts()) {
                    shortcutEditor.message = qsTranslate("SettingsView", "Unable to save shortcuts")
                }
            }
            Keys.onReturnPressed: clicked()
            Keys.onEnterPressed: clicked()
        }
    }
}
