import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Inicio: mosaico vivo de sesiones anteriores (a la izquierda en horizontal,
// arriba en vertical o estrecho; configurable en el perfil) y, al lado, la
// cabecera del estudio y el formulario en orden: Cámara → Sesión (nombre e
// «Iniciar») → Sesiones anteriores.
Item {
    id: home
    signal settingsRequested()
    signal studioRequested()
    signal mosaicWallRequested()
    // Sesiones de los otros puestos en línea: se ven en su propia pantalla.
    readonly property int studioCount: App.station.peers
        .filter(p => p.online).reduce((n, p) => n + p.sessions.length, 0)

    readonly property var profile: Theme.profile
    // Pantalla en vertical o estrecha: el formulario a todo el ancho, una columna.
    readonly property bool narrow: width < 1000 || height > width
    readonly property bool mosaicLeft: profile.mosaicPlacement === "left"
                                       || (profile.mosaicPlacement !== "top" && !narrow)
    readonly property real mosaicShare: (profile.mosaicPercent || 35) / 100

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Comma && (event.modifiers & Qt.ControlModifier) && !App.client.locked) {
            home.settingsRequested(); event.accepted = true
        }
    }

    function focusMain() { sessionForm.focusName() }
    FocusFollow { view: form }

    // Un solo reloj para todas las tarjetas: cambian de foto cada 3 s.
    property int tick: 0
    Timer {
        interval: 3000
        repeat: true
        running: home.visible && Qt.application.state === Qt.ApplicationActive && !Theme.still
        onTriggered: home.tick++
    }

    Mosaic {
        id: mosaic
        objectName: "homeMosaic"
        readonly property int edge: App.mosaicLook.margin
        x: edge
        y: edge
        width: home.mosaicLeft ? (home.width - edge * 2) * home.mosaicShare : home.width - edge * 2
        height: home.mosaicLeft ? home.height - edge * 2 : (home.height - edge * 2) * home.mosaicShare
        slides: App.mosaic
        rotate: App.rotateMosaic
        expandable: true
        onExpandToggled: home.mosaicWallRequested()
    }

    Flickable {
        id: form
        x: home.mosaicLeft ? mosaic.x + mosaic.width + Theme.s7 : Theme.s6
        y: home.mosaicLeft ? Theme.s6 : mosaic.y + mosaic.height + Theme.s5
        width: home.width - x - Theme.s6
        height: home.height - y - Theme.s4
        contentHeight: column.implicitHeight + Theme.s4
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

        ColumnLayout {
            id: column
            width: form.width - Theme.s3
            spacing: Theme.s4

            // --- Cabecera: marca, nombre del estudio, perfiles y engranaje -------
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s3
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.s2
                    Image {
                        visible: (home.profile.brandImagePath || "").length > 0
                        source: visible ? App.fileUrl(home.profile.brandImagePath) : ""
                        sourceSize.height: 48
                        fillMode: Image.PreserveAspectFit
                        Layout.alignment: Theme.titleAlign === Text.AlignHCenter ? Qt.AlignHCenter : Qt.AlignLeft
                        Accessible.name: qsTr("Logo del estudio")
                    }
                    Text {
                        Layout.fillWidth: true
                        text: App.studioTitle
                        color: Theme.cream
                        font.family: Theme.titleFamily
                        font.pixelSize: Math.min(home.profile.titleSize || Theme.titleLg, home.narrow ? 56 : 120)
                        font.weight: Font.Medium
                        horizontalAlignment: Theme.titleAlign
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                        lineHeight: 0.92
                        Accessible.role: Accessible.Heading
                    }
                }
                // Este equipo (Ajustes › Este equipo): con varios puestos se sabe en cuál se está.
                Rectangle {
                    id: stationBadge
                    objectName: "stationBadge"
                    readonly property string text: App.station.name
                    readonly property color dotColor: App.station.color
                    Layout.alignment: Qt.AlignTop
                    implicitWidth: stationRow.implicitWidth + Theme.s3 * 2
                    implicitHeight: Theme.touchSm
                    radius: height / 2
                    color: Theme.surface
                    border.width: 1
                    border.color: Theme.hairline
                    Accessible.role: Accessible.StaticText
                    Accessible.name: qsTr("Equipo: %1").arg(text)
                    Row {
                        id: stationRow
                        anchors.centerIn: parent
                        spacing: Theme.s2
                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 10; height: 10; radius: 5
                            color: stationBadge.dotColor
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: stationBadge.text
                            color: Theme.muted
                            font.pixelSize: Theme.textSm
                            elide: Text.ElideRight
                            width: Math.min(implicitWidth, 180)
                        }
                    }
                }
                // Con el candado del modo cliente no se cambia de perfil ni se abren Ajustes.
                ProfileSwitcher {
                    objectName: "profileSwitcher"
                    Layout.alignment: Qt.AlignTop
                    visible: !App.client.locked
                }
                IconButton {
                    visible: !App.client.locked
                    Layout.alignment: Qt.AlignTop
                    glyph: "⚙︎"
                    tip: qsTr("Ajustes  (Ctrl+,)")
                    onClicked: home.settingsRequested()
                }
            }

            // Otro puesto del estudio tiene una versión más nueva: solo se informa.
            Text {
                objectName: "homeVersionNotice"
                Layout.fillWidth: true
                visible: App.station.versionNotice.length > 0
                text: qsTr("%1 · este puesto tiene la %2").arg(App.station.versionNotice)
                                                          .arg(Qt.application.version)
                textFormat: Text.PlainText  // nombre y versión del otro puesto
                color: Theme.muted
                font.pixelSize: Theme.textSm
                wrapMode: Text.WordWrap
            }

            // --- Cámara -----------------------------------------------------
            SectionTitle { text: qsTr("Cámara") }
            CameraPanel {
                Layout.fillWidth: true
            }

            // --- Sesión -----------------------------------------------------
            SectionTitle { text: qsTr("Sesión") }
            SessionForm {
                id: sessionForm
                Layout.fillWidth: true
                columns: home.narrow ? 1 : 2
                onSubmitted: if (App.newSession(sessionForm.clientName, sessionForm.dealSpec())) sessionForm.reset()
            }
            Text {
                Layout.fillWidth: true
                visible: App.homeMessageVisible
                text: App.message + (App.hint.length ? " · " + App.hint : "")
                color: Theme.warn
                font.pixelSize: Theme.textSm
                wrapMode: Text.WordWrap
            }

            // --- Sesión que otro puesto pasó a este ---------------------------
            Rectangle {
                id: handoffBanner
                objectName: "handoffBanner"
                readonly property var handoff: App.station.handoff
                Layout.fillWidth: true
                visible: handoff.sessionId !== undefined
                implicitHeight: Theme.touchLg
                radius: Theme.radius
                color: Theme.surface
                border.color: Theme.gold
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: Theme.s4
                    anchors.rightMargin: Theme.s2
                    spacing: Theme.s3
                    Text {
                        Layout.fillWidth: true
                        text: handoffBanner.handoff.from
                              ? qsTr("Sesión %1 lista, de %2").arg(handoffBanner.handoff.name || "")
                                                              .arg(handoffBanner.handoff.from)
                              : qsTr("Sesión %1 lista").arg(handoffBanner.handoff.name || "")
                        textFormat: Text.PlainText
                        color: Theme.cream
                        font.pixelSize: Theme.textMd
                        elide: Text.ElideRight
                    }
                    GoldButton {
                        objectName: "handoffOpen"
                        text: qsTr("Abrir")
                        compact: true
                        primary: true
                        enabled: !App.station.share.busy
                        onClicked: App.station.openHandoff()
                    }
                    GoldButton {
                        text: "✕"
                        compact: true
                        Accessible.name: qsTr("Descartar el aviso")
                        onClicked: App.station.dismissHandoff()
                    }
                }
            }

            // --- Sesiones anteriores ----------------------------------------
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Theme.s3
                SectionTitle { text: qsTr("Sesiones anteriores"); Layout.fillWidth: true }
                Text {
                    text: App.sessions.count === 1 ? qsTr("1 sesión") : qsTr("%1 sesiones").arg(App.sessions.count)
                    color: Theme.muted
                    font.pixelSize: Theme.textSm
                }
                // Las de los otros puestos, en su pantalla (no alargan esta).
                GoldButton {
                    objectName: "studioOpen"
                    visible: App.station.sharing && (home.studioCount > 0 || App.station.share.busy)
                    text: App.station.share.busy && App.station.share.total > 0
                          ? qsTr("Copiando %1 de %2").arg(App.station.share.done).arg(App.station.share.total)
                          : qsTr("Del estudio · %1").arg(home.studioCount)
                    compact: true
                    tinted: true
                    Accessible.description: qsTr("Abre las sesiones de los otros puestos")
                    onClicked: home.studioRequested()
                }
                GoldButton {
                    visible: App.sessions.count > 6
                    text: cards.showAll ? qsTr("Ver menos") : qsTr("Ver todas")
                    compact: true
                    onClicked: cards.showAll = !cards.showAll
                }
            }
            GridLayout {
                id: cards
                property bool showAll: false
                property string pinFocus  // al fijar la lista se rehace: la estrella recupera el foco
                Layout.fillWidth: true
                // De 2 a 5 columnas según el ancho.
                columns: Math.max(2, Math.min(5, Math.floor(column.width / 230)))
                columnSpacing: Theme.s3
                rowSpacing: Theme.s3
                Repeater {
                    model: App.sessions
                    delegate: SessionCard {
                        visible: cards.showAll || index < 6
                        Layout.preferredWidth: (column.width - cards.columnSpacing * (cards.columns - 1)) / cards.columns
                        Layout.preferredHeight: Layout.preferredWidth * 2 / 3 + 56
                    }
                }
            }
            Text {
                visible: App.sessions.count === 0
                text: qsTr("Aún no hay sesiones. La primera aparecerá aquí.")
                color: Theme.muted
                font.pixelSize: Theme.textMd
            }
        }
    }

    component SectionTitle: Text {
        color: Theme.gold
        font.pixelSize: Theme.textXs
        font.letterSpacing: 2.5
        font.capitalization: Font.AllUppercase
        font.weight: Font.DemiBold
    }

    component SessionCard: Item {
        id: card
        required property int index
        required property string folder
        required property string name
        required property string date
        required property int photoCount
        required property int pickedCount
        required property string cover
        required property string error
        required property bool pinned
        required property var picks
        required property string sessionType
        required property string profileId
        // Entre las elegidas cada 3 s; sin elegidas, la portada.
        readonly property string shown: picks.length > 0 ? picks[home.tick % picks.length] : cover

        Rectangle {
            anchors.fill: parent
            color: hover.hovered ? Theme.surfaceHigh : Theme.surface
            radius: Theme.radius
            border.width: 1
            border.color: hover.hovered ? Theme.hairlineStrong : Theme.hairline
            Behavior on color { ColorAnimation { duration: Theme.fast } }
        }
        HoverHandler { id: hover; cursorShape: card.error.length ? Qt.ArrowCursor : Qt.PointingHandCursor }
        activeFocusOnTab: card.error.length === 0
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Abrir sesión %1, %2 elegidas").arg(card.name).arg(card.pickedCount)
        Accessible.onPressAction: App.openSession(card.folder)
        Keys.onReturnPressed: App.openSession(card.folder)
        Keys.onEnterPressed: App.openSession(card.folder)
        Keys.onSpacePressed: App.openSession(card.folder)
        FocusRing { visible: card.activeFocus }
        TapHandler {
            enabled: card.error.length === 0
            onTapped: App.openSession(card.folder)
        }

        Column {
            anchors.fill: parent
            anchors.margins: Theme.s2
            spacing: Theme.s1
            Rectangle {
                width: parent.width
                height: width * 2 / 3
                color: Theme.bg
                radius: Theme.radius - 2
                clip: true
                Image {
                    anchors.fill: parent
                    source: card.shown
                    sourceSize.width: 480
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    visible: card.shown.length > 0
                    opacity: status === Image.Ready ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: Theme.normal } }
                }
                Text {
                    anchors.centerIn: parent
                    visible: card.shown.length === 0
                    text: card.error.length ? qsTr("Sesión dañada") : qsTr("Sin fotos")
                    color: card.error.length ? Theme.error : Theme.muted
                    font.pixelSize: Theme.textSm
                }
            }
            Text {
                width: parent.width - Theme.touchSm
                text: card.name
                color: Theme.cream
                font.pixelSize: Theme.textMd
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            Text {
                text: card.error.length ? card.error
                      : [card.date, card.sessionType, qsTr("%1 elegidas").arg(card.pickedCount)]
                            .filter(x => x && x.length).join(" · ")
                width: parent.width
                color: card.error.length ? Theme.error : Theme.muted
                font.pixelSize: Theme.textXs
                elide: Text.ElideRight
            }
        }
        // Sesiones de versiones anteriores (sin perfil): se pueden pasar a un perfil.
        AbstractButton {
            id: assign
            objectName: "assignProfile"
            function openMenu() { assignMenu.open() }
            visible: App.showAllProfiles && card.profileId.length === 0 && card.error.length === 0
                     && App.profiles.length > 0 && !App.client.locked
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Theme.s3
            width: Theme.touchSm
            height: Theme.touchSm
            focusPolicy: Qt.TabFocus
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Asignar al perfil…")
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Asignar al perfil…")
            onClicked: openMenu()
            Keys.onReturnPressed: openMenu()
            Keys.onEnterPressed: openMenu()
            contentItem: Text {
                text: "⋯"
                color: Theme.cream
                font.pixelSize: 20
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                color: assign.hovered ? Theme.surfaceHigh : Qt.rgba(0, 0, 0, 0.55)
                radius: width / 2
                FocusRing { visible: assign.visualFocus }
            }
            HouseMenu {
                id: assignMenu
                y: assign.height + Theme.s1
                HouseMenuItem {
                    heading: true
                    text: qsTr("Asignar al perfil…")
                }
                Repeater {
                    model: App.profiles
                    HouseMenuItem {
                        required property var modelData
                        text: modelData.name
                        onTriggered: App.assignProfile(card.folder, modelData.id)
                    }
                }
            }
        }
        AbstractButton {
            id: pin
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 16
            width: Theme.touchSm
            height: Theme.touchSm
            focusPolicy: Qt.TabFocus
            Accessible.role: Accessible.CheckBox
            Accessible.name: qsTr("Fijar sesión arriba")
            Accessible.checked: card.pinned
            function flip() {
                cards.pinFocus = activeFocus ? card.folder : ""
                App.togglePinned(card.folder)
            }
            onClicked: flip()
            Keys.onReturnPressed: flip()
            Keys.onEnterPressed: flip()
            Component.onCompleted: if (cards.pinFocus === card.folder) {
                cards.pinFocus = ""
                Qt.callLater(() => pin.forceActiveFocus(Qt.TabFocusReason))
            }
            contentItem: Text {
                text: card.pinned ? "★" : "☆"
                color: card.pinned ? Theme.gold : Theme.muted
                font.pixelSize: 18
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                color: "transparent"
                radius: width / 2
                FocusRing { visible: pin.visualFocus }
            }
        }
    }
}
