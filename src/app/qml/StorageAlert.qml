import QtQuick
import QtQuick.Layouts
import TetherStudio

// Aviso grande, encima de cualquier pantalla (galería, visor, Inicio): hay fotos
// que el disco no acepta (P053: la franja de la galería pasaba desapercibida) y,
// al guardarse, «hay espacio otra vez» durante unos segundos.
Rectangle {
    id: alert
    objectName: "storageAlert"
    readonly property bool waiting: App.pendingPhotos > 0
    readonly property bool recovered: !waiting && App.pendingRecovered
    visible: waiting || recovered
    z: 1000
    anchors.horizontalCenter: parent.horizontalCenter
    anchors.top: parent.top
    anchors.topMargin: Theme.s7 + Theme.s5
    width: Math.min(parent.width - 2 * Theme.s6, 620)
    height: body.implicitHeight + 2 * Theme.s4
    radius: Theme.panelRadius
    color: Theme.surfaceHigh
    border.width: 2
    border.color: waiting ? Theme.warn : Theme.ok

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
            color: alert.border.color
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
                text: alert.waiting
                      ? (App.pendingPhotos === 1 ? qsTr("1 foto sin guardar")
                                                 : qsTr("%1 fotos sin guardar").arg(App.pendingPhotos))
                      : qsTr("Hay espacio otra vez: se guardaron todas las fotos")
            }
            Text {
                Layout.fillWidth: true
                visible: alert.waiting
                wrapMode: Text.WordWrap
                color: Theme.creamDim
                font.pixelSize: Theme.textMd
                text: (App.pendingReason.length ? App.pendingReason + ". " : "")
                      + qsTr("Esperan en memoria: libera espacio en el disco y se guardarán solas.")
            }
        }
    }
}
