import QtQuick
import TetherStudio

// Tira de miniaturas del visor (CAP-45).
ListView {
    id: strip
    required property var viewer
    objectName: "viewerStrip"
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    anchors.margins: Theme.s3
    height: 64
    orientation: ListView.Horizontal
    spacing: Theme.s1
    model: viewer.visible ? viewer.photos : null
    currentIndex: viewer.row
    // Al cambiar el modelo, ListView vuelve a 0 y rompe el enlace: la fila
    // de acciones leería otra foto. Se sincroniza a mano siempre.
    onCountChanged: currentIndex = viewer.row
    clip: true
    reuseItems: true
    highlightMoveDuration: Theme.normal
    preferredHighlightBegin: width / 2 - 48
    preferredHighlightEnd: width / 2 + 48
    highlightRangeMode: ListView.ApplyRange
    boundsBehavior: Flickable.StopAtBounds

    delegate: Item {
        id: thumb
        required property int index
        required property string source
        required property int rating
        required property bool picked
        required property int number
        width: 96
        height: strip.height
        // Fotos enteras, también las verticales (CAP-45).
        Image {
            id: stripImage
            anchors.fill: parent
            anchors.margins: 3
            source: Theme.rounded(thumb.source, 2)
            sourceSize: Qt.size(216, 144)
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            opacity: thumb.index === viewer.row ? 1 : 0.7
        }
        Rectangle {
            anchors.fill: parent
            color: "transparent"
            border.width: thumb.index === viewer.row ? 2 : 0
            border.color: Theme.gold
            radius: 3
        }
        Rectangle {  // insignia de elegida
            visible: thumb.picked
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: 5
            width: 16; height: 16; radius: 8
            color: Theme.gold
            Text { anchors.centerIn: parent; text: "✓"; color: Theme.bg; font.pixelSize: 10; font.bold: true }
        }
        TapHandler { onTapped: viewer.navigate(thumb.index) }
    }
}
