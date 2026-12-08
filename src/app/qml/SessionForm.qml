import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Datos de la sesión nueva: nombre de la cliente, tipo, paquete (solo los de
// ese tipo), anticipo y maquillaje. Sin paquetes en el perfil, solo el nombre.
GridLayout {
    id: form
    columnSpacing: Theme.s4
    rowSpacing: Theme.s3
    signal submitted()

    readonly property var catalog: App.deal.catalog
    readonly property bool hasPackages: catalog.packages.length > 0
    readonly property string clientName: nameField.text.trim()
    readonly property bool ready: clientName.length > 0
    property string type: catalog.sessionTypes.length ? catalog.sessionTypes[0] : ""
    property int packageIndex: -1  // -1 = sin paquete
    property int advanceIndex: 0
    property string makeup: "none"
    readonly property var packages: App.deal.packagesFor(type)
    readonly property var advanceOptions: {
        const list = [{ text: qsTr("Sin anticipo"), amount: 0 }]
        for (const a of catalog.advances) list.push({ text: a.text, amount: a.amount })
        list.push({ text: qsTr("Todo el paquete"), all: true })
        return list
    }
    onTypeChanged: packageIndex = -1

    function focusName() { nameField.forceActiveFocus() }
    function reset() { nameField.text = ""; packageIndex = -1; advanceIndex = 0; makeup = "none" }
    /// Lo que se pasa a App.newSession; vacío = sin paquete.
    function dealSpec() {
        if (packageIndex < 0 || packageIndex >= packages.length) return ({})
        const a = advanceOptions[advanceIndex]
        return { type: type, package: packages[packageIndex].name, makeup: makeup,
                 allPackage: a.all === true, advance: a.amount || 0 }
    }

    component Field: ColumnLayout {
        property string label
        default property alias content: holder.data
        Layout.fillWidth: true
        spacing: 4
        Label { text: parent.label; color: Theme.muted; font.pixelSize: Theme.textSm }
        Item { id: holder; Layout.fillWidth: true; implicitHeight: childrenRect.height }
    }

    Field {
        label: qsTr("Nombre de la cliente")
        Layout.columnSpan: form.columns
        RowLayout {
            width: parent.width
            spacing: Theme.s3
            TextField {
                id: nameField
                objectName: "sessionName"
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.touchLg
                leftPadding: Theme.s4
                placeholderText: qsTr("Con este nombre se crea la carpeta de la sesión")
                placeholderTextColor: Theme.muted
                color: Theme.cream
                font.pixelSize: Theme.textLg
                selectByMouse: true
                focus: true
                Accessible.name: qsTr("Nombre de la cliente")
                background: Rectangle {
                    implicitHeight: Theme.touchLg
                    color: Theme.surface
                    radius: Theme.panelRadius
                    border.width: 1
                    border.color: nameField.activeFocus ? Theme.gold : Theme.hairline
                }
                onAccepted: if (form.ready) form.submitted()
            }
            GoldButton {
                objectName: "sessionStart"
                Layout.preferredHeight: Theme.touchLg
                Layout.preferredWidth: Math.max(132, implicitWidth)
                large: true
                primary: true
                text: qsTr("Iniciar")
                enabled: form.ready
                Accessible.name: qsTr("Iniciar la sesión")
                onClicked: form.submitted()
            }
        }
    }
    Field {
        label: qsTr("Tipo de sesión")
        visible: form.hasPackages
        HouseCombo {
            id: typeBox
            objectName: "sessionType"
            width: parent.width
            model: form.catalog.sessionTypes
            currentIndex: Math.max(0, form.catalog.sessionTypes.indexOf(form.type))
            onActivated: (i) => form.type = form.catalog.sessionTypes[i]
            Accessible.name: qsTr("Tipo de sesión")
        }
    }
    Field {
        label: qsTr("Paquete contratado")
        visible: form.hasPackages
        HouseCombo {
            width: parent.width
            model: [qsTr("Sin paquete")].concat(form.packages.map(p => qsTr("%1 · %2 fotos · %3").arg(p.name).arg(p.included).arg(p.priceText)))
            currentIndex: form.packageIndex + 1
            onActivated: (i) => form.packageIndex = i - 1
            Accessible.name: qsTr("Paquete contratado")
        }
    }
    Field {
        label: qsTr("Anticipo")
        visible: form.hasPackages && form.packageIndex >= 0
        HouseCombo {
            width: parent.width
            model: form.advanceOptions.map(o => o.text)
            currentIndex: form.advanceIndex
            onActivated: (i) => form.advanceIndex = i
            Accessible.name: qsTr("Anticipo")
        }
    }
    Field {
        label: qsTr("Maquillaje")
        visible: form.hasPackages && form.packageIndex >= 0 && form.catalog.makeupEnabled
        Segmented {
            options: [qsTr("Sin maquillaje"), qsTr("Pagado"), qsTr("Por pagar")]
            current: ["none", "paid", "due"].indexOf(form.makeup)
            onPicked: (i) => form.makeup = ["none", "paid", "due"][i]
        }
    }
}
