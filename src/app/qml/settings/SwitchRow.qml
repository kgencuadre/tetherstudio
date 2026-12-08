import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Un interruptor con su texto y una nota debajo.
RowLayout {
    id: row
    property string label
    property string note
    property bool checked
    signal toggled(bool on)
    Layout.fillWidth: true
    spacing: Theme.s4
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 2
        Label { text: row.label; color: Theme.cream; font.pixelSize: Theme.textMd }
        Text {
            Layout.fillWidth: true
            visible: row.note.length > 0
            text: row.note
            wrapMode: Text.WordWrap
            color: Theme.muted
            font.pixelSize: Theme.textXs
        }
    }
    GoldSwitch { text: row.label; checked: row.checked; onToggled: row.toggled(checked) }
}
