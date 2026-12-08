import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Barra inferior (CAP-18), o la barra de selección al marcar fotos (CAP-32).
Rectangle {
    id: bar
    required property var page
    required property var photos
    required property var grid

    Layout.fillWidth: true
    Layout.preferredHeight: 80
    color: Theme.surface
    Rectangle { anchors.top: parent.top; width: parent.width; height: 1; color: Theme.hairline }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.s5
        anchors.rightMargin: Theme.s5
        spacing: Theme.s3
        visible: !page.selecting

        Stars {
            visible: page.review
            size: 30
            spacing: 2
            enabled: grid.currentIndex >= 0
            rating: grid.currentItem ? grid.currentItem.rating : 0
            onRated: (v) => photos.rate(grid.currentIndex, v === 0 ? grid.currentItem.rating : v)  // la misma estrella la quita
        }
        GoldButton {
            visible: page.review
            readonly property bool chosen: grid.currentItem ? grid.currentItem.picked : false
            text: chosen ? qsTr("Elegida ✓") : qsTr("Elegir")
            tinted: chosen
            enabled: grid.currentIndex >= 0
            Accessible.name: chosen ? qsTr("Quitar elegida (Intro)") : qsTr("Elegir la foto (Intro)")
            onClicked: page.enterKey()
        }
        Text {
            // En ventanas estrechas se oculta el texto para dejar sitio a los botones.
            Layout.fillWidth: true
            visible: page.width >= 1280
            elide: Text.ElideRight
            // La conexión la dice la cámara de la cabecera: aquí, solo
            // otros avisos (disco, guardado…) y la cuenta de fotos.
            // Las fotos sin guardar ya las dice el aviso grande (StorageAlert).
            readonly property bool warns: App.message.length > 0 && !App.messageAboutLink
                                          && App.message !== App.pendingReason
            color: warns ? Theme.warn : Theme.creamDim
            font.pixelSize: Theme.textMd
            text: warns ? App.message + (App.hint.length ? " · " + App.hint : "")
                  : (grid.currentIndex >= 0 ? qsTr("Seleccionada %1 / %2 · ").arg(grid.currentIndex + 1).arg(photos.count) : "")
                    + qsTr("%1 elegidas · %2 valoradas").arg(photos.pickedCount).arg(photos.ratedCount)
        }
        Item { Layout.fillWidth: true; visible: page.width < 1280 }
        // Desde aquí, todo en el mismo sitio en los dos módulos.
        SizeSlider {
            sliderName: "thumbSlider"
            trackWidth: page.width >= 1280 ? 180 : 140
            from: page.minCellSize
            to: page.maxCellSize
            value: page.cellSize
            onMoved: (v) => page.setCellSize(v)
        }
        GoldButton {
            objectName: "gallerySelectMany"
            text: qsTr("Seleccionar varias")
            onClicked: page.selectMode = true
        }
        // Hueco de ancho fijo: «Eliminar foto» en «Sesión», «Exportar y
        // enviar» en «Selección».
        Item {
            Layout.preferredWidth: 210
            Layout.preferredHeight: Theme.touch
            GoldButton {
                // Con el panel abierto, «Eliminar foto» está allí.
                objectName: "galleryDelete"
                anchors.fill: parent
                visible: !page.review && !page.infoOpen
                text: qsTr("Eliminar foto")
                symbol: "trash"
                enabled: page.currentFile.length > 0
                onClicked: page.deleteRequested(page.currentFile)
            }
            // «Selección» es donde se marca: desde aquí se copia, guarda o
            // envía la lista.
            GoldButton {
                objectName: "galleryExport"
                anchors.fill: parent
                visible: page.review && App.client.canExport
                text: qsTr("Exportar y enviar ↓")
                Accessible.name: qsTr("Exportar la selección y enviarla")
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: Qt.platform.os === "osx" ? "⌘⇧E" : "Ctrl+Mayús+E"
                onClicked: page.exportRequested()
            }
        }
    }

    GalleryBulkBar { page: bar.page; photos: bar.photos }
}
