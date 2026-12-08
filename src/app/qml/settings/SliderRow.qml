import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Un deslizador con su nombre y su valor.
RowLayout {
    id: row
    property string label
    property string unit
    property alias from: slider.from
    property alias to: slider.to
    property int value
    signal moved(int value)
    Layout.fillWidth: true
    spacing: Theme.s3
    Label {
        Layout.preferredWidth: 150
        text: row.label
        color: Theme.creamDim
        font.pixelSize: Theme.textSm
        wrapMode: Text.WordWrap
    }
    Slider {
        id: slider
        Layout.fillWidth: true
        implicitHeight: Theme.touchSm
        stepSize: 1
        value: row.value
        onMoved: row.moved(Math.round(value))
        Accessible.name: row.label
        background: Rectangle {
            x: slider.leftPadding
            y: slider.topPadding + slider.availableHeight / 2 - height / 2
            width: slider.availableWidth; height: 6; radius: 3
            color: Theme.surfaceHigh
            Rectangle { width: slider.visualPosition * parent.width; height: parent.height; radius: 3; color: Theme.gold }
        }
        handle: Rectangle {
            x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
            y: slider.topPadding + slider.availableHeight / 2 - height / 2
            width: 28; height: 28; radius: 14
            color: Theme.cream
            border.width: slider.visualFocus ? 2 : 0
            border.color: Theme.goldBright
        }
    }
    Label {
        Layout.preferredWidth: 56
        text: row.value + " " + row.unit
        color: Theme.cream
        font.pixelSize: Theme.textSm
        horizontalAlignment: Text.AlignRight
    }
}
