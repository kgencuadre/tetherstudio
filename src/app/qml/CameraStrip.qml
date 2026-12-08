import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Cámaras en la cabecera de la sesión: una pastilla por cámara conectada y
// «+ Cámara». Es el único sitio de la sesión donde se dice cómo está la cámara.
RowLayout {
    id: strip
    spacing: Theme.s2
    readonly property var deck: App.cameraDeck
    /// Con el candado del cliente no se tocan las cámaras.
    property bool locked: false

    RowLayout {
        visible: strip.deck.cameras.length === 0
        spacing: Theme.s2
        StatusDot { state: App.cameraState }
        Text {
            text: qsTr("Sin cámara")
            color: Theme.muted
            font.pixelSize: Theme.textSm
        }
    }

    Repeater {
        model: strip.deck.cameras.length
        delegate: Rectangle {
            id: pill
            required property int index
            readonly property var modelData: strip.deck.cameras[index]
                || ({ name: "", state: "", source: "", kind: "", address: "",
                      shooter: false, auto: false })
            readonly property string stateText:
                modelData.state === "connected" ? qsTr("conectada")
                : modelData.state === "unresponsive" ? qsTr("no responde")
                : modelData.state === "reconnecting" ? qsTr("reintentando")
                : modelData.state === "connecting" ? qsTr("conectando") : qsTr("sin conexión")
            implicitHeight: Theme.touchSm
            implicitWidth: pillRow.implicitWidth + Theme.s4 * 2
            radius: height / 2
            color: pillArea.containsMouse ? Theme.surfaceHigh : Theme.surface
            border.width: 1
            border.color: modelData.shooter && strip.deck.cameras.length > 1 ? Theme.hairlineStrong : Theme.hairline

            RowLayout {
                id: pillRow
                anchors.centerIn: parent
                spacing: Theme.s2
                StatusDot { state: pill.modelData.state }
                Text {
                    text: pill.modelData.name
                    color: Theme.cream
                    font.pixelSize: Theme.textMd
                    elide: Text.ElideRight
                    Layout.maximumWidth: 160
                }
                Text {
                    // Solo cuando algo no va bien: conectada ya lo dice el punto.
                    visible: pill.modelData.state !== "connected"
                    text: pill.stateText
                    color: Theme.warn
                    font.pixelSize: Theme.textXs
                }
                Text {
                    objectName: "cameraClockSkew"
                    // Su reloj se aleja más de 10 s del equipo: las fotos llevarán otra hora.
                    visible: (pill.modelData.clockSkew || 0) !== 0
                    text: qsTr("Hora de la cámara: %1%2 s")
                          .arg(pill.modelData.clockSkew > 0 ? "+" : "").arg(pill.modelData.clockSkew)
                    color: Theme.warn
                    font.pixelSize: Theme.textXs
                }
                Text {
                    objectName: "cameraBattery"
                    // Solo si la cámara la da; en aviso por debajo del 15 %.
                    visible: (pill.modelData.battery ?? -1) >= 0
                    text: qsTr("Batería %1 %").arg(pill.modelData.battery)
                    color: pill.modelData.lowBattery ? Theme.warn : Theme.muted
                    font.pixelSize: Theme.textXs
                    font.features: { "tnum": 1 }
                }
                Text {
                    objectName: "cameraShotsLeft"
                    // Disparos que caben en la tarjeta; en aviso cuando queda poco.
                    visible: (pill.modelData.shotsLeft ?? -1) >= 0
                    text: qsTr("%1 fotos").arg(pill.modelData.shotsLeft)
                    color: pill.modelData.cardFull ? Theme.warn : Theme.muted
                    font.pixelSize: Theme.textXs
                    font.features: { "tnum": 1 }
                }
                Text {
                    // Con varias cámaras se marca la que dispara desde el ordenador.
                    visible: pill.modelData.shooter && strip.deck.cameras.length > 1
                    text: "◎"
                    color: Theme.gold
                    font.pixelSize: Theme.textSm
                }
                Text {
                    visible: pill.modelData.auto
                    text: qsTr("auto")
                    color: Theme.muted
                    font.pixelSize: Theme.textXs
                }
            }
            MouseArea {
                id: pillArea
                anchors.fill: parent
                hoverEnabled: true
                enabled: !strip.locked
                cursorShape: Qt.PointingHandCursor
                onClicked: pillMenu.open()
            }
            activeFocusOnTab: !strip.locked
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Cámara %1: %2").arg(modelData.name).arg(stateText)
            Accessible.onPressAction: pillMenu.open()
            Keys.onReturnPressed: pillMenu.open()
            Keys.onEnterPressed: pillMenu.open()
            Keys.onSpacePressed: pillMenu.open()
            FocusRing { visible: pill.activeFocus }

            CameraMenu {
                id: pillMenu
                camera: pill.modelData
                y: pill.height + Theme.s1
            }
        }
    }

    AddCameraButton { enabled: !strip.locked }
}
