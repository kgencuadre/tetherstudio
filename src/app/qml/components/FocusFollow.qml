import QtQuick
import QtQuick.Window
import TetherStudio

// Sin ratón: lo que recibe el foco dentro de `view` se desplaza hasta verse.
Item {
    id: follow
    property Flickable view
    readonly property Item focused: Window.activeFocusItem
    onFocusedChanged: Qt.callLater(reveal)

    function reveal() {
        let parentItem = focused
        while (view && parentItem && parentItem !== view.contentItem) parentItem = parentItem.parent
        if (!view || !parentItem || focused === view.contentItem) return
        const top = focused.mapToItem(view.contentItem, 0, 0).y
        const bottom = top + focused.height + Theme.s5
        const max = Math.max(0, view.contentHeight - view.height)
        if (top - Theme.s5 < view.contentY) view.contentY = Math.max(0, top - Theme.s5)
        else if (bottom > view.contentY + view.height)
            view.contentY = Math.min(max, bottom - view.height)
    }
}
