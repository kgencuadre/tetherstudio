import QtQuick
import QtQuick.Controls.Basic
import TetherStudio

// Menú desplegable de la casa: fondo oscuro, filete del color del perfil y
// esquinas redondeadas, como el resto de la interfaz. Se usa con HouseMenuItem
// y HouseMenuSeparator.
Menu {
    id: menu
    padding: Theme.s1
    overlap: 0

    // El ancho lo pone la opción más larga (el menú básico lo deja fijo).
    implicitWidth: {
        let widest = 200
        for (let i = 0; i < count; ++i) {
            const item = itemAt(i)
            if (item) widest = Math.max(widest, item.implicitWidth)
        }
        return widest + leftPadding + rightPadding
    }

    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fast } }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.fast } }

    background: Rectangle {
        color: Theme.surfaceHigh
        radius: Theme.panelRadius
        border.width: 1
        border.color: Theme.hairlineStrong
    }
}
