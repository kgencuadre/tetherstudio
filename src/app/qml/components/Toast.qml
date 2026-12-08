import QtQuick
import TetherStudio

// Aviso de 1 segundo tras valorar o elegir. Centrado, no se puede tocar ni mover
// (deja pasar los clics) y cada aviso reemplaza al anterior.
Item {
    id: toast
    anchors.fill: parent
    z: 1000
    enabled: false  // los clics pasan a lo de debajo

    readonly property int duration: 1000

    function show(text) {
        label.text = text
        box.opacity = 1
        timer.restart()
    }

    Timer { id: timer; interval: toast.duration; onTriggered: box.opacity = 0 }

    Rectangle {
        id: box
        anchors.centerIn: parent
        width: Math.min(toast.width - 64, label.implicitWidth + Theme.s6 * 2)
        height: label.implicitHeight + Theme.s4 * 2
        radius: Theme.radius + 4
        color: Qt.rgba(0.08, 0.08, 0.09, 0.92)
        border.width: 1
        border.color: Theme.hairlineStrong
        opacity: 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Theme.fast } }
        Accessible.role: Accessible.AlertMessage
        Accessible.name: label.text

        Text {
            id: label
            anchors.centerIn: parent
            width: Math.min(implicitWidth, toast.width - 64 - Theme.s6 * 2)
            color: Theme.cream
            font.pixelSize: Theme.textLg + 3
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
        }
    }
}
