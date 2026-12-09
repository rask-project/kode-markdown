import QtQuick

import Rask.Platform

// A stretch of Markdown as it reads, selectable, for other plugins (their
// manifest's depends: ["markdown"]; the Agents' chat): headings, lists,
// emphasis, code, tables and links (opened by the system).
TextEdit {
    id: view

    property string markdown

    readOnly: true
    selectByMouse: true
    wrapMode: TextEdit.Wrap
    textFormat: TextEdit.MarkdownText
    text: view.markdown
    color: SystemColors.label
    selectionColor: SystemColors.selectedTextBackground
    selectedTextColor: SystemColors.label
    onLinkActivated: link => Qt.openUrlExternally(link)

    HoverHandler {
        cursorShape: view.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.IBeamCursor
    }
}
