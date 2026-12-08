import QtQuick
import QtQuick.Controls.Basic
import TetherStudio

// Campo de texto de la casa: fondo oscuro, texto crema y alto cómodo para el dedo.
// El del estilo Basic es blanco y el texto crema no se leía.
TextField {
    id: control
    implicitHeight: Theme.touchSm
    leftPadding: Theme.s4
    rightPadding: Theme.s4
    font.family: Theme.ui
    font.pixelSize: Theme.textMd
    color: Theme.cream
    placeholderTextColor: Theme.muted
    selectionColor: Theme.gold
    selectedTextColor: Theme.bg
    selectByMouse: true
    background: Rectangle {
        implicitWidth: 200
        implicitHeight: Theme.touchSm
        radius: Theme.panelRadius
        color: Theme.bg
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? Theme.gold : Theme.hairlineStrong
    }
}
