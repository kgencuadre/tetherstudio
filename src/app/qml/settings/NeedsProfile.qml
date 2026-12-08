import QtQuick
import QtQuick.Layouts
import TetherStudio

// Aviso en las páginas que se guardan en el perfil cuando no hay ninguno.
Rectangle {
    Layout.fillWidth: true
    visible: App.activeProfileId.length === 0
    implicitHeight: visible ? row.implicitHeight + Theme.s4 * 2 : 0
    radius: Theme.radius
    color: Qt.rgba(0.96, 0.76, 0.35, 0.12)
    border.width: 1
    border.color: Qt.rgba(0.96, 0.76, 0.35, 0.4)
    RowLayout {
        id: row
        anchors.fill: parent
        anchors.margins: Theme.s4
        spacing: Theme.s3
        Text {
            Layout.fillWidth: true
            text: qsTr("Estos ajustes se guardan en un perfil de estudio. Crea uno para cambiarlos.")
            color: Theme.warn
            font.pixelSize: Theme.textSm
            wrapMode: Text.WordWrap
        }
        GoldButton { text: qsTr("Nuevo perfil"); compact: true; onClicked: App.newProfile("") }
    }
}
