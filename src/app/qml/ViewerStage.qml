import QtQuick
import QtQuick.Controls.Basic
import TetherStudio

// Escenario del visor: la foto a pantalla completa con zoom, arrastre, pellizco,
// rueda, toques y precarga de las vecinas.
Item {
    id: stage
    objectName: "viewerStage"
    anchors.fill: parent
    clip: true
    required property var viewer
    /// Alto de la barra superior: la pista de zoom va debajo.
    property real topInset: 0
    readonly property real maxZoom: 12
    property real zoom: 1
    property real panX: 0
    property real panY: 0

    function resetZoom() { zoom = 1; panX = 0; panY = 0 }

    /// Paso de teclado: un octavo de la ventana. Devuelve false si no es una flecha.
    function pan(key) {
        const x = key === Qt.Key_Left ? 1 : key === Qt.Key_Right ? -1 : 0
        const y = key === Qt.Key_Up ? 1 : key === Qt.Key_Down ? -1 : 0
        if (!x && !y) return false
        panX += x * stage.width / 8
        panY += y * stage.height / 8
        clampPan()
        return true
    }
    // Ajusta el desplazamiento para no dejar ver fondo más allá de la foto.
    function clampPan() {
        const maxX = Math.max(0, (photo.paintedWidth * zoom - stage.width) / 2)
        const maxY = Math.max(0, (photo.paintedHeight * zoom - stage.height) / 2)
        panX = Math.max(-maxX, Math.min(maxX, panX))
        panY = Math.max(-maxY, Math.min(maxY, panY))
    }
    // Zoom manteniendo fijo el punto (px, py) relativo al centro del escenario.
    function zoomAt(newZoom, px, py) {
        newZoom = Math.max(1, Math.min(maxZoom, newZoom))
        const k = newZoom / zoom
        panX = px - (px - panX) * k
        panY = py - (py - panY) * k
        zoom = newZoom
        if (zoom === 1) { panX = 0; panY = 0 }
        clampPan()
    }

    Image {
        id: photo
        anchors.fill: parent
        source: viewer.row >= 0 ? viewer.photos.sourceAt(viewer.row) : ""
        sourceSize: Qt.size(4096, 4096)  // la copia 2M llega entera; un RAW, su vista previa
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        smooth: true
        mipmap: stage.zoom < 1.01
        transform: [
            Scale {
                origin.x: photo.width / 2
                origin.y: photo.height / 2
                xScale: stage.zoom
                yScale: stage.zoom
            },
            Translate { x: stage.panX; y: stage.panY }
        ]
    }
    // Precarga: la anterior y la siguiente se decodifican en segundo plano con
    // el mismo tamaño, así al pasar salen de la caché al instante.
    Repeater {
        model: viewer.visible ? [-1, 1] : []
        Image {
            required property int modelData
            readonly property int target: viewer.row + modelData
            visible: false
            source: target >= 0 && target < viewer.photos.count ? viewer.photos.sourceAt(target) : ""
            sourceSize: photo.sourceSize
            asynchronous: true
        }
    }
    Text {
        anchors.centerIn: parent
        visible: photo.status === Image.Error
        text: qsTr("No se puede mostrar esta foto")
        color: Theme.creamDim
        font.family: Theme.display
        font.pixelSize: Theme.titleSm
    }
    // Pistas de zoom (CAP-48).
    Rectangle {
        visible: stage.zoom > 1.01 || !viewer.hintExpired
        // Arriba, bajo la barra: abajo chocaría con los botones y la tira.
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: stage.topInset + Theme.s2
        z: 1
        width: zoomHint.implicitWidth + Theme.s5
        height: zoomHint.implicitHeight + Theme.s3
        radius: Theme.radius
        color: Theme.scrim
        Text {
            id: zoomHint
            anchors.centerIn: parent
            text: stage.zoom > 1.01
                  ? qsTr("%1× · doble clic o 0 para ajustar").arg(stage.zoom.toLocaleString(Qt.locale(), "f", 1))
                  : qsTr("Rueda, pellizco o doble clic para acercar")
            color: Theme.cream
            font.pixelSize: Theme.textLg
        }
    }
    BusyIndicator {
        anchors.centerIn: parent
        running: photo.status === Image.Loading
        visible: running
    }

    // Precarga de las vecinas para que las flechas no esperen.
    Image { visible: false; asynchronous: true; sourceSize: Qt.size(4096, 4096); source: viewer.visible && viewer.row + 1 < viewer.photos.count ? viewer.photos.sourceAt(viewer.row + 1) : "" }
    Image { visible: false; asynchronous: true; sourceSize: Qt.size(4096, 4096); source: viewer.visible && viewer.row > 0 ? viewer.photos.sourceAt(viewer.row - 1) : "" }

    WheelHandler {
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: (event) => {
            const p = Qt.point(point.position.x - stage.width / 2, point.position.y - stage.height / 2)
            stage.zoomAt(stage.zoom * Math.pow(1.0018, event.angleDelta.y), p.x, p.y)
        }
    }
    PinchHandler {
        target: null
        property real startZoom: 1
        onActiveChanged: if (active) startZoom = stage.zoom
        onActiveScaleChanged: stage.zoomAt(startZoom * activeScale,
                                            centroid.position.x - stage.width / 2,
                                            centroid.position.y - stage.height / 2)
    }
    DragHandler {
        id: drag
        target: null
        enabled: stage.zoom > 1
        cursorShape: active ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        property real lastX: 0
        property real lastY: 0
        onActiveChanged: { lastX = 0; lastY = 0 }
        onTranslationChanged: {
            stage.panX += translation.x - lastX
            stage.panY += translation.y - lastY
            lastX = translation.x
            lastY = translation.y
            stage.clampPan()
        }
    }
    // Deslizar con el dedo o arrastrar con el ratón (sin zoom) cambia de foto (CAP-44).
    DragHandler {
        target: null
        enabled: stage.zoom <= 1.01
        xAxis.enabled: true
        yAxis.enabled: false
        onActiveChanged: {
            if (active) return
            if (translation.x < -80) viewer.navigate(viewer.row + 1)
            else if (translation.x > 80) viewer.navigate(viewer.row - 1)
        }
    }
    TapHandler {
        onDoubleTapped: (ev) => {
            if (stage.zoom > 1) stage.resetZoom()
            else stage.zoomAt(2.5, point.position.x - stage.width / 2, point.position.y - stage.height / 2)
        }
    }
}
