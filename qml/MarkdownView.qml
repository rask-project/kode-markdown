pragma ComponentBehavior: Bound

import QtQuick

import Rask.Platform

// A stretch of Markdown as it reads, selectable, for other plugins (their
// manifest's depends: ["markdown"]; the Agents' chat): headings, lists,
// emphasis, code, tables and links (opened by the system), math and Mermaid
// diagrams drawn as the editor draws them.
Column {
    id: view

    property string markdown

    spacing: 8

    MarkdownParts {
        id: parts

        markdown: view.markdown
    }

    Repeater {
        // Nothing laid out before its width is known: text wrapped in no width is tall, and slow.
        model: view.width > 0 ? parts : null

        delegate: Loader {
            id: part

            required property string text
            required property string image
            required property int imageWidth
            required property int imageHeight

            width: view.width
            // A Column positions once a frame: its height, which a list lays out by, at once instead.
            onHeightChanged: view.forceLayout()
            sourceComponent: part.image !== "" ? drawing : textRun

            Component {
                id: textRun

                TextEdit {
                    id: run

                    readOnly: true
                    selectByMouse: true
                    wrapMode: TextEdit.Wrap
                    textFormat: TextEdit.MarkdownText
                    text: part.text
                    color: SystemColors.label
                    selectionColor: SystemColors.selectedTextBackground
                    selectedTextColor: SystemColors.label
                    onLinkActivated: link => Qt.openUrlExternally(link)

                    HoverHandler {
                        cursorShape: run.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.IBeamCursor
                    }
                }
            }

            Component {
                id: drawing

                // The Loader sizes its item: the image keeps its own width inside.
                Item {
                    implicitHeight: picture.height

                    Image {
                        id: picture

                        source: part.image
                        width: Math.min(part.imageWidth, part.width)
                        height: part.imageHeight * width / Math.max(1, part.imageWidth)
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: true
                        asynchronous: true
                    }
                }
            }
        }
    }
}
