import QtQuick
import QtQuick.Controls.Basic
import TetherStudio

// Botón de la casa, en cápsula y pensado para el dedo. `primary` = relleno oro;
// `tinted` = encendido (borde y velo del color del perfil); si no, contorno fino.
// `symbol` añade un icono de Glyph tras el texto. Con un solo símbolo queda redondo.
// `flat` (de Button) quita el contorno: la ✕ que cierra un panel.
Button {
    id: control
    property bool primary: false
    property bool tinted: false
    property bool compact: false
    /// Para el cliente con el dedo, a distancia: la talla grande.
    property bool large: false
    /// Acción que borra: el botón principal pasa a rojo.
    property bool danger: false
    /// Aviso (p. ej. paquete superado): texto y contorno en ámbar.
    property bool warning: false
    /// Icono: info, trash, folder, lock o unlock.
    property string symbol
    /// Encima de una foto (visor): velo oscuro translúcido para que se lea.
    property bool overlay: false
    /// El icono en el color del perfil: lo que abre está abierto.
    property bool lit: false
    readonly property bool iconOnly: text.length <= 2

    font.family: Theme.ui
    font.pixelSize: iconOnly ? Theme.textXl : large ? Theme.textLg
                    : compact ? Theme.textMd : Theme.textMd + 1
    font.weight: Font.DemiBold
    font.letterSpacing: 0.3
    padding: Theme.s2
    leftPadding: iconOnly ? Theme.s3 : large ? Theme.s5 : compact ? Theme.s4 : Theme.s4 + Theme.s1
    rightPadding: leftPadding
    hoverEnabled: true
    // Un clic no roba el foco a la galería (sus atajos siguen vivos); Tab sí llega.
    focusPolicy: Qt.TabFocus
    Accessible.name: text
    Keys.onReturnPressed: { if (checkable) toggle(); clicked() }
    Keys.onEnterPressed: { if (checkable) toggle(); clicked() }
    // Al tocar no hay «pasar por encima»: el botón se hunde un poco.
    scale: down ? 0.97 : 1
    Behavior on scale { NumberAnimation { duration: Theme.fast } }

    contentItem: Item {
        id: holder
        readonly property real markSpace: !mark.visible ? 0
                                          : mark.implicitWidth + (label.visible ? content.spacing : 0)
        implicitWidth: (label.visible ? label.implicitWidth : 0) + markSpace
        implicitHeight: Math.max(label.implicitHeight, mark.visible ? mark.implicitHeight : 0)
        Row {
            id: content
            anchors.centerIn: parent
            spacing: Theme.s2
            Text {
                id: label
                anchors.verticalCenter: parent.verticalCenter
                visible: control.text.length > 0
                width: Math.min(implicitWidth, holder.width - holder.markSpace)
                text: control.text
                font: control.font
                color: !control.enabled ? Theme.muted
                       : control.primary ? (control.danger ? Theme.cream : Theme.bg)
                       : control.warning ? Theme.warn
                       : control.tinted ? Theme.goldBright : Theme.cream
                elide: Text.ElideRight
            }
            Glyph {
                id: mark
                anchors.verticalCenter: parent.verticalCenter
                visible: control.symbol.length > 0
                name: control.symbol
                color: control.lit ? Theme.goldBright : label.color
            }
        }
    }

    background: Rectangle {
        implicitHeight: control.large ? Theme.touchLg : control.compact ? Theme.touchSm : Theme.touch
        implicitWidth: implicitHeight
        radius: height / 2
        readonly property color fill: control.danger ? Theme.error : Theme.gold
        color: control.primary
               ? (control.down || !control.hovered ? fill : Qt.lighter(fill, 1.12))
               : control.overlay ? Qt.rgba(0, 0, 0, control.down || control.hovered ? 0.6 : 0.38)
               : control.down ? Theme.chip
               : control.tinted ? Theme.tint
               : control.hovered ? Theme.track : "transparent"
        opacity: control.enabled ? 1 : 0.45
        border.width: control.primary || control.flat ? 0 : control.tinted ? 2 : 1
        border.color: control.warning ? Theme.warn : control.tinted ? Theme.gold
                      : control.hovered ? Theme.hairlineStrong : Theme.hairline
        Behavior on color { ColorAnimation { duration: Theme.fast } }

        FocusRing { visible: control.visualFocus }
    }
}
