import QtQuick
import QtQuick.Controls.Basic
import TetherStudio

// Mosaico de Inicio (CAP-01): hasta 2 × 3 fotos de una sesión anterior; con menos
// fotos, las teselas crecen hasta llenarlo. Arriba, el nombre de la sesión y sus
// fotos; encima, el lema del estudio. Con «Rotar el mosaico», cada 5 s pasa al
// turno siguiente (CAP-02): primero las fotos con estrellas y después las elegidas
// sin ellas (el orden lo arma mosaic::plan). Movimiento, separación y esquinas
// salen de App.mosaicLook. Se detiene con la ventana inactiva o tapada.
// Con `expandable`, un botón arriba a la derecha lo pone a pantalla completa
// (MosaicWall); allí `columns` × `rows` dicen cuántas fotos caben.
Item {
    id: mosaic
    /// [{name, photoCount, kind, sources}] de AppController::mosaic.
    property var slides: []
    property bool rotate: true
    property int interval: 5000
    /// Sin textos en la vista previa de Ajustes.
    property bool captions: true
    /// Botón de pantalla completa; `expanded` cambia su icono por el de volver.
    property bool expandable: false
    property bool expanded: false
    signal expandToggled()
    /// Cuadrícula a pantalla completa (0: el 2 × 3 de Inicio).
    property int columns: 0
    property int rows: 0
    readonly property bool grid: columns > 0 && rows > 0
    readonly property var look: App.mosaicLook
    readonly property bool active: Qt.application.state === Qt.ApplicationActive && visible
    property int current: 0
    property int turn: 0
    readonly property var shown: slides.length ? slides[current % slides.length] : null
    readonly property int count: shown ? shown.sources.length : grid ? columns * rows : 6

    readonly property bool moving: look.motion && !Theme.still
    readonly property var effects: ["zoom", "pan", "slide", "flip"]
    readonly property string effect: !moving ? "none"
                                     : look.style === "mixed" ? effects[turn % effects.length]
                                     : look.style

    Accessible.role: Accessible.Graphic
    Accessible.name: shown ? qsTr("Mosaico de la sesión %1").arg(shown.name)
                           : qsTr("Mosaico de sesiones anteriores")

    // Una recarga de la lista no reinicia el mosaico si el turno mostrado sigue igual.
    property string shownKey: ""
    function keyOf(slide) { return slide ? slide.kind + slide.sources.join("|") : "" }
    onSlidesChanged: {
        // Directo de la lista: aquí «shown» puede ir atrasado.
        if (!(current < slides.length && keyOf(slides[current]) === shownKey)) current = 0
        shownKey = keyOf(slides[current])
    }

    Timer {
        interval: mosaic.interval
        repeat: true
        // En «variado» también cambia el movimiento aunque no haya otro turno.
        running: mosaic.active && ((mosaic.rotate && mosaic.slides.length > 1)
                                   || (mosaic.moving && mosaic.look.style === "mixed"))
        onTriggered: {
            if (mosaic.rotate && mosaic.slides.length > 1) {
                mosaic.current = (mosaic.current + 1) % mosaic.slides.length
                mosaic.shownKey = mosaic.keyOf(mosaic.slides[mosaic.current])
            }
            mosaic.turn++
        }
    }

    // Sitio de la tesela `index`: el lado largo del mosaico lleva más fotos y la
    // última línea se estira para no dejar huecos.
    function cell(index) {
        const gap = look.gap
        const wide = width >= height
        const perLine = perLineFor(count, wide)
        const lines = Math.ceil(count / perLine)
        const line = Math.floor(index / perLine)
        const inLine = Math.max(1, Math.min(perLine, count - line * perLine))
        const along = Math.max(0, ((wide ? width : height) - gap * (inLine - 1)) / inLine)
        const across = Math.max(0, ((wide ? height : width) - gap * (lines - 1)) / lines)
        const a = (index - line * perLine) * (along + gap)
        const c = line * (across + gap)
        return wide ? Qt.rect(a, c, along, across) : Qt.rect(c, a, across, along)
    }

    // Fotos en cada línea a lo largo del lado largo. En la cuadrícula, si el turno
    // trae menos fotos de las que caben, crecen manteniendo la proporción.
    function perLineFor(n, wide) {
        if (!grid) return [1, 2, 3, 2, 3, 3][Math.max(1, Math.min(6, n)) - 1]
        const along = wide ? columns : rows
        const ratio = wide ? width / Math.max(1, height) : height / Math.max(1, width)
        return Math.max(1, Math.min(along, n, Math.ceil(Math.sqrt(n * ratio))))
    }

    Repeater {
        model: mosaic.count

        MosaicTile {
            readonly property rect place: mosaic.cell(index)
            objectName: "mosaicTile"
            x: place.x
            y: place.y
            width: place.width
            height: place.height
            // Al taparse suelta las fotos.
            source: mosaic.visible && mosaic.shown ? (mosaic.shown.sources[index] || "") : ""
            placeholder: mosaic.slides.length === 0
            effect: mosaic.effect
            turn: mosaic.turn
            drifting: mosaic.active && effect !== "none"
            period: mosaic.interval
            rounding: mosaic.look.rounding
            areaHeight: mosaic.height
            veils: mosaic.captions
            // Con muchas teselas la entrada escalonada no puede pasar del turno.
            stagger: Math.min(110, Math.round(1800 / Math.max(1, mosaic.count)))
        }
    }

    // Arriba: sesión mostrada, número de fotos y de qué grupo son.
    Row {
        anchors { left: parent.left; top: parent.top; margins: Theme.s5 }
        spacing: Theme.s3
        visible: mosaic.captions && mosaic.shown !== null
        Text {
            text: mosaic.shown ? mosaic.shown.name : ""
            color: Theme.cream
            font.pixelSize: Theme.textMd
            font.weight: Font.DemiBold
        }
        Text {
            text: mosaic.shown ? (mosaic.shown.photoCount === 1 ? qsTr("1 foto")
                                                                 : qsTr("%1 fotos").arg(mosaic.shown.photoCount)) : ""
            color: Theme.creamDim
            font.pixelSize: Theme.textMd
        }
        Text {
            text: !mosaic.shown ? "" : mosaic.shown.kind === "stars" ? qsTr("★ Con estrellas")
                  : mosaic.shown.kind === "picked" ? qsTr("Elegidas") : ""
            color: Theme.gold
            font.pixelSize: Theme.textMd
        }
    }

    // Encima del mosaico: lema y subtítulo, con la tipografía del perfil.
    Column {
        visible: mosaic.captions
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.s6 }
        spacing: Theme.s2
        Text {
            width: parent.width
            text: qsTr("Cada disparo, al instante.")
            color: Theme.cream
            font.family: Theme.overlayFamily
            font.pixelSize: Theme.profile.overlaySize || 28
            horizontalAlignment: Theme.overlayAlign
            wrapMode: Text.WordWrap
            Accessible.role: Accessible.StaticText
        }
        Text {
            width: parent.width
            text: qsTr("Las fotos llegan de la cámara a la pantalla mientras disparas.")
            color: Theme.creamDim
            font.pixelSize: Theme.textMd
            horizontalAlignment: Theme.overlayAlign
            wrapMode: Text.WordWrap
        }
    }

    // Arriba a la derecha: pantalla completa o volver.
    AbstractButton {
        id: sizeButton
        objectName: "mosaicExpand"
        readonly property string tip: mosaic.expanded ? qsTr("Salir de pantalla completa  (Esc)")
                                                       : qsTr("Mosaico a pantalla completa")
        visible: mosaic.expandable
        anchors { right: parent.right; top: parent.top; margins: Theme.s4 }
        width: Theme.touchSm
        height: Theme.touchSm
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        Accessible.role: Accessible.Button
        Accessible.name: tip
        ToolTip.visible: hovered
        ToolTip.text: tip
        ToolTip.delay: 400
        onClicked: mosaic.expandToggled()
        Keys.onReturnPressed: mosaic.expandToggled()
        Keys.onEnterPressed: mosaic.expandToggled()
        contentItem: Item {
            Glyph {
                anchors.centerIn: parent
                name: mosaic.expanded ? "collapse" : "expand"
                color: sizeButton.hovered ? Theme.goldBright : Theme.cream
            }
        }
        background: Rectangle {
            radius: width / 2
            color: Qt.rgba(0, 0, 0, sizeButton.hovered ? 0.75 : 0.5)
            FocusRing { visible: sizeButton.visualFocus }
        }
    }
}
