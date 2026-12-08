import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Confirmación de la casa. «Cancelar» es la opción por defecto: Intro y Esc
// no borran nada; solo el botón de acción confirma.
Popup {
    id: dialog
    property string title
    property string text
    property string confirmText: qsTr("Aceptar")
    property bool destructive: false
    property var action: null   // función que se ejecuta al confirmar

    function ask(t, body, confirmLabel, destructiveAction, fn) {
        title = t
        text = body
        confirmText = confirmLabel
        destructive = destructiveAction
        action = fn
        open()
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 480
    modal: true
    focus: true
    padding: Theme.s6
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    onOpened: cancel.forceActiveFocus()

    Overlay.modal: Rectangle { color: Theme.scrim }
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
            text: dialog.title
            color: Theme.cream
            font.family: Theme.display
            font.pixelSize: Theme.titleSm + 4
            wrapMode: Text.WordWrap
        }
        Text {
            Layout.fillWidth: true
            text: dialog.text
            color: Theme.creamDim
            font.pixelSize: Theme.textMd
            wrapMode: Text.WordWrap
            visible: text.length > 0
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.s2
            spacing: Theme.s3
            Item { Layout.fillWidth: true }
            GoldButton {
                id: cancel
                text: qsTr("Cancelar")
                large: true
                onClicked: dialog.close()
            }
            GoldButton {
                text: dialog.confirmText
                primary: true
                large: true
                danger: dialog.destructive
                onClicked: {
                    const fn = dialog.action
                    dialog.action = null
                    dialog.close()
                    if (fn) fn()
                }
            }
        }
    }
}
