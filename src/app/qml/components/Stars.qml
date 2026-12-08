import QtQuick
import TetherStudio

// Cinco estrellas. Pulsar la estrella activa la quita (vuelve a 0).
Row {
    id: root
    property int rating: 0
    property int size: 14
    property bool interactive: true
    signal rated(int value)
    spacing: 1

    Accessible.role: Accessible.Slider
    Accessible.name: qsTr("%1 de 5 estrellas").arg(rating)

    Repeater {
        model: 5
        Text {
            required property int index
            readonly property bool lit: index < root.rating
            text: lit ? "★" : "☆"
            font.pixelSize: root.size
            color: lit ? Theme.gold : Theme.muted
            width: root.size + 2
            horizontalAlignment: Text.AlignHCenter
            MouseArea {
                anchors.fill: parent
                anchors.margins: -2
                enabled: root.interactive
                cursorShape: Qt.PointingHandCursor
                onClicked: root.rated(root.rating === index + 1 ? 0 : index + 1)
            }
        }
    }
}
