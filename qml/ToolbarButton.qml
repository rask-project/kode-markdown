import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls.impl

import Rask.Controls
import Rask.Platform

// A flat button with an SF Symbol, as Kode's bars have (Rask's
// ToolbarButton is the title bar's capsule), its help tag Rask's.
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

    HelpTag {
        text: button.toolTip
    }

    background: Rectangle {
        radius: 6
        color: button.hovered ? Qt.alpha(SystemColors.label, button.down ? 0.16 : 0.08) : "transparent"
    }

    contentItem: IconImage {
        name: button.icon.name
        sourceSize.width: button.icon.width
        sourceSize.height: button.icon.height
        fillMode: Image.Pad
        color: button.checked ? SystemColors.controlAccent : SystemColors.label
        opacity: button.hovered || button.checked ? 1 : 0.8
    }
}
