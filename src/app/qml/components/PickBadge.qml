import QtQuick
import TetherStudio

// Marca de foto elegida. Pulsar alterna la selección.
Rectangle {
    id: badge
    property bool picked: false
    signal toggled()
    width: 32
    height: 32
    radius: 16
    color: picked ? Theme.gold : Qt.rgba(0, 0, 0, 0.45)
    border.width: picked ? 0 : 1
    border.color: Theme.hairlineStrong
    Accessible.role: Accessible.CheckBox
    Accessible.checked: picked
    Accessible.name: picked ? qsTr("Elegida") : qsTr("Elegir")

    Text {
        anchors.centerIn: parent
        text: "✓"
        font.pixelSize: 17
        font.bold: true
        color: badge.picked ? Theme.bg : Theme.creamDim
    }
    MouseArea {
        anchors.fill: parent
        anchors.margins: -6  // 44 px para el dedo
        cursorShape: Qt.PointingHandCursor
        onClicked: badge.toggled()
    }
}
