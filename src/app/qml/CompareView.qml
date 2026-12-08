import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Comparar de 2 a 4 fotos a pantalla completa: 1×2, 1×3 o 2×2. Una está activa
// (borde del acento); ←/→ cambian la activa y 1–5 e Intro se le aplican. Esc cierra.
// Trabaja por nombre de archivo: una foto que sale del filtro sigue aquí.
Rectangle {
    id: compare
    color: Theme.bg
    visible: false
    focus: visible

    property var files: []
    property int active: 0
    readonly property var photos: App.photos
    // Se incrementa con cada cambio para refrescar estrellas y elegidas.
    property int revision: 0
    Connections { target: App.photos; function onCountsChanged() { compare.revision++ } }

    function open(list) {
        files = list.slice(0, 4)
        active = 0
        visible = true
        forceActiveFocus()
    }
    function close() { visible = false; files = [] }
    readonly property string activeFile: files.length ? files[active] : ""

    Keys.onPressed: (e) => {
        switch (e.key) {
        case Qt.Key_Escape: compare.close(); break
        case Qt.Key_Left: active = (active + files.length - 1) % files.length; break
        case Qt.Key_Right: active = (active + 1) % files.length; break
        case Qt.Key_Return: case Qt.Key_Enter: photos.togglePickedFile(activeFile); break
        case Qt.Key_1: case Qt.Key_2: case Qt.Key_3: case Qt.Key_4: case Qt.Key_5:
            photos.rateFile(activeFile, e.key - Qt.Key_0)
            break
        default:
            if (e.matches(StandardKey.Undo)) photos.undo()
            else return
        }
        e.accepted = true
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.s4
        spacing: Theme.s3

        RowLayout {
            Layout.fillWidth: true
            Text {
                Layout.fillWidth: true
                text: qsTr("Comparar · %1 fotos").arg(compare.files.length)
                color: Theme.cream
                font.family: Theme.display
                font.pixelSize: Theme.titleSm
            }
            Text {
                text: qsTr("←/→ cambia la activa · 1–5 estrellas · Intro elegir · Esc cerrar")
                color: Theme.muted
                font.pixelSize: Theme.textSm
            }
            GoldButton { text: qsTr("Cerrar"); compact: true; onClicked: compare.close() }
        }

        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            columns: compare.files.length === 4 ? 2 : compare.files.length
            columnSpacing: Theme.s3
            rowSpacing: Theme.s3

            Repeater {
                model: compare.files
                Rectangle {
                    id: cell
                    required property string modelData
                    required property int index
                    readonly property var info: compare.revision >= 0 ? compare.photos.infoOf(modelData) : ({})
                    readonly property bool isActive: compare.active === index
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    color: Theme.surface
                    radius: Theme.radius
                    border.width: isActive ? 3 : 1
                    border.color: isActive ? Theme.gold : Theme.hairline
                    Accessible.role: Accessible.Graphic
                    Accessible.name: qsTr("Foto N.º %1%2").arg(info.number || "").arg(isActive ? qsTr(", activa") : "")

                    Image {
                        anchors.fill: parent
                        anchors.margins: Theme.s3
                        anchors.bottomMargin: 44
                        source: cell.info.source || ""
                        sourceSize.width: 1600
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                    }
                    RowLayout {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        anchors.margins: Theme.s3
                        height: Theme.touchSm
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("N.º %1").arg(cell.info.number || "")
                            color: cell.isActive ? Theme.cream : Theme.creamDim
                            font.pixelSize: Theme.textMd
                        }
                        Text {
                            visible: cell.info.picked === true
                            text: qsTr("Elegida ✓")
                            color: Theme.gold
                            font.pixelSize: Theme.textMd
                            font.weight: Font.DemiBold
                        }
                        Stars {
                            size: 30
                            spacing: 2
                            rating: cell.info.rating || 0
                            onRated: (v) => { compare.active = cell.index; compare.photos.rateFile(cell.modelData, v === 0 ? cell.info.rating : v) }
                        }
                    }
                    TapHandler { onTapped: compare.active = cell.index }
                }
            }
        }
    }
}
