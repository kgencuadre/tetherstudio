import QtQuick
import TetherStudio

// Una foto del mosaico. Tiene dos capas: la siguiente se carga oculta y entra
// cuando está lista, según el movimiento:
//   zoom  funde y se acerca o se aleja despacio
//   pan   funde y recorre la foto de lado a lado
//   slide entra deslizándose
//   flip  gira como una tarjeta
//   none  quieta
Item {
    id: tile
    required property int index
    property string source
    property string effect: "none"
    /// Sube en cada cambio del mosaico: se vuelve a entrar aunque la foto repita.
    property int turn: 0
    property bool drifting: false
    property int period: 5000
    /// 0 esquinas rectas, 100 completamente redondas.
    property int rounding: 0
    /// Sin sesiones: fondo neutro con un toque del acento.
    property bool placeholder: false
    /// Alto del mosaico entero: los velos del texto son comunes a todas las teselas.
    property real areaHeight: height
    property bool veils: true
    readonly property int cornerRadius: Math.round(rounding / 100 * Math.min(width, height) / 2)

    /// Va de 0 a 1 y vuelve mientras hay movimiento.
    property real drift: 0
    property bool showA: true
    property real slideOffset: 0
    property real flipAngle: 0
    property bool loading: false
    property bool built: false
    readonly property var front: showA ? a : b
    readonly property var back: showA ? b : a
    // Caja de decodificación: la tesela ampliada por el movimiento (como mucho
    // 1,22 en «pan»), a saltos de 200 puntos para no recargar al mover la
    // ventana. Se carga de la original lo justo para cubrirla, sin tope: nunca
    // se estira una versión reducida (QML la multiplica por la densidad).
    readonly property real maxZoom: 1.22
    readonly property int decodeStep: 200
    function decodeEdge(side) { return Math.max(1, Math.ceil(side * maxZoom / decodeStep)) * decodeStep }
    /// Retraso entre teselas al cambiar de turno, en ms.
    property int stagger: 110
    /// La foto pide al proveedor que cubra la tesela, no que quepa en ella.
    readonly property string coverSource: source === "" ? "" : source + "?cover"

    clip: true

    SequentialAnimation on drift {
        running: tile.drifting
        loops: Animation.Infinite
        NumberAnimation { from: 0; to: 1; duration: tile.period; easing.type: Easing.InOutSine }
        NumberAnimation { from: 1; to: 0; duration: tile.period; easing.type: Easing.InOutSine }
    }

    Component.onCompleted: { built = true; show() }
    onSourceChanged: queue()
    onTurnChanged: queue()
    onEffectChanged: queue()

    // Las teselas cambian una a una, no todas de golpe.
    function queue() {
        if (!built) return
        if (source === "" || front.source.toString() === "") { show(); return }
        delay.interval = Theme.still ? 1 : 1 + index * stagger
        delay.restart()
    }

    // Sin transición: al crear la tesela, al taparla y al volver.
    function show() {
        delay.stop(); slide.stop(); flip.stop()
        loading = false
        showA = true
        slideOffset = 0
        flipAngle = 0
        b.source = ""
        a.effect = tile.effect
        a.source = tile.coverSource
    }

    function enterIfReady() {
        if (!loading || (back.status !== Image.Ready && back.status !== Image.Error)) return
        loading = false
        slide.stop(); flip.stop()
        slideOffset = 0
        flipAngle = 0
        if (effect === "flip") { flip.start(); return }
        if (effect === "slide") slideOffset = index % 2 ? -1 : 1
        showA = !showA
        if (effect === "slide") slide.start()
    }

    Timer {
        id: delay
        onTriggered: {
            tile.back.effect = tile.effect
            tile.back.source = tile.coverSource
            tile.loading = true
            tile.enterIfReady()
        }
    }

    NumberAnimation {
        id: slide
        target: tile; property: "slideOffset"
        to: 0; duration: 700; easing.type: Easing.OutCubic
    }
    SequentialAnimation {
        id: flip
        NumberAnimation { target: tile; property: "flipAngle"; from: 0; to: 90; duration: 320; easing.type: Easing.InQuad }
        ScriptAction { script: tile.showA = !tile.showA }
        NumberAnimation { target: tile; property: "flipAngle"; from: -90; to: 0; duration: 320; easing.type: Easing.OutQuad }
    }

    Item {
        width: parent.width
        height: parent.height
        transform: Rotation {
            origin.x: tile.width / 2
            origin.y: tile.height / 2
            axis { x: 0; y: 1; z: 0 }
            angle: tile.flipAngle
        }

        Rectangle { anchors.fill: parent; color: Theme.surface }
        Rectangle {
            anchors.fill: parent
            visible: tile.placeholder
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.rgba(Theme.gold.r, Theme.gold.g, Theme.gold.b, 0.08 + tile.index * 0.02) }
                GradientStop { position: 1; color: Theme.surface }
            }
        }
        Layer { id: a; isFront: tile.showA }
        Layer { id: b; isFront: !tile.showA }
    }

    // Velos para que el texto se lea sobre cualquier foto: solo sobre las fotos,
    // así los huecos y las esquinas quedan del color del fondo.
    Item {
        visible: tile.veils
        y: -tile.y
        width: tile.width
        height: tile.areaHeight
        Rectangle {
            width: parent.width
            height: 96
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.rgba(0, 0, 0, 0.62) }
                GradientStop { position: 1; color: "transparent" }
            }
        }
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: parent.height * 0.55
            gradient: Gradient {
                GradientStop { position: 0; color: "transparent" }
                GradientStop { position: 1; color: Qt.rgba(0, 0, 0, 0.78) }
            }
        }
    }

    // Esquinas: un marco del color del fondo, más grande que la tesela, cuyo borde
    // interior es la curva. Se ve igual con cualquier tarjeta gráfica o sin ella.
    Rectangle {
        visible: tile.cornerRadius > 0
        anchors.fill: parent
        anchors.margins: -tile.cornerRadius
        radius: tile.cornerRadius * 2
        color: "transparent"
        border.width: tile.cornerRadius
        border.color: Theme.bg
    }

    component Layer: Image {
        property bool isFront
        /// El movimiento con que entró; la que sale conserva el suyo.
        property string effect: "none"
        readonly property string motion: tile.effect === "none" ? "none" : effect
        readonly property real travel: motion === "pan" ? (tile.drift - 0.5) * 0.18 * (tile.index % 4 < 2 ? 1 : -1) : 0
        width: tile.width
        height: tile.height
        x: (tile.index % 2 ? 0 : travel * width) + (isFront ? tile.slideOffset * width : 0)
        y: tile.index % 2 ? travel * height : 0
        z: isFront ? 1 : 0
        scale: motion === "zoom" ? 1 + 0.18 * (tile.index % 2 ? 1 - tile.drift : tile.drift)
               : motion === "pan" ? 1.22
               : motion === "none" ? 1 : 1.03 + 0.08 * tile.drift
        sourceSize.width: tile.decodeEdge(tile.width)
        sourceSize.height: tile.decodeEdge(tile.height)
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        // La de debajo se queda mientras la nueva entra deslizándose.
        opacity: status === Image.Ready && (isFront || slide.running) ? 1 : 0
        onStatusChanged: tile.enterIfReady()
        Behavior on opacity {
            enabled: tile.effect !== "slide" && tile.effect !== "flip"
            NumberAnimation { duration: Theme.still ? 0 : 700; easing.type: Easing.InOutQuad }
        }
    }
}
