import QtQuick
import QtQuick.Window
import TetherStudio

// Mosaico de Inicio a pantalla completa: más grande y con todas las fotos que
// quepan. Cuántas, lo dice el tamaño de la pantalla: una columna por cada
// `tileEdge` de ancho y una fila por cada `tileEdge` de alto, así en horizontal
// hay más columnas y en vertical más filas. Cada turno de App.mosaicWall se parte
// en páginas de ese tamaño. Se sale con Esc o con el botón de volver; la ventana
// vuelve a como estaba (si ya estaba a pantalla completa, se queda así).
Item {
    id: wall
    visible: false
    signal closed()

    /// Lado aproximado de cada foto, en puntos.
    readonly property int tileEdge: 340
    readonly property int maxTiles: 36  // mosaic::kWallTiles
    /// Al menos 3 × 3, para que en una pantalla chica no salgan menos que las 6 de Inicio.
    readonly property int minLine: 3
    readonly property int columns: Math.max(minLine, Math.round(width / tileEdge))
    readonly property int rows: Math.max(minLine, Math.min(Math.round(height / tileEdge),
                                                     Math.floor(maxTiles / columns)))
    readonly property int capacity: columns * rows

    /// Los turnos partidos en páginas de `capacity` fotos.
    readonly property var pages: {
        const out = []
        for (const slide of App.mosaicWall) {
            for (let start = 0; start < slide.sources.length; start += capacity) {
                out.push({ name: slide.name, photoCount: slide.photoCount, kind: slide.kind,
                           sources: slide.sources.slice(start, start + capacity) })
            }
        }
        return out
    }

    property int visibilityBefore: Window.Windowed
    property bool madeFullscreen: false

    function open() {
        const win = Window.window
        if (win && win.visibility !== Window.FullScreen) {
            visibilityBefore = win.visibility === Window.Maximized ? Window.Maximized : Window.Windowed
            madeFullscreen = true
            win.showFullScreen()
        }
        visible = true
        forceActiveFocus()
    }

    function close() {
        if (!visible) return
        visible = false
        if (madeFullscreen) restore.begin()
        madeFullscreen = false
        closed()
    }

    // macOS no deja salir de pantalla completa mientras anima la entrada: si se
    // pulsa Esc enseguida, se insiste unas veces hasta que la ventana vuelve.
    Timer {
        id: restore
        readonly property int maxTries: 8
        property int tries: 0
        interval: 400
        repeat: true
        function begin() { tries = 0; apply(); start() }
        function apply() { if (wall.Window.window) wall.Window.window.visibility = wall.visibilityBefore }
        onTriggered: {
            const win = wall.Window.window
            if (wall.visible || !win || win.visibility !== Window.FullScreen || ++tries > maxTries) {
                stop()
                return
            }
            apply()
        }
    }

    Keys.onEscapePressed: close()

    Rectangle { anchors.fill: parent; color: Theme.bg }

    Mosaic {
        id: mosaic
        objectName: "wallMosaic"
        readonly property int edge: App.mosaicLook.margin
        x: edge
        y: edge
        width: wall.width - edge * 2
        height: wall.height - edge * 2
        slides: wall.visible ? wall.pages : []
        rotate: App.rotateMosaic
        columns: wall.columns
        rows: wall.rows
        expandable: true
        expanded: true
        onExpandToggled: wall.close()
    }
}
