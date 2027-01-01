import QtQuick 2.9
import QtQuick.Controls 2.2
import QtQuick.Controls.Material 2.2

Rectangle {
    id: keyCap
    property alias text: keyLabel.text
    property bool emphasized: false

    implicitHeight: keyLabel.implicitHeight + 9
    implicitWidth: Math.max(implicitHeight, keyLabel.implicitWidth + 14)
    radius: 6
    color: adwaita.dark ? "#28282c" : "#d5d5d9"

    AdwaitaPalette {
        id: adwaita
        dark: keyCap.Material.theme === Material.Dark
    }

    Rectangle {
        width: parent.width
        height: parent.height - 2
        radius: parent.radius
        color: adwaita.dark ? "#4c4c51" : "#ffffff"
        border.width: 1
        border.color: adwaita.dark ? "#5e5e64" : "#d5d5d9"

        Label {
            id: keyLabel
            anchors.centerIn: parent
            color: keyCap.emphasized ? adwaita.windowForeground : adwaita.dimForeground
            font.pointSize: 10
            font.bold: keyCap.emphasized
        }
    }
}
