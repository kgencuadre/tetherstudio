import QtQuick
import QtQuick.Layouts
import TetherStudio

// Ajustes › Tipos de sesión: lista editable.
ColumnLayout {
    id: root
    spacing: Theme.s4
    readonly property var types: App.deal.catalog.sessionTypes
    function save(list) { App.setProfileValue("sessionTypes", list) }
    NeedsProfile {}
    SettingsCard {
        title: qsTr("Tipos")
        note: qsTr("Un paquete puede ofrecerse solo para algunos tipos (en «Paquetes y precios»).")
        enabled: App.activeProfileId.length > 0
        Repeater {
            model: root.types.length
            RowLayout {
                id: typeRow
                required property int index
                Layout.fillWidth: true
                HouseField {
                    Layout.fillWidth: true
                    text: root.types[typeRow.index] || ""
                    maximumLength: 80
                    Accessible.name: qsTr("Tipo de sesión %1").arg(typeRow.index + 1)
                    onEditingFinished: {
                        if (text === root.types[typeRow.index]) return
                        const list = root.types.slice()
                        list[typeRow.index] = text
                        root.save(list)
                    }
                }
                GoldButton {
                    text: qsTr("Quitar")
                    compact: true
                    onClicked: {
                        const list = root.types.slice()
                        list.splice(typeRow.index, 1)
                        newType.forceActiveFocus()  // esta fila desaparece
                        root.save(list)
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            HouseField {
                id: newType
                Layout.fillWidth: true
                placeholderText: qsTr("Nuevo tipo, p. ej. «Boda»")
                maximumLength: 80
                onAccepted: add.clicked()
                Accessible.name: qsTr("Nuevo tipo de sesión")
            }
            GoldButton {
                id: add
                text: qsTr("Añadir")
                compact: true
                enabled: newType.text.trim().length > 0
                onClicked: { root.save(root.types.concat([newType.text.trim()])); newType.text = "" }
            }
        }
    }
}
