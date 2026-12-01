pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import Kode.Sdk

// Markdown's formatting bar, under a split's bar (the manifest's toolbar).
Rectangle {
    id: toolbar

    // Kode's: the split's editor.
    property ViewRef view

    implicitHeight: 32
    color: Qt.alpha(palette.window, 0.6)

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: Qt.alpha(toolbar.palette.windowText, 0.1)
    }

    component Separator: Rectangle {
        Layout.preferredWidth: 1
        Layout.preferredHeight: 16
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        color: Qt.alpha(toolbar.palette.windowText, 0.15)
    }

    Flickable {
        anchors.fill: parent
        anchors.leftMargin: 6
        anchors.rightMargin: 6
        contentWidth: row.implicitWidth
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentWidth > width

        RowLayout {
            id: row

            height: parent.height
            spacing: 1

            ToolbarButton {
                id: headingButton

                icon.name: "textformat.size"
                toolTip: qsTr("Paragraph Style")
                onClicked: headingMenu.popup(headingButton, 0, headingButton.height)

                Menu {
                    id: headingMenu

                    popupType: Popup.Native

                    MenuItem {
                        text: qsTr("Body")
                        onTriggered: Formatting.setHeading(toolbar.view, 0)
                    }
                    Repeater {
                        model: 6

                        MenuItem {
                            required property int index

                            text: qsTr("Heading %1").arg(index + 1)
                            onTriggered: Formatting.setHeading(toolbar.view, index + 1)
                        }
                    }
                }
            }

            Separator {}

            ToolbarButton {
                icon.name: "bold"
                toolTip: qsTr("Bold")
                onClicked: Formatting.toggleWrap(toolbar.view, "**")
            }
            ToolbarButton {
                icon.name: "italic"
                toolTip: qsTr("Italic")
                onClicked: Formatting.toggleWrap(toolbar.view, "*")
            }
            ToolbarButton {
                icon.name: "strikethrough"
                toolTip: qsTr("Strikethrough")
                onClicked: Formatting.toggleWrap(toolbar.view, "~~")
            }
            ToolbarButton {
                icon.name: "highlighter"
                toolTip: qsTr("Highlight")
                onClicked: Formatting.toggleWrap(toolbar.view, "==")
            }
            ToolbarButton {
                icon.name: "chevron.left.forwardslash.chevron.right"
                toolTip: qsTr("Code")
                onClicked: Formatting.toggleWrap(toolbar.view, "`")
            }
            ToolbarButton {
                icon.name: "textformat.superscript"
                toolTip: qsTr("Superscript")
                onClicked: Formatting.toggleWrap(toolbar.view, "^")
            }
            ToolbarButton {
                icon.name: "textformat.subscript"
                toolTip: qsTr("Subscript")
                onClicked: Formatting.toggleWrap(toolbar.view, "~")
            }

            Separator {}

            ToolbarButton {
                icon.name: "list.bullet"
                toolTip: qsTr("Bulleted List")
                onClicked: Formatting.toggleList(toolbar.view, "bullet")
            }
            ToolbarButton {
                icon.name: "list.number"
                toolTip: qsTr("Numbered List")
                onClicked: Formatting.toggleList(toolbar.view, "number")
            }
            ToolbarButton {
                icon.name: "checklist"
                toolTip: qsTr("Task List")
                onClicked: Formatting.toggleList(toolbar.view, "task")
            }
            ToolbarButton {
                icon.name: "text.quote"
                toolTip: qsTr("Quote")
                onClicked: Formatting.toggleQuote(toolbar.view)
            }

            Separator {}

            ToolbarButton {
                icon.name: "link"
                toolTip: qsTr("Link")
                onClicked: Formatting.insertLink(toolbar.view, false)
            }
            ToolbarButton {
                icon.name: "photo"
                toolTip: qsTr("Image")
                onClicked: Formatting.insertLink(toolbar.view, true)
            }
            ToolbarButton {
                id: tableButton

                icon.name: "tablecells"
                toolTip: qsTr("Table")
                onClicked: tableMenu.popup(tableButton, 0, tableButton.height)

                Menu {
                    id: tableMenu

                    popupType: Popup.Native

                    Repeater {
                        model: [[2, 2], [3, 2], [3, 3], [4, 3], [4, 4], [5, 4]]

                        MenuItem {
                            required property var modelData

                            text: qsTr("%1 Columns × %2 Rows").arg(modelData[0]).arg(modelData[1])
                            onTriggered: Formatting.insertTable(toolbar.view, modelData[1], modelData[0])
                        }
                    }
                }
            }
            ToolbarButton {
                icon.name: "curlybraces"
                toolTip: qsTr("Code Block")
                onClicked: Formatting.insertCodeBlock(toolbar.view)
            }
            ToolbarButton {
                icon.name: "function"
                toolTip: qsTr("Math")
                onClicked: Formatting.insertMath(toolbar.view)
            }
            ToolbarButton {
                icon.name: "text.append"
                toolTip: qsTr("Footnote")
                onClicked: Formatting.insertFootnote(toolbar.view)
            }
            ToolbarButton {
                icon.name: "minus"
                toolTip: qsTr("Horizontal Rule")
                onClicked: Formatting.insertRule(toolbar.view)
            }

            Separator {}

            ToolbarButton {
                icon.name: toolbar.view && toolbar.view.presenting ? "eye" : "eye.slash"
                toolTip: qsTr("Show as Formatted Text")
                checkable: true
                checked: toolbar.view ? toolbar.view.presenting : true
                onToggled: {
                    if (toolbar.view)
                        toolbar.view.presenting = checked;
                }
            }
        }
    }
}
