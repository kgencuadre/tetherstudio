import QtQuick
import QtQuick.Layouts
import TetherStudio

// Aviso de unos segundos, encima de cualquier pantalla: un móvil eligió o calificó
// fotos de la sesión abierta (P019 de Selección). La galería ya se puso al día sola.
Rectangle {
    id: alert
    objectName: "deviceAlert"
    // Si hay otro aviso grande, este va debajo.
    property Item above: null
    visible: App.deviceNotice.length > 0
    z: 1000
    anchors.horizontalCenter: parent.horizontalCenter
    anchors.top: above && above.visible ? above.bottom : parent.top
    anchors.topMargin: above && above.visible ? Theme.s3 : Theme.s7 + Theme.s5
    width: Math.min(parent.width - 2 * Theme.s6, 620)
    height: body.implicitHeight + 2 * Theme.s4
    radius: Theme.panelRadius
    color: Theme.surfaceHigh
    border.width: 2
    border.color: Theme.ok
    Accessible.role: Accessible.AlertMessage
    Accessible.name: App.deviceNotice

    RowLayout {
        id: body
        anchors.fill: parent
        anchors.margins: Theme.s4
        spacing: Theme.s4
        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredWidth: 14
            Layout.preferredHeight: 14
            radius: 7
            color: Theme.ok
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.cream
            font.pixelSize: Theme.textLg
            font.bold: true
            text: App.deviceNotice
            textFormat: Text.PlainText
        }
    }
}
