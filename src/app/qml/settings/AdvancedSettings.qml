import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
import TetherStudio

// Ajustes › Avanzado.
ColumnLayout {
    spacing: Theme.s4
    FolderDialog {
        id: rootDialog
        title: qsTr("Carpeta de sesiones")
        onAccepted: App.sessionsRoot = selectedFolder
    }
    SettingsCard {
        title: qsTr("Carpeta de sesiones")
        RowLayout {
            Layout.fillWidth: true
            Text {
                Layout.fillWidth: true
                text: App.sessionsRoot
                color: Theme.cream
                font.pixelSize: Theme.textSm
                elide: Text.ElideMiddle
            }
            GoldButton { text: qsTr("Cambiar…"); compact: true; onClicked: rootDialog.open() }
        }
        Text {
            visible: !App.sessionsRootWritable
            Layout.fillWidth: true
            text: Qt.platform.os === "windows"
                  ? qsTr("No se puede guardar en esta carpeta. Elige otra, o en Seguridad de Windows → Protección antivirus → Administrar la protección contra ransomware → Permitir una aplicación, agrega TetherStudio.exe.")
                  : qsTr("No se puede guardar en esta carpeta. Elige otra o revisa sus permisos.")
            color: Theme.error
            font.pixelSize: Theme.textSm
            wrapMode: Text.WordWrap
        }
        SwitchRow {
            label: qsTr("Mostrar sesiones de todos los perfiles")
            note: qsTr("Si está apagado, Inicio esconde las sesiones creadas con otro perfil de este equipo. Las de versiones anteriores, sin perfil, se ven siempre. Vale para este equipo.")
            checked: App.showAllProfiles
            onToggled: (on) => App.showAllProfiles = on
        }
    }
    SettingsCard {
        title: qsTr("Accesibilidad")
        SwitchRow {
            label: qsTr("Reducir movimiento")
            note: qsTr("Sin fundidos ni movimientos en el mosaico y las tarjetas.")
            checked: App.reduceMotion
            onToggled: (on) => App.reduceMotion = on
        }
    }
    SettingsCard {
        title: qsTr("Diagnóstico")
        note: qsTr("Sin nombres de clientes ni rutas personales.")
        RowLayout {
            spacing: Theme.s3
            GoldButton {
                text: qsTr("Exportar diagnóstico")
                compact: true
                onClicked: {
                    const path = App.exportDiagnostics()
                    done.text = path.length ? qsTr("Guardado en el Escritorio") : ""
                    if (path.length) App.revealFile(path)
                }
            }
            Text { id: done; color: Theme.ok; font.pixelSize: Theme.textXs }
        }
    }
}
