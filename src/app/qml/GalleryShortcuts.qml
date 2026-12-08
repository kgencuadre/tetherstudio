import QtQuick
import TetherStudio

// Atajos de teclado de la galería (Anexo 3). Qué hace cada uno lo decide `page`.
Item {
    required property var page
    required property var photos
    required property var grid

    Shortcut { sequence: "Left"; enabled: page.gridKeys; onActivated: page.move(-1) }
    Shortcut { sequence: "Right"; enabled: page.gridKeys; onActivated: page.move(1) }
    Shortcut { sequence: "Up"; enabled: page.gridKeys; onActivated: page.move(-page.columns) }
    Shortcut { sequence: "Down"; enabled: page.gridKeys; onActivated: page.move(page.columns) }
    Shortcut { sequence: "Space"; enabled: page.gridKeys; onActivated: if (grid.currentIndex >= 0) page.openViewer(grid.currentIndex) }
    Shortcut { sequences: ["Return", "Enter"]; enabled: page.gridKeys; onActivated: page.enterKey() }
    Shortcut { sequences: ["1"]; enabled: page.keysActive; onActivated: page.rateKey(1) }
    Shortcut { sequences: ["2"]; enabled: page.keysActive; onActivated: page.rateKey(2) }
    Shortcut { sequences: ["3"]; enabled: page.keysActive; onActivated: page.rateKey(3) }
    Shortcut { sequences: ["4"]; enabled: page.keysActive; onActivated: page.rateKey(4) }
    Shortcut { sequences: ["5"]; enabled: page.keysActive; onActivated: page.rateKey(5) }
    Shortcut { sequences: ["Delete", "Backspace"]; enabled: page.keysActive; onActivated: page.deleteKey() }
    Shortcut { sequence: "U"; enabled: page.keysActive; onActivated: page.toggleFollow() }
    Shortcut { sequence: "I"; enabled: page.keysActive && !page.review; onActivated: page.infoOpen = !page.infoOpen }
    Shortcut { sequence: "M"; enabled: page.keysActive && !page.locked; onActivated: page.setModule(!page.review) }
    Shortcut { sequence: "L"; enabled: page.keysActive && page.review && App.client.enabled; onActivated: page.toggleLock() }
    Shortcut { sequence: "End"; enabled: page.gridKeys; onActivated: page.goLast() }
    Shortcut { sequence: "Home"; enabled: page.gridKeys; onActivated: page.select(0) }
    Shortcut { sequence: "Ctrl+Down"; enabled: page.keysActive; onActivated: page.goLast() }
    Shortcut { sequence: "Ctrl+A"; enabled: page.keysActive; onActivated: { photos.selectAll(); page.anchorRow = -1 } }
    Shortcut { sequences: ["Ctrl+=", "Ctrl++"]; enabled: page.keysActive; onActivated: page.stepColumns(-1) }
    Shortcut { sequence: "Ctrl+-"; enabled: page.keysActive; onActivated: page.stepColumns(1) }
    Shortcut { sequence: "0"; enabled: page.keysActive && page.review; onActivated: page.setFilter(0) }
    Shortcut { sequence: "E"; enabled: page.keysActive && page.review; onActivated: page.setFilter(1) }
    Shortcut { sequence: "Ctrl+1"; enabled: page.keysActive && page.review; onActivated: page.setFilter(5) }
    Shortcut { sequence: "Ctrl+2"; enabled: page.keysActive && page.review; onActivated: page.setFilter(6) }
    Shortcut { sequence: "Ctrl+3"; enabled: page.keysActive && page.review; onActivated: page.setFilter(7) }
    Shortcut { sequence: "Ctrl+4"; enabled: page.keysActive && page.review; onActivated: page.setFilter(8) }
    Shortcut { sequence: "Ctrl+5"; enabled: page.keysActive && page.review; onActivated: page.setFilter(9) }
    Shortcut { sequences: [StandardKey.Undo]; enabled: page.keysActive && page.review; onActivated: photos.undo() }
    Shortcut { sequence: "C"; enabled: page.keysActive && page.review; onActivated: page.compare() }
    Shortcut { sequence: "Ctrl+E"; enabled: page.keysActive && App.client.canExport; onActivated: if (page.currentFile) page.exportPhotoRequested(page.currentFile) }
    Shortcut { sequence: "Ctrl+Shift+E"; enabled: page.keysActive && App.client.canExport; onActivated: page.exportRequested() }
    Shortcut { sequence: "Shift+Left"; enabled: page.gridKeys; onActivated: page.extend(-1) }
    Shortcut { sequence: "Shift+Right"; enabled: page.gridKeys; onActivated: page.extend(1) }
    Shortcut { sequence: "Shift+Up"; enabled: page.gridKeys; onActivated: page.extend(-page.columns) }
    Shortcut { sequence: "Shift+Down"; enabled: page.gridKeys; onActivated: page.extend(page.columns) }
    Shortcut { sequence: "S"; enabled: page.keysActive; onActivated: page.toggleCurrentSelected() }
    Shortcut {
        sequence: "Esc"
        enabled: page.keysActive && (page.onControl || page.selecting || page.infoOpen)
        onActivated: page.onControl ? page.focusGrid()
                     : page.selecting ? page.endSelection() : (page.infoOpen = false)
    }
}
