import QtQuick
import QtQuick.Controls.Basic
import TetherStudio

// Opciones de una cámara conectada: usarla para disparar, conectarla sola en
// este puesto o soltarla (para llevarla a otro puesto).
HouseMenu {
    id: menu
    required property var camera
    readonly property var deck: App.cameraDeck
    readonly property bool real: camera.kind === "usb" || camera.kind === "wifi"

    HouseMenuItem {
        heading: true
        text: menu.camera.address.length ? menu.camera.name + " · " + menu.camera.address
                                         : menu.camera.name
    }
    HouseMenuSeparator {}
    HouseMenuItem {
        text: qsTr("Usar para disparar")
        visible: menu.deck.cameras.length > 1
        height: visible ? implicitHeight : 0
        checkable: true
        checked: menu.camera.shooter
        onTriggered: menu.deck.setShooter(menu.camera.source)
    }
    HouseMenuItem {
        text: qsTr("Conectar sola en este puesto")
        visible: menu.real
        height: visible ? implicitHeight : 0
        checkable: true
        checked: menu.camera.auto
        onTriggered: menu.deck.setAuto(menu.camera.source, !menu.camera.auto)
    }
    HouseMenuItem {
        text: qsTr("Soltar (para llevarla a otro puesto)")
        onTriggered: menu.deck.release(menu.camera.source)
    }
}
