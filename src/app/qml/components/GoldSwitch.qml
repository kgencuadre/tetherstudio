import QtQuick
import QtQuick.Controls.Basic
import TetherStudio

// Interruptor de la casa: pista oro cuando está activo.
Switch {
    id: control
    Accessible.name: text
    Keys.onReturnPressed: { toggle(); toggled() }
    Keys.onEnterPressed: { toggle(); toggled() }
    // El texto solo sirve a la accesibilidad: la etiqueta visible la pone quien lo usa.
    contentItem: Item {}
    padding: 0
    implicitWidth: 56
    implicitHeight: Theme.touchSm  // toda la altura responde al dedo
    indicator: Rectangle {
        implicitWidth: 56; implicitHeight: 32; radius: 16
        x: 0
        y: (control.height - height) / 2
        color: control.checked ? Theme.gold : Theme.surfaceHigh
        border.width: 1
        border.color: Theme.hairline
        Rectangle {
            x: control.checked ? parent.width - width - 3 : 3
            anchors.verticalCenter: parent.verticalCenter
            width: 26; height: 26; radius: 13
            color: control.checked ? Theme.bg : Theme.creamDim
            Behavior on x { NumberAnimation { duration: Theme.fast } }
        }
        FocusRing { visible: control.visualFocus }
    }
}
