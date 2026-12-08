import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Paquete de la sesión: cuenta detallada y cambio de paquete, anticipo y
// maquillaje. La sesión guarda una copia del paquete elegido.
Popup {
    id: sheet
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent.width - 80, 560)
    modal: true
    focus: true
    padding: Theme.s6
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    readonly property var deal: App.deal
    readonly property var catalog: deal.catalog
    readonly property var bill: deal.bill

    // Lo que se está eligiendo (se aplica con «Guardar»).
    property string type: ""
    property string packageName: ""
    property int advanceIndex: 0   // índice en advanceOptions
    property string otherAmount: ""
    property string makeup: "none"
    readonly property var packages: deal.packagesFor(type)
    readonly property var advanceOptions: {
        const list = [{ text: qsTr("Sin anticipo"), amount: 0 }]
        for (const a of catalog.advances) list.push({ text: a.text, amount: a.amount })
        list.push({ text: qsTr("Todo el paquete"), all: true })
        list.push({ text: qsTr("Otro monto…"), other: true })
        return list
    }

    onOpened: {
        const first = catalog.packages.length ? typeBox : cancel
        first.forceActiveFocus(Qt.TabFocusReason)
    }
    onAboutToShow: {
        type = bill.hasDeal && bill.sessionType ? bill.sessionType : (catalog.sessionTypes[0] || "")
        packageName = bill.hasDeal ? bill.packageName : ""
        makeup = bill.hasDeal ? bill.makeup : "none"
        otherAmount = ""
        advanceIndex = 0
        if (bill.hasDeal) {
            const i = advanceOptions.findIndex(o => o.amount === bill.advance)
            if (i >= 0) advanceIndex = i
            else if (bill.advance > 0) { advanceIndex = advanceOptions.length - 1; otherAmount = String(bill.advance) }
        }
    }

    function save() {
        const opt = advanceOptions[advanceIndex]
        const spec = { type: type, package: packageName, makeup: makeup,
                       allPackage: opt.all === true,
                       advance: opt.other ? Math.max(0, parseInt(otherAmount || "0", 10) || 0) : (opt.amount || 0) }
        if (deal.apply(spec)) close()
    }

    Overlay.modal: Rectangle { color: Theme.scrim }
    background: Rectangle {
        color: Theme.surface
        radius: Theme.radius + 4
        border.width: 1
        border.color: Theme.hairlineStrong
    }

    component Caption: Label { color: Theme.muted; font.pixelSize: Theme.textSm }
    component Line: RowLayout {
        property string label
        property string value
        property bool strong: false
        Layout.fillWidth: true
        Text { Layout.fillWidth: true; text: parent.label; color: parent.strong ? Theme.cream : Theme.creamDim; font.pixelSize: Theme.textMd; font.weight: parent.strong ? Font.DemiBold : Font.Normal }
        Text { text: parent.value; color: parent.strong ? Theme.gold : Theme.cream; font.pixelSize: Theme.textMd; font.weight: parent.strong ? Font.DemiBold : Font.Normal; font.features: { "tnum": 1 } }
    }

    contentItem: ColumnLayout {
        spacing: Theme.s3

        Text {
            text: qsTr("Paquete de «%1»").arg(App.sessionName)
            color: Theme.cream
            font.family: Theme.display
            font.pixelSize: Theme.titleSm
            Layout.fillWidth: true
            elide: Text.ElideRight
        }

        Text {
            Layout.fillWidth: true
            visible: sheet.catalog.packages.length === 0
            text: qsTr("El perfil activo no tiene paquetes. Créalos en Ajustes → Paquetes y precios.")
            color: Theme.warn
            wrapMode: Text.WordWrap
            font.pixelSize: Theme.textSm
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: Theme.s4
            rowSpacing: Theme.s3
            visible: sheet.catalog.packages.length > 0

            Caption { text: qsTr("Tipo de sesión") }
            HouseCombo {
                id: typeBox
                Layout.fillWidth: true
                model: sheet.catalog.sessionTypes
                currentIndex: Math.max(0, sheet.catalog.sessionTypes.indexOf(sheet.type))
                onActivated: (i) => { sheet.type = sheet.catalog.sessionTypes[i]; sheet.packageName = "" }
                Accessible.name: qsTr("Tipo de sesión")
            }
            Caption { text: qsTr("Paquete") }
            HouseCombo {
                id: packageBox
                Layout.fillWidth: true
                model: sheet.packages.map(p => qsTr("%1 · %2 fotos · %3").arg(p.name).arg(p.included).arg(p.priceText))
                currentIndex: sheet.packages.findIndex(p => p.name === sheet.packageName)
                displayText: currentIndex < 0 ? qsTr("Elige un paquete") : currentText
                onActivated: (i) => sheet.packageName = sheet.packages[i].name
                Accessible.name: qsTr("Paquete")
            }
            Caption { text: qsTr("Anticipo") }
            RowLayout {
                Layout.fillWidth: true
                HouseCombo {
                    Layout.fillWidth: true
                    model: sheet.advanceOptions.map(o => o.text)
                    currentIndex: sheet.advanceIndex
                    onActivated: (i) => sheet.advanceIndex = i
                    Accessible.name: qsTr("Anticipo")
                }
                TextField {
                    visible: sheet.advanceOptions[sheet.advanceIndex].other === true
                    Layout.preferredWidth: 140
                    text: sheet.otherAmount
                    placeholderText: qsTr("Monto")
                    inputMethodHints: Qt.ImhDigitsOnly
                    placeholderTextColor: Theme.muted
                    color: Theme.cream
                    background: Rectangle { implicitHeight: 40; color: Theme.surface; radius: Theme.radius; border.width: 1; border.color: parent.activeFocus ? Theme.gold : Theme.hairline }
                    validator: RegularExpressionValidator { regularExpression: /[0-9]{0,12}/ }
                    onTextEdited: sheet.otherAmount = text
                    Accessible.name: qsTr("Otro monto de anticipo")
                }
            }
            Caption { text: qsTr("Maquillaje"); visible: sheet.catalog.makeupEnabled }
            Segmented {
                visible: sheet.catalog.makeupEnabled
                options: [qsTr("Sin maquillaje"), qsTr("Pagado"), qsTr("Por pagar")]
                current: ["none", "paid", "due"].indexOf(sheet.makeup)
                onPicked: (i) => sheet.makeup = ["none", "paid", "due"][i]
            }
        }

        // Cuenta actual de la sesión.
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.hairline; visible: sheet.bill.hasDeal }
        ColumnLayout {
            Layout.fillWidth: true
            visible: sheet.bill.hasDeal === true
            spacing: Theme.s1
            Line { label: qsTr("%1 · %2 fotos incluidas").arg(sheet.bill.packageName || "").arg(sheet.bill.included || 0); value: sheet.bill.priceText || "" }
            Line { label: qsTr("%1 extra × %2").arg(sheet.bill.extra || 0).arg(sheet.bill.unitText || ""); value: sheet.bill.extraText || "" }
            Line { visible: sheet.bill.makeup !== "none"; label: sheet.bill.makeup === "paid" ? qsTr("Maquillaje (pagado)") : qsTr("Maquillaje (por pagar)"); value: sheet.bill.makeupText || "" }
            Line { label: qsTr("Total"); value: sheet.bill.totalText || ""; strong: true }
            Line { label: qsTr("Pagado"); value: sheet.bill.paidText || "" }
            Line { label: qsTr("Falta"); value: sheet.bill.dueText || ""; strong: true }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.s3
            spacing: Theme.s3
            GoldButton {
                visible: sheet.bill.hasDeal === true
                text: qsTr("Quitar paquete")
                compact: true
                onClicked: { sheet.deal.clear(); sheet.close() }
            }
            Item { Layout.fillWidth: true }
            GoldButton { id: cancel; text: qsTr("Cancelar"); compact: true; onClicked: sheet.close() }
            GoldButton {
                text: qsTr("Guardar")
                primary: true
                enabled: sheet.packageName.length > 0
                onClicked: sheet.save()
            }
        }
    }
}
