import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Barra de acciones en grupo (CAP-32): ocupa la barra inferior al marcar fotos.
RowLayout {
    required property var page
    required property var photos

    anchors.fill: parent
    anchors.leftMargin: Theme.s5
    anchors.rightMargin: Theme.s5
    spacing: Theme.s3
    visible: page.selecting
    readonly property bool any: photos.selectedCount > 0

    Text {
        Layout.fillWidth: true
        text: parent.any ? qsTr("%1 seleccionadas").arg(photos.selectedCount)
                         : qsTr("Toca las fotos para seleccionarlas")
        color: Theme.cream
        font.pixelSize: Theme.textLg
        font.weight: Font.DemiBold
        elide: Text.ElideRight
    }
    GoldButton { text: qsTr("Todas"); onClicked: photos.selectAll() }
    GoldButton {
        visible: page.review
        text: qsTr("Comparar")
        enabled: photos.selectedCount >= 2 && photos.selectedCount <= 4
        Accessible.name: qsTr("Comparar de 2 a 4 fotos (C)")
        onClicked: page.compare()
    }
    GoldButton { visible: page.review; text: qsTr("Elegir"); enabled: parent.any; onClicked: photos.pickSelected(true) }
    GoldButton { visible: page.review; text: qsTr("Quitar elegida"); enabled: parent.any; onClicked: photos.pickSelected(false) }
    Stars {
        visible: page.review
        size: 30
        spacing: 2
        enabled: parent.any
        // Valor común; vacías si difieren.
        rating: Math.max(0, photos.selectedRating)
        onRated: (v) => photos.rateSelected(v === 0 ? photos.selectedRating : v)
    }
    GoldButton {
        visible: !page.review
        text: qsTr("Eliminar")
        enabled: parent.any
        onClicked: page.deleteManyRequested(photos.selectedFiles())
    }
    GoldButton { text: qsTr("Listo"); primary: true; onClicked: page.endSelection() }
}
