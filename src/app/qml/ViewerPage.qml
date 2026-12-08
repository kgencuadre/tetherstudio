import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Window
import TetherStudio

// Visor a pantalla completa: la foto ocupa toda la ventana y los botones van
// encima, sobre un velo translúcido. Flechas, zoom con rueda hasta 12×, arrastre
// y tira de miniaturas. Se cierra con Esc o Espacio.
FocusScope {
    id: viewer
    objectName: "viewer"
    signal exportRequested()
    signal deleteRequested(string file)
    /// CAP-41: pantalla completa o solo la ventana. Lo aplica Main.qml.
    property bool fullscreen: false
    signal fullscreenToggled()

    // «Última» (CAP-12): con el visor abierto, cada foto nueva se muestra sola.
    Connections {
        target: App
        function onPhotoArrived() {
            if (!viewer.visible || !App.followLatest) return
            const r = viewer.photos.rowOf(App.lastFile)
            if (r >= 0) viewer.go(r)
        }
    }
    // Moverse a mano a otra foto no apaga «Última»: solo su botón o U. La foto
    // siguiente que llegue vuelve a mostrarse sola.
    function navigate(r) {
        go(r)
    }
    function toggleFollow() {
        if (photos.selectionModule) return  // «Última» es del módulo «Sesión»
        App.followLatest = !App.followLatest
        if (App.followLatest) go(photos.count - 1)
    }
    visible: false
    z: 10

    property int row: -1
    onRowChanged: strip.currentIndex = row
    onVisibleChanged: if (visible) strip.currentIndex = row
    property string currentFile: ""  // la foto que se ve, aunque la lista cambie
    readonly property var photos: App.photos
    readonly property color backdrop: "#050505"
    /// Opacidad de los velos de arriba y abajo en su borde; se apagan hacia la foto.
    readonly property real shadeStrength: 0.55
    readonly property color textShadow: Qt.rgba(0, 0, 0, 0.8)
    /// La pista de zoom sin acercar se va sola para no tapar la foto.
    property bool hintExpired: false
    property alias zoom: stage.zoom
    property alias panX: stage.panX
    property alias panY: stage.panY

    function show(r) {
        row = r
        currentFile = photos.fileAt(r)
        resetZoom()
        hintExpired = false
        visible = true
        hintTimer.restart()
        forceActiveFocus()
    }
    Timer { id: hintTimer; interval: 4000; onTriggered: viewer.hintExpired = true }
    function close() { visible = false; row = -1 }
    function go(r) {
        if (photos.count === 0) { close(); return }
        row = Math.max(0, Math.min(photos.count - 1, r))
        currentFile = photos.fileAt(row)
        resetZoom()
        strip.positionViewAtIndex(row, ListView.Contain)
    }
    // Zoom y desplazamiento los lleva el escenario.
    function resetZoom() { stage.resetZoom() }
    function pan(key) { return stage.pan(key) }
    function zoomAt(newZoom, px, py) { stage.zoomAt(newZoom, px, py) }

    // Si el filtro saca la foto actual de la lista, el visor se queda en una vecina.
    Connections {
        target: viewer.photos
        // Elegir, valorar o la llegada de una foto no deben mover el zoom: solo
        // se cambia de foto si la actual salió de la lista.
        function onCountChanged() {
            if (!viewer.visible) return
            const now = viewer.photos.rowOf(viewer.currentFile)
            if (now >= 0) viewer.row = now
            else viewer.go(viewer.row)
        }
    }

    // Esc y Espacio cierran aunque el foco esté en un botón del visor; con una
    // pregunta o «Exportar» delante, Qt no los activa.
    Shortcut { sequences: ["Esc", "Space"]; enabled: viewer.visible; onActivated: viewer.close() }

    // Atajos del Anexo 3 de la especificación funcional.
    Keys.onPressed: (e) => {
        const r = viewer.row
        // Con zoom, Mayús + flechas mueven la foto (lo que se hace arrastrando).
        if (viewer.zoom > 1 && (e.modifiers & Qt.ShiftModifier) && viewer.pan(e.key)) {
            e.accepted = true
            return
        }
        switch (e.key) {
        case Qt.Key_Left: viewer.navigate(r - 1); break
        case Qt.Key_Right: viewer.navigate(r + 1); break
        case Qt.Key_Home: viewer.navigate(0); break
        case Qt.Key_End: viewer.go(photos.count - 1); break
        case Qt.Key_Down:
            if (e.modifiers & Qt.ControlModifier) viewer.go(photos.count - 1)
            else return
            break
        case Qt.Key_Return: case Qt.Key_Enter: if (photos.selectionModule) photos.togglePicked(r); break
        case Qt.Key_1: case Qt.Key_2: case Qt.Key_3: case Qt.Key_4: case Qt.Key_5:
            if (photos.selectionModule) photos.rate(r, e.key - Qt.Key_0)  // en «Sesión» no se valora
            break
        case Qt.Key_0: viewer.resetZoom(); break
        case Qt.Key_Plus: case Qt.Key_Equal: viewer.zoomAt(viewer.zoom * 1.5, 0, 0); break
        case Qt.Key_Minus: viewer.zoomAt(viewer.zoom / 1.5, 0, 0); break
        case Qt.Key_Delete: case Qt.Key_Backspace: if (!photos.selectionModule) viewer.deleteRequested(viewer.currentFile); break
        case Qt.Key_U: viewer.toggleFollow(); break
        case Qt.Key_F: viewer.fullscreenToggled(); break
        case Qt.Key_E:
            if (e.modifiers & Qt.ControlModifier) viewer.exportRequested()
            else return
            break
        default:
            if (e.matches(StandardKey.Undo) && photos.selectionModule) { photos.undo(); break }
            return
        }
        e.accepted = true
    }

    Rectangle { anchors.fill: parent; color: viewer.backdrop }

    ViewerStage {
        id: stage
        viewer: viewer
        topInset: topBar.height
    }

    // El velo de abajo, bajo los botones y la tira (el de arriba va en la barra).
    Rectangle {
        objectName: "viewerBottomShade"
        readonly property real strength: viewer.shadeStrength
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: strip.height + actions.rowHeight + Theme.s7
        gradient: Gradient {
            GradientStop { position: 0; color: "transparent" }
            GradientStop { position: 0.4; color: Qt.rgba(0, 0, 0, viewer.shadeStrength * 0.6) }
            GradientStop { position: 1; color: Qt.rgba(0, 0, 0, viewer.shadeStrength) }
        }
    }

    ViewerTopBar {
        id: topBar
        viewer: viewer
        current: strip.currentItem
    }

    ViewerActions {
        id: actions
        viewer: viewer
        current: strip.currentItem
        bottomInset: strip.height + 2 * Theme.s3  // la tira y sus márgenes
    }

    // La tira está sobre la foto: un toque o la rueda ahí no deben hacer zoom ni
    // cambiar de foto por debajo.
    MouseArea { anchors.fill: strip; onWheel: (wheel) => wheel.accepted = true }

    ViewerStrip {
        id: strip
        viewer: viewer
    }
}
