import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
import TetherStudio

// Ajustes › Cámara y conexión.
ColumnLayout {
    id: root
    spacing: Theme.s4
    property bool wifiChosen: false
    readonly property int sourceKind: App.cameraSource.startsWith("folder:") ? 2
                                      : (App.cameraSource.startsWith("wifi:") || wifiChosen) ? 1 : 0
    FolderDialog {
        id: watchDialog
        title: qsTr("Carpeta que se vigila")
        onAccepted: App.cameraSource = "folder:" + decodeURIComponent(selectedFolder.toString().replace(/^file:\/\//, ""))
    }
    SettingsCard {
        title: qsTr("Conexión")
        Segmented {
            options: [qsTr("USB"), qsTr("Wi-Fi"), qsTr("Carpeta")]
            current: root.sourceKind
            opacity: App.demoMode ? 0.5 : 1
            onPicked: (i) => {
                root.wifiChosen = i === 1
                if (i === 0) App.cameraSource = "usb"
                else if (i === 2) watchDialog.open()
            }
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.muted
            font.pixelSize: Theme.textSm
            text: root.sourceKind === 0
                  ? qsTr("En la cámara: «PC Remote» por USB, tamaño de guardado en el PC «2M» y destino «PC+tarjeta» para guardar el RAW en la tarjeta.")
                  : root.sourceKind === 1
                    ? (App.cameraSource.startsWith("wifi:")
                       ? qsTr("%1 en %2. Para cambiarla, suéltala y elige otra en Inicio.").arg(App.wifiCameraName || qsTr("Cámara")).arg(App.cameraSource.substring(5))
                       : qsTr("Elige la cámara en Inicio: aparece en la lista cuando está encendida y en la misma Wi-Fi que este ordenador."))
                    : qsTr("Vigila %1: cada imagen nueva entra en la sesión.").arg(App.cameraSource.substring(7))
        }
        SwitchRow {
            label: qsTr("Conectar automáticamente")
            note: qsTr("Al abrir la app, conecta sola la cámara automática de este puesto (la marca «auto» en Mis cámaras). Vale para este equipo, no para el perfil. Si la app se cerró a mitad de una conexión, no reintenta sola.")
            checked: App.autoConnect
            onToggled: (on) => App.autoConnect = on
        }
    }
    SettingsCard {
        title: qsTr("Mis cámaras")
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.muted
            font.pixelSize: Theme.textSm
            text: qsTr("Las cámaras que este puesto ya usó. Solo una se conecta sola; las demás, con «+ Cámara» en la cabecera. Hasta 1 por USB y 3 por Wi-Fi a la vez. Para pasar una cámara al otro puesto, suéltala primero aquí. El prefijo del nombre de archivo se pone en el menú de cada cámara.")
        }
        Text {
            visible: knownList.count === 0
            text: qsTr("Todavía no hay cámaras: conecta una y aparecerá aquí.")
            color: Theme.creamDim
            font.pixelSize: Theme.textSm
        }
        Repeater {
            id: knownList
            model: App.cameraDeck.knownList.length
            delegate: RowLayout {
                id: camRow
                required property int index
                readonly property var modelData: App.cameraDeck.knownList[index]
                    || ({ name: "", state: "", source: "", kind: "", address: "", auto: false })
                Layout.fillWidth: true
                spacing: Theme.s3
                StatusDot { state: camRow.modelData.state }
                TextField {
                    Layout.fillWidth: true
                    text: camRow.modelData.name
                    color: Theme.cream
                    font.pixelSize: Theme.textSm
                    background: Rectangle { color: Theme.surfaceHigh; radius: Theme.radius }
                    Accessible.name: qsTr("Nombre de la cámara")
                    onEditingFinished: if (text !== camRow.modelData.name) App.cameraDeck.rename(camRow.modelData.source, text)
                }
                Text {
                    text: camRow.modelData.kind === "usb" ? qsTr("USB") : camRow.modelData.address
                    color: Theme.muted
                    font.pixelSize: Theme.textSm
                }
                GoldButton {
                    compact: true
                    primary: camRow.modelData.auto
                    text: camRow.modelData.auto ? qsTr("Automática ✓") : qsTr("Hacer automática")
                    onClicked: App.cameraDeck.setAuto(camRow.modelData.source, !camRow.modelData.auto)
                }
                GoldButton {
                    compact: true
                    text: camRow.modelData.state === "disconnected" ? qsTr("Conectar") : qsTr("Soltar")
                    onClicked: camRow.modelData.state === "disconnected"
                               ? App.cameraDeck.connectCamera(camRow.modelData.source)
                               : App.cameraDeck.release(camRow.modelData.source)
                }
                GoldButton {
                    compact: true
                    text: qsTr("Olvidar")
                    enabled: camRow.modelData.state === "disconnected"
                    onClicked: App.cameraDeck.forget(camRow.modelData.source)
                }
            }
        }
    }
    SettingsCard {
        title: qsTr("Demostración")
        SwitchRow {
            label: qsTr("Modo demostración")
            note: qsTr("Fotos de prueba cada 4 segundos, sin cámara. Para enseñar la app.")
            checked: App.demoMode
            onToggled: (on) => App.demoMode = on
        }
    }
}
