import QtQuick 2.9
import QtQuick.Controls 2.2
import QtQuick.Controls.Material 2.2

CheckBox {
    id: describedCheckBox
    property string description

    hoverEnabled: true
    font.pointSize: 12
    Accessible.description: description

    AdwaitaPalette {
        id: adwaita
        dark: describedCheckBox.Material.theme === Material.Dark
    }

    Component.onCompleted: {
        indicator.y = Qt.binding(function() {
            return topPadding + (contentItem.firstLineHeight - indicator.height) / 2
        })
    }

    contentItem: Column {
        readonly property real textWidth: width - leftPadding
        readonly property real firstLineHeight: titleLabel.implicitHeight / Math.max(1, titleLabel.lineCount)
        leftPadding: describedCheckBox.indicator.width + describedCheckBox.spacing
        spacing: 2

        Label {
            id: titleLabel
            width: parent.textWidth
            text: describedCheckBox.text
            font: describedCheckBox.font
            wrapMode: Text.Wrap
        }

        Label {
            width: parent.textWidth
            visible: text !== ""
            text: describedCheckBox.description
            font.pointSize: 10
            color: adwaita.dimForeground
            opacity: enabled ? 1 : 0.5
            wrapMode: Text.Wrap
        }
    }
}
