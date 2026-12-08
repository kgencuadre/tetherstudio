import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Window
import TetherStudio

// Galería (especificación A2–A5): cabecera «EN VIVO», hoja de contactos con
// panel de información y barra inferior; selección múltiple con su propia barra.
// Dos módulos (tecla M): «Sesión», para el fotógrafo mientras dispara (sin
// estrellas, elegidas ni filtros), y «Selección», para el cliente (sin «Última»,
// panel, borrar ni terminar).
Item {
    id: page
    objectName: "gallery"
    signal openViewer(int row)
    signal exportRequested()
    signal exportPhotoRequested(string file)
    signal deleteRequested(string file)
    signal deleteManyRequested(var files)
    signal endRequested()
    signal trashRequested()

    readonly property var photos: App.photos
    readonly property bool review: photos.selectionModule  // módulo «Selección»
    // Modo cliente con el candado puesto: solo «Selección», sin borrar ni salir.
    readonly property bool locked: App.client.locked
    /// Qué le pasa a la cámara, solo cuando algo no va bien.
    readonly property string cameraProblem:
        App.cameraState === "unresponsive" ? qsTr("La cámara no responde · reintentando…")
        : App.cameraState === "reconnecting" ? qsTr("Sin conexión con la cámara · reintentando…") : ""
    signal currentRowChanged(int row)
    signal lockRequested()
    signal unlockRequested()
    function toggleLock() {
        if (locked) unlockRequested()
        else if (review && App.client.enabled) lockRequested()  // el candado es de «Selección»
    }
    function setModule(selection) {
        if (selection === review || locked) return
        const keep = currentFile
        endSelection()
        if (selection) infoOpen = false
        photos.selectionModule = selection
        const row = photos.rowOf(keep)
        grid.currentIndex = row >= 0 ? row : photos.count - 1
        grid.positionViewAtIndex(grid.currentIndex, GridView.Contain)
        focusGrid()
    }
    // La foto actual salió del filtro (p. ej. en ★1 pasó a ★2): queda la vecina.
    Connections {
        target: App.photos
        function onCurrentSuggested(row) {
            grid.currentIndex = row
            grid.positionViewAtIndex(row, GridView.Contain)
        }
    }
    property bool infoOpen: App.pref("infoOpen", false) && !review
    onInfoOpenChanged: {
        App.setPref("infoOpen", infoOpen)
        if (infoOpen && currentPath) App.requestExif(currentPath)
    }
    readonly property string currentPath: grid.currentItem ? grid.currentItem.path : ""
    readonly property string currentFile: grid.currentItem ? grid.currentItem.file : ""
    readonly property bool atLatest: photos.count > 0 && grid.currentIndex === photos.count - 1

    // --- Tamaño de las miniaturas (CAP-20–22): lo calcula la hoja de contactos
    readonly property int minCellSize: grid.minCellSize
    readonly property int maxCellSize: grid.maxCellSize
    readonly property int cellSize: grid.cellSize
    readonly property real gridWidth: grid.gridWidth
    readonly property int columns: grid.columns
    function setCellSize(size) { grid.setCellSize(size) }
    function stepColumns(delta) { grid.stepColumns(delta) }

    // --- Filtros con teclado: 0 todas, E elegidas, Ctrl+1…5 cada estrella ------
    function setFilter(f) {
        if (!review) return
        refilter(() => photos.filter = f)
    }
    // Cámara por prefijo: vale en vivo y en selección.
    function setCameraFilter(prefix) {
        refilter(() => photos.cameraFilter = prefix)
    }
    // Aplica un filtro y deja la foto actual si sigue visible; si no, la última.
    function refilter(apply) {
        const keep = currentFile
        anchorRow = -1
        apply()
        const row = photos.rowOf(keep)
        grid.currentIndex = row >= 0 ? row : photos.count - 1
        grid.positionViewAtIndex(grid.currentIndex, GridView.Contain)
        focusGrid()
    }

    // --- Comparar 2–4 fotos marcadas (tecla C) ---------------------------------
    signal compareRequested(var files)
    function compare() {
        if (!review || photos.selectedCount < 2 || photos.selectedCount > 4) return
        compareRequested(photos.selectedFiles())
    }

    // --- Selección múltiple (CAP-30–36) --------------------------------------
    property bool selectMode: false
    property int anchorRow: -1
    readonly property bool selecting: selectMode || photos.selectedCount > 0
    function endSelection() { photos.clearSelection(); selectMode = false; anchorRow = -1 }
    function rateKey(n) {
        if (!review) return  // en «Sesión» no se valora
        if (selecting) { if (photos.selectedCount > 0) photos.rateSelected(n) }
        else if (grid.currentIndex >= 0) photos.rate(grid.currentIndex, n)
    }
    function enterKey() {
        if (!review) return
        if (selecting) { if (photos.selectedCount > 0) photos.pickSelected(!photos.selectedAllPicked) }
        else if (grid.currentIndex >= 0) photos.togglePicked(grid.currentIndex)
    }
    function deleteKey() {
        if (review) return  // en «Selección» no se borra
        if (selecting) { if (photos.selectedCount > 0) page.deleteManyRequested(photos.selectedFiles()) }
        else if (currentFile) page.deleteRequested(currentFile)
    }

    focus: true
    Component.onCompleted: {
        grid.forceActiveFocus()
        if (photos.count > 0) grid.currentIndex = photos.count - 1
        grid.positionViewAtEnd()
        // Capturas de prueba (--shot --page): panel abierto o modo selección.
        if (startPage === "gallery-info") infoOpen = true
        if (startPage === "gallery-select") { selectMode = true; photos.toggleSelected(0); photos.toggleSelected(1) }
        if (startPage === "gallery-compare") {
            setModule(true); photos.filter = 0
            for (let i = 0; i < 3; ++i) photos.toggleSelected(i)
            Qt.callLater(compare)
        }
    }

    Connections {
        target: App
        function onPhotoArrived() {
            // «Última» (CAP-12): la foto nueva pasa a ser la actual si la vista la muestra.
            // Aunque se haya mirado otra foto: «Última» sigue encendida hasta apagarla.
            if (App.followLatest && App.photos.rowOf(App.lastFile) === App.photos.count - 1) {
                grid.currentIndex = App.photos.count - 1
                grid.positionViewAtIndex(grid.currentIndex, GridView.Contain)
            }
        }
        function onSessionChanged() { page.selectMode = false; page.anchorRow = -1 }
    }

    // --- Atajos del Anexo 3 ---------------------------------------------------
    property bool keysActive: true
    function select(row) {
        if (row < 0 || row >= photos.count) return
        grid.currentIndex = row
        grid.positionViewAtIndex(row, GridView.Contain)
        // Moverse a mano no apaga «Última»: solo su botón o U.
    }
    function move(delta) {
        if (photos.count === 0) return
        page.select(Math.max(0, Math.min(photos.count - 1, grid.currentIndex + delta)))
    }
    function toggleFollow() {
        if (review) return
        App.followLatest = !App.followLatest
        if (App.followLatest) page.goLast()
    }
    function goLast() {
        if (photos.count === 0) return
        grid.currentIndex = photos.count - 1
        grid.positionViewAtEnd()
    }
    function focusGrid() { grid.forceActiveFocus() }
    // Con el foco en un botón o deslizador (se llegó con Tab), Intro, Espacio y las
    // flechas son suyos; Esc devuelve el teclado a las fotos.
    readonly property bool onControl: {
        const item = Window.activeFocusItem
        return !!item && item !== grid && item.activeFocusOnTab
    }
    readonly property bool gridKeys: keysActive && !onControl
    /// Mayús + flechas: marca desde la foto de partida hasta la nueva actual.
    function extend(delta) {
        if (photos.count === 0) return
        if (anchorRow < 0) anchorRow = grid.currentIndex
        const from = anchorRow
        move(delta)
        photos.selectRange(from, grid.currentIndex)
    }
    /// S: marca o desmarca la foto actual (lo que hace Ctrl + clic).
    function toggleCurrentSelected() {
        if (grid.currentIndex < 0) return
        photos.toggleSelected(grid.currentIndex)
        anchorRow = grid.currentIndex
    }

    GalleryShortcuts { page: page; photos: page.photos; grid: grid }

    DealSheet { id: dealSheet; objectName: "dealSheet" }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        GalleryHeader { page: page; photos: page.photos; onDealRequested: dealSheet.open() }

        GalleryNotices {}

        // --- Hoja de contactos + panel ---------------------------------------
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            ContactSheet {
                id: grid
                page: page
                photos: page.photos
            }

            InfoPanel {
                id: info
                Layout.fillHeight: true
                Layout.preferredWidth: App.pref("panelWidth", 320)
                visible: page.infoOpen && !page.review
                path: page.currentPath
                file: page.currentFile
                source: grid.currentItem ? grid.currentItem.source : ""
                onPathChanged: if (page.infoOpen && path) App.requestExif(path)
                onWidthChanged: Qt.callLater(() => { if (grid.currentIndex >= 0) grid.positionViewAtIndex(grid.currentIndex, GridView.Contain) })
                onCloseRequested: page.infoOpen = false
                onDeleteRequested: (file) => page.deleteRequested(file)
            }
        }

        GalleryBottomBar { page: page; photos: page.photos; grid: grid }
    }
}
