import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Cuenta del paquete en una cápsula de dos líneas: nombre y elegidas de las
// incluidas arriba, avance en medio y lo que queda (y falta) abajo. Así se lee
// entera también en ventanas estrechas. Ámbar al pasarse. Al tocarla se abre la
// cuenta; sin paquete, ofrece asignarlo.
AbstractButton {
    id: pill
    readonly property var bill: App.deal.bill
    readonly property bool hasDeal: bill.hasDeal === true
    readonly property bool over: hasDeal && bill.over === true
    readonly property color accent: over ? Theme.warn : Theme.gold
    readonly property string status: {
        if (!hasDeal) return ""
        const left = bill.included - bill.picked
        let text = left > 0 ? qsTr("quedan %1").arg(left)
                   : left === 0 ? qsTr("completo") : qsTr("%1 extra").arg(bill.extra)
        if (bill.showPrices) {
            if (left < 0) text += qsTr(" (%1)").arg(bill.extraText)  // lo que cuestan las extras
            text += qsTr(" · Falta %1").arg(bill.dueText)
        }
        return text
    }

    implicitHeight: Theme.touchSm + 2 * Theme.s1
    implicitWidth: Math.max(300, implicitContentWidth + leftPadding + rightPadding)
    topPadding: Theme.s1
    bottomPadding: Theme.s1
    leftPadding: Theme.s6
    rightPadding: Theme.s6
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
    Accessible.name: hasDeal ? qsTr("Paquete: %1").arg(bill.summary) : qsTr("Asignar paquete")

    background: Rectangle {
        radius: height / 2
        color: pill.down ? Theme.chip : pill.hovered && pill.enabled ? Theme.chip : Theme.track
        border.width: 1
        border.color: pill.over ? Theme.warn : Theme.hairline
        FocusRing { visible: pill.visualFocus }
    }

    contentItem: ColumnLayout {
        spacing: 1
        Text {
            visible: !pill.hasDeal
            Layout.fillWidth: true
            Layout.fillHeight: true
            text: qsTr("+ Asignar paquete")
            color: Theme.cream
            font.pixelSize: Theme.textMd
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        RowLayout {
            visible: pill.hasDeal
            Layout.fillWidth: true
            spacing: Theme.s4
            Text {
                // Solo un nombre larguísimo, sin sitio, acaba en «…».
                Layout.fillWidth: true
                text: pill.hasDeal ? pill.bill.packageName.toUpperCase() : ""
                color: Theme.creamDim
                font.pixelSize: Theme.textMd
                font.weight: Font.DemiBold
                font.letterSpacing: 0.6
                elide: Text.ElideRight
            }
            Text {
                text: pill.hasDeal ? qsTr("%1 / %2").arg(pill.bill.picked).arg(pill.bill.included) : ""
                color: pill.over ? Theme.warn : Theme.cream
                font.pixelSize: Theme.textMd
                font.weight: Font.Bold
                font.features: { "tnum": 1 }
            }
        }
        Rectangle {
            visible: pill.hasDeal
            Layout.fillWidth: true
            implicitHeight: 3
            radius: 2
            color: Theme.chip
            Rectangle {
                width: pill.hasDeal && pill.bill.included > 0
                       ? parent.width * Math.min(1, pill.bill.picked / pill.bill.included) : 0
                height: parent.height
                radius: parent.radius
                color: pill.accent
                Behavior on width { NumberAnimation { duration: Theme.normal } }
            }
        }
        Text {
            visible: pill.hasDeal
            Layout.fillWidth: true
            text: pill.status
            color: pill.over ? Theme.warn : Theme.creamDim
            font.pixelSize: Theme.textMd
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
    }
}
