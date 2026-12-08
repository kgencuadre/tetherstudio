import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
import TetherStudio

// «Exportar selección» (CAP-70–74): la lista de nombres que el fotógrafo pega
// en Lightroom o Capture One. Las opciones se recuerdan.
Popup {
    id: sheet
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 640
    height: Math.min(parent.height - 80, 680)
    modal: true
    focus: true
    padding: Theme.s6
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    // Preferencias por perfil (sin perfil, las de este equipo).
    readonly property string prefix: "export/" + (App.activeProfileId || "local") + "/"
    function pref(key, fallback) { return App.pref(prefix + key, fallback) }
    property bool picked: true
    property var stars: []              // [1–5]
    property string grouping: "category"  // category | single
    property string separator: "lines"    // lines | comma
    property string naming: "arw"         // bare | arw | jpg | both | number
    property bool includeBill: false
    function loadPrefs() {
        picked = pref("picked", true)
        stars = String(pref("stars", "")).split(",").filter(x => x.length).map(Number)
        grouping = pref("grouping", "category")
        separator = pref("separator", "lines")
        naming = pref("naming", "arw")
        includeBill = pref("includeBill", false)
    }
    function savePrefs() {
        App.setPref(prefix + "picked", picked)
        App.setPref(prefix + "stars", stars.join(","))
        App.setPref(prefix + "grouping", grouping)
        App.setPref(prefix + "separator", separator)
        App.setPref(prefix + "naming", naming)
        App.setPref(prefix + "includeBill", includeBill)
    }
    function toggleStar(n) {
        stars = stars.includes(n) ? stars.filter(x => x !== n) : stars.concat([n])
        optionsChanged()
    }
    readonly property var allStars: [1, 2, 3, 4, 5]
    readonly property bool allChosen: picked && allStars.every(n => stars.includes(n))
    function chooseAll(on) {
        picked = on
        stars = on ? allStars.slice() : []
        optionsChanged()
    }
    // Cambiar una opción rehace la lista (es lo que se pidió) y se recuerda.
    function optionsChanged() { if (visible) { savePrefs(); regenerate(true) } }
    // Lo último generado: si la caja sigue igual, se puede rehacer; si el usuario
    // la editó, no se le pisan los cambios cuando llega una foto.
    property string lastGenerated: ""
    function regenerate(force) {
        const fresh = App.deal.exportList({ picked: picked, stars: stars, grouping: grouping,
                                            separator: separator, naming: naming,
                                            includeBill: includeBill && App.deal.bill.hasDeal })
        if (force || box.text === lastGenerated) box.text = fresh
        lastGenerated = fresh
        status = ""
    }
    property string status: ""
    onAboutToShow: loadPrefs()
    onOpened: {
        regenerate(true)
        App.taildrop.clearResult()
        const first = selectAll.enabled ? selectAll : clearAll
        first.forceActiveFocus(Qt.TabFocusReason)
    }
    Connections {
        target: App.photos
        function onCountsChanged() { if (sheet.visible) sheet.regenerate(false) }
    }

    FileDialog {
        id: txtSaver
        title: qsTr("Guardar la lista")
        fileMode: FileDialog.SaveFile
        nameFilters: [qsTr("Texto (*.txt)")]
        onAccepted: sheet.status = App.saveText(selectedFile.toString(), box.text)
                                   ? qsTr("Guardado ✓") : qsTr("No se pudo guardar")
    }

    TaildropDevicePicker {
        id: devicePicker
        payload: box.text
    }

    Overlay.modal: Rectangle { color: Theme.scrim }
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.normal } }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.fast } }
    background: Rectangle {
        color: Theme.surface
        radius: Theme.radius + 4
        border.width: 1
        border.color: Theme.hairlineStrong
    }

    contentItem: ColumnLayout {
        spacing: Theme.s4

        Text {
            Layout.fillWidth: true
            text: qsTr("Exportar selección")
            color: Theme.cream
            font.family: Theme.display
            font.pixelSize: Theme.titleMd - 6
        }
        // En la misma fila que el nombre: no quitan alto a la lista.
        RowLayout {
            spacing: Theme.s2
            Text {
                Layout.fillWidth: true
                text: qsTr("Fotos de «%1»").arg(App.sessionName)
                color: Theme.creamDim
                font.pixelSize: Theme.textSm
                elide: Text.ElideRight
            }
            GoldButton {
                id: selectAll
                objectName: "exportSelectAll"
                text: qsTr("Seleccionar todas")
                compact: true
                enabled: !sheet.allChosen
                onClicked: sheet.chooseAll(true)
            }
            GoldButton {
                id: clearAll
                objectName: "exportClearAll"
                text: qsTr("Borrar selección")
                compact: true
                enabled: sheet.picked || sheet.stars.length > 0
                onClicked: sheet.chooseAll(false)
            }
        }

        // Categorías: cada casilla con su número.
        Flow {
            Layout.fillWidth: true
            spacing: Theme.s2
            GoldButton {
                text: qsTr("Elegidas · %1").arg(App.photos.pickedCount)
                compact: true
                primary: sheet.picked
                Accessible.role: Accessible.CheckBox
                Accessible.checked: sheet.picked
                onClicked: { sheet.picked = !sheet.picked; sheet.optionsChanged() }
            }
            Repeater {
                model: [5, 4, 3, 2, 1]
                GoldButton {
                    required property int modelData
                    text: "★" + modelData + " · " + App.photos.starCounts[modelData]
                    compact: true
                    primary: sheet.stars.includes(modelData)
                    Accessible.role: Accessible.CheckBox
                    Accessible.checked: primary
                    onClicked: sheet.toggleStar(modelData)
                }
            }
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: Theme.s4
            rowSpacing: Theme.s2
            Label { text: qsTr("Agrupar"); color: Theme.muted; font.pixelSize: Theme.textSm }
            HouseCombo {
                Layout.fillWidth: true
                readonly property var values: ["category", "single"]
                model: [qsTr("Por categoría, con títulos"), qsTr("Una sola lista, sin repetidas")]
                currentIndex: Math.max(0, values.indexOf(sheet.grouping))
                onActivated: (i) => { sheet.grouping = values[i]; sheet.optionsChanged() }
                Accessible.name: qsTr("Agrupar")
            }
            Label { text: qsTr("Separar"); color: Theme.muted; font.pixelSize: Theme.textSm }
            HouseCombo {
                Layout.fillWidth: true
                readonly property var values: ["lines", "comma"]
                model: [qsTr("Una por línea"), qsTr("Con comas (Lightroom, Capture One)")]
                currentIndex: Math.max(0, values.indexOf(sheet.separator))
                onActivated: (i) => { sheet.separator = values[i]; sheet.optionsChanged() }
                Accessible.name: qsTr("Separar")
            }
            Label { text: qsTr("Nombre"); color: Theme.muted; font.pixelSize: Theme.textSm }
            HouseCombo {
                Layout.fillWidth: true
                readonly property var values: ["bare", "arw", "jpg", "both", "number"]
                model: [qsTr("Sin extensión"), ".ARW", ".JPG", qsTr("Ambas (.JPG y .ARW)"), qsTr("Solo el número")]
                currentIndex: Math.max(0, values.indexOf(sheet.naming))
                onActivated: (i) => { sheet.naming = values[i]; sheet.optionsChanged() }
                Accessible.name: qsTr("Nombre de cada foto")
            }
        }
        RowLayout {
            visible: App.deal.bill.hasDeal === true
            spacing: Theme.s3
            GoldSwitch {
                text: qsTr("Incluir el paquete y la cuenta")
                checked: sheet.includeBill
                onToggled: { sheet.includeBill = checked; sheet.optionsChanged() }
            }
            Label { text: qsTr("Incluir el paquete y la cuenta"); color: Theme.creamDim; font.pixelSize: Theme.textSm }
        }

        ScrollView {
            objectName: "exportList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            TextArea {
                id: box
                placeholderText: qsTr("No hay fotos con esta selección.")
                placeholderTextColor: Theme.muted
                color: Theme.cream
                font.family: "Menlo"
                font.pixelSize: Theme.textSm
                selectByMouse: true
                wrapMode: TextEdit.Wrap
                background: Rectangle { color: Theme.bg; radius: Theme.radius; border.width: 1; border.color: box.activeFocus ? Theme.gold : Theme.hairline }
                Accessible.name: qsTr("Lista de archivos (se puede editar)")
                onTextChanged: if (box.text !== sheet.lastGenerated) sheet.status = ""
                // Tab sale de la caja en vez de escribir un tabulador.
                Keys.onTabPressed: nextItemInFocusChain(true).forceActiveFocus(Qt.TabFocusReason)
                Keys.onBacktabPressed: nextItemInFocusChain(false).forceActiveFocus(Qt.BacktabFocusReason)
            }
        }

        // Enviar al iMac por Taildrop (CAP-73). La primera vez pregunta el equipo.
        RowLayout {
            id: taildropRow
            readonly property var drop: App.taildrop
            readonly property string stateText: {
                switch (drop.state) {
                case "listing": return qsTr("Buscando equipos…")
                case "sending": return qsTr("Enviando a %1…").arg(drop.device)
                case "sent": return qsTr("Enviado a %1 ✓").arg(drop.device)
                case "offline": return qsTr("%1 está apagado o sin conexión").arg(drop.device)
                case "missing": return qsTr("Tailscale no está instalado en este equipo")
                case "error": return drop.detail.length ? drop.detail : qsTr("No se pudo enviar")
                default: return drop.device.length ? qsTr("Equipo: %1").arg(drop.device) : ""
                }
            }
            Layout.fillWidth: true
            spacing: Theme.s3
            GoldButton {
                text: qsTr("Enviar al iMac")
                compact: true
                enabled: box.text.length > 0 && taildropRow.drop.state !== "sending"
                onClicked: {
                    if (taildropRow.drop.device.length === 0) devicePicker.open()
                    else taildropRow.drop.send(box.text, App.sessionName)
                }
            }
            GoldButton {
                text: qsTr("Cambiar equipo")
                compact: true
                visible: taildropRow.drop.device.length > 0
                onClicked: devicePicker.open()
            }
            Text {
                Layout.fillWidth: true
                text: taildropRow.stateText
                color: taildropRow.drop.state === "sent" ? Theme.ok
                     : ["offline", "missing", "error"].includes(taildropRow.drop.state) ? Theme.warn
                     : Theme.creamDim
                font.pixelSize: Theme.textSm
                elide: Text.ElideRight
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s3
            Text {
                Layout.fillWidth: true
                text: sheet.status
                color: Theme.ok
                font.pixelSize: Theme.textSm
            }
            GoldButton { text: qsTr("Cerrar"); onClicked: sheet.close() }
            GoldButton {
                text: qsTr("Enviar por correo")
                enabled: box.text.length > 0
                onClicked: App.emailText(box.text)
            }
            GoldButton {
                text: qsTr("Guardar .txt…")
                enabled: box.text.length > 0
                onClicked: {
                    txtSaver.currentFolder = App.fileUrl(App.exportFolder())
                    txtSaver.selectedFile = App.fileUrl(App.exportFolder(), App.sessionName + ".txt")
                    txtSaver.open()
                }
            }
            GoldButton {
                text: qsTr("Copiar")
                primary: true
                enabled: box.text.length > 0
                onClicked: { App.copyText(box.text); sheet.status = qsTr("Copiado ✓") }
            }
        }
    }
}
