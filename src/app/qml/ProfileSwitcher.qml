import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import TetherStudio

// Cambio rápido de perfil: dos flechas junto al engranaje. Menú con los
// perfiles, «Sin perfil», «Nuevo perfil…», «Importar…» y «Exportar este perfil…»
// (archivo .tetherprofile, sin el PIN).
IconButton {
    id: switcher
    glyph: "⇅"
    tip: qsTr("Cambiar de perfil")
    onClicked: menu.open()

    FileDialog {
        id: importDialog
        title: qsTr("Importar un perfil")
        nameFilters: [qsTr("Perfiles de Reveluz Capture (*.tetherprofile)")]
        onAccepted: App.importProfile(selectedFile.toString())
    }
    FileDialog {
        id: exportDialog
        title: qsTr("Exportar este perfil")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "tetherprofile"
        nameFilters: [qsTr("Perfiles de Reveluz Capture (*.tetherprofile)")]
        onAccepted: App.exportProfile(selectedFile.toString())
    }

    HouseMenu {
        id: menu
        x: switcher.width - width
        y: switcher.height + Theme.s1
        Repeater {
            model: [{ id: "", name: qsTr("Sin perfil") }].concat(App.profiles)
            HouseMenuItem {
                required property var modelData
                text: modelData.name
                checkable: true
                checked: modelData.id === App.activeProfileId
                onTriggered: App.selectProfile(modelData.id)
            }
        }
        HouseMenuSeparator {}
        HouseMenuItem { text: qsTr("Nuevo perfil…"); onTriggered: App.newProfile("") }
        HouseMenuItem { text: qsTr("Importar…"); onTriggered: importDialog.open() }
        HouseMenuItem {
            text: qsTr("Exportar este perfil…")
            enabled: App.activeProfileId.length > 0
            onTriggered: {
                exportDialog.selectedFile = App.fileUrl(App.exportFolder(), App.studioTitle + ".tetherprofile")
                exportDialog.open()
            }
        }
    }
}
