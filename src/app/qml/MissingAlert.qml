import QtQuick
import QtQuick.Layouts
import TetherStudio

// Aviso grande, encima de cualquier pantalla: tras un corte, la cámara numeró
// fotos que no llegaron y quedaron en la tarjeta (P053, hallazgo 3). Se queda
// hasta «Entendido»; la sesión lo guarda anotado.
Rectangle {
    id: alert
    objectName: "missingAlert"
    // Si también está el aviso de disco, este va debajo.
    property Item above: null
    visible: App.missingNotice.length > 0
    z: 1000
    anchors.horizontalCenter: parent.horizontalCenter
    anchors.top: above && above.visible ? above.bottom : parent.top
    anchors.topMargin: above && above.visible ? Theme.s3 : Theme.s7 + Theme.s5
    width: Math.min(parent.width - 2 * Theme.s6, 620)
    height: body.implicitHeight + 2 * Theme.s4
    radius: Theme.panelRadius
    color: Theme.surfaceHigh
    border.width: 2
    border.color: Theme.warn

    RowLayout {
        id: body
        anchors.fill: parent
        anchors.margins: Theme.s4
        spacing: Theme.s4
        Rectangle {
            Layout.alignment: Qt.AlignTop
            Layout.preferredWidth: 14
            Layout.preferredHeight: 14
            Layout.topMargin: 4
            radius: 7
            color: Theme.warn
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.s1
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.cream
                font.pixelSize: Theme.textLg
                font.bold: true
                text: App.missingNotice
                textFormat: Text.PlainText
            }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.creamDim
                font.pixelSize: Theme.textMd
                text: qsTr("Se dispararon sin conexión. Cópialas de la tarjeta al terminar la sesión.")
            }
        }
        GoldButton {
            Layout.alignment: Qt.AlignVCenter
            text: qsTr("Entendido")
            onClicked: App.dismissMissing()
        }
    }
}
