import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Ajustes › Galería y visor (de este equipo, con o sin perfil).
ColumnLayout {
    spacing: Theme.s4
    SettingsCard {
        title: qsTr("Esquinas de las miniaturas")
        note: App.cornerRadius === 0 ? qsTr("Rectas") : qsTr("%1 px").arg(App.cornerRadius)
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s4
            Slider {
                Layout.fillWidth: true
                from: 0; to: 16; stepSize: 1
                value: App.cornerRadius
                onMoved: App.cornerRadius = value
                Accessible.name: qsTr("Redondeo de las esquinas")
            }
            Repeater {
                model: [[72, 48], [40, 60]]  // una horizontal y una vertical
                Rectangle {
                    required property var modelData
                    width: modelData[0]; height: modelData[1]
                    radius: App.cornerRadius
                    gradient: Gradient {
                        GradientStop { position: 0; color: Qt.rgba(Theme.gold.r, Theme.gold.g, Theme.gold.b, 0.9) }
                        GradientStop { position: 1; color: Theme.surfaceHigh }
                    }
                }
            }
        }
    }
    SettingsCard {
        title: qsTr("Visor")
        SwitchRow {
            label: qsTr("Abrir el visor a pantalla completa")
            checked: App.pref("viewerFullscreen", false)
            onToggled: (on) => App.setPref("viewerFullscreen", on)
        }
        SwitchRow {
            label: qsTr("Visor del cliente en otra pantalla")
            note: qsTr("Con un segundo monitor o TV, el visor (barra espaciadora o doble toque) se abre en la otra pantalla y la galería sigue en la del fotógrafo.")
            checked: App.pref("viewer/secondScreen", false)
            onToggled: (on) => App.setPref("viewer/secondScreen", on)
        }
    }
}
