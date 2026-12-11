import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
import TetherStudio

// Ajustes › Perfil y marca (CAP-80): el perfil activo, su vista previa en vivo,
// nombre, acento, tipografías, imagen de marca e icono.
ColumnLayout {
    id: root
    spacing: Theme.s4
    readonly property var p: App.profile
    readonly property bool hasProfile: p.active === true

    FileDialog {
        id: brandDialog
        title: qsTr("Imagen de marca")
        nameFilters: [qsTr("Imágenes (*.png *.jpg *.jpeg *.webp *.svg)")]
        onAccepted: App.setProfileValue("brandImagePath", selectedFile.toString())
    }
    component Caption: Label { color: Theme.muted; font.pixelSize: Theme.textSm }
    component Note: Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.muted
        font.pixelSize: Theme.textXs
    }

    SettingsCard {
        title: qsTr("Perfil activo")
        note: root.hasProfile ? qsTr("Los ajustes se guardan en el perfil activo.")
                              : qsTr("Sin perfil: título «Reveluz Capture by Kg.Encuadre» y oro. Crea un perfil para personalizarlo.")
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.s3
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s3
                HouseCombo {
                    id: profilePicker
                    Layout.fillWidth: true
                    textRole: "name"
                    valueRole: "id"
                    model: [{ id: "", name: qsTr("Sin perfil") }].concat(App.profiles)
                    currentIndex: Math.max(0, indexOfValue(App.activeProfileId))
                    onActivated: App.selectProfile(currentValue)
                    Accessible.name: qsTr("Perfil activo")
                }
                GoldButton { text: qsTr("Nuevo perfil"); compact: true; onClicked: App.newProfile("") }
                GoldButton {
                    text: qsTr("Eliminar perfil")
                    compact: true
                    enabled: root.hasProfile
                    onClicked: App.deleteProfile(App.activeProfileId)
                }
            }

            // Vista previa en vivo: título y bloque del mosaico con el acento.
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 150
                radius: Theme.radius
                color: Theme.bg
                border.width: 1
                border.color: Theme.hairline
                clip: true
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: Theme.s4
                    spacing: Theme.s4
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        spacing: 4
                        Image {
                            visible: (root.p.brandImagePath || "").length > 0
                            source: visible ? App.fileUrl(root.p.brandImagePath) : ""
                            sourceSize.height: 28
                            fillMode: Image.PreserveAspectFit
                            Layout.alignment: Theme.titleAlign === Text.AlignHCenter ? Qt.AlignHCenter : Qt.AlignLeft
                        }
                        Text {
                            Layout.fillWidth: true
                            text: App.studioTitle
                            color: Theme.cream
                            font.family: Theme.titleFamily
                            font.pixelSize: Math.round((root.p.titleSize || 72) * 0.45)
                            horizontalAlignment: Theme.titleAlign
                            elide: Text.ElideRight
                        }
                        Rectangle { width: 40; height: 2; color: Theme.gold; Layout.alignment: Theme.titleAlign === Text.AlignHCenter ? Qt.AlignHCenter : Qt.AlignLeft }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredWidth: 1
                        radius: Theme.radius
                        gradient: Gradient {
                            GradientStop { position: 0; color: Qt.rgba(Theme.gold.r, Theme.gold.g, Theme.gold.b, 0.35) }
                            GradientStop { position: 1; color: Theme.surfaceHigh }
                        }
                        Text {
                            anchors.fill: parent
                            anchors.margins: Theme.s3
                            verticalAlignment: Text.AlignBottom
                            text: qsTr("Cada disparo, al instante.")
                            color: Theme.cream
                            font.family: Theme.overlayFamily
                            font.pixelSize: Math.round((root.p.overlaySize || 28) * 0.7)
                            horizontalAlignment: Theme.overlayAlign
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: Theme.s4
                rowSpacing: Theme.s3
                enabled: root.hasProfile
                opacity: enabled ? 1 : 0.5

                Caption { text: qsTr("Nombre del estudio") }
                TextField {
                    id: titleField
                    Layout.fillWidth: true
                    text: App.studioTitle
                    color: Theme.cream
                    font.pixelSize: Theme.textLg
                    selectByMouse: true
                    Accessible.name: qsTr("Nombre del estudio")
                    background: Rectangle { implicitHeight: 40; color: Theme.bg; radius: Theme.radius; border.width: 1; border.color: titleField.activeFocus ? Theme.gold : Theme.hairline }
                    onEditingFinished: App.studioTitle = text
                }

                Caption { text: qsTr("Color de acento") }
                Row {
                    spacing: Theme.s2
                    Repeater {
                        model: App.accentPalette()
                        Rectangle {
                            required property var modelData
                            width: Theme.touchSm; height: Theme.touchSm; radius: width / 2
                            color: modelData.color
                            border.width: Qt.colorEqual(modelData.color, App.accentColor) ? 3 : 1
                            border.color: Qt.colorEqual(modelData.color, App.accentColor) ? Theme.cream : Theme.hairline
                            ToolTip.visible: accentHover.hovered
                            ToolTip.text: modelData.name
                            HoverHandler { id: accentHover }
                            KeyTap {
                                Accessible.role: Accessible.RadioButton
                                Accessible.name: parent.modelData.name
                                onActivated: App.setProfileValue("accentHex", parent.modelData.hex)
                            }
                        }
                    }
                }

                Caption { text: qsTr("Título") }
                RowLayout {
                    spacing: Theme.s3
                    Segmented {
                        options: [qsTr("Serif"), "Inter"]
                        current: root.p.titleFont === "sans" ? 1 : 0
                        onPicked: (i) => App.setProfileValue("titleFont", i === 1 ? "sans" : "serif")
                    }
                    Segmented {
                        options: [qsTr("Izquierda"), qsTr("Centrado")]
                        current: root.p.titleAlignment === "center" ? 1 : 0
                        onPicked: (i) => App.setProfileValue("titleAlignment", i === 1 ? "center" : "left")
                    }
                }
                Caption { text: qsTr("Tamaño del título") }
                Slider {
                    Layout.fillWidth: true
                    from: 32; to: 120; stepSize: 2
                    value: root.p.titleSize || 72
                    onMoved: App.setProfileValue("titleSize", Math.round(value))
                    Accessible.name: qsTr("Tamaño del título")
                }

                Caption { text: qsTr("Bloque del mosaico") }
                RowLayout {
                    spacing: Theme.s3
                    Segmented {
                        options: [qsTr("Serif"), "Inter"]
                        current: root.p.overlayFont === "sans" ? 1 : 0
                        onPicked: (i) => App.setProfileValue("overlayFont", i === 1 ? "sans" : "serif")
                    }
                    Segmented {
                        options: [qsTr("Izquierda"), qsTr("Centrado")]
                        current: root.p.overlayAlignment === "center" ? 1 : 0
                        onPicked: (i) => App.setProfileValue("overlayAlignment", i === 1 ? "center" : "left")
                    }
                }
                Caption { text: qsTr("Tamaño del bloque") }
                Slider {
                    Layout.fillWidth: true
                    from: 16; to: 56; stepSize: 1
                    value: root.p.overlaySize || 28
                    onMoved: App.setProfileValue("overlaySize", Math.round(value))
                    Accessible.name: qsTr("Tamaño del bloque del mosaico")
                }

                Caption { text: qsTr("Imagen de marca") }
                RowLayout {
                    spacing: Theme.s3
                    Text {
                        Layout.fillWidth: true
                        text: (root.p.brandImagePath || "").length ? root.p.brandImagePath.split("/").pop() : qsTr("Ninguna")
                        color: Theme.creamDim
                        font.pixelSize: Theme.textSm
                        elide: Text.ElideMiddle
                    }
                    GoldButton { text: qsTr("Elegir…"); compact: true; onClicked: brandDialog.open() }
                    GoldButton {
                        text: qsTr("Quitar")
                        compact: true
                        visible: (root.p.brandImagePath || "").length > 0
                        onClicked: App.setProfileValue("brandImagePath", "")
                    }
                }

                Caption { text: qsTr("Icono de la app") }
                Flow {
                    Layout.fillWidth: true
                    spacing: Theme.s2
                    Repeater {
                        model: 10
                        Rectangle {
                            required property int index
                            readonly property bool chosen: (root.p.appIcon || 1) === index + 1
                            width: 52; height: 52; radius: Theme.panelRadius
                            color: chosen ? Theme.surfaceHigh : "transparent"
                            border.width: chosen ? 2 : 1
                            border.color: chosen ? Theme.gold : Theme.hairline
                            Image {
                                anchors.centerIn: parent
                                source: "image://appicon/" + (index + 1)
                                sourceSize: Qt.size(96, 96)
                                width: 40; height: 40
                            }
                            KeyTap {
                                Accessible.role: Accessible.RadioButton
                                Accessible.name: qsTr("Icono %1").arg(parent.index + 1)
                                onActivated: App.setProfileValue("appIcon", parent.index + 1)
                            }
                        }
                    }
                }
            }


        }
    }
}
