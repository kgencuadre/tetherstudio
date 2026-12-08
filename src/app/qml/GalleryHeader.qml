import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Cabecera de la galería (CAP-11).
// Dos filas con el mismo alto en los dos módulos, para que nada se mueva
// al cambiar: arriba el título, la cámara y los módulos; debajo, los
// botones de «Sesión» o el filtro y el paquete de «Selección».
Rectangle {
    id: header
    required property var page
    required property var photos
    signal dealRequested()

    Layout.fillWidth: true
    Layout.preferredHeight: headerRows.implicitHeight + 2 * Theme.s3
    color: Theme.bg
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.hairline }

    ColumnLayout {
        id: headerRows
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: Theme.s5
        anchors.rightMargin: Theme.s5
        spacing: Theme.s3

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s3

            ColumnLayout {
                spacing: 2
                Layout.fillWidth: true
                Layout.minimumWidth: 160
                RowLayout {
                    spacing: Theme.s2
                    Rectangle {
                        id: liveDot
                        width: 9; height: 9; radius: 5
                        color: page.atLatest ? Theme.ok : Theme.muted
                        // Late mientras la foto actual es la última.
                        SequentialAnimation on opacity {
                            running: page.atLatest && !Theme.still
                            loops: Animation.Infinite
                            alwaysRunToEnd: true
                            NumberAnimation { to: 0.25; duration: 700; easing.type: Easing.InOutSine }
                            NumberAnimation { to: 1; duration: 700; easing.type: Easing.InOutSine }
                        }
                    }
                    Text {
                        text: !page.review || photos.filter === 0 ? qsTr("EN VIVO · %1 FOTOS").arg(photos.total)
                                                  : qsTr("EN VIVO · %1 DE %2 FOTOS").arg(photos.count).arg(photos.total)
                        color: Theme.gold
                        font.pixelSize: Theme.textSm
                        font.letterSpacing: 2
                        font.weight: Font.DemiBold
                        font.features: { "tnum": 1 }
                    }
                    // Sin red con los otros puestos: lo que aún no les llegó.
                    Text {
                        objectName: "galleryUnsent"
                        readonly property int unsent: App.station.share.pending
                        visible: unsent > 0
                        text: unsent === 1 ? qsTr("· 1 cambio sin mandar") : qsTr("· %1 cambios sin mandar").arg(unsent)
                        color: Theme.muted
                        font.pixelSize: Theme.textSm
                        font.features: { "tnum": 1 }
                        Accessible.description: qsTr("Se mandarán a los otros puestos al volver la red")
                    }
                }
                Text {
                    Layout.fillWidth: true
                    text: App.sessionName
                    color: Theme.cream
                    font.family: Theme.display
                    font.pixelSize: Theme.titleSm + 8
                    font.weight: Font.Medium
                    elide: Text.ElideRight
                }
            }

            // Candado del modo cliente: solo en «Selección». Su hueco se
            // guarda también en «Sesión» para no correr las cámaras.
            Item {
                visible: App.client.enabled
                Layout.preferredWidth: page.locked ? lockButton.implicitWidth : Theme.touch
                Layout.preferredHeight: Theme.touch
                GoldButton {
                    id: lockButton
                    objectName: "galleryLock"
                    anchors.fill: parent
                    visible: page.review
                    text: page.locked ? qsTr("Modo cliente") : ""
                    symbol: page.locked ? "lock" : "unlock"
                    primary: page.locked
                    Accessible.name: page.locked ? qsTr("Salir del modo cliente (L)") : qsTr("Poner el candado del modo cliente (L)")
                    onClicked: page.toggleLock()
                }
            }

            // Con muchas cámaras en una ventana estrecha se desliza con el dedo.
            Flickable {
                objectName: "galleryCameras"
                Layout.preferredWidth: cameras.implicitWidth
                Layout.maximumWidth: cameras.implicitWidth
                Layout.minimumWidth: 160
                Layout.fillWidth: true
                implicitHeight: cameras.implicitHeight
                contentWidth: cameras.implicitWidth
                contentHeight: height
                flickableDirection: Flickable.HorizontalFlick
                boundsBehavior: Flickable.StopAtBounds
                clip: contentWidth > width
                CameraStrip { id: cameras; locked: page.locked }
            }

            Segmented {
                objectName: "galleryModules"
                enabled: !page.locked
                options: [qsTr("Sesión"), qsTr("Selección")]
                current: page.review ? 1 : 0
                onPicked: (i) => page.setModule(i === 1)
                Accessible.name: qsTr("Módulo de la galería (M)")
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.touchSm + 2 * Theme.s1
            spacing: Theme.s3

            GoldButton {
                objectName: "sessionLast"
                visible: !page.review
                text: qsTr("Última ↓")
                tinted: App.followLatest
                Accessible.name: qsTr("Seguir la última foto (U)")
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("Activo: cada foto nueva pasa a ser la actual, también en el visor. Tecla U.")
                onClicked: page.toggleFollow()
            }

            // Filtros (CAP-18): cada estrella filtra ese número exacto. Con
            // recuentos muy largos y la ventana al mínimo, se deslizan.
            Flickable {
                visible: page.review
                Layout.preferredWidth: filterRail.implicitWidth
                Layout.maximumWidth: filterRail.implicitWidth
                Layout.minimumWidth: 300
                Layout.fillWidth: true
                implicitHeight: filterRail.implicitHeight
                contentWidth: filterRail.implicitWidth
                contentHeight: height
                flickableDirection: Flickable.HorizontalFlick
                boundsBehavior: Flickable.StopAtBounds
                clip: contentWidth > width
                Segmented {
                    id: filterRail
                    objectName: "galleryFilters"
                    readonly property var filters: [0, 1, 5, 6, 7, 8, 9]
                    readonly property var counts: photos.starCounts
                    optionPadding: page.width >= 1280 ? Theme.s4 : Theme.s3
                    options: [qsTr("Todas %1").arg(photos.total), qsTr("Elegidas %1").arg(photos.pickedCount),
                              "★1 · " + counts[1], "★2 · " + counts[2], "★3 · " + counts[3],
                              "★4 · " + counts[4], "★5 · " + counts[5]]
                    current: Math.max(0, filters.indexOf(photos.filter))
                    onPicked: (i) => page.setFilter(filters[i])
                    Accessible.name: qsTr("Filtro de fotos")
                }
            }

            // Con fotos de más de una cámara: ver solo las de una (por el prefijo).
            GoldButton {
                id: cameraFilterButton
                objectName: "galleryCameraFilter"
                visible: photos.cameraPrefixes.length > 1
                text: photos.cameraFilter.length ? qsTr("Fotos de: %1").arg(photos.cameraFilter)
                                                 : qsTr("Fotos de: todas")
                compact: true
                Accessible.name: qsTr("Ver solo las fotos de una cámara")
                onClicked: cameraFilterMenu.open()
                HouseMenu {
                    id: cameraFilterMenu
                    objectName: "galleryCameraMenu"
                    y: cameraFilterButton.height + Theme.s1
                    HouseMenuItem {
                        text: qsTr("Todas")
                        onTriggered: page.setCameraFilter("")
                    }
                    Repeater {
                        model: photos.cameraPrefixes
                        HouseMenuItem {
                            required property string modelData
                            text: modelData
                            onTriggered: page.setCameraFilter(modelData)
                        }
                    }
                }
            }

            Item { Layout.fillWidth: true }

            DealPill {
                objectName: "dealPill"
                visible: page.review && (App.deal.bill.hasDeal === true || !page.locked)
                enabled: !page.locked  // con el candado, solo informa
                Layout.fillWidth: true
                Layout.maximumWidth: implicitWidth
                // El paquete manda: antes ceden el hueco y el filtro.
                Layout.minimumWidth: Math.min(implicitWidth, 420)
                onClicked: header.dealRequested()
            }

            GoldButton {
                objectName: "sessionInfo"
                visible: !page.review
                symbol: "info"
                lit: page.infoOpen
                Accessible.name: qsTr("Panel de información (I)")
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("Información · I")
                onClicked: page.infoOpen = !page.infoOpen
            }
            GoldButton {
                id: handOffButton
                objectName: "sessionHandOff"
                readonly property var online: App.station.sharing
                                              ? App.station.peers.filter(p => p.online) : []
                visible: !page.review && online.length > 0
                text: qsTr("Pasar sesión")
                compact: true
                Accessible.name: qsTr("Pasar la sesión a otro puesto del estudio")
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("Guarda, suelta la cámara y la deja lista en otro puesto")
                onClicked: handOffMenu.open()
                HouseMenu {
                    id: handOffMenu
                    y: handOffButton.height + Theme.s1
                    HouseMenuItem {
                        heading: true
                        text: qsTr("Pasar sesión a…")
                    }
                    Repeater {
                        model: handOffButton.online
                        HouseMenuItem {
                            required property var modelData
                            text: modelData.name
                            onTriggered: App.handOffSession(modelData.host)
                        }
                    }
                }
            }
            GoldButton {
                objectName: "sessionTrash"
                visible: !page.review
                symbol: "trash"
                Accessible.name: qsTr("Mandar la sesión completa a la papelera")
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("Mandar la sesión a la papelera")
                onClicked: page.trashRequested()
            }
            GoldButton {
                objectName: "sessionEnd"
                visible: !page.review
                text: "✕"
                Accessible.name: qsTr("Terminar la sesión")
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("Terminar la sesión")
                onClicked: page.endRequested()
            }
        }
    }
}
