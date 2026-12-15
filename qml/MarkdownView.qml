import QtQuick

import Rask.Controls
import Rask.Platform

// A stretch of Markdown as it reads, selectable, for other plugins (their
// manifest's depends: ["markdown"]; the Agents' chat): headings, lists,
// emphasis, code, tables and links (opened by the system), math and Mermaid
// diagrams drawn as the editor draws them, in one text: a selection crosses
// them and ⌘C copies it as it reads, its Markdown along. `marked`: a find's text (its options
// markedCaseSensitive, markedRegularExpression; markedCurrent: the one a find
// shows), its matches marked (Rask's TextMarks); markedY() where the first one is.
TextEdit {
    id: view

    property string markdown
    property string marked
    property bool markedCaseSensitive
    property bool markedRegularExpression
    // The text a find shows: its matches in full color.
    property bool markedCurrent

    // The first mark's y in the view; -1: none.
    function markedY(): real {
        return marks.first >= 0 ? view.positionToRectangle(marks.first).y : -1;
    }

    readOnly: true
    selectByMouse: true
    persistentSelection: false
    wrapMode: TextEdit.Wrap
    textFormat: TextEdit.MarkdownText
    color: SystemColors.label
    selectionColor: SystemColors.selectedTextBackground
    selectedTextColor: SystemColors.label
    onLinkActivated: link => Qt.openUrlExternally(link)
    Keys.onPressed: event => {
        if (event.matches(StandardKey.Copy) && view.selectedText !== "") {
            content.copy(view.selectionStart, view.selectionEnd);
            event.accepted = true;
        }
    }

    // Nothing laid out before its width is known: text wrapped in no width is tall, and slow.
    MarkdownText {
        id: content

        document: view.width > 0 ? view.textDocument : null
        markdown: view.markdown
    }

    TextMarks {
        id: marks

        document: view.textDocument
        text: view.marked
        caseSensitive: view.markedCaseSensitive
        regularExpression: view.markedRegularExpression
        current: view.markedCurrent
        color: SystemColors.findHighlight
    }

    HoverHandler {
        cursorShape: view.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.IBeamCursor
    }
}
