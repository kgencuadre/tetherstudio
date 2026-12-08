import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Tamaño de las miniaturas: icono pequeño · deslizador continuo · icono grande.
// A la derecha, miniaturas más grandes.
RowLayout {
    id: root
    property string sliderName
    property int from: 140
    property int to: 560
    property int value
    property int trackWidth: 180
    signal moved(real value)
    spacing: Theme.s2

    Rectangle { width: 12; height: 9; radius: 2; color: "transparent"; border.width: 1; border.color: Theme.creamDim }
    Slider {
        id: slider
        objectName: root.sliderName
        Layout.preferredWidth: root.trackWidth
        implicitHeight: Theme.touchSm
        from: root.from
        to: root.to
        stepSize: 10  // solo para el teclado
        value: root.value
        onMoved: root.moved(value)
        focusPolicy: Qt.TabFocus  // arrastrarlo no quita las flechas a la galería
        Accessible.name: qsTr("Tamaño de las miniaturas")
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
    Rectangle { width: 22; height: 16; radius: 3; color: "transparent"; border.width: 1; border.color: Theme.creamDim }
}
