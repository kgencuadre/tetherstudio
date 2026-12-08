import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Aviso de la galería: bandeja «Sin sesión». Las fotos sin guardar las avisa StorageAlert.
Rectangle {
    Layout.fillWidth: true
    Layout.preferredHeight: visible ? 40 : 0
    visible: App.inboxCount > 0
    color: Theme.surface
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.hairline }
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.s5
        anchors.rightMargin: Theme.s5
        spacing: Theme.s4
        Text {
            Layout.fillWidth: true
            color: Theme.creamDim
            font.pixelSize: Theme.textSm
            elide: Text.ElideRight
            text: qsTr("Hay %1 fotos que llegaron sin sesión abierta.").arg(App.inboxCount)
        }
        GoldButton {
            text: qsTr("Importar a esta sesión")
            compact: true
            onClicked: App.importInbox()
        }
    }
}
