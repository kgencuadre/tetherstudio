import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Teclado numérico grande para salir del modo cliente: dedo, ratón o teclas.
// Tres fallos → 30 s de espera. Esc lo cierra sin desbloquear.
Rectangle {
    id: pad
    color: Qt.rgba(0, 0, 0, 0.86)
    visible: false
    focus: visible
    property string entered: ""
    property string error: ""
    readonly property int wait: App.client.waitSeconds

    function open() { entered = ""; error = ""; visible = true; forceActiveFocus() }
    function close() { visible = false; entered = "" }
    function press(d) {
        if (wait > 0 || entered.length >= 4) return
        entered += d
        if (entered.length === 4) {
            const r = App.client.unlock(entered)
            if (r === "ok") close()
            else { error = r === "wait" ? "" : qsTr("PIN incorrecto"); entered = "" }
        }
    }
    Keys.onPressed: (e) => {
        if (e.key >= Qt.Key_0 && e.key <= Qt.Key_9) press(String(e.key - Qt.Key_0))
        else if (e.key === Qt.Key_Backspace) entered = entered.slice(0, -1)
        else if (e.key === Qt.Key_Escape) close()
        else return
        e.accepted = true
    }
    MouseArea { anchors.fill: parent }  // no deja tocar lo de detrás

    ColumnLayout {
        anchors.centerIn: parent
        spacing: Theme.s5
        Text {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("PIN para salir del modo cliente")
            color: Theme.cream
            font.family: Theme.display
            font.pixelSize: Theme.titleSm
        }
        Row {
            Layout.alignment: Qt.AlignHCenter
            spacing: Theme.s4
            Repeater {
                model: 4
                Rectangle {
                    required property int index
                    width: 18; height: 18; radius: 9
                    color: index < pad.entered.length ? Theme.gold : "transparent"
                    border.width: 2
                    border.color: Theme.gold
                }
            }
        }
        Text {
            Layout.alignment: Qt.AlignHCenter
            text: pad.wait > 0 ? qsTr("Demasiados intentos. Espera %1 s").arg(pad.wait) : pad.error
            color: Theme.warn
            font.pixelSize: Theme.textMd
            Layout.preferredHeight: 22
        }
        GridLayout {
            Layout.alignment: Qt.AlignHCenter
            columns: 3
            columnSpacing: Theme.s4
            rowSpacing: Theme.s4
            Repeater {
                model: ["1", "2", "3", "4", "5", "6", "7", "8", "9", "←", "0", "✕"]
                RoundButton {
                    required property string modelData
                    implicitWidth: 84
                    implicitHeight: 84
                    enabled: pad.wait === 0 || modelData === "✕"
                    focusPolicy: Qt.NoFocus
                    Accessible.name: modelData === "←" ? qsTr("Borrar") : modelData === "✕" ? qsTr("Cancelar") : modelData
                    contentItem: Text {
                        text: parent.modelData
                        color: Theme.cream
                        font.pixelSize: 30
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: width / 2
                        color: parent.down ? Theme.surfaceHigh : Theme.surface
                        border.width: 1
                        border.color: Theme.hairlineStrong
                        opacity: parent.enabled ? 1 : 0.4
                    }
                    onClicked: {
                        if (modelData === "←") pad.entered = pad.entered.slice(0, -1)
                        else if (modelData === "✕") pad.close()
                        else pad.press(modelData)
                    }
                }
            }
        }
    }
}
