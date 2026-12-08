import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Ajustes › Pantalla principal: dónde va el mosaico, cómo se mueve y cómo se ve.
ColumnLayout {
    id: page
    spacing: Theme.s4
    readonly property var look: App.mosaicLook
    readonly property var styles: ["mixed", "zoom", "pan", "slide", "flip"]
    readonly property var presets: ["joined", "classic", "open", "round"]
    NeedsProfile {}
    SettingsCard {
        title: qsTr("Mosaico")
        note: qsTr("Automático: a la izquierda en pantallas horizontales y arriba en verticales o estrechas.")
        enabled: App.activeProfileId.length > 0
        Segmented {
            options: [qsTr("Automático"), qsTr("Siempre a la izquierda"), qsTr("Siempre arriba")]
            current: ["auto", "left", "top"].indexOf(App.profile.mosaicPlacement || "auto")
            onPicked: (i) => App.setProfileValue("mosaicPlacement", ["auto", "left", "top"][i])
        }
        SliderRow {
            label: qsTr("Tamaño del mosaico")
            unit: "%"
            from: 30; to: 50
            value: App.profile.mosaicPercent || 35
            onMoved: (v) => App.setProfileValue("mosaicPercent", v)
        }
    }
    SettingsCard {
        title: qsTr("Movimiento")
        note: qsTr("Primero salen las fotos con estrellas y después las elegidas sin estrellas.")
        SwitchRow {
            label: qsTr("Rotar el mosaico")
            note: qsTr("Cambia de sesión cada 5 segundos.")
            checked: App.rotateMosaic
            onToggled: (on) => App.rotateMosaic = on
        }
        SwitchRow {
            label: qsTr("Mover las fotos")
            note: App.reduceMotion
                  ? qsTr("Ahora no se mueven: «Reducir movimiento» está activado en Avanzado.")
                  : qsTr("Acercamientos, recorridos, deslizamientos y giros. Vale para este equipo.")
            checked: page.look.motion
            onToggled: (on) => page.look.motion = on
        }
        Segmented {
            enabled: page.look.motion && !App.reduceMotion
            optionPadding: Theme.s3
            options: [qsTr("Variado"), qsTr("Acercar"), qsTr("Recorrer"), qsTr("Deslizar"), qsTr("Girar")]
            current: page.styles.indexOf(page.look.style)
            onPicked: (i) => page.look.style = page.styles[i]
        }
    }
    SettingsCard {
        title: qsTr("Separación y esquinas")
        note: qsTr("Elige un estilo o ajústalo a tu gusto. Vale para este equipo.")
        Segmented {
            optionPadding: Theme.s3
            options: [qsTr("Unido"), qsTr("Clásico"), qsTr("Abierto"), qsTr("Redondo")]
            current: page.presets.indexOf(page.look.preset)
            onPicked: (i) => page.look.applyPreset(page.presets[i])
        }
        SliderRow {
            label: qsTr("Espacio entre fotos")
            unit: "px"
            from: 0; to: 40
            value: page.look.gap
            onMoved: (v) => page.look.gap = v
        }
        SliderRow {
            label: qsTr("Margen con los bordes")
            unit: "px"
            from: 0; to: 64
            value: page.look.margin
            onMoved: (v) => page.look.margin = v
        }
        SliderRow {
            label: qsTr("Esquinas redondas")
            unit: "%"
            from: 0; to: 100
            value: page.look.rounding
            onMoved: (v) => page.look.rounding = v
        }
        // Vista previa en vivo, con el margen a la mitad.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 260
            color: Theme.bg
            radius: Theme.radius
            Mosaic {
                anchors.fill: parent
                anchors.margins: page.look.margin / 2
                captions: false
                slides: App.mosaic
                rotate: App.rotateMosaic
            }
        }
    }
}
