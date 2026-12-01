import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import QtQuick.Controls.impl

// A flat button with an SF Symbol, as Kode's bars have.
T.ToolButton {
    id: button

    property string toolTip

    implicitWidth: 28
    implicitHeight: 26
    padding: 0
    focusPolicy: Qt.NoFocus
    hoverEnabled: true
    icon.width: 15
    icon.height: 15
    ToolTip.visible: hovered && toolTip !== ""
    ToolTip.delay: 600
    ToolTip.text: toolTip

    background: Rectangle {
        radius: 6
        color: button.hovered ? Qt.alpha(button.palette.windowText, button.down ? 0.16 : 0.08) : "transparent"
    }

    contentItem: IconImage {
        name: button.icon.name
        sourceSize.width: button.icon.width
        sourceSize.height: button.icon.height
        fillMode: Image.Pad
        color: button.checked ? button.palette.accent : button.palette.windowText
        opacity: button.hovered || button.checked ? 1 : 0.8
    }
}
