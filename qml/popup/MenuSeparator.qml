import QtQuick
import Qcm.Material as MD

/** @ingroup control */
MD.Control {
    id: control

    property bool gap: false
    // not MD.Menu: Menu -> MenuSeparator -> Menu never finishes loading on Qt 6.10
    readonly property MD.MenuBase menu: ListView.view?.menu ?? null
    readonly property bool expressive: menu?.variant !== 1 // MD.Menu.Variant.Baseline

    focusPolicy: Qt.NoFocus
    padding: 0
    implicitHeight: gap && expressive ? MD.MenuMetrics.groupGap : (expressive ? 5 : 17)

    background: Item {
        Rectangle {
            visible: !control.gap || !control.expressive
            anchors.verticalCenter: parent.verticalCenter
            x: MD.MenuMetrics.horizontalPadding
            width: Math.max(0, parent.width - x * 2)
            height: 1
            color: control.MD.MProp.color.outline_variant
        }
    }
}
