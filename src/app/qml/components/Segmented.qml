import QtQuick
import QtQuick.Controls.Basic
import TetherStudio

// Selector de opciones en línea (módulos, filtros, ajustes): un riel redondeado
// con la opción elegida resaltada, de alto cómodo para el dedo.
Rectangle {
    id: root
    property var options: []
    property int current: 0
    /// Menos relleno lateral cuando la fila va justa de sitio.
    property int optionPadding: Theme.s4
    signal picked(int index)

    implicitWidth: row.implicitWidth + 2 * Theme.s1
    implicitHeight: Theme.touchSm + 2 * Theme.s1
    radius: Theme.panelRadius
    color: Theme.track
    border.width: 1
    border.color: Theme.hairline
    opacity: enabled ? 1 : 0.45

    Row {
        id: row
        x: Theme.s1
        y: Theme.s1
        spacing: 2  // deja ver entero el anillo de foco

        Repeater {
            model: root.options
            AbstractButton {
                id: b
                required property int index
                required property string modelData
                readonly property bool active: index === root.current
                text: modelData
                hoverEnabled: true
                focusPolicy: Qt.TabFocus
                padding: Theme.s2
                leftPadding: root.optionPadding
                rightPadding: root.optionPadding
                Accessible.role: Accessible.RadioButton
                Accessible.checked: active
                Accessible.name: modelData
                // El dueño actualiza `current`: así su enlace no se rompe al pulsar.
                onClicked: root.picked(index)
                Keys.onReturnPressed: root.picked(index)
                Keys.onEnterPressed: root.picked(index)

                contentItem: Text {
                    text: b.text
                    font.family: Theme.ui
                    font.pixelSize: Theme.textMd
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                    color: b.active || b.hovered ? Theme.cream : Theme.creamDim
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    implicitHeight: Theme.touchSm
                    implicitWidth: Theme.touchSm
                    color: b.active ? Theme.chip : b.down ? Theme.track : "transparent"
                    radius: Theme.panelRadius - Theme.s1
                    FocusRing { visible: b.visualFocus }
                }
            }
        }
    }
}
