import QtQuick
import TetherStudio

// Punto de estado de la cámara, con latido suave mientras conecta.
Rectangle {
    id: dot
    property string state: "disconnected"
    width: 8
    height: 8
    radius: 4
    color: state === "connected" ? Theme.ok
         : state === "disconnected" ? Theme.muted : Theme.warn

    SequentialAnimation on opacity {
        running: !Theme.still && (dot.state === "connecting" || dot.state === "reconnecting"
                                  || dot.state === "unresponsive")
        loops: Animation.Infinite
        alwaysRunToEnd: true
        NumberAnimation { to: 0.3; duration: 600; easing.type: Easing.InOutSine }
        NumberAnimation { to: 1; duration: 600; easing.type: Easing.InOutSine }
    }
}
