import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Lista desplegable de la casa: el mismo diseño que HouseMenu (fondo oscuro,
// filete del color del perfil, esquinas redondeadas y marca en lo elegido).
// El modelo es una lista de textos.
ComboBox {
    id: combo
    implicitHeight: Theme.touch
    leftPadding: Theme.s4
    rightPadding: Theme.s7
    font.family: Theme.ui
    font.pixelSize: Theme.textMd

    contentItem: Text {
        text: combo.displayText
        color: combo.enabled ? Theme.cream : Theme.muted
        font: combo.font
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    indicator: Text {
        x: combo.width - width - Theme.s4
        y: (combo.height - height) / 2
        text: "▾"
        color: combo.enabled ? Theme.gold : Theme.muted
        font.pixelSize: Theme.textMd
    }

    background: Rectangle {
        color: combo.hovered || combo.popup.visible ? Theme.surfaceHigh : Theme.surface
        radius: Theme.panelRadius
        border.width: 1
        border.color: combo.popup.visible || combo.visualFocus ? Theme.gold : Theme.hairline
    }

    delegate: ItemDelegate {
        id: option
        required property int index
        readonly property bool chosen: combo.currentIndex === index
        width: ListView.view.width
        implicitHeight: Theme.touch
        leftPadding: Theme.s3
        rightPadding: Theme.s3
        highlighted: combo.highlightedIndex === index
        Accessible.name: combo.textAt(index)

        contentItem: RowLayout {
            spacing: Theme.s4
            Text {
                Layout.fillWidth: true
                text: combo.textAt(option.index)
                color: option.highlighted ? Theme.cream : Theme.creamDim
                font.family: Theme.ui
                font.pixelSize: Theme.textMd
                font.weight: option.chosen ? Font.DemiBold : Font.Normal
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }
            Text {
                Layout.preferredWidth: 14
                text: option.chosen ? "✓" : ""
                color: Theme.gold
                font.pixelSize: Theme.textMd
                font.bold: true
            }
        }

        background: Rectangle {
            radius: Theme.panelRadius - Theme.s1
            color: option.highlighted ? Qt.rgba(Theme.gold.r, Theme.gold.g, Theme.gold.b, 0.16)
                                      : "transparent"
        }
    }

    popup: Popup {
        y: combo.height + Theme.s1
        width: combo.width
        // Nunca fuera de la ventana; las listas largas se desplazan.
        margins: Theme.s2
        height: Math.min(implicitContentHeight + topPadding + bottomPadding, 320)
        padding: Theme.s1

        enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fast } }
        exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.fast } }

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: combo.popup.visible ? combo.delegateModel : null
            currentIndex: combo.highlightedIndex
            boundsBehavior: Flickable.StopAtBounds
            ScrollIndicator.vertical: ScrollIndicator {}
        }

        background: Rectangle {
            color: Theme.surfaceHigh
            radius: Theme.panelRadius
            border.width: 1
            border.color: Theme.hairlineStrong
        }
    }
}
