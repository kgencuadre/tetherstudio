import QtQuick
import QtQuick.Controls.Basic
import TetherStudio

// Botón redondo con un símbolo (engranaje, perfiles…) y su ayuda.
RoundButton {
    id: control
    property string glyph
    property string tip
    implicitWidth: 52
    implicitHeight: 52
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Accessible.name: tip
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
    ToolTip.visible: hovered && tip.length > 0
    ToolTip.text: tip
    ToolTip.delay: 400
    contentItem: Text {
        text: control.glyph
        font.pixelSize: 20
        color: control.hovered ? Theme.goldBright : Theme.gold
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
    background: Rectangle {
        radius: width / 2
        color: control.down ? Theme.chip : control.hovered ? Theme.surfaceHigh : "transparent"
        border.width: 1
        border.color: control.hovered ? Theme.hairlineStrong : Theme.hairline
        FocusRing { visible: control.visualFocus }
    }
}
