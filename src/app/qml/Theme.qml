pragma Singleton
import QtQuick

// Identidad visual de TetherStudio: negro cálido, oro y crema.
// Todo color, tamaño y duración de la interfaz sale de aquí.
QtObject {
    // Color
    readonly property color bg: "#0B0B0C"
    readonly property color surface: "#141416"
    readonly property color surfaceHigh: "#1C1C1F"
    // Acento del perfil activo (oro, cobre, oliva, azul o marfil). Botones,
    // filetes y estrellas cambian al momento (CAP-80).
    readonly property color gold: App.accentColor
    readonly property color goldBright: Qt.lighter(gold, 1.15)
    readonly property color hairline: Qt.rgba(gold.r, gold.g, gold.b, 0.28)
    readonly property color hairlineStrong: Qt.rgba(gold.r, gold.g, gold.b, 0.6)
    readonly property color cream: "#F5F1E8"
    readonly property color creamDim: Qt.rgba(0.961, 0.945, 0.910, 0.68)
    readonly property color muted: Qt.rgba(0.961, 0.945, 0.910, 0.56)  // ≥ 4,5:1 sobre bg y surface
    readonly property color ok: "#4CD680"
    readonly property color warn: "#F5C15A"
    readonly property color error: "#E5484D"
    readonly property color scrim: Qt.rgba(0, 0, 0, 0.72)

    // Tipografía (familias resueltas en C++: libres si están, si no del sistema)
    readonly property string display: App.displayFont
    readonly property string ui: App.uiFont
    // Cifras de la foto, alineadas.
    readonly property string mono: Qt.platform.os === "osx" ? "Menlo"
                                   : Qt.platform.os === "windows" ? "Consolas" : "monospace"
    // Título del estudio y bloque del mosaico según el perfil.
    readonly property var profile: App.profile
    readonly property string titleFamily: profile.titleFont === "sans" ? ui : display
    readonly property int titleAlign: profile.titleAlignment === "center" ? Text.AlignHCenter : Text.AlignLeft
    readonly property string overlayFamily: profile.overlayFont === "sans" ? ui : display
    readonly property int overlayAlign: profile.overlayAlignment === "center" ? Text.AlignHCenter : Text.AlignLeft
    readonly property int textXs: 11
    readonly property int textSm: 12
    readonly property int textMd: 14
    readonly property int textLg: 17
    readonly property int textXl: 22
    readonly property int titleSm: 26
    readonly property int titleMd: 40
    readonly property int titleLg: 72

    // Espacio
    readonly property int s1: 4
    readonly property int s2: 8
    readonly property int s3: 12
    readonly property int s4: 16
    readonly property int s5: 24
    readonly property int s6: 32
    readonly property int s7: 48
    readonly property int radius: 6

    // Pantalla táctil: botones en cápsula y nada por debajo de 44 px.
    readonly property int touchSm: 44
    readonly property int touch: 48
    readonly property int touchLg: 56
    readonly property int panelRadius: 14  // selectores, listas y campos
    readonly property color tint: Qt.rgba(gold.r, gold.g, gold.b, 0.18)   // encendido
    readonly property color track: Qt.rgba(cream.r, cream.g, cream.b, 0.07)
    readonly property color chip: Qt.rgba(cream.r, cream.g, cream.b, 0.16) // opción elegida

    // Esquinas de las miniaturas (CAP-81): se recortan al decodificar, en píxeles
    // de la imagen (lógicos × densidad de pantalla).
    readonly property int photoRadius: App.cornerRadius
    function rounded(src, dpr) {
        return src && photoRadius > 0 ? src + "?r=" + Math.round(photoRadius * dpr) : src
    }

    // Movimiento: con «reducir movimiento» todo es instantáneo
    readonly property bool still: App.reduceMotion
    readonly property int fast: still ? 0 : 140
    readonly property int normal: still ? 0 : 240
    readonly property int slow: still ? 0 : 1400
}
