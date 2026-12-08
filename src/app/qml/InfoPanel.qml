import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Panel de información (CAP-50–53), solo en «Sesión»: miniatura de la foto
// actual, datos EXIF y, al pie, mostrar y eliminar. Ancho ajustable arrastrando
// el borde izquierdo.
Rectangle {
    id: panel
    objectName: "infoPanel"
    property string path
    property string file
    property string source
    property var info: ({})
    signal closeRequested()
    signal deleteRequested(string file)
    color: Theme.surface

    Connections {
        target: App
        function onExifReady(p, map) { if (p === panel.path) panel.info = map }
    }
    onPathChanged: info = ({})

    // Borde izquierdo: se ilumina al pasar y se arrastra para cambiar el ancho.
    Rectangle {
        id: edge
        anchors.left: parent.left
        width: edgeHover.hovered || edgeDrag.active || activeFocus ? 3 : 1
        height: parent.height
        color: edgeHover.hovered || edgeDrag.active || activeFocus ? Theme.gold : Theme.hairline
        z: 2
        activeFocusOnTab: true
        Accessible.role: Accessible.Slider
        Accessible.name: qsTr("Ancho del panel (flechas izquierda y derecha)")
        function resize(delta) {
            const width = Math.max(280, Math.min(620, panel.width + delta))
            panel.Layout.preferredWidth = width
            App.setPref("panelWidth", Math.round(width))
        }
        Keys.onLeftPressed: resize(20)
        Keys.onRightPressed: resize(-20)
        FocusRing { visible: edge.activeFocus }
        HoverHandler { id: edgeHover; cursorShape: Qt.SizeHorCursor; margin: 4 }
        DragHandler {
            id: edgeDrag
            target: null
            margin: 4
            xAxis.enabled: true
            yAxis.enabled: false
            property real startWidth: 0
            onActiveChanged: {
                if (active) startWidth = panel.width
                else App.setPref("panelWidth", Math.round(panel.width))
            }
            onTranslationChanged: panel.Layout.preferredWidth =
                Math.max(280, Math.min(620, startWidth - translation.x))
        }
    }

    component Divider: Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.hairline }

    ScrollView {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: footer.top
        anchors.leftMargin: 3
        anchors.bottomMargin: Theme.s3
        clip: true
        contentWidth: availableWidth

        ColumnLayout {
            width: panel.width - Theme.s5 * 2 - 3
            x: Theme.s5
            spacing: 0

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Theme.s3
                Layout.bottomMargin: Theme.s2
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Información")
                    color: Theme.cream
                    font.pixelSize: Theme.textMd
                    font.letterSpacing: 1
                    font.weight: Font.Bold
                    font.capitalization: Font.AllUppercase
                }
                GoldButton {
                    text: "✕"
                    compact: true
                    flat: true
                    Accessible.name: qsTr("Cerrar el panel")
                    onClicked: panel.closeRequested()
                }
            }

            // Miniatura entera de la foto actual; crece con el panel.
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: width * 2 / 3
                Layout.bottomMargin: Theme.s3
                color: Theme.bg
                radius: Theme.radius
                Image {
                    anchors.fill: parent
                    anchors.margins: 2
                    source: Theme.rounded(panel.source, 2)
                    sourceSize.width: 1240
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                    Accessible.name: panel.file
                }
            }

            Divider {}
            Repeater {
                model: [
                    [qsTr("Cámara"), "camera"], [qsTr("Exposición"), "exposure"], [qsTr("Apertura"), "aperture"],
                    [qsTr("ISO"), "iso"], [qsTr("Distancia focal"), "focal"], [qsTr("Lente"), "lens"],
                    [qsTr("Hora"), "taken"], [qsTr("Dimensiones"), "dimensions"], [qsTr("Tamaño"), "size"]
                ]
                ColumnLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 0
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 38
                        spacing: Theme.s3
                        Text {
                            text: modelData[0]
                            color: Theme.cream
                            font.pixelSize: Theme.textMd
                        }
                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignRight
                            text: panel.info[modelData[1]] || "—"
                            color: Theme.cream
                            font.family: Theme.mono
                            font.pixelSize: Theme.textMd
                            elide: Text.ElideRight
                        }
                    }
                    Divider {}
                }
            }
        }
    }

    // Botones al pie, siempre a la vista: los datos se desplazan por encima.
    ColumnLayout {
        id: footer
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.s5 + 3
        anchors.rightMargin: Theme.s5
        anchors.bottomMargin: Theme.s4
        spacing: Theme.s3
        GoldButton {
            objectName: "infoReveal"
            Layout.maximumWidth: parent.width
            text: Qt.platform.os === "osx" ? qsTr("Mostrar en el Finder")
                  : Qt.platform.os === "windows" ? qsTr("Mostrar en el explorador")
                  : qsTr("Mostrar en la carpeta")
            symbol: "folder"
            enabled: panel.file.length > 0
            onClicked: App.revealPhoto(panel.file)
        }
        GoldButton {
            objectName: "infoDelete"
            text: qsTr("Eliminar foto")
            symbol: "trash"
            enabled: panel.file.length > 0
            onClicked: panel.deleteRequested(panel.file)
        }
    }
}
