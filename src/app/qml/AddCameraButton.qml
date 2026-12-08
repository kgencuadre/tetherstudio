import QtQuick
import QtQuick.Controls.Basic
import TetherStudio

// «+ Cámara»: conecta otra de las conocidas o de las que se ven en la red.
GoldButton {
    id: addButton
    readonly property var deck: App.cameraDeck
    function openMenu() { menu.open() }
    objectName: "addCamera"
    text: qsTr("+ Cámara")
    compact: true
    Accessible.name: qsTr("Conectar otra cámara")
    onClicked: openMenu()

    HouseMenu {
        id: menu
        y: addButton.height + Theme.s1
        Repeater {
            model: addButton.deck.addable
            HouseMenuItem {
                required property var modelData
                text: modelData.kind === "usb" ? qsTr("Por USB")
                      : modelData.name + " · " + modelData.address
                onTriggered: addButton.deck.connectCamera(modelData.source)
            }
        }
        HouseMenuSeparator {}
        HouseMenuItem {
            heading: true
            text: qsTr("Hasta 1 por USB y 3 por Wi-Fi")
        }
    }
}
