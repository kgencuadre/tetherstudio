import QtQuick
import TetherStudio

// Convierte en botón, también para el teclado, lo que lo contiene: se llega con
// Tab, se pulsa con Intro o Espacio y se ve dónde está el foco. El dedo y el ratón
// siguen como antes.
Item {
    id: tap
    signal activated()
    anchors.fill: parent
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.onPressAction: tap.activated()
    Keys.onReturnPressed: tap.activated()
    Keys.onEnterPressed: tap.activated()
    Keys.onSpacePressed: tap.activated()
    HoverHandler { cursorShape: Qt.PointingHandCursor; enabled: tap.enabled }
    TapHandler { onTapped: tap.activated() }
    FocusRing {
        visible: tap.activeFocus
        radius: (tap.parent && tap.parent.radius !== undefined ? tap.parent.radius : Theme.radius) + 3
    }
}
