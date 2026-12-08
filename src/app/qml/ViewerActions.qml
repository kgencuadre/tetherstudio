import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Fila de acciones para el cliente (CAP-43), grande, para el dedo, y flechas
// laterales. La fila lee el estado de la foto desde la tira: muestra lo guardado.
Item {
    id: actions
    required property var viewer
    /// La miniatura actual de la tira.
    property var current: null
    /// Espacio que ocupa la tira por debajo de la fila.
    property real bottomInset: 0
    readonly property real rowHeight: row.height
    anchors.fill: parent

    // Un toque o la rueda sobre la fila no deben hacer zoom ni cambiar de foto.
    MouseArea { anchors.fill: row; onWheel: (wheel) => wheel.accepted = true }

    Row {
        id: row
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: actions.bottomInset
        spacing: Theme.s3
        height: Theme.touchLg
        GoldButton {
            visible: viewer.photos.selectionModule
            anchors.verticalCenter: parent.verticalCenter
            large: true
            overlay: true
            tinted: actions.current ? actions.current.picked : false
            text: tinted ? qsTr("Elegida ✓") : qsTr("Elegir")
            Accessible.name: tinted ? qsTr("Elegida. Tocar para quitar") : qsTr("Elegir esta foto")
            onClicked: viewer.photos.togglePicked(viewer.row)
        }
        Rectangle {
            visible: viewer.photos.selectionModule
            width: stars.width + 2 * Theme.s4
            height: Theme.touchLg
            radius: height / 2
            color: Qt.rgba(0, 0, 0, 0.38)
            Stars {
                id: stars
                anchors.centerIn: parent
                size: 34
                spacing: 6
                rating: actions.current ? actions.current.rating : 0
                onRated: (v) => viewer.photos.rate(viewer.row, v === 0 ? (actions.current ? actions.current.rating : 0) : v)
            }
        }
        GoldButton {
            visible: !viewer.photos.selectionModule
            anchors.verticalCenter: parent.verticalCenter
            large: true
            overlay: true
            text: qsTr("Eliminar")
            onClicked: viewer.deleteRequested(viewer.currentFile)
        }
    }

    // Flechas laterales
    Repeater {
        model: [-1, 1]
        Rectangle {
            required property int modelData
            anchors.verticalCenter: parent.verticalCenter
            x: modelData < 0 ? Theme.s4 : viewer.width - width - Theme.s4
            width: Theme.touchLg; height: Theme.touchLg; radius: width / 2
            color: arrowHover.hovered ? Qt.rgba(0, 0, 0, 0.7) : Qt.rgba(0, 0, 0, 0.4)
            border.width: 1
            border.color: Theme.hairline
            visible: modelData < 0 ? viewer.row > 0 : viewer.row < viewer.photos.count - 1
            Accessible.role: Accessible.Button
            Accessible.name: modelData < 0 ? qsTr("Anterior") : qsTr("Siguiente")
            Text { anchors.centerIn: parent; text: modelData < 0 ? "‹" : "›"; color: Theme.cream; font.pixelSize: 30 }
            HoverHandler { id: arrowHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: viewer.navigate(viewer.row + modelData) }
        }
    }
}
