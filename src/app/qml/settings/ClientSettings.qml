import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Ajustes › Modo cliente: PIN de 4 dígitos (se escribe dos veces), cambiarlo
// pidiendo el actual, «Olvidé el PIN» y si se puede exportar con el candado.
ColumnLayout {
    id: root
    spacing: Theme.s4
    property string status: ""

    component PinField: HouseField {
        Layout.preferredWidth: 140
        echoMode: TextInput.Password
        maximumLength: 4
        inputMethodHints: Qt.ImhDigitsOnly
        validator: RegularExpressionValidator { regularExpression: /[0-9]{0,4}/ }
        horizontalAlignment: Text.AlignHCenter
        font.pixelSize: Theme.textLg
        // Separados solo los puntos del PIN, no la pista.
        font.letterSpacing: length > 0 ? 6 : 0
    }

    NeedsProfile {}
    SettingsCard {
        visible: !App.client.enabled
        enabled: App.activeProfileId.length > 0
        title: qsTr("Activar el modo cliente")
        note: qsTr("Con el candado (en «Selección», botón 🔓 o tecla L) la galería queda a pantalla completa y no se puede borrar, terminar la sesión, exportar ni cerrar la app. Para salir, el PIN.")
        RowLayout {
            spacing: Theme.s3
            PinField { id: newPin; placeholderText: qsTr("PIN"); Accessible.name: qsTr("PIN nuevo") }
            PinField { id: newPin2; placeholderText: qsTr("Otra vez"); Accessible.name: qsTr("Repite el PIN") }
            GoldButton {
                text: qsTr("Activar")
                primary: true
                compact: true
                enabled: newPin.text.length === 4 && newPin2.text.length === 4
                onClicked: {
                    root.status = App.client.enable(newPin.text, newPin2.text) ? "" : qsTr("Los dos PIN no coinciden")
                    newPin.text = ""; newPin2.text = ""
                }
            }
        }
    }
    SettingsCard {
        visible: App.client.enabled
        title: qsTr("Modo cliente activo")
        note: qsTr("Pon el candado en «Selección» con el botón 🔓 o la tecla L.")
        SwitchRow {
            label: qsTr("Permitir exportar con el candado")
            checked: App.client.exportAllowed
            onToggled: (on) => App.client.exportAllowed = on
        }
        Label { text: qsTr("Cambiar PIN"); color: Theme.creamDim; font.pixelSize: Theme.textSm }
        RowLayout {
            spacing: Theme.s3
            PinField { id: current; placeholderText: qsTr("Actual"); Accessible.name: qsTr("PIN actual") }
            PinField { id: changed; placeholderText: qsTr("Nuevo"); Accessible.name: qsTr("PIN nuevo") }
            PinField { id: changed2; placeholderText: qsTr("Otra vez"); Accessible.name: qsTr("Repite el PIN nuevo") }
            GoldButton {
                text: qsTr("Cambiar")
                compact: true
                enabled: current.text.length === 4 && changed.text.length === 4 && changed2.text.length === 4
                onClicked: {
                    root.status = App.client.changePin(current.text, changed.text, changed2.text)
                                  ? qsTr("PIN cambiado ✓") : qsTr("El PIN actual no es correcto o los nuevos no coinciden")
                    current.text = ""; changed.text = ""; changed2.text = ""
                }
            }
        }
        GoldButton {
            text: qsTr("Olvidé el PIN")
            compact: true
            onClicked: { App.client.forgetPin(); root.status = qsTr("PIN borrado: el modo cliente quedó apagado") }
        }
    }
    Text { text: root.status; visible: text.length > 0; color: root.status.endsWith("✓") ? Theme.ok : Theme.warn; font.pixelSize: Theme.textSm }
}
