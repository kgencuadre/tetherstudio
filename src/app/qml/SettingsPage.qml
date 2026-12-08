import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Ajustes a pantalla completa: una sección más de la app (Esc o X para volver).
// Menú lateral por categorías con el perfil activo y un buscador arriba; cada
// página tiene título, una frase y sus ajustes en tarjetas. Los cambios se
// guardan solos. En ventanas de menos de 900 px el menú es una lista desplegable.
Rectangle {
    id: page
    color: Theme.bg
    visible: false
    focus: visible
    signal closed()

    function open(pageId) {
        current = pageId ? Math.max(0, pages.findIndex(p => p.id === pageId)) : current
        query = ""
        visible = true
        forceActiveFocus()
    }
    function close() { visible = false; closed() }
    Keys.onEscapePressed: close()

    property int current: 0
    property string query: ""
    readonly property bool compact: width < 900

    readonly property var pages: [
        { id: "profile",  section: qsTr("Estudio"), title: qsTr("Perfil y marca"),
          phrase: qsTr("Nombre del estudio, color de acento, tipografías, imagen de marca e icono."),
          keywords: "perfil nombre estudio color acento tipografía letra título marca logo icono" },
        { id: "home",     section: qsTr("Estudio"), title: qsTr("Pantalla principal"),
          phrase: qsTr("Dónde va el mosaico, cuánto ocupa, cómo se mueve y su separación y esquinas."),
          keywords: "inicio mosaico izquierda arriba ancho rotar lema movimiento animación estrellas separación margen espacio bordes esquinas redondas" },
        { id: "types",    section: qsTr("Negocio"), title: qsTr("Tipos de sesión"),
          phrase: qsTr("Los tipos que se eligen al crear una sesión."),
          keywords: "tipos cumpleaños navidad book familia embarazo" },
        { id: "packages", section: qsTr("Negocio"), title: qsTr("Paquetes y precios"),
          phrase: qsTr("Paquetes con sus fotos incluidas, precio por foto extra y rebajas por cantidad."),
          keywords: "paquetes precios moneda peso dólar euro rebaja tramo extra mostrar precios cliente" },
        { id: "advances", section: qsTr("Negocio"), title: qsTr("Anticipos y maquillaje"),
          phrase: qsTr("Anticipos que se ofrecen al crear una sesión y el precio del maquillaje."),
          keywords: "anticipo abono maquillaje" },
        { id: "gallery",  section: qsTr("Con el cliente"), title: qsTr("Galería y visor"),
          phrase: qsTr("Esquinas de las miniaturas, pantalla completa y visor en otra pantalla."),
          keywords: "galería visor esquinas redondeo pantalla completa segunda pantalla monitor tv" },
        { id: "client",   section: qsTr("Con el cliente"), title: qsTr("Modo cliente"),
          phrase: qsTr("Bloquea la galería con un PIN mientras el cliente elige."),
          keywords: "modo cliente pin candado bloquear" },
        { id: "camera",   section: qsTr("Sistema"), title: qsTr("Cámara y conexión"),
          phrase: qsTr("USB, Wi-Fi o una carpeta; conectar al abrir y modo demostración."),
          keywords: "cámara usb wifi wi-fi carpeta conectar automáticamente demostración prueba" },
        { id: "station",  section: qsTr("Sistema"), title: qsTr("Este equipo"),
          phrase: qsTr("Cómo lo reconocen los otros puestos y qué comparte con el estudio."),
          keywords: "equipo puesto nombre color estudio tailscale identificador compartir clave vecinos" },
        { id: "advanced", section: qsTr("Sistema"), title: qsTr("Avanzado"),
          phrase: qsTr("Carpeta de sesiones, sesiones por perfil, movimiento y diagnóstico."),
          keywords: "carpeta sesiones perfil perfiles todas mostrar filtrar movimiento animación diagnóstico registro" }
    ]
    readonly property var visiblePages: {
        const q = query.trim().toLowerCase()
        if (!q.length) return pages.map((p, i) => i)
        return pages.map((p, i) => i).filter(i => (pages[i].title + " " + pages[i].phrase + " " + pages[i].keywords)
                                                  .toLowerCase().includes(q))
    }
    onQueryChanged: if (visiblePages.length && !visiblePages.includes(current)) current = visiblePages[0]

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // --- Menú lateral ------------------------------------------------------
        Rectangle {
            visible: !page.compact
            Layout.fillHeight: true
            Layout.preferredWidth: 280
            color: Theme.surface
            Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.hairline }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: Theme.s5
                spacing: Theme.s3
                ProfileBadge {}
                SearchField {}
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: page.visiblePages
                    spacing: 2
                    delegate: Column {
                        required property int modelData
                        required property int index
                        width: ListView.view.width
                        readonly property var info: page.pages[modelData]
                        readonly property bool firstOfSection: index === 0
                            || page.pages[page.visiblePages[index - 1]].section !== info.section
                        Text {
                            visible: parent.firstOfSection
                            text: parent.info.section
                            height: visible ? 32 : 0
                            verticalAlignment: Text.AlignBottom
                            bottomPadding: 6
                            color: Theme.gold
                            font.pixelSize: Theme.textXs
                            font.letterSpacing: 2
                            font.capitalization: Font.AllUppercase
                            font.weight: Font.DemiBold
                        }
                        Rectangle {
                            width: parent.width
                            height: Theme.touch
                            radius: Theme.panelRadius
                            readonly property bool selected: page.current === parent.modelData
                            color: selected ? Theme.surfaceHigh : hover.hovered ? Qt.rgba(1, 1, 1, 0.03) : "transparent"
                            border.width: selected ? 1 : 0
                            border.color: Theme.hairlineStrong
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                x: Theme.s3
                                text: parent.parent.info.title
                                color: parent.selected ? Theme.cream : Theme.creamDim
                                font.pixelSize: Theme.textMd
                            }
                            HoverHandler { id: hover }
                            KeyTap {
                                objectName: "settingsNav-" + parent.parent.info.id
                                Accessible.role: Accessible.PageTab
                                Accessible.name: parent.parent.info.title
                                onActivated: page.current = parent.parent.modelData
                            }
                        }
                    }
                }
            }
        }

        // --- Página -----------------------------------------------------------
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            RowLayout {
                Layout.fillWidth: true
                Layout.margins: Theme.s6
                Layout.bottomMargin: Theme.s3
                spacing: Theme.s4
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Text {
                        text: page.pages[page.current].title
                        color: Theme.cream
                        font.family: Theme.display
                        font.pixelSize: Theme.titleMd - 4
                    }
                    Text {
                        Layout.fillWidth: true
                        text: page.pages[page.current].phrase
                        color: Theme.creamDim
                        font.pixelSize: Theme.textMd
                        wrapMode: Text.WordWrap
                    }
                }
                IconButton {
                    Layout.alignment: Qt.AlignTop
                    glyph: "✕"
                    tip: qsTr("Volver (Esc)")
                    onClicked: page.close()
                }
            }
            // En ventanas estrechas, el menú pasa a una lista desplegable.
            RowLayout {
                visible: page.compact
                Layout.fillWidth: true
                Layout.leftMargin: Theme.s6
                Layout.rightMargin: Theme.s6
                spacing: Theme.s3
                HouseCombo {
                    Layout.fillWidth: true
                    model: page.pages.map(p => p.section + " · " + p.title)
                    currentIndex: page.current
                    onActivated: (i) => page.current = i
                    Accessible.name: qsTr("Sección de ajustes")
                }
                ProfileBadge {}
            }

            FocusFollow { view: scroll.contentItem }
            ScrollView {
                id: scroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: availableWidth
                clip: true
                Loader {
                    // Se rehace al abrir Ajustes: así los interruptores muestran lo que
                    // se cambió fuera (p. ej. «Pantalla completa» desde el visor).
                    active: page.visible
                    width: Math.min(scroll.availableWidth - Theme.s6 * 2, 860)
                    x: Theme.s6
                    y: Theme.s3
                    sourceComponent: [profilePage, homePage, typesPage, packagesPage, advancesPage,
                                      galleryPage, clientPage, cameraPage, stationPage, advancedPage][page.current]
                }
            }
        }
    }

    component ProfileBadge: RowLayout {
        spacing: Theme.s2
        Rectangle { width: 10; height: 10; radius: 5; color: Theme.gold }
        Text {
            Layout.fillWidth: true
            text: App.activeProfileId.length ? qsTr("Perfil: %1").arg(App.studioTitle) : qsTr("Sin perfil")
            color: Theme.cream
            font.pixelSize: Theme.textSm
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }
    }
    component SearchField: TextField {
        Layout.fillWidth: true
        placeholderText: qsTr("Buscar un ajuste")
        placeholderTextColor: Theme.muted
        color: Theme.cream
        text: page.query
        onTextEdited: page.query = text
        selectByMouse: true
        Accessible.name: qsTr("Buscar un ajuste")
        background: Rectangle { implicitHeight: Theme.touch; radius: Theme.panelRadius; color: Theme.bg; border.width: 1; border.color: parent.activeFocus ? Theme.gold : Theme.hairline }
    }

    Component { id: profilePage; ProfileSettings {} }
    Component { id: homePage; HomeSettings {} }
    Component { id: typesPage; TypesSettings {} }
    Component { id: packagesPage; PackagesSettings {} }
    Component { id: advancesPage; AdvancesSettings {} }
    Component { id: galleryPage; GallerySettings {} }
    Component { id: clientPage; ClientSettings {} }
    Component { id: cameraPage; CameraSettings {} }
    Component { id: stationPage; StationSettings {} }
    Component { id: advancedPage; AdvancedSettings {} }
}
