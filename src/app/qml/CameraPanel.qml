import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// La cámara en Inicio: una sola lista con las que están ahí. Las conectadas (con
// sus opciones al tocarlas) y, debajo, las que se ven en la red, listas para usar.
// Una cámara emparejada que no aparece en la red no sale (CameraDeck.listed).
Rectangle {
    id: panel
    readonly property var deck: App.cameraDeck
    readonly property bool demo: App.demoMode
    property bool showIp: false
    // Los primeros segundos se dice «buscando»; después, cómo arreglarlo.
    property bool searchedAWhile: false

    readonly property bool usbListed: deck.listed.some(c => c.kind === "usb")
    readonly property bool waitingOnCamera: deck.listed.some(
        c => c.kind === "wifi" && c.inUse
             && (c.state === "connecting" || c.state === "reconnecting"))

    // Capturas de prueba (--shot --page): un menú o el campo de IP ya a la vista.
    Component.onCompleted: {
        if (startPage === "home-camera-ip") showIp = true
        if (startPage === "home-camera-options") Qt.callLater(() => rows.itemAt(0)?.openMenu())
    }

    Timer { id: again; interval: 8000; running: true; onTriggered: panel.searchedAWhile = true }

    // Mientras la lista se acorta, una fila puede quedarse un instante sin cámara.
    readonly property var noCamera: ({ kind: "", name: "", address: "", manufacturer: "",
        model: "", state: "", source: "", inUse: false, paired: false, shooter: false, auto: false })
    function describe(camera) {
        if (!camera.inUse)
            return [qsTr("Wi-Fi"), camera.address, camera.manufacturer,
                    camera.paired ? qsTr("emparejada") : ""]
                .filter(x => x && x.length).join(" · ")
        switch (camera.state) {
        case "unresponsive": return qsTr("No responde · reintentando…")
        case "reconnecting": return qsTr("Sin conexión · reintentando…")
        case "connecting": return qsTr("Conectando…")
        case "connected":
            if (camera.kind === "demo") return qsTr("Modo demostración: fotos de prueba, sin cámara")
            if (camera.kind === "wifi") return qsTr("Conectada por Wi-Fi · %1").arg(camera.address)
            if (camera.kind === "folder") return qsTr("Conectada")
            return camera.model.length && camera.model !== camera.name
                   ? qsTr("Conectada por USB · %1").arg(camera.model) : qsTr("Conectada por USB")
        }
        return qsTr("Sin conexión")
    }

    implicitHeight: content.implicitHeight + Theme.s2 * 2
    radius: Theme.radius + 2
    color: Theme.surface
    border.width: 1
    border.color: Theme.hairline

    ColumnLayout {
        id: content
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: Theme.s2
        spacing: Theme.s1

        // Ninguna a la vista: se busca y se dice qué hacer.
        CameraRow {
            objectName: "cameraSearching"
            visible: panel.deck.listed.length === 0
            state: panel.searchedAWhile ? "disconnected" : "connecting"
            title: panel.searchedAWhile ? qsTr("No se ve ninguna cámara") : qsTr("Buscando cámaras…")
            detail: qsTr("Pon la cámara en «PC Remote», en la misma Wi-Fi que este ordenador, o conéctala por USB.")
        }
        Repeater {
            id: rows
            // Por número: cambiar de estado no rehace la fila ni le quita el foco.
            model: panel.deck.listed.length
            CameraRow {
                id: row
                required property int index
                readonly property var modelData: panel.deck.listed[index] || panel.noCamera
                function openMenu() { options.open() }
                interactive: true
                state: modelData.state
                title: modelData.name
                detail: panel.describe(modelData)
                shooter: modelData.shooter && panel.deck.cameras.length > 1
                automatic: modelData.auto
                action: modelData.inUse ? "" : qsTr("Usar")
                onActivated: {
                    if (modelData.inUse) openMenu()
                    else panel.deck.connectCamera(modelData.source)
                }
                CameraMenu {
                    id: options
                    camera: row.modelData
                    x: row.width - width
                    y: row.height + Theme.s1
                }
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.s3
            Layout.rightMargin: Theme.s3
            visible: panel.waitingOnCamera
            wrapMode: Text.WordWrap
            color: Theme.warn
            font.pixelSize: Theme.textSm
            text: qsTr("Si la cámara lo pide, acepta la conexión en su pantalla.")
        }

        // Windows: una Sony por USB sin WinUSB. Se explica cómo cambiarlo con Zadig.
        UsbGuide {
            visible: App.needsUsbDriver && !panel.demo
            Layout.fillWidth: true
            onRetry: { App.refreshUsbDriver(); panel.deck.connectManually("usb") }
        }

        Rectangle {
            visible: !panel.demo
            Layout.fillWidth: true
            Layout.leftMargin: Theme.s2
            Layout.rightMargin: Theme.s2
            implicitHeight: 1
            color: Theme.hairline
        }

        // Cuando una cámara no aparece sola.
        Flow {
            visible: !panel.demo
            Layout.fillWidth: true
            Layout.margins: Theme.s2
            spacing: Theme.s3
            GoldButton {
                text: qsTr("Buscar otra vez")
                compact: true
                onClicked: { panel.searchedAWhile = false; again.restart(); App.rescanNetwork() }
            }
            GoldButton {
                visible: !panel.usbListed
                text: qsTr("Conectar por USB")
                compact: true
                onClicked: { App.refreshUsbDriver(); panel.deck.connectManually("usb") }
            }
            GoldButton {
                text: qsTr("Conectar por IP")
                compact: true
                onClicked: { panel.showIp = !panel.showIp; if (panel.showIp) ipField.forceActiveFocus() }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.s2
            Layout.topMargin: 0
            visible: panel.showIp && !panel.demo
            spacing: Theme.s2
            TextField {
                id: ipField
                objectName: "cameraIp"
                Layout.fillWidth: true
                placeholderText: qsTr("IP que muestra la cámara, p. ej. 192.168.1.31")
                placeholderTextColor: Theme.muted
                color: Theme.cream
                selectByMouse: true
                inputMethodHints: Qt.ImhPreferNumbers
                Accessible.name: qsTr("Dirección IP de la cámara")
                background: Rectangle { implicitHeight: 36; color: Theme.bg; radius: Theme.radius; border.width: 1; border.color: ipField.activeFocus ? Theme.gold : Theme.hairline }
                onAccepted: connectIpButton.clicked()
            }
            GoldButton {
                id: connectIpButton
                text: qsTr("Conectar")
                compact: true
                enabled: ipField.text.trim().length > 0
                onClicked: if (App.connectIp(ipField.text)) { ipField.text = ""; panel.showIp = false }
            }
        }
    }

    component CameraRow: Rectangle {
        id: base
        property string state
        property string title
        property string detail
        /// Texto a la derecha de una cámara por usar; vacío = «⋯» (sus opciones).
        property string action
        property bool interactive: false
        property bool shooter: false
        property bool automatic: false
        signal activated()

        Layout.fillWidth: true
        implicitHeight: 56
        radius: Theme.panelRadius
        color: interactive && (hover.hovered || activeFocus) ? Theme.surfaceHigh : "transparent"
        activeFocusOnTab: interactive
        Accessible.role: interactive ? Accessible.Button : Accessible.StaticText
        Accessible.name: qsTr("Cámara %1: %2").arg(title).arg(detail)
        Accessible.onPressAction: base.activated()
        Keys.onReturnPressed: base.activated()
        Keys.onSpacePressed: base.activated()
        HoverHandler { id: hover; enabled: base.interactive; cursorShape: Qt.PointingHandCursor }
        TapHandler { enabled: base.interactive; onTapped: base.activated() }
        FocusRing { visible: base.activeFocus }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Theme.s3
            anchors.rightMargin: Theme.s3
            spacing: Theme.s3
            StatusDot { state: base.state }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Text {
                    Layout.fillWidth: true
                    text: base.title
                    color: Theme.cream
                    font.pixelSize: Theme.textMd
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    text: base.detail
                    color: base.action.length || base.state === "connected"
                           || base.state === "disconnected" || !base.interactive
                           ? Theme.muted : Theme.warn
                    font.pixelSize: Theme.textSm
                    elide: Text.ElideRight
                }
            }
            Text {
                visible: base.shooter
                text: qsTr("◎ dispara")
                color: Theme.gold
                font.pixelSize: Theme.textXs
            }
            Text {
                visible: base.automatic
                text: qsTr("auto")
                color: Theme.muted
                font.pixelSize: Theme.textXs
            }
            Text {
                visible: base.interactive
                text: base.action.length ? base.action : "⋯"
                color: hover.hovered ? Theme.goldBright : Theme.gold
                font.pixelSize: base.action.length ? Theme.textSm : Theme.textLg
                font.weight: base.action.length ? Font.DemiBold : Font.Normal
            }
        }
    }
}
