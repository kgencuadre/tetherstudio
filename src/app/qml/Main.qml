import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Window
import TetherStudio

ApplicationWindow {
    id: window
    width: 1440
    height: 900
    minimumWidth: 1024
    minimumHeight: 680
    visible: true
    title: App.sessionOpen ? App.sessionName + " · Reveluz Capture" : "Reveluz Capture"
    color: Theme.bg
    font.family: Theme.ui

    // Salir con fotos en memoria sin guardar pide confirmación.
    property bool quitConfirmed: false
    onClosing: (close) => {
        // Con el candado del modo cliente la app no se cierra (tampoco con Cmd+Q).
        if (App.client.locked) {
            close.accepted = false
            pinPad.open()
            return
        }
        if (App.pendingPhotos > 0 && !quitConfirmed) {
            close.accepted = false
            quitDialog.open()
        }
    }
    Popup {
        id: quitDialog
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 460
        modal: true
        padding: Theme.s6
        Overlay.modal: Rectangle { color: Theme.scrim }
        background: Rectangle { color: Theme.surface; radius: Theme.radius + 4; border.width: 1; border.color: Theme.hairlineStrong }
        focus: true
        onOpened: stay.forceActiveFocus()
        onClosed: Qt.callLater(window.refocus)
        contentItem: Column {
            spacing: Theme.s4
            Text {
                width: parent.width
                text: qsTr("%1 fotos aún no se han guardado").arg(App.pendingPhotos)
                color: Theme.cream
                font.family: Theme.display
                font.pixelSize: Theme.titleSm
                wrapMode: Text.WordWrap
            }
            Text {
                width: parent.width
                text: qsTr("Esperan en memoria porque el disco no las acepta. Si sales ahora se perderán aquí (siguen en la tarjeta si la cámara guarda en ella).")
                color: Theme.creamDim
                font.pixelSize: Theme.textSm
                wrapMode: Text.WordWrap
            }
            Row {
                anchors.right: parent.right
                spacing: Theme.s3
                GoldButton { text: qsTr("Salir igualmente"); onClicked: { window.quitConfirmed = true; window.close() } }
                GoldButton { id: stay; text: qsTr("Seguir aquí"); primary: true; onClicked: quitDialog.close() }
            }
        }
    }

    // La galería abierta reacciona a la sesión: al abrirla se entra, al cerrarla se vuelve.
    Connections {
        target: App
        // No se pudo guardar al terminar (p. ej. Windows bloquea la carpeta): se pregunta.
        function onEndSessionFailed(reason) {
            confirm.ask(qsTr("No se pudo guardar la sesión"),
                        qsTr("%1\n\nSi terminas igual, se pierden las elegidas y estrellas que no se guardaron. Las fotos ya escritas siguen en su carpeta.").arg(reason),
                        qsTr("Terminar sin guardar"), true, () => App.endSession(true))
        }
        // La primera foto de una sesión nueva sale sola en grande, salvo que haya
        // un diálogo delante.
        function onFirstPhotoArrived(row) {
            if (row >= 0 && !confirm.visible && !exporter.visible && !compareView.visible
                    && !pinPad.visible && !quitDialog.visible)
                window.openViewer(row)
        }
        function onSessionChanged() {
            if (App.sessionOpen && stack.depth === 1) stack.push(galleryPage)
            else if (!App.sessionOpen && stack.depth > 1) stack.pop()
        }
    }

    StackView {
        id: stack
        anchors.fill: parent
        focus: true
        // Con algo delante, lo de detrás no recibe ni Tab ni teclas.
        enabled: !settings.visible && !compareView.visible && !pinPad.visible && !mosaicWall.visible
        // Tapado por el mosaico a pantalla completa: suelta sus fotos y no se mueve.
        visible: !mosaicWall.visible
        // Con una sesión ya abierta (--open), el inicio queda debajo sin crearse:
        // StackView solo instancia el último elemento de la lista.
        Component.onCompleted: {
            if (App.sessionOpen) push([homePage, galleryPage], StackView.Immediate)
            else push(homePage, StackView.Immediate)
        }

        pushEnter: Transition {
            ParallelAnimation {
                NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.normal }
                NumberAnimation { property: "y"; from: Theme.still ? 0 : 16; to: 0; duration: Theme.normal; easing.type: Easing.OutCubic }
            }
        }
        pushExit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.fast } }
        popEnter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.normal } }
        popExit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.fast } }
    }

    Component {
        id: homePage
        HomePage {
            onSettingsRequested: settings.open()
            onStudioRequested: studio.open()
            onMosaicWallRequested: mosaicWall.open()
        }
    }

    Component {
        id: galleryPage
        GalleryPage {
            keysActive: !viewer.visible && !compareView.visible && !exporter.visible && !settings.visible && !confirm.visible
            enabled: !viewer.visible  // el visor retiene el foco y el tabulador
            onOpenViewer: (row) => window.openViewer(row)
            onCurrentRowChanged: (row) => { if (clientViewer.visible && row >= 0) clientViewer.go(row) }
            onCompareRequested: (files) => compareView.open(files)
            onLockRequested: {
                App.client.lock()
                window.visibilityBeforeLock = window.visibility
                window.visibility = Window.FullScreen
            }
            onUnlockRequested: pinPad.open()
            onExportRequested: if (App.client.canExport) exporter.open()
            onDeleteRequested: (file) => window.confirmDelete(file)
            onDeleteManyRequested: (files) => confirm.ask(
                qsTr("¿Eliminar %1 fotos?").arg(files.length),
                qsTr("Se mueven a la papelera del sistema y se quitan de la sesión con su elegida y sus estrellas. Se pueden recuperar desde la papelera."),
                qsTr("Mover a la papelera"), true, () => { App.deletePhotos(files); App.photos.clearSelection() })
            onExportPhotoRequested: (file) => {
                photoSaver.file = file
                photoSaver.currentFolder = App.fileUrl(App.exportFolder())
                photoSaver.selectedFile = App.fileUrl(App.exportFolder(), file)
                photoSaver.open()
            }
            onEndRequested: confirm.ask(qsTr("¿Terminar la sesión?"),
                                        qsTr("Se suelta la cámara y vuelves al inicio. Las fotos guardadas no se pierden."),
                                        qsTr("Terminar"), false, () => App.endSession())
            onTrashRequested: confirm.ask(qsTr("¿Mandar «%1» a la papelera?").arg(App.sessionName),
                                          qsTr("Se mueve la carpeta completa de la sesión, con todas sus fotos, a la papelera del sistema. Se puede recuperar desde allí."),
                                          qsTr("Mover a la papelera"), true, () => App.trashSession())
        }
    }

    ViewerPage {
        fullscreen: window.visibility === Window.FullScreen
        onFullscreenToggled: window.setViewerFullscreen(!fullscreen)
        onVisibleChanged: {
            if (visible && App.pref("viewerFullscreen", false)) window.setViewerFullscreen(true)
            else if (!visible && window.viewerMadeFullscreen) {
                window.viewerMadeFullscreen = false
                window.visibility = window.visibilityBeforeViewer
            }
        }
        id: viewer
        anchors.fill: parent
        onExportRequested: if (App.client.canExport) exporter.open()
        onDeleteRequested: (file) => window.confirmDelete(file)
    }

    // --- Visor del cliente en otra pantalla ---------------------------------
    // Con un segundo monitor o TV y el ajuste activo, el visor (Espacio o doble
    // toque) se abre allí, sin marco y a pantalla completa; la galería sigue aquí.
    function otherScreen() {
        for (const s of Qt.application.screens) if (s.name !== window.screen.name) return s
        return null
    }
    function openViewer(row) {
        const other = otherScreen()
        if (App.pref("viewer/secondScreen", false) && other) {
            clientWindow.screen = other
            clientWindow.x = other.virtualX
            clientWindow.y = other.virtualY
            clientWindow.showFullScreen()
            clientViewer.show(row)
        } else {
            viewer.show(row)
        }
    }
    Window {
        id: clientWindow
        flags: Qt.Window | Qt.FramelessWindowHint
        color: "black"
        title: qsTr("Visor del cliente")
        visible: false
        ViewerPage {
            id: clientViewer
            objectName: "clientViewer"
            anchors.fill: parent
            fullscreen: true
            // Esc o «Cerrar» (y Alt+F4, que cierra la ventana) vuelven a la galería.
            onVisibleChanged: if (!visible) { clientWindow.hide(); window.requestActivate(); Qt.callLater(window.refocus) }
            onDeleteRequested: (file) => window.confirmDelete(file)
        }
        Toast { id: clientToast }
        onClosing: clientViewer.close()
    }

    // Modo cliente: el teclado del PIN; al salir, la ventana vuelve a como estaba.
    property int visibilityBeforeLock: Window.Windowed
    PinPad {
        id: pinPad
        anchors.fill: parent
        z: 900
        onVisibleChanged: if (!visible) Qt.callLater(window.refocus)
    }
    Connections {
        target: App.client
        function onChanged() {
            if (!App.client.locked && window.visibility === Window.FullScreen && window.lockMadeFullscreen) {
                window.lockMadeFullscreen = false
                window.visibility = window.visibilityBeforeLock
            }
            if (App.client.locked) window.lockMadeFullscreen = true
        }
    }
    property bool lockMadeFullscreen: false
    // Con el candado puesto la app no se cierra (tampoco con Cmd+Q).

    CompareView {
        id: compareView
        objectName: "compareView"
        anchors.fill: parent
        onVisibleChanged: if (!visible) Qt.callLater(window.refocus)
    }

    // Aviso de 1 s al valorar o elegir, encima de la galería y del visor.
    Toast { id: toast }

    // Disco lleno: se ve en cualquier pantalla, no solo en la galería.
    StorageAlert { id: storageAlert }
    // Fotos que quedaron en la tarjeta tras un corte.
    MissingAlert { id: missingAlert; above: storageAlert }
    // Un móvil eligió o calificó en la sesión abierta.
    DeviceAlert { above: missingAlert.visible ? missingAlert : storageAlert }
    Connections {
        target: App.photos
        function onNotice(text) {
            toast.show(text)
            if (clientWindow.visible) clientToast.show(text)  // en las dos pantallas
        }
    }

    // CAP-61: «¿Eliminar esta foto?» · se confirma por nombre de archivo, así una
    // foto que llegue mientras el diálogo está abierto nunca se borra por error.
    property bool askedFromClient: false  // la pregunta vino de la otra pantalla
    function confirmDelete(file) {
        if (!file) return
        askedFromClient = clientWindow.visible && clientWindow.active
        if (askedFromClient) window.requestActivate()  // el diálogo está en esta ventana
        confirm.ask(qsTr("¿Eliminar esta foto?"),
                    qsTr("%1 se mueve a la papelera del sistema y se quita de la sesión con su elegida y sus estrellas. Se puede recuperar desde la papelera.").arg(file),
                    qsTr("Mover a la papelera"), true, () => App.deletePhoto(file))
    }
    ConfirmDialog {
        id: confirm
        objectName: "confirm"
        onClosed: Qt.callLater(window.refocus)
    }

    // Al cerrar el visor o una hoja, el teclado vuelve a lo que quede delante.
    function refocus() {
        const front = [pinPad, settings, compareView, viewer, mosaicWall].find(item => item.visible)
        if (front) front.forceActiveFocus()
        else if (askedFromClient && clientWindow.visible) {
            clientWindow.requestActivate()
            clientViewer.forceActiveFocus()
        } else if (stack.currentItem && stack.currentItem.focusGrid) stack.currentItem.focusGrid()
        else if (stack.currentItem && stack.currentItem.focusMain) stack.currentItem.focusMain()
        else stack.forceActiveFocus()
        askedFromClient = false
    }
    Connections {
        target: viewer
        function onVisibleChanged() { if (!viewer.visible) Qt.callLater(window.refocus) }
    }
    ExportSheet { id: exporter; objectName: "exporter"; onClosed: Qt.callLater(window.refocus) }

    // Ctrl+E (CAP-75): copia de la foto actual donde elija el usuario.
    FileDialog {
        id: photoSaver
        property string file
        title: qsTr("Exportar %1").arg(file)
        fileMode: FileDialog.SaveFile
        onAccepted: App.exportPhoto(file, selectedFile.toString())
    }

    // Visor a pantalla completa (CAP-41): al cerrar, la ventana vuelve a como estaba.
    // Solo se deshace la pantalla completa que puso el visor: si la ventana ya
    // estaba así, se queda así.
    property int visibilityBeforeViewer: Window.Windowed
    property bool viewerMadeFullscreen: false
    function setViewerFullscreen(on) {
        App.setPref("viewerFullscreen", on)
        if (on && window.visibility !== Window.FullScreen) {
            visibilityBeforeViewer = window.visibility === Window.Maximized ? Window.Maximized : Window.Windowed
            viewerMadeFullscreen = true
            window.showFullScreen()
        } else if (!on && viewerMadeFullscreen) {
            viewerMadeFullscreen = false
            window.visibility = visibilityBeforeViewer
        }
    }
    MosaicWall {
        id: mosaicWall
        objectName: "mosaicWall"
        anchors.fill: parent
        z: 48
        onClosed: Qt.callLater(window.refocus)
    }
    StudioSessionsPage {
        id: studio
        objectName: "studioSessions"
        anchors.fill: parent
        z: 49
        onClosed: Qt.callLater(window.refocus)
    }
    SettingsPage {
        id: settings
        objectName: "settings"
        anchors.fill: parent
        z: 50
        onClosed: Qt.callLater(window.refocus)
    }

    Component.onCompleted: {
        // La app se cerró (o se cayó) con el candado puesto: vuelve igual.
        if (App.client.locked) {
            App.photos.selectionModule = true
            window.visibilityBeforeLock = Window.Windowed
            window.lockMadeFullscreen = true
            window.visibility = Window.FullScreen
        }
        // Páginas para capturas de prueba (--shot --page) y para --bench.
        if (startPage.startsWith("settings")) settings.open(startPage.split("-")[1] || "")
        if (startPage === "viewer" && App.photos.count > 0) viewer.show(App.photos.count - 1)
        if (startPage === "export") exporter.open()
        if (startPage === "studio") studio.open()
    }
}
