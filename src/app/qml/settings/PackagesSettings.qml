import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Ajustes › Paquetes y precios: moneda, «Mostrar precios al cliente» y los
// paquetes con sus rebajas por cantidad. Cada cambio se guarda en el perfil.
ColumnLayout {
    id: root
    spacing: Theme.s4
    readonly property var catalog: App.deal.catalog
    // Copia de trabajo: se edita y se guarda entera.
    readonly property var list: JSON.parse(JSON.stringify(catalog.packages))
    function commit(l) { App.setProfileValue("packages", l) }
    function change(i, key, value) {
        const l = list.slice()
        l[i] = Object.assign({}, l[i], { [key]: value })
        commit(l)
    }
    /// Índice del paquete recién añadido: recibe el foco al crearse.
    property int justAdded: -1
    // Mientras la lista se acorta, una tarjeta puede quedarse un instante sin datos.
    readonly property var emptyPackage: ({ name: "", included: 0, price: 0, extraBase: 0,
                                           tiers: [], sessionTypes: [] })
    readonly property var emptyTier: ({ from: 1, percent: false, value: 0 })
    function addPackage() {
        // Los paquetes se guardan en un perfil: sin ninguno, se crea.
        if (!App.activeProfileId.length && !App.newProfile("").length) return
        justAdded = list.length
        commit(list.concat([{ name: qsTr("Paquete %1").arg(list.length + 1),
                              included: 10, price: 0, extraBase: 0,
                              tiers: [], sessionTypes: [] }]))
    }
    readonly property var currencies: ["CLP", "USD", "EUR", "MXN"]

    NeedsProfile {}
    SettingsCard {
        title: qsTr("Moneda y precios")
        enabled: App.activeProfileId.length > 0
        Segmented {
            options: [qsTr("Peso chileno"), qsTr("Dólar"), qsTr("Euro"), qsTr("Peso mexicano")]
            current: Math.max(0, root.currencies.indexOf(root.catalog.currency))
            onPicked: (i) => App.setProfileValue("currency", root.currencies[i])
        }
        SwitchRow {
            label: qsTr("Mostrar precios al cliente")
            note: qsTr("Apagado: en pantalla completa, en los avisos y en el modo cliente solo se ven cantidades.")
            checked: root.catalog.showPrices
            onToggled: (on) => App.setProfileValue("showPrices", on)
        }
    }

    Repeater {
        model: root.list.length
        SettingsCard {
            id: pack
            required property int index
            readonly property var pkg: root.list[index] || root.emptyPackage
            title: pkg.name || qsTr("Paquete sin nombre")
            note: qsTr("Rebaja por cantidad: se aplica el tramo más alto alcanzado a todas las fotos extra.")

            GridLayout {
                Layout.fillWidth: true
                columns: 4
                columnSpacing: Theme.s4
                rowSpacing: Theme.s3
                Label { text: qsTr("Nombre"); color: Theme.creamDim; font.pixelSize: Theme.textMd }
                HouseField {
                    id: nameField
                    objectName: "packageName"
                    Component.onCompleted: if (root.justAdded === pack.index) {
                        root.justAdded = -1
                        Qt.callLater(() => nameField.forceActiveFocus(Qt.TabFocusReason))
                    }
                    Layout.columnSpan: 3
                    Layout.fillWidth: true
                    text: pack.pkg.name
                    maximumLength: 80
                    onEditingFinished: if (text !== pack.pkg.name) root.change(pack.index, "name", text)
                    Accessible.name: qsTr("Nombre del paquete")
                }
                Label { text: qsTr("Fotos incluidas"); color: Theme.creamDim; font.pixelSize: Theme.textMd }
                HouseSpinBox {
                    from: 0; to: 10000
                    value: pack.pkg.included
                    onValueModified: root.change(pack.index, "included", value)
                    Accessible.name: qsTr("Fotos incluidas")
                }
                Label { text: qsTr("Precio del paquete"); color: Theme.creamDim; font.pixelSize: Theme.textMd }
                AmountField {
                    Layout.fillWidth: true
                    text: String(pack.pkg.price)
                    onEditingFinished: if (amount !== pack.pkg.price) root.change(pack.index, "price", amount)
                    Accessible.name: qsTr("Precio del paquete")
                }
                Label { text: qsTr("Por foto extra"); color: Theme.creamDim; font.pixelSize: Theme.textMd }
                AmountField {
                    Layout.fillWidth: true
                    text: String(pack.pkg.extraBase)
                    onEditingFinished: if (amount !== pack.pkg.extraBase) root.change(pack.index, "extraBase", amount)
                    Accessible.name: qsTr("Precio por foto extra")
                }
            }

            // Tramos: «desde N fotos extra» → precio fijo o % de descuento.
            Label { text: qsTr("Rebajas por cantidad"); color: Theme.creamDim; font.pixelSize: Theme.textMd }
            Repeater {
                model: pack.pkg.tiers.length
                RowLayout {
                    id: tier
                    required property int index
                    readonly property var info: pack.pkg.tiers[index] || root.emptyTier
                    readonly property bool percent: info.percent === true
                    function save(t) {
                        const tiers = pack.pkg.tiers.slice()
                        tiers[tier.index] = t
                        root.change(pack.index, "tiers", tiers)
                    }
                    Layout.fillWidth: true
                    spacing: Theme.s2
                    Label { text: qsTr("Desde"); color: Theme.creamDim; font.pixelSize: Theme.textMd }
                    HouseSpinBox {
                        from: 1; to: 10000
                        value: tier.info.from
                        onValueModified: tier.save(Object.assign({}, tier.info, { from: value }))
                        Accessible.name: qsTr("Desde cuántas fotos extra")
                    }
                    Label { text: qsTr("extra →"); color: Theme.creamDim; font.pixelSize: Theme.textMd }
                    Segmented {
                        options: [qsTr("Precio"), "%"]
                        current: tier.percent ? 1 : 0
                        onPicked: (i) => tier.save(i === 1 ? { from: tier.info.from, percent: true, value: 10 }
                                                           : { from: tier.info.from, percent: false, value: pack.pkg.extraBase })
                    }
                    AmountField {
                        Layout.preferredWidth: 130
                        text: String(tier.info.value)
                        onEditingFinished: tier.save({ from: tier.info.from, percent: tier.percent,
                                                       value: tier.percent ? Math.min(100, amount) : amount })
                        Accessible.name: tier.percent ? qsTr("Porcentaje de descuento") : qsTr("Precio por foto")
                    }
                    Item { Layout.fillWidth: true }
                    GoldButton {
                        text: "✕"
                        compact: true
                        Accessible.name: qsTr("Quitar este tramo")
                        onClicked: {
                            const t = pack.pkg.tiers.slice()
                            t.splice(tier.index, 1)
                            addTier.forceActiveFocus()  // esta fila desaparece
                            root.change(pack.index, "tiers", t)
                        }
                    }
                }
            }
            GoldButton {
                id: addTier
                text: qsTr("+ Añadir tramo")
                compact: true
                enabled: pack.pkg.tiers.length < 20
                onClicked: {
                    const t = pack.pkg.tiers.slice()
                    const last = t.length ? t[t.length - 1].from : 0
                    t.push({ from: last + 10, percent: false, value: pack.pkg.extraBase })
                    root.change(pack.index, "tiers", t)
                }
            }

            // Dónde se ofrece: ningún tipo marcado = en todos.
            Label { text: qsTr("Se ofrece en (ninguno = en todos)"); color: Theme.creamDim; font.pixelSize: Theme.textMd }
            Flow {
                Layout.fillWidth: true
                spacing: Theme.s2
                Repeater {
                    model: root.catalog.sessionTypes.length
                    GoldButton {
                        required property int index
                        readonly property string type: root.catalog.sessionTypes[index] || ""
                        readonly property bool on: pack.pkg.sessionTypes.includes(type)
                        text: type
                        compact: true
                        primary: on
                        Accessible.role: Accessible.CheckBox
                        Accessible.checked: on
                        onClicked: {
                            const types = pack.pkg.sessionTypes.filter(t => t !== type)
                            if (!on) types.push(type)
                            root.change(pack.index, "sessionTypes", types)
                        }
                    }
                }
            }
            GoldButton {
                Layout.alignment: Qt.AlignRight
                text: qsTr("Eliminar paquete")
                compact: true
                onClicked: {
                    const l = root.list.slice()
                    l.splice(pack.index, 1)
                    add.forceActiveFocus()  // esta tarjeta desaparece
                    root.commit(l)
                }
            }
        }
    }

    GoldButton {
        id: add
        objectName: "addPackage"
        enabled: root.list.length < 50
        text: qsTr("+ Añadir paquete")
        primary: true
        onClicked: root.addPackage()
    }
}
