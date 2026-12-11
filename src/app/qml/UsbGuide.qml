import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TetherStudio

// Guía de USB en Windows (W3): hay una Sony por USB que todavía usa el controlador
// de Windows. Se explica el cambio a WinUSB con Zadig en cuatro dibujos, como en
// COMO-INSTALAR-USB.txt, y se abre Zadig con confirmación.
Rectangle {
    id: guide
    objectName: "usbGuide"
    signal retry()

    implicitHeight: content.implicitHeight + Theme.s4 * 2
    radius: Theme.radius + 2
    color: Theme.surface
    border.width: 1
    border.color: Theme.warn

    ColumnLayout {
        id: content
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: Theme.s4
        spacing: Theme.s3

        Text {
            Layout.fillWidth: true
            text: qsTr("La cámara USB necesita un paso en Windows")
            color: Theme.warn
            font.pixelSize: Theme.textLg
            font.weight: Font.DemiBold
            wrapMode: Text.WordWrap
        }
        Text {
            Layout.fillWidth: true
            text: qsTr("Windows la está usando con su propio controlador y Reveluz Capture no la ve. "
                       + "Se cambia una sola vez por cámara y por PC. Por Wi-Fi no hace falta.")
            color: Theme.creamDim
            font.pixelSize: Theme.textSm
            wrapMode: Text.WordWrap
        }

        GridLayout {
            Layout.fillWidth: true
            columns: guide.width > 620 ? 4 : 2
            columnSpacing: Theme.s2
            rowSpacing: Theme.s2

            Step {
                number: 1
                caption: qsTr("En la cámara: Menú > Red > «PC remoto». Conecta el cable.")
                drawing: Component { CameraDrawing {} }
            }
            Step {
                number: 2
                caption: qsTr("Abre Zadig y acepta el permiso de administrador.")
                drawing: Component { ShieldDrawing {} }
            }
            Step {
                number: 3
                caption: qsTr("Options > List All Devices. Elige la cámara (USB ID 054C) y «WinUSB».")
                drawing: Component { PickerDrawing {} }
            }
            Step {
                number: 4
                caption: qsTr("Pulsa «Replace Driver», espera y vuelve aquí.")
                drawing: Component { ReplaceDrawing {} }
            }
        }

        Flow {
            Layout.fillWidth: true
            spacing: Theme.s3
            GoldButton {
                objectName: "openZadig"
                visible: App.zadigAvailable
                text: qsTr("Abrir Zadig")
                compact: true
                onClicked: confirm.ask(qsTr("¿Abrir Zadig?"),
                    qsTr("Windows pedirá permiso de administrador. En Zadig elige solo la cámara Sony "
                         + "(USB ID 054C): cambiar otro aparato puede dejarlo sin funcionar."),
                    qsTr("Abrir Zadig"), false, () => App.openZadig())
            }
            GoldButton {
                text: qsTr("Ya está: conectar por USB")
                compact: true
                onClicked: guide.retry()
            }
        }
        Text {
            Layout.fillWidth: true
            visible: !App.zadigAvailable
            text: qsTr("No se encuentra zadig.exe junto a Reveluz Capture: vuelve a descomprimir el ZIP completo.")
            color: Theme.warn
            font.pixelSize: Theme.textSm
            wrapMode: Text.WordWrap
        }
    }

    ConfirmDialog { id: confirm }

    // Un paso: número, dibujo y una línea de texto.
    component Step: Rectangle {
        id: step
        property int number
        property string caption
        property Component drawing

        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.fillHeight: true  // las cuatro tarjetas igual de altas
        implicitHeight: stepContent.implicitHeight + Theme.s3 * 2
        radius: Theme.panelRadius
        color: Theme.bg
        Accessible.role: Accessible.StaticText
        Accessible.name: qsTr("Paso %1: %2").arg(number).arg(caption)

        ColumnLayout {
            id: stepContent
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Theme.s3
            spacing: Theme.s2
            Item {
                Layout.fillWidth: true
                implicitHeight: 64
                Rectangle {
                    width: 22; height: 22; radius: 11
                    color: Theme.gold
                    Text {
                        anchors.centerIn: parent
                        text: step.number
                        color: Theme.bg
                        font.pixelSize: Theme.textSm
                        font.weight: Font.Bold
                    }
                }
                Loader { anchors.centerIn: parent; sourceComponent: step.drawing }
            }
            Text {
                Layout.fillWidth: true
                text: step.caption
                color: Theme.cream
                font.pixelSize: Theme.textSm
                wrapMode: Text.WordWrap
            }
        }
    }

    // Cámara con «PC remoto» en pantalla y el cable hacia el ordenador.
    component CameraDrawing: Item {
        width: 104; height: 56
        Rectangle {
            x: 0; y: 10; width: 56; height: 38; radius: 5
            color: "transparent"; border.width: 2; border.color: Theme.cream
            Rectangle {
                anchors.centerIn: parent; width: 36; height: 22; radius: 2
                color: Theme.surfaceHigh; border.width: 1; border.color: Theme.gold
                Text { anchors.centerIn: parent; text: "PC"; color: Theme.gold; font.pixelSize: Theme.textXs; font.weight: Font.Bold }
            }
        }
        Rectangle { x: 6; y: 4; width: 14; height: 8; radius: 2; color: Theme.cream }
        Rectangle { x: 56; y: 28; width: 26; height: 2; color: Theme.gold }
        Rectangle {
            x: 82; y: 16; width: 22; height: 26; radius: 3
            color: "transparent"; border.width: 2; border.color: Theme.cream
        }
    }

    // Ventana de Zadig con el escudo del permiso de administrador.
    component ShieldDrawing: Item {
        width: 84; height: 56
        Rectangle {
            anchors.fill: parent; radius: 4
            color: "transparent"; border.width: 2; border.color: Theme.cream
            Rectangle { width: parent.width; height: 10; radius: 4; color: Theme.cream; opacity: 0.4 }
        }
        Text {
            anchors.centerIn: parent; anchors.verticalCenterOffset: 5
            text: "🛡"; color: Theme.gold; font.pixelSize: 24
        }
    }

    // Lista desplegable con la cámara elegida y «WinUSB» a la derecha de la flecha.
    component PickerDrawing: Column {
        spacing: 6
        Rectangle {
            width: 110; height: 20; radius: 3
            color: Theme.surfaceHigh; border.width: 1; border.color: Theme.gold
            Text { anchors.left: parent.left; anchors.leftMargin: 6; anchors.verticalCenter: parent.verticalCenter
                   text: "ILCE · 054C"; color: Theme.cream; font.pixelSize: Theme.textXs }
            Text { anchors.right: parent.right; anchors.rightMargin: 6; anchors.verticalCenter: parent.verticalCenter
                   text: "▾"; color: Theme.gold; font.pixelSize: Theme.textXs }
        }
        Row {
            spacing: 6
            Text { text: "→"; color: Theme.ok; font.pixelSize: Theme.textMd; font.weight: Font.Bold }
            Rectangle {
                width: 70; height: 20; radius: 3
                color: Theme.surfaceHigh; border.width: 1; border.color: Theme.gold
                Text { anchors.centerIn: parent; text: "WinUSB"; color: Theme.gold; font.pixelSize: Theme.textXs; font.weight: Font.Bold }
            }
        }
    }

    // El botón «Replace Driver» y la marca de terminado.
    component ReplaceDrawing: Row {
        spacing: 8
        Rectangle {
            width: 92; height: 26; radius: 4
            color: Theme.gold
            anchors.verticalCenter: parent.verticalCenter
            Text { anchors.centerIn: parent; text: "Replace Driver"; color: Theme.bg; font.pixelSize: Theme.textXs; font.weight: Font.Bold }
        }
        Text { text: "✓"; color: Theme.ok; font.pixelSize: 24; anchors.verticalCenter: parent.verticalCenter }
    }
}
