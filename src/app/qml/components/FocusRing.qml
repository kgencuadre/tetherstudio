import QtQuick
import TetherStudio

// Anillo de foco visible para teclado (accesibilidad).
Rectangle {
    anchors.fill: parent
    anchors.margins: -3
    // Sigue la forma de lo que rodea (cápsula, círculo o esquina).
    radius: (parent && parent.radius !== undefined ? parent.radius : Theme.radius) + 3
    color: "transparent"
    border.width: 2
    border.color: Theme.goldBright
}
