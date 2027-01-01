import QtQuick 2.9
import QtQuick.Controls 2.2
import QtQuick.Controls.Material 2.2

import StreamingPreferences 1.0

Button {
    id: profileButton
    objectName: "sessionProfileButton"

    signal manageRequested()

    readonly property var profiles: [{"key": "", "name": qsTranslate("SettingsView", "Current settings")}]
                                    .concat(StreamingPreferences.sessionProfiles)
    readonly property var selectedProfile: profiles.find(function(profile) {
        return profile.key === StreamingPreferences.sessionProfile
    }) || profiles[0]

    activeFocusOnTab: true
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    leftPadding: 18
    rightPadding: 22
    topPadding: 0
    bottomPadding: 0
    implicitHeight: 52

    text: selectedProfile.name

    contentItem: Row {
        spacing: 10

        Image {
            anchors.verticalCenter: parent.verticalCenter
            source: "qrc:/res/session_profile.svg"
            sourceSize.width: 20
            sourceSize.height: 20
        }

        Column {
            anchors.verticalCenter: parent.verticalCenter

            Label {
                text: qsTranslate("SettingsView", "Session profile")
                color: adwaita.accentForeground
                opacity: 0.85
                font.pointSize: 9
            }

            Label {
                width: Math.min(implicitWidth, 260)
                text: profileButton.text
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: adwaita.accentForeground
                font.pointSize: 11
                font.bold: true
            }
        }
    }

    Accessible.name: qsTranslate("SettingsView", "Session profile") + ": " + text
    ToolTip.delay: 1000
    ToolTip.timeout: 3000
    ToolTip.visible: hovered && !profileMenu.visible
    ToolTip.text: qsTranslate("SettingsView", "Session profile")

    AdwaitaPalette {
        id: adwaita
        dark: profileButton.Material.theme === Material.Dark
    }

    background: Rectangle {
        implicitHeight: 52
        radius: height / 2
        color: profileButton.down ? Qt.darker(adwaita.accent, 1.2) :
               profileButton.hovered ? Qt.lighter(adwaita.accent, 1.08) : adwaita.accent
        border.width: profileButton.visualFocus ? 3 : 0
        border.color: adwaita.dark ? "#99c1f1" : "#1a5fb4"

        Rectangle {
            z: -1
            anchors.fill: parent
            anchors.topMargin: 3
            anchors.bottomMargin: -3
            radius: parent.radius
            color: "#33000000"
        }
    }

    function selectProfile(key) {
        if (!StreamingPreferences.selectSessionProfile(key)) {
            ToolTip.show(qsTranslate("SettingsView", "Unable to save profile"), 3000)
        }
    }

    onClicked: {
        if (profileMenu.visible) {
            profileMenu.close()
        }
        else {
            profileMenu.open()
        }
    }

    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    NavigableMenu {
        id: profileMenu
        objectName: "sessionProfileMenu"
        initiator: profileButton
        y: -height - 8
        x: profileButton.width - width

        background: Rectangle {
            implicitWidth: 200
            radius: 12
            color: adwaita.dark ? "#36363a" : "#ffffff"
            border.width: 1
            border.color: adwaita.cardBorder
        }

        Instantiator {
            model: profileButton.profiles
            delegate: NavigableMenuItem {
                id: profileItem
                objectName: "sessionProfileItem"
                text: modelData.name
                checkable: true
                checked: profileButton.selectedProfile.key === modelData.key
                contentItem: Label {
                    leftPadding: profileItem.mirrored ? 0 : profileItem.indicator.width + profileItem.spacing
                    rightPadding: profileItem.mirrored ? profileItem.indicator.width + profileItem.spacing : 0
                    text: modelData.name
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    verticalAlignment: Text.AlignVCenter
                }
                onTriggered: {
                    profileButton.selectProfile(modelData.key)
                    checked = Qt.binding(function() { return profileButton.selectedProfile.key === modelData.key })
                }
            }
            onObjectAdded: function(index, object) { profileMenu.insertItem(index, object) }
            onObjectRemoved: function(index, object) { profileMenu.removeItem(object) }
        }

        MenuSeparator {}

        NavigableMenuItem {
            objectName: "manageSessionProfiles"
            text: qsTranslate("SettingsView", "Manage profiles")
            onTriggered: profileButton.manageRequested()
        }
    }
}
