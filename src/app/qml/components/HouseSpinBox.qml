import QtQuick
import QtQuick.Controls.Basic
import TetherStudio

// Número con − y +, en cápsula oscura: se escribe o se toca.
SpinBox {
    id: control
    editable: true
    implicitWidth: 164
    implicitHeight: Theme.touchSm
    leftPadding: Theme.touchSm
    rightPadding: Theme.touchSm
    font.family: Theme.ui
    font.pixelSize: Theme.textLg

    component Step: Rectangle {
        property string mark
        property bool pressed: false
        property bool hovered: false
        implicitWidth: Theme.touchSm
        implicitHeight: Theme.touchSm
        height: control.height
        radius: height / 2
        color: pressed ? Theme.chip : hovered ? Theme.track : "transparent"
        Text {
            anchors.centerIn: parent
            text: parent.mark
            color: parent.enabled ? Theme.gold : Theme.muted
            font.pixelSize: Theme.textXl
        }
    }

    down.indicator: Step {
        x: 0
        mark: "−"
        pressed: control.down.pressed
        hovered: control.down.hovered
    }
    up.indicator: Step {
        x: control.width - width
        mark: "+"
        pressed: control.up.pressed
        hovered: control.up.hovered
    }
    contentItem: TextInput {
        text: control.displayText
        font: control.font
        color: Theme.cream
        selectionColor: Theme.gold
        selectedTextColor: Theme.bg
        horizontalAlignment: Qt.AlignHCenter
        verticalAlignment: Qt.AlignVCenter
        readOnly: !control.editable
        validator: control.validator
        inputMethodHints: Qt.ImhDigitsOnly
        selectByMouse: true
        clip: true
    }
    background: Rectangle {
        implicitWidth: 164
        implicitHeight: Theme.touchSm
        radius: height / 2
        color: Theme.bg
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? Theme.gold : Theme.hairlineStrong
    }
}
