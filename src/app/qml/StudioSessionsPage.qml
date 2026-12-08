import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// «Sesiones del estudio» a pantalla completa (Esc o ✕ para volver): las sesiones de
// los otros puestos en línea en una sola lista, la más nueva primero, con buscador y
// filtro por equipo. «Abrir aquí» las copia a este puesto (solo lo que falta) y las
// abre. La lista es perezosa: con cientos de sesiones solo dibuja las que se ven.
Rectangle {
    id: page
    color: Theme.bg
    visible: false
    focus: visible
    signal closed()

    readonly property var station: App.station
    readonly property var share: station.share
    // Equipos en línea con alguna sesión: son las opciones del filtro.
    readonly property var groups: station.peers.filter(p => p.online && p.sessions.length > 0)
    readonly property int totalCount: groups.reduce((n, p) => n + p.sessions.length, 0)
    property string query: ""
    property int stationIndex: 0  // 0 = todos; si no, groups[stationIndex - 1]
    readonly property string host: stationIndex > 0 && stationIndex <= groups.length
                                   ? groups[stationIndex - 1].host : ""
    // Se rehace al llegar novedades de los puestos, al buscar o al filtrar.
    readonly property var rows: { station.peers; return station.studioSessions(query, host) }

    function open() {
        query = ""
        stationIndex = 0
        visible = true
        search.forceActiveFocus()
    }
    function close() { visible = false; closed() }
    Keys.onEscapePressed: close()
    // Al abrirse la sesión copiada se vuelve solo, con la galería delante.
    Connections {
        target: App
        function onSessionChanged() { if (App.sessionOpen && page.visible) page.close() }
    }
    // Mientras está abierta, los clics y la rueda no llegan a la pantalla de abajo.
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onWheel: (w) => w.accepted = true }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.s6
        spacing: Theme.s4

        // --- Título --------------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s3
            Text {
                text: qsTr("Sesiones del estudio")
                color: Theme.cream
                font.family: Theme.titleFamily
                font.pixelSize: Theme.titleSm
                Accessible.role: Accessible.Heading
            }
            Text {
                Layout.fillWidth: true
                text: page.totalCount === 1 ? qsTr("1 sesión") : qsTr("%1 sesiones").arg(page.totalCount)
                color: Theme.muted
                font.pixelSize: Theme.textSm
            }
            IconButton {
                objectName: "studioClose"
                glyph: "✕"
                tip: qsTr("Volver  (Esc)")
                onClicked: page.close()
            }
        }

        // --- Copia en curso ------------------------------------------------
        RowLayout {
            objectName: "remoteProgress"
            Layout.fillWidth: true
            visible: page.share.busy
            spacing: Theme.s3
            Text {
                text: page.share.total > 0
                      ? qsTr("Copiando %1 de %2 fotos").arg(page.share.done).arg(page.share.total)
                      : qsTr("Preparando la copia…")
                color: Theme.cream
                font.pixelSize: Theme.textSm
            }
            Rectangle {
                Layout.fillWidth: true
                height: 4
                radius: 2
                color: Theme.track
                Rectangle {
                    width: parent.width * (page.share.total > 0 ? page.share.done / page.share.total : 0)
                    height: parent.height
                    radius: parent.radius
                    color: Theme.gold
                    Behavior on width { NumberAnimation { duration: Theme.normal } }
                }
            }
            GoldButton {
                objectName: "remoteCancel"
                text: qsTr("Cancelar")
                compact: true
                onClicked: page.share.cancel()
            }
        }

        // --- Buscador y filtro por equipo ----------------------------------
        HouseField {
            id: search
            objectName: "studioSearch"
            Layout.fillWidth: true
            placeholderText: qsTr("Buscar por nombre")
            Accessible.name: qsTr("Buscar una sesión del estudio")
            text: page.query
            onTextEdited: page.query = text
        }
        Segmented {
            objectName: "studioStations"
            visible: page.groups.length > 1
            options: [qsTr("Todos")].concat(page.groups.map(p => p.name))
            current: page.stationIndex
            onCurrentChanged: page.stationIndex = current
        }

        // --- Lista ---------------------------------------------------------
        ListView {
            id: list
            objectName: "studioList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: Theme.s2
            model: page.rows
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            delegate: Rectangle {
                id: row
                required property var modelData
                width: list.width - Theme.s3
                implicitHeight: Theme.touchLg
                radius: Theme.radius
                color: Theme.surface
                border.color: Theme.hairline

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: Theme.s4
                    anchors.rightMargin: Theme.s2
                    spacing: Theme.s3
                    Rectangle {
                        width: 10; height: 10; radius: 5
                        color: row.modelData.stationColor.length ? row.modelData.stationColor : Theme.muted
                    }
                    Text {
                        Layout.preferredWidth: Math.min(implicitWidth, 160)
                        text: row.modelData.stationName
                        textFormat: Text.PlainText  // viene de otro puesto
                        color: Theme.muted
                        font.pixelSize: Theme.textSm
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        text: row.modelData.name
                        textFormat: Text.PlainText
                        color: Theme.cream
                        font.pixelSize: Theme.textMd
                        elide: Text.ElideRight
                    }
                    Text {
                        text: row.modelData.date
                        color: Theme.muted
                        font.pixelSize: Theme.textSm
                    }
                    Text {
                        text: row.modelData.photoCount === 1
                              ? qsTr("1 foto") : qsTr("%1 fotos").arg(row.modelData.photoCount)
                        color: Theme.muted
                        font.pixelSize: Theme.textSm
                    }
                    GoldButton {
                        text: row.modelData.here ? qsTr("Actualizar y abrir") : qsTr("Abrir aquí")
                        compact: true
                        primary: !row.modelData.here
                        enabled: !page.share.busy
                        Accessible.description: qsTr("Copia a este puesto lo que falte de %1 y la abre")
                                                .arg(row.modelData.name)
                        onClicked: page.station.openRemote(row.modelData.host, row.modelData.id)
                    }
                }
            }
        }
        Text {
            Layout.fillWidth: true
            visible: page.rows.length === 0
            text: page.totalCount === 0
                  ? qsTr("Ningún otro puesto en línea tiene sesiones.")
                  : qsTr("Ninguna sesión coincide con la búsqueda.")
            color: Theme.muted
            font.pixelSize: Theme.textMd
        }
    }
}
