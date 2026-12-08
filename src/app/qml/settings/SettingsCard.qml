import QtQuick
import QtQuick.Layouts
import TetherStudio

// Tarjeta de una página de Ajustes: título, frase opcional y sus ajustes.
Rectangle {
    id: card
    property string title
    property string note
    default property alias content: body.data
    Layout.fillWidth: true
    implicitHeight: body.implicitHeight + head.implicitHeight + Theme.s5 * 2 + Theme.s3
    color: Theme.surface
    opacity: enabled ? 1 : 0.55
    radius: Theme.radius + 2
    border.width: 1
    border.color: Theme.hairline

    ColumnLayout {
        id: head
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.s5 }
        spacing: 2
        Text { text: card.title; color: Theme.cream; font.pixelSize: Theme.textLg; font.weight: Font.DemiBold; visible: text.length > 0 }
        Text { Layout.fillWidth: true; text: card.note; visible: text.length > 0; color: Theme.muted; font.pixelSize: Theme.textSm; wrapMode: Text.WordWrap }
    }
    ColumnLayout {
        id: body
        anchors { left: parent.left; right: parent.right; top: head.bottom; margins: Theme.s5; topMargin: Theme.s3 }
        spacing: Theme.s3
    }
}
