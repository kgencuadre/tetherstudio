import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Ajustes › Anticipos y maquillaje.
ColumnLayout {
    id: root
    spacing: Theme.s4
    readonly property var catalog: App.deal.catalog
    readonly property var amounts: catalog.advances.map(a => a.amount)
    NeedsProfile {}
    SettingsCard {
        title: qsTr("Anticipos ofrecidos")
        note: qsTr("Al crear una sesión se elige uno de estos, «Todo el paquete» u «Otro monto…».")
        enabled: App.activeProfileId.length > 0
        Flow {
            Layout.fillWidth: true
            spacing: Theme.s2
            Repeater {
                model: root.catalog.advances.length
                GoldButton {
                    required property int index
                    readonly property var advance: root.catalog.advances[index] || ({ text: "" })
                    text: advance.text + "  ✕"
                    compact: true
                    Accessible.name: qsTr("Quitar el anticipo de %1").arg(advance.text)
                    onClicked: {
                        const l = root.amounts.slice()
                        l.splice(index, 1)
                        newAmount.forceActiveFocus()  // este botón desaparece
                        App.setProfileValue("advances", l)
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            AmountField { id: newAmount; Layout.fillWidth: true; placeholderText: qsTr("Monto, p. ej. 25000") }
            GoldButton {
                text: qsTr("Añadir")
                compact: true
                enabled: newAmount.amount > 0
                onClicked: {
                    App.setProfileValue("advances", root.amounts.concat([newAmount.amount]).sort((a, b) => a - b))
                    newAmount.text = ""
                }
            }
        }
    }
    SettingsCard {
        title: qsTr("Maquillaje")
        enabled: App.activeProfileId.length > 0
        SwitchRow {
            label: qsTr("Ofrecer maquillaje")
            note: qsTr("En la sesión: sin maquillaje, pagado o por pagar.")
            checked: root.catalog.makeupEnabled
            onToggled: (on) => App.setProfileValue("makeupEnabled", on)
        }
        RowLayout {
            visible: root.catalog.makeupEnabled
            Label { text: qsTr("Precio"); color: Theme.creamDim; font.pixelSize: Theme.textSm }
            AmountField {
                Layout.preferredWidth: 200
                text: root.catalog.makeupPrice > 0 ? String(root.catalog.makeupPrice) : ""
                onEditingFinished: App.setProfileValue("makeupPrice", amount)
            }
            Label { text: root.catalog.makeupText; color: Theme.cream; font.pixelSize: Theme.textSm }
        }
    }
}
