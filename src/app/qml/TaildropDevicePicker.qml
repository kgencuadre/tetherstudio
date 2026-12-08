import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Equipos de la red Tailscale a los que enviar la lista: conectados primero, Mac
// antes que el resto. Al elegir uno se envía `payload`.
Popup {
    id: devicePicker
    /// Texto que se envía al equipo elegido.
    property string payload

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 420
    modal: true
    focus: true
    padding: Theme.s5
    onOpened: App.taildrop.listDevices()
    Overlay.modal: Rectangle { color: Theme.scrim }
    background: Rectangle {
        color: Theme.surfaceHigh
        radius: Theme.radius + 4
        border.width: 1
        border.color: Theme.hairlineStrong
    }
    contentItem: ColumnLayout {
        spacing: Theme.s3
        Text {
            text: qsTr("¿A qué equipo se envía?")
            color: Theme.cream
            font.family: Theme.display
            font.pixelSize: Theme.titleSm
        }
        Text {
            Layout.fillWidth: true
            visible: App.taildrop.state === "missing" || App.taildrop.state === "error"
                     || (App.taildrop.state === "" && App.taildrop.devices.length === 0)
            text: App.taildrop.state === "missing"
                  ? qsTr("Tailscale no está instalado en este equipo. Instálalo y entra en la red del estudio.")
                  : App.taildrop.state === "error" ? App.taildrop.detail
                  : qsTr("No hay otros equipos en la red Tailscale.")
            color: Theme.warn
            wrapMode: Text.WordWrap
            font.pixelSize: Theme.textSm
        }
        Text {
            visible: App.taildrop.state === "listing"
            text: qsTr("Buscando equipos…")
            color: Theme.creamDim
            font.pixelSize: Theme.textSm
        }
        Repeater {
            model: App.taildrop.devices
            Rectangle {
                id: row
                required property var modelData
                Layout.fillWidth: true
                implicitHeight: 48
                radius: Theme.radius
                color: pick.hovered ? Theme.surface : "transparent"
                border.width: 1
                border.color: modelData.name === App.taildrop.device ? Theme.gold : Theme.hairline
                HoverHandler { id: pick }
                KeyTap {
                    Accessible.name: qsTr("Enviar a %1").arg(row.modelData.label)
                    onActivated: {
                        if (App.taildrop.setDevice(row.modelData.name)) {
                            devicePicker.close()
                            App.taildrop.send(devicePicker.payload, App.sessionName)
                        }
                    }
                }
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: Theme.s3
                    spacing: Theme.s3
                    Rectangle {
                        width: 8; height: 8; radius: 4
                        color: row.modelData.online ? Theme.ok : Theme.muted
                    }
                    Text {
                        Layout.fillWidth: true
                        text: row.modelData.label
                        textFormat: Text.PlainText
                        color: Theme.cream
                        font.pixelSize: Theme.textMd
                        elide: Text.ElideRight
                    }
                    Text {
                        text: (row.modelData.os || "") + (row.modelData.online ? "" : qsTr(" · apagado"))
                        textFormat: Text.PlainText
                        color: Theme.muted
                        font.pixelSize: Theme.textXs
                    }
                }
            }
        }
        GoldButton {
            Layout.alignment: Qt.AlignRight
            text: qsTr("Cancelar")
            compact: true
            onClicked: devicePicker.close()
        }
    }
}
