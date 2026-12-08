import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Hoja de contactos de la galería: cuadrícula, tamaño de las miniaturas y clics.
// Qué foto es la actual y qué se marca lo decide `page`.
GridView {
    id: grid
    required property var page
    required property var photos
    objectName: "galleryGrid"

    // --- Tamaño de las miniaturas (CAP-20–22): ancho deseado de celda, se recuerda
    readonly property int minCellSize: 140
    readonly property int maxCellSize: 560
    property int cellSize: Math.max(minCellSize, Math.min(maxCellSize, App.pref("gallery/cellSize", 250)))
    readonly property real gridWidth: grid.width - grid.leftMargin - grid.rightMargin
    // Las columnas salen del espacio disponible; las celdas se estiran para llenar la fila.
    readonly property int columns: Math.max(1, Math.floor(gridWidth / cellSize))
    onColumnsChanged: Qt.callLater(keepCurrentVisible)
    function keepCurrentVisible() {
        if (grid.currentIndex >= 0) grid.positionViewAtIndex(grid.currentIndex, GridView.Contain)
    }
    function setCellSize(size) {
        const v = Math.max(minCellSize, Math.min(maxCellSize, Math.round(size)))
        if (v === cellSize) return
        cellSize = v
        App.setPref("gallery/cellSize", v)
    }
    /// Un paso (Ctrl + rueda, Ctrl +/−): una columna más o menos, así siempre se nota.
    function stepColumns(delta) {
        setCellSize(Math.floor(gridWidth / Math.max(1, columns + delta)))
    }

    function cellClicked(row, modifiers) {
        if (modifiers & Qt.ControlModifier) {
            photos.toggleSelected(row); page.anchorRow = row
        } else if (modifiers & Qt.ShiftModifier) {
            photos.selectRange(page.anchorRow >= 0 ? page.anchorRow : grid.currentIndex, row); page.anchorRow = row
        } else if (page.selectMode) {
            photos.toggleSelected(row); page.anchorRow = row
        } else {
            // Un clic normal termina la selección y hace actual esa foto.
            photos.clearSelection()
            page.select(row)
        }
        grid.forceActiveFocus()
    }

    // Con el visor del cliente en otra pantalla, la foto elegida aquí se ve allí.
    onCurrentIndexChanged: page.currentRowChanged(currentIndex)
    Layout.fillWidth: true
    Layout.fillHeight: true
    leftMargin: Theme.s4
    rightMargin: Theme.s4
    topMargin: Theme.s4
    bottomMargin: Theme.s4
    clip: true
    model: photos
    focus: true
    activeFocusOnTab: true  // con Tab también se vuelve a las fotos
    keyNavigationEnabled: false  // las flechas van por Shortcut
    // Las celdas se estiran un poco para llenar la fila, sin hueco a la derecha.
    // En 1/64 de píxel: sin hueco y sin perder una columna por redondeo.
    cellWidth: gridWidth > 0 ? Math.floor(gridWidth / columns * 64) / 64 : cellSize
    cellHeight: (cellWidth - 2 * Theme.s2) * 2 / 3 + 2 * Theme.s2 + 30
    cacheBuffer: cellHeight
    boundsBehavior: Flickable.StopAtBounds
    highlightFollowsCurrentItem: false
    reuseItems: true
    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
    Accessible.role: Accessible.List
    Accessible.name: qsTr("Fotos de la sesión")

    delegate: PhotoCell {
        width: grid.cellWidth
        height: grid.cellHeight
        current: GridView.isCurrentItem
        selectMode: page.selecting
        showMarks: page.review
        onClicked: (row, modifiers) => grid.cellClicked(row, modifiers)
        onOpened: (row) => page.openViewer(row)
    }

    // Ctrl + rueda (CAP-21): un paso por muesca; el trackpad suma poco a poco.
    WheelHandler {
        acceptedModifiers: Qt.ControlModifier
        property real pending: 0
        onWheel: (event) => {
            pending += event.angleDelta.y
            const steps = Math.trunc(pending / 120)
            if (steps !== 0) {
                pending -= steps * 120
                page.stepColumns(-steps)
            }
        }
    }

    // Rendimiento (--bench): desplazamiento continuo arriba y abajo.
    SequentialAnimation on contentY {
        running: benchMode
        loops: Animation.Infinite
        NumberAnimation { to: grid.originY - grid.topMargin; duration: 6000 }
        NumberAnimation { to: grid.originY + grid.contentHeight - grid.height + grid.bottomMargin; duration: 6000 }
    }

    Column {
        anchors.centerIn: parent
        visible: photos.count === 0
        spacing: Theme.s3
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: photos.total === 0 ? qsTr("Esperando la primera foto")
                  : photos.filter === 1 ? qsTr("No hay fotos elegidas")
                  : photos.filter >= 5 ? (photos.filter === 5 ? qsTr("No hay fotos con 1 estrella")
                                                              : qsTr("No hay fotos con %1 estrellas").arg(photos.filter - 4))
                  : qsTr("No hay fotos con este filtro")
            color: Theme.cream
            font.family: Theme.display
            font.pixelSize: Theme.titleMd
            font.italic: true
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: photos.total === 0
                  ? (App.cameraState === "connected"
                     ? qsTr("Dispara en la cámara: la foto aparece aquí en un segundo.")
                     : App.cameraState === "unresponsive" || App.cameraState === "reconnecting"
                     ? page.cameraProblem
                     : qsTr("Conecta la cámara por USB o Wi-Fi, en modo «PC Remote»."))
                  : qsTr("Elige «Todas» en el filtro de arriba para ver todas las fotos.")
            color: Theme.creamDim
            font.pixelSize: Theme.textMd
        }
    }
}
