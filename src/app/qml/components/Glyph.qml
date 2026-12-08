import QtQuick
import TetherStudio

// Iconos de la casa, dibujados con rectángulos: se ven igual en Mac y Windows y
// toman el color que se les dé. `name`: info, trash, folder, lock, unlock,
// expand (pantalla completa) o collapse (volver).
Item {
    id: glyph
    property string name
    property color color: Theme.cream
    implicitWidth: 20
    implicitHeight: 20

    component Fill: Rectangle { color: glyph.color }
    component Line: Rectangle { color: "transparent"; border.width: 2; border.color: glyph.color }

    Item {
        anchors.fill: parent
        visible: glyph.name === "info"
        Line { anchors.fill: parent; radius: width / 2 }
        Fill { x: 9; y: 5; width: 2; height: 2; radius: 1 }
        Fill { x: 9; y: 9; width: 2; height: 6; radius: 1 }
    }
    Item {
        anchors.fill: parent
        visible: glyph.name === "trash"
        Line { x: 6; y: 0; width: 8; height: 5; radius: 2 }
        Fill { x: 1; y: 3; width: 18; height: 2; radius: 1 }
        Line { x: 3; y: 6; width: 14; height: 14; radius: 3 }
        Fill { x: 7; y: 9; width: 2; height: 8; radius: 1 }
        Fill { x: 11; y: 9; width: 2; height: 8; radius: 1 }
    }
    Item {
        anchors.fill: parent
        visible: glyph.name === "folder"
        Fill { x: 1; y: 2; width: 9; height: 6; radius: 2 }
        Line { x: 1; y: 5; width: 18; height: 13; radius: 3 }
    }
    Item {
        anchors.fill: parent
        visible: glyph.name === "lock"
        Item { x: 5; y: 0; width: 10; height: 9; clip: true
            Line { width: 10; height: 16; radius: 5 } }
        Line { x: 2; y: 8; width: 16; height: 12; radius: 3 }
        Fill { x: 9; y: 12; width: 2; height: 4; radius: 1 }
    }
    Item {
        anchors.fill: parent
        visible: glyph.name === "unlock"
        Item { x: 9; y: 0; width: 10; height: 6; clip: true
            Line { width: 10; height: 16; radius: 5 } }
        Fill { x: 9; y: 5; width: 2; height: 4 }
        Line { x: 0; y: 8; width: 14; height: 12; radius: 3 }
        Fill { x: 6; y: 12; width: 2; height: 4; radius: 1 }
    }
    // Cuatro esquinas hacia fuera: pantalla completa.
    Item {
        anchors.fill: parent
        visible: glyph.name === "expand"
        Fill { x: 1; y: 1; width: 7; height: 2; radius: 1 }
        Fill { x: 1; y: 1; width: 2; height: 7; radius: 1 }
        Fill { x: 12; y: 1; width: 7; height: 2; radius: 1 }
        Fill { x: 17; y: 1; width: 2; height: 7; radius: 1 }
        Fill { x: 1; y: 17; width: 7; height: 2; radius: 1 }
        Fill { x: 1; y: 12; width: 2; height: 7; radius: 1 }
        Fill { x: 12; y: 17; width: 7; height: 2; radius: 1 }
        Fill { x: 17; y: 12; width: 2; height: 7; radius: 1 }
    }
    // Cuatro esquinas hacia dentro: volver.
    Item {
        anchors.fill: parent
        visible: glyph.name === "collapse"
        Fill { x: 1; y: 6; width: 7; height: 2; radius: 1 }
        Fill { x: 6; y: 1; width: 2; height: 7; radius: 1 }
        Fill { x: 12; y: 6; width: 7; height: 2; radius: 1 }
        Fill { x: 12; y: 1; width: 2; height: 7; radius: 1 }
        Fill { x: 1; y: 12; width: 7; height: 2; radius: 1 }
        Fill { x: 6; y: 12; width: 2; height: 7; radius: 1 }
        Fill { x: 12; y: 12; width: 7; height: 2; radius: 1 }
        Fill { x: 12; y: 12; width: 2; height: 7; radius: 1 }
    }
}
