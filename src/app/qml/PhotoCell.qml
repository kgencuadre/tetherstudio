import QtQuick
import QtQuick.Window
import TetherStudio

// Celda de la hoja de contactos (CAP-13/14): marco 3:2 con la foto entera,
// «N.º 42 · 17:20» y, si tiene, sus estrellas. Marcas: foto actual = filete
// dorado; elegida = insignia dorada sobre la foto; seleccionada = círculo blanco
// arriba a la izquierda, velo claro y filete blanco.
Item {
    id: cell
    required property int index
    required property string source
    required property string file
    required property string path
    required property int number
    required property string time
    required property int rating
    required property bool picked
    required property bool selected
    required property bool renderable
    property bool current: false
    property bool selectMode: false
    /// Estrellas y elegida: solo en el módulo «Selección».
    property bool showMarks: true
    signal clicked(int row, int modifiers)
    signal opened(int row)

    Accessible.role: Accessible.ListItem
    Accessible.name: qsTr("Foto %1, %2%3%4%5").arg(number).arg(file)
                     .arg(picked ? qsTr(", elegida") : "")
                     .arg(rating > 0 ? qsTr(", %1 estrellas").arg(rating) : "")
                     .arg(selected ? qsTr(", seleccionada") : "")

    Rectangle {
        id: frame
        anchors.fill: parent
        anchors.margins: Theme.s2
        color: Theme.surface
        radius: Theme.radius
        border.width: cell.selected || cell.current ? 2 : 1
        border.color: cell.selected ? Theme.cream
                      : cell.current ? Theme.gold
                      : hover.hovered ? Theme.hairlineStrong : Theme.hairline

        Item {
            id: photoArea
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Theme.s2
            height: width * 2 / 3

            Image {
                id: img
                anchors.fill: parent
                source: cell.renderable ? Theme.rounded(cell.source, Screen.devicePixelRatio) : ""
                // En pasos de 160 px: redimensionar no redecodifica a cada píxel.
                sourceSize.width: Math.min(1600, Math.ceil(width * Screen.devicePixelRatio / 160) * 160)
                sourceSize.height: Math.min(1600, Math.ceil(height * Screen.devicePixelRatio / 160) * 160)
                fillMode: Image.PreserveAspectFit  // la foto entera, sin recortar
                asynchronous: true
                smooth: true
                opacity: status === Image.Ready ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: Theme.normal } }
            }
            // Rectángulo que ocupa de verdad la foto (las verticales dejan bandas).
            Item {
                id: painted
                width: img.paintedWidth
                height: img.paintedHeight
                anchors.centerIn: parent

                Rectangle {  // velo de seleccionada
                    anchors.fill: parent
                    visible: cell.selected
                    color: Qt.rgba(1, 1, 1, 0.16)
                }
                PickBadge {
                    anchors.top: parent.top
                    anchors.right: parent.right
                    anchors.margins: Theme.s2
                    picked: cell.picked
                    visible: cell.showMarks && (cell.picked || (hover.hovered && !cell.selectMode))
                    onToggled: App.photos.togglePicked(cell.index)
                }
                Rectangle {  // marca de selección
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.margins: Theme.s2
                    visible: cell.selectMode || cell.selected
                    width: 24; height: 24; radius: 12
                    color: cell.selected ? Theme.cream : Qt.rgba(0, 0, 0, 0.35)
                    border.width: 2
                    border.color: Theme.cream
                    Text {
                        anchors.centerIn: parent
                        visible: cell.selected
                        text: "✓"
                        color: Theme.bg
                        font.pixelSize: 13
                        font.bold: true
                    }
                }
            }
            Text {
                anchors.centerIn: parent
                visible: img.status === Image.Error || !cell.renderable
                text: qsTr("No se puede mostrar")
                color: Theme.muted
                font.pixelSize: Theme.textSm
            }
        }

        Text {
            anchors.left: parent.left
            anchors.bottom: parent.bottom
            anchors.leftMargin: Theme.s3
            anchors.bottomMargin: Theme.s2 + 1
            text: qsTr("N.º %1 · %2").arg(cell.number).arg(cell.time)
            color: cell.current ? Theme.cream : Theme.muted
            font.pixelSize: Theme.textXs
            font.letterSpacing: 0.6
            font.features: { "tnum": 1 }
        }
        Stars {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.rightMargin: Theme.s3
            anchors.bottomMargin: Theme.s2
            visible: cell.showMarks && cell.rating > 0
            interactive: false
            rating: cell.rating
            size: 13
        }
    }

    HoverHandler { id: hover }
    MouseArea {
        // Debajo de todo: la insignia de elegida recibe su propio clic.
        z: -1
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton
        onClicked: (mouse) => cell.clicked(cell.index, mouse.modifiers)
        onDoubleClicked: if (!cell.selectMode) cell.opened(cell.index)
    }
}
