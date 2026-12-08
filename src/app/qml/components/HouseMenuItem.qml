import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Opción de HouseMenu. `heading` = rótulo que no se pulsa (nombre de la cámara,
// una nota); `checkable` deja a la derecha la marca de lo activado.
MenuItem {
    id: item
    property bool heading: false

    enabled: !heading
    implicitHeight: heading ? 32 : Theme.touch
    leftPadding: Theme.s3
    rightPadding: Theme.s3
    spacing: Theme.s4
    indicator: null
    arrow: null

    contentItem: RowLayout {
        spacing: item.spacing
        Text {
            Layout.fillWidth: true
            text: item.text
            textFormat: Text.PlainText  // nombres de puestos y perfiles, no formato
            color: item.heading || !item.enabled ? Theme.muted
                   : item.highlighted ? Theme.cream : Theme.creamDim
            font.family: Theme.ui
            font.pixelSize: item.heading ? Theme.textSm : Theme.textMd
            font.weight: item.checked ? Font.DemiBold : Font.Normal
            elide: Text.ElideRight
        }
        Text {
            visible: item.checkable
            Layout.preferredWidth: 14
            text: item.checked ? "✓" : ""
            color: Theme.gold
            font.pixelSize: Theme.textMd
            font.bold: true
        }
    }

    background: Rectangle {
        radius: Theme.panelRadius - Theme.s1
        color: item.highlighted && item.enabled ? Qt.rgba(Theme.gold.r, Theme.gold.g, Theme.gold.b, 0.16)
                                                : "transparent"
    }
}
