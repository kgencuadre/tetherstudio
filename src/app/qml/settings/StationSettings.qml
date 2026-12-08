import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Ajustes › Este equipo: nombre y color con que los otros puestos del estudio lo
// reconocen, compartir con el estudio, conectar un móvil, la clave común y los
// otros equipos.
// Valen para este equipo, con o sin perfil.
ColumnLayout {
    spacing: Theme.s4
    SettingsCard {
        title: qsTr("Nombre del equipo")
        note: qsTr("Así lo verán los otros puestos del estudio. Por defecto, el nombre del sistema.")
        HouseField {
            id: nameField
            objectName: "stationName"
            Layout.fillWidth: true
            text: App.station.name
            maximumLength: 40
            Accessible.name: qsTr("Nombre del equipo")
            onEditingFinished: {
                App.station.name = text
                text = Qt.binding(() => App.station.name)  // vacío vuelve al guardado
            }
        }
    }
    SettingsCard {
        title: qsTr("Color del equipo")
        note: qsTr("Marca de este puesto en la cabecera y en las sesiones de los otros.")
        Flow {
            Layout.fillWidth: true
            spacing: Theme.s2
            Repeater {
                model: App.accentPalette()
                Rectangle {
                    required property var modelData
                    readonly property bool chosen: Qt.colorEqual(modelData.color, App.station.color)
                    width: Theme.touchSm; height: Theme.touchSm; radius: width / 2
                    color: modelData.color
                    border.width: chosen ? 3 : 1
                    border.color: chosen ? Theme.cream : Theme.hairline
                    ToolTip.visible: stationHover.hovered
                    ToolTip.text: modelData.name
                    HoverHandler { id: stationHover }
                    KeyTap {
                        Accessible.role: Accessible.RadioButton
                        Accessible.name: parent.modelData.name
                        Accessible.checked: parent.chosen
                        onActivated: App.station.color = parent.modelData.color.toString()
                    }
                }
            }
        }
    }
    SettingsCard {
        title: qsTr("Identificador")
        note: qsTr("Fijo: firma los cambios de las sesiones hechos en este equipo.")
        Text {
            Layout.fillWidth: true
            text: App.station.stationId
            color: Theme.muted
            font.family: "monospace"
            font.pixelSize: Theme.textSm
            wrapMode: Text.WrapAnywhere
        }
    }
    SettingsCard {
        title: qsTr("Estudio")
        note: qsTr("Los equipos del estudio se hablan por Tailscale; nada queda abierto a internet.")
        SwitchRow {
            objectName: "studioSharing"
            label: qsTr("Compartir con el estudio")
            note: App.station.shareState === "on" ? qsTr("Los otros puestos ven las sesiones de este.")
                : App.station.shareState === "off" ? qsTr("Apagado: este equipo no ofrece ni ve sesiones.")
                : App.station.shareDetail
            checked: App.station.sharing
            onToggled: on => App.station.sharing = on
        }
    }
    SettingsCard {
        id: mobileCard
        // Abierto de entrada en la captura de prueba.
        property bool open: startPage === "settings-station-mobile"
        visible: App.station.sharing
        title: qsTr("Conectar un móvil")
        note: qsTr("Abre Selección en el móvil y escanea el código. El móvil necesita Tailscale en la misma red.")
        GoldButton {
            objectName: "mobileConnect"
            text: mobileCard.open ? qsTr("Ocultar el código") : qsTr("Conectar un móvil")
            compact: true
            onClicked: mobileCard.open = !mobileCard.open
        }
        Text {
            visible: mobileCard.open && App.station.mobileLink.length === 0
            Layout.fillWidth: true
            text: qsTr("Esperando a Tailscale para saber la dirección de este equipo…")
            color: Theme.muted
            font.pixelSize: Theme.textSm
            wrapMode: Text.WordWrap
        }
        Image {
            objectName: "mobileQr"
            visible: mobileCard.open && App.station.mobileQr.length > 0
            source: App.station.mobileQr
            Layout.preferredWidth: 240
            Layout.preferredHeight: 240
            fillMode: Image.PreserveAspectFit
            smooth: false  // módulos nítidos
            Accessible.role: Accessible.Graphic
            Accessible.name: qsTr("Código QR para conectar un móvil")
        }
        Text {
            visible: mobileCard.open && App.station.mobileLink.length > 0
            Layout.fillWidth: true
            text: qsTr("O escríbelo a mano en el móvil:")
            color: Theme.muted
            font.pixelSize: Theme.textXs
        }
        Text {
            objectName: "mobileLinkText"
            visible: mobileCard.open && App.station.mobileLink.length > 0
            Layout.fillWidth: true
            text: App.station.mobileLink
            textFormat: Text.PlainText
            color: Theme.cream
            font.family: "monospace"
            font.pixelSize: Theme.textSm
            wrapMode: Text.WrapAnywhere
        }
        GoldButton {
            visible: mobileCard.open && App.station.mobileLink.length > 0
            text: qsTr("Copiar el enlace")
            compact: true
            onClicked: App.copyText(App.station.mobileLink)
        }
    }
    SettingsCard {
        title: qsTr("Clave del estudio")
        note: qsTr("La misma en todos los puestos: cópiala aquí y pégala en los demás.")
        Text {
            objectName: "studioKey"
            Layout.fillWidth: true
            text: App.station.studioKey
            color: Theme.cream
            font.family: "monospace"
            font.pixelSize: Theme.textSm
            wrapMode: Text.WrapAnywhere
        }
        RowLayout {
            spacing: Theme.s2
            GoldButton {
                text: qsTr("Copiar")
                compact: true
                onClicked: App.copyText(App.station.studioKey)
            }
            HouseField {
                id: pasteField
                objectName: "studioKeyPaste"
                Layout.fillWidth: true
                placeholderText: qsTr("Pegar la clave de otro puesto")
                Accessible.name: qsTr("Pegar la clave de otro puesto")
            }
            GoldButton {
                text: qsTr("Usar")
                compact: true
                enabled: pasteField.text.length > 0
                onClicked: {
                    keyError.visible = !App.station.pasteKey(pasteField.text)
                    if (!keyError.visible) pasteField.text = ""
                }
            }
        }
        Text {
            id: keyError
            visible: false
            Layout.fillWidth: true
            text: qsTr("Eso no es una clave del estudio.")
            color: Theme.warn
            font.pixelSize: Theme.textXs
        }
    }
    SettingsCard {
        visible: App.station.sharing
        title: qsTr("Equipos del estudio")
        note: qsTr("Se consultan cada 10 segundos.")
        Text {
            visible: App.station.peers.length === 0
            text: qsTr("No hay otros equipos en Tailscale.")
            color: Theme.muted
            font.pixelSize: Theme.textSm
        }
        Repeater {
            model: App.station.peers
            RowLayout {
                id: peerRow
                required property var modelData
                Layout.fillWidth: true
                spacing: Theme.s2
                StatusDot { state: peerRow.modelData.online ? "connected" : "disconnected" }
                Rectangle {
                    visible: peerRow.modelData.color.length > 0
                    width: 10; height: 10; radius: 5
                    color: peerRow.modelData.color || "transparent"
                }
                Label {
                    text: peerRow.modelData.name
                    textFormat: Text.PlainText  // viene de otro puesto
                    color: Theme.cream
                    font.pixelSize: Theme.textMd
                }
                Text {
                    Layout.fillWidth: true
                    text: peerRow.modelData.online ? qsTr("En línea") : (peerRow.modelData.detail || qsTr("Apagado"))
                    textFormat: Text.PlainText
                    color: Theme.muted
                    font.pixelSize: Theme.textXs
                    elide: Text.ElideRight
                }
            }
        }
    }
}
