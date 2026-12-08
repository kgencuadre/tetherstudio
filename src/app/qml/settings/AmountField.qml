import QtQuick
import TetherStudio

// Importe entero (sin decimales ni separadores), como máximo 12 cifras.
HouseField {
    readonly property real amount: parseInt(text || "0", 10) || 0
    inputMethodHints: Qt.ImhDigitsOnly
    validator: RegularExpressionValidator { regularExpression: /[0-9]{0,12}/ }
}
