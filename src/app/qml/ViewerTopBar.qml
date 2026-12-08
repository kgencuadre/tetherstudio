import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Velo y barra superior del visor. Letra grande, con sombra: se lee desde donde se
// mira la foto. En «Selección», los recuentos tienen su propia fila.
Item {
    id: topBar
    required property var viewer
    /// La miniatura actual de la tira: de ella sale el número de la foto.
    property var current: null
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.top: parent.top
    height: topRows.implicitHeight + 2 * Theme.s3

    component OverText: Text {
        style: Text.Raised
        styleColor: viewer.textShadow
        font.features: { "tnum": 1 }
    }

    // El velo: la máscara translúcida sobre la que van los botones.
    Rectangle {
        objectName: "viewerTopShade"
        readonly property real strength: viewer.shadeStrength
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: topBar.height + Theme.s6
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.rgba(0, 0, 0, viewer.shadeStrength) }
            // Hasta debajo de la letra el velo aguanta: sobre una foto clara se lee.
            GradientStop { position: 0.7; color: Qt.rgba(0, 0, 0, viewer.shadeStrength * 0.85) }
            GradientStop { position: 1; color: "transparent" }
        }
    }

    ColumnLayout {
        id: topRows
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: Theme.s5
        anchors.rightMargin: Theme.s5
        spacing: Theme.s2
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s4
            OverText {
                // Número de llegada, el mismo que en la galería, aunque haya filtro.
                objectName: "viewerTitle"
                Layout.fillWidth: true
                text: topBar.current ? qsTr("N.º %1").arg(topBar.current.number) + " · " + viewer.currentFile : ""
                color: Theme.cream
                font.pixelSize: Theme.textXl
                font.weight: Font.DemiBold
                elide: Text.ElideMiddle
            }
            OverText {
                visible: viewer.zoom > 1.01
                text: Math.round(viewer.zoom * 100) + " %"
                color: Theme.cream
                font.pixelSize: Theme.textLg
            }
            OverText {
                visible: App.followLatest && !viewer.photos.selectionModule
                text: qsTr("● SIGUIENDO LA ÚLTIMA · U")
                color: Theme.gold
                font.pixelSize: Theme.textMd + 1
                font.letterSpacing: 1
                font.weight: Font.DemiBold
            }
            OverText {
                text: qsTr("%1 de %2").arg(viewer.row + 1).arg(viewer.photos.count)
                color: Theme.cream
                font.pixelSize: Theme.textLg
            }
            GoldButton {
                text: viewer.fullscreen ? qsTr("Solo la ventana") : qsTr("Pantalla completa")
                large: true
                overlay: true
                Accessible.name: qsTr("Cambiar entre pantalla completa y solo la ventana (F)")
                onClicked: viewer.fullscreenToggled()
            }
            GoldButton {
                objectName: "viewerClose"
                text: qsTr("Cerrar")
                large: true
                overlay: true
                onClicked: viewer.close()
            }
        }
        // Recuentos siempre a la vista en «Selección»: el filtro activo resaltado.
        RowLayout {
            visible: viewer.photos.selectionModule
            Layout.fillWidth: true
            spacing: Theme.s5
            Repeater {
                model: [
                    { filter: 0, text: qsTr("%1 fotos").arg(viewer.photos.total) },
                    { filter: 1, text: qsTr("%1 elegidas").arg(viewer.photos.pickedCount) },
                    { filter: 5, text: "★1 · " + viewer.photos.starCounts[1] },
                    { filter: 6, text: "★2 · " + viewer.photos.starCounts[2] },
                    { filter: 7, text: "★3 · " + viewer.photos.starCounts[3] },
                    { filter: 8, text: "★4 · " + viewer.photos.starCounts[4] },
                    { filter: 9, text: "★5 · " + viewer.photos.starCounts[5] }
                ]
                OverText {
                    required property var modelData
                    readonly property bool active: viewer.photos.filter === modelData.filter
                    text: modelData.text
                    color: active ? Theme.gold : Theme.cream
                    font.pixelSize: Theme.textLg
                    font.weight: active ? Font.DemiBold : Font.Normal
                }
            }
            OverText {
                // Paquete: con «Mostrar precios» apagado, solo cantidades. Si no
                // cabe en una línea, baja a la segunda en vez de cortarse.
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: App.deal.bill.hasDeal === true ? App.deal.bill.summary || "" : ""
                color: App.deal.bill.over ? Theme.warn : Theme.cream
                font.pixelSize: Theme.textLg
                wrapMode: Text.WordWrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }
        }
    }
}
