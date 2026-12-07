#include "rust_editor.hpp"

#include <QApplication>
#include <QAccessible>
#include <QSaveFile>
#include <QAction>
#include <QCheckBox>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFontDatabase>
#include <QFontInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QHBoxLayout>
#include <QInputMethodEvent>
#include <QUrl>
#include <QKeySequence>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QTimer>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QTest>
#include <QTableWidget>
#include <QTextBlock>
#include <QTextCursor>
#include <QWheelEvent>
#include <QToolTip>
#ifdef HICK_EDITOR_QT_KATEX
#include <QPointer>
#include <QSignalSpy>
#include <QWebEnginePage>
#include <QWebEngineView>
#endif

#include <algorithm>
#include <cstdio>
#include <future>
#include <cstdlib>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace {

using hick_editor::Editor;

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void verifySourceSelectionGroup() {
    const auto baseline = QStringLiteral("# 🐝\r\ncall(alpha, alpha)\r\n");
    const auto first = std::size_t(baseline.indexOf(QStringLiteral("alpha")));
    Editor editor(baseline.toUtf8());
    editor.resize(620, 260);
    editor.show();
    editor.activateWindow();
    auto* input = editor.textControl();
    input->setFocus();
    require(editor.reveal(first), "Could not place the selection-group fixture.");
    editor.openFind();
    auto* panel = editor.findChild<QFrame*>(QStringLiteral("source-find-panel"));
    require(panel, "Find panel did not mount.");
    auto* query = panel->findChild<QLineEdit*>(QStringLiteral("source-find-query"));
    auto* choose = panel->findChild<QPushButton*>(QStringLiteral("source-find-select-matches"));
    require(query && choose, "Find did not offer Select all matches.");
    query->setText(QStringLiteral("alpha"));
    QTest::mouseClick(choose, Qt::LeftButton);
    require(QTest::qWaitFor([&] { return !panel->isVisible() && input->hasFocus(); }),
        "Find did not mount the selection group and return editor focus.");

    const auto read = [&](const QString& body, std::size_t anchor, std::size_t head) {
        const auto expected = (QStringLiteral("# 🐝\r\ncall(") + body + QStringLiteral(")\r\n")).toUtf8();
        const auto snapshot = editor.captureSource();
        const auto selection = editor.sourceSelection();
        if (!hick_editor_snapshot_equal_bytes(snapshot.get(),
                reinterpret_cast<const uint8_t*>(expected.constData()), std::size_t(expected.size()))) {
            qWarning() << "Expected" << QString::fromUtf8(expected) << "in source, projected" << input->toPlainText();
            require(false, "Grouped input changed the wrong source ranges.");
        }
        require(selection.anchor == anchor && selection.caret == head, "Grouped input moved the primary selection incorrectly.");
    };
    read(QStringLiteral("alpha, alpha"), first, first + 5);
    require(input->extraSelections().size() == 1, "The second selection was not visible in the projection.");

    std::vector<Editor::WorkspaceEdit> delivered;
    require(editor.onWorkspaceEdit([&](auto edit) { delivered.push_back(std::move(edit)); }),
        "Group fixture could not mount the workspace observer.");
    QTest::keyClicks(input, QStringLiteral("x"));
    read(QStringLiteral("x, x"), first + 1, first + 1);
    QCoreApplication::processEvents();
    require(delivered.size() == 1 && delivered.front().batch.size() == 2, "Grouped input was not one workspace batch.");
    require(editor.undo(), "Grouped typing had no undo step.");
    read(QStringLiteral("alpha, alpha"), first, first + 5);
    require(input->extraSelections().size() == 1, "Undo did not restore the second selection.");
    require(editor.redo(), "Grouped typing had no redo step.");
    read(QStringLiteral("x, x"), first + 1, first + 1);

    QApplication::clipboard()->setText(QStringLiteral("🧪"));
    const auto pasteShortcut = QKeySequence(QKeySequence::Paste)[0];
    QKeyEvent paste(QEvent::KeyPress, pasteShortcut.key(), pasteShortcut.keyboardModifiers());
    QApplication::sendEvent(input, &paste);
    read(QStringLiteral("x🧪, x🧪"), first + 3, first + 3);
    QTest::keyClick(input, Qt::Key_Backspace);
    read(QStringLiteral("x, x"), first + 1, first + 1);
    require(editor.undo(), "Grouped Backspace had no undo step.");
    read(QStringLiteral("x🧪, x🧪"), first + 3, first + 3);

    QInputMethodEvent marked(QStringLiteral("候"), {});
    QApplication::sendEvent(input, &marked);
    QInputMethodEvent commit;
    commit.setCommitString(QStringLiteral("犬"));
    QApplication::sendEvent(input, &commit);
    QCoreApplication::processEvents();
    read(QStringLiteral("x🧪犬, x🧪"), first + 4, first + 4);

    editor.openFind();
    query->setText(QStringLiteral("🧪"));
    QTest::mouseClick(choose, Qt::LeftButton);
    require(QTest::qWaitFor([&] { return !panel->isVisible() && input->extraSelections().size() == 1; }),
        "Find did not select the two Unicode matches.");
    input->setReadOnly(true);
    require(input->extraSelections().isEmpty(), "Read-only source retained a writable selection group.");
    QTest::keyClicks(input, QStringLiteral("z"));
    input->setReadOnly(false);
    const auto snapshot = editor.captureSource();
    const auto expected = QStringLiteral("# 🐝\r\ncall(x🧪犬, x🧪)\r\n").toUtf8();
    require(hick_editor_snapshot_equal_bytes(snapshot.get(),
        reinterpret_cast<const uint8_t*>(expected.constData()), std::size_t(expected.size())),
        "Typing into a retired read-only group changed source.");
}

void verifySourceColumns() {
    const auto baseline = QStringLiteral("pq🙂xy\r\ns\r\nuvwx\r\n");
    Editor editor(baseline.toUtf8());
    editor.resize(620, 260);
    editor.show();
    editor.activateWindow();
    auto* input = editor.textControl();
    input->setFocus();
    require(QTest::qWaitFor([&] { return input->hasFocus(); }), "Column fixture did not receive focus.");

    const auto last = std::size_t(baseline.indexOf(QStringLiteral("uvwx")));
    require(editor.revealWorkspaceSelection(editor.captureSource().get(), {4, last + 3}) &&
        editor.selectSourceRectangle(), "The column command did not convert the cross-row selection.");
    const auto primary = editor.sourceSelection();
    require(primary.anchor == last + 4 && primary.caret == last + 3 && input->extraSelections().size() == 1,
        "Rectangle projection lost its directed primary or the supplementary scalar selection.");
    QTest::keyClicks(input, QStringLiteral("Z"));
    require(editor.readLine(0) == QStringLiteral("pqZxy\r\n") && editor.readLine(1) == QStringLiteral("sZ\r\n") &&
        editor.readLine(2) == QStringLiteral("uvwZ\r\n"), "Grouped typing split a scalar or crossed a row ending.");
    require(editor.undo() && editor.readLine(0) == QStringLiteral("pq🙂xy\r\n") && editor.readLine(1) == QStringLiteral("s\r\n"),
        "Undo did not restore the rectangle's exact source.");
    QTest::keyClick(input, Qt::Key_Escape);
    require(editor.reveal(4) && editor.addSourceCursor(1) &&
        editor.sourceSelection().caret == std::size_t(baseline.indexOf(QStringLiteral("s\r\n"))) + 1 &&
        editor.addSourceCursor(1) && editor.sourceSelection().caret == last + 4,
        "Adding carets below lost the original column on a short row.");
    QTest::keyClicks(input, QStringLiteral("X"));
    require(editor.readLine(0) == QStringLiteral("pq🙂Xxy\r\n") && editor.readLine(1) == QStringLiteral("sX\r\n") &&
        editor.readLine(2) == QStringLiteral("uvwxX\r\n"), "Adjacent carets did not type at the projected columns.");
    require(editor.undo(), "Adjacent caret input had no native Undo step.");
    QTest::keyClick(input, Qt::Key_Escape);
    require(editor.reveal(last + 3) && editor.addSourceCursor(-1) && editor.addSourceCursor(-1) &&
        editor.sourceSelection().caret == 2 && !editor.addSourceCursor(-1),
        "Adding carets above lost the desired column or crossed the start of the document.");
    require(editor.reveal(last), "The next navigation could not reveal the requested row.");
    QTest::keyClicks(input, QStringLiteral("V"));
    require(editor.readLine(0) == QStringLiteral("pq🙂xy\r\n") && editor.readLine(1) == QStringLiteral("s\r\n") &&
        editor.readLine(2) == QStringLiteral("Vuvwx\r\n"), "Navigation left the old carets armed.");
    input->setReadOnly(true);
    require(!editor.selectSourceRectangle() && !editor.addSourceCursor(1),
        "A read-only source admitted an editable selection group.");
    std::puts("Verified Qt column and adjacent-caret commands across CRLF, Unicode, short rows, and native history.");
}

void verifySourcePairs() {
    const auto text = QStringLiteral("# Notes 🧪\r\n```python\r\nresult = call\r\n```\r\n");
    const auto caret = std::size_t(text.indexOf(QStringLiteral("call"))) + 4;
    Editor editor(text.toUtf8());
    editor.setSourcePairPath(QStringLiteral("notes.md"));
    editor.resize(620, 260);
    editor.show();
    editor.activateWindow();
    auto* input = editor.textControl();
    input->setFocus();
    require(QTest::qWaitFor([&] { return input->hasFocus(); }), "Pair fixture did not receive focus.");

    const auto read = [&](const QString& inner, std::size_t anchor, std::size_t head) {
        auto expected = text;
        expected.replace(QStringLiteral("result = call"), QStringLiteral("result = call") + inner);
        const auto bytes = expected.toUtf8();
        const auto source = editor.captureSource();
        const auto selection = editor.sourceSelection();
        require(hick_editor_snapshot_equal_bytes(source.get(),
            reinterpret_cast<const uint8_t*>(bytes.constData()), std::size_t(bytes.size())),
            "Delimiter editing changed the exact source fixture.");
        require(selection.anchor == anchor && selection.caret == head, "Delimiter editing selected a different range.");
    };

    std::vector<Editor::WorkspaceEdit> delivered;
    require(editor.onWorkspaceEdit([&](auto edit) { delivered.push_back(std::move(edit)); }),
        "Pair fixture could not mount the workspace observer.");
    const auto type = [&](const QString& chars) { QTest::keyClicks(input, chars); QCoreApplication::processEvents(); };

    require(editor.reveal(caret), "Could not place the caret at the Python call.");
    type(QStringLiteral("("));
    read(QStringLiteral("()"), caret + 1, caret + 1);
    require(delivered.size() == 1 && delivered.front().batch.size() == 1 &&
        delivered.front().inserted == QStringLiteral("(") && delivered.front().keyboard &&
        delivered.front().caret == caret + 1, "The pair batch did not deliver the typed opener and its final caret.");

    type(QStringLiteral("x)"));
    read(QStringLiteral("(x)"), caret + 3, caret + 3);
    type(QStringLiteral("("));
    QTest::keyClick(input, Qt::Key_Backspace);
    read(QStringLiteral("(x)"), caret + 3, caret + 3);
    require(editor.undo(), "Paired Backspace had no native undo step.");
    read(QStringLiteral("(x)()"), caret + 4, caret + 4);
    require(editor.redo(), "Paired Backspace had no native redo step.");
    read(QStringLiteral("(x)"), caret + 3, caret + 3);

    auto source = editor.captureSource();
    require(editor.revealWorkspaceSelection(source.get(), {caret + 2, caret + 1}),
        "Could not select the argument backward.");
    type(QStringLiteral("["));
    read(QStringLiteral("([x])"), caret + 3, caret + 2);
    require(editor.undo(), "Wrapping had no native undo step.");
    read(QStringLiteral("(x)"), caret + 2, caret + 1);

    require(editor.reveal(caret + 3), "Could not place the literal input caret.");
    QApplication::clipboard()->setText(QStringLiteral("{"));
    input->paste();
    read(QStringLiteral("(x){"), caret + 4, caret + 4);
    QInputMethodEvent marked(QStringLiteral("["), {});
    QApplication::sendEvent(input, &marked);
    QInputMethodEvent commit;
    commit.setCommitString(QStringLiteral("["));
    QApplication::sendEvent(input, &commit);
    QCoreApplication::processEvents();
    read(QStringLiteral("(x){["), caret + 5, caret + 5);
}

void verifyWorkspaceCompletion() {
    const auto text = QStringLiteral("# café 🐝\r\nprice = book.pC\r\n");
    const auto imported = QStringLiteral("from model import Book\r\n");
    const auto chosen = QStringLiteral("priceCents");
    const auto start = std::size_t(text.indexOf(QStringLiteral("pC")));
    const auto caret = start + 2;
    const auto finalCaret = start + std::size_t(imported.size() + chosen.size());
    const auto result = (imported + text.left(qsizetype(start)) + chosen + text.mid(qsizetype(caret))).toUtf8();
    Editor editor(text.toUtf8());
    editor.resize(620, 260);
    editor.show();
    editor.activateWindow();
    auto *input = editor.textControl();
    input->setFocus();
    require(editor.reveal(caret), "Fixture caret could not be revealed.");
    require(QTest::qWaitFor([&] { return editor.workspaceCaret().has_value(); }), "Fixture has no visible caret.");
    const auto before = editor.captureSource();
    std::vector<Editor::WorkspaceEdit> reported;
    require(editor.onWorkspaceEdit([&](Editor::WorkspaceEdit edit) { reported.push_back(std::move(edit)); }),
            "Fixture did not attach workspace edits.");
    const auto geometry = input->geometry();
    const std::vector<Editor::SourceReplacement> edits{{{0, 0}, imported}, {{start, caret}, chosen}};
    require(editor.reveal(start) && !editor.completeWorkspaceSource(before.get(), caret, edits, finalCaret),
            "A held completion survived caret motion.");
    require(editor.reveal(caret), "Fixture caret could not be restored.");
    editor.textControl()->setReadOnly(true);
    require(!editor.completeWorkspaceSource(before.get(), caret, edits, finalCaret), "Read-only completion wrote source.");
    editor.textControl()->setReadOnly(false);
    const auto split = std::size_t(text.indexOf(QStringLiteral("🐝"))) + 1;
    require(!editor.completeWorkspaceSource(before.get(), caret, edits, split + std::size_t(imported.size())),
            "Completion placed the caret inside a surrogate pair.");
    require(editor.completeWorkspaceSource(before.get(), caret, edits, finalCaret), "Completion batch was refused.");
    const auto exact = [&] {
        return hick_editor_snapshot_equal_bytes(editor.captureSource().get(),
            reinterpret_cast<const uint8_t*>(result.constData()), result.size());
    };
    require(exact() && editor.sourceSelection().caret == finalCaret && input->hasFocus() && input->geometry() == geometry,
            "Completion changed native focus, geometry or the planned draft.");
    require(!editor.completeWorkspaceSource(before.get(), finalCaret, edits, finalCaret), "Stale revision accepted a second edit.");
    require(editor.undo() && !editor.canUndo() && editor.sourceSelection().caret == caret &&
            hick_editor_snapshot_equal(editor.captureSource().get(), before.get()), "Undo did not restore the complete draft.");
    require(editor.redo() && exact() && editor.sourceSelection().caret == finalCaret, "Redo did not restore the completion.");
    require(QTest::qWaitFor([&] { return reported.size() == 3; }) && reported[0].batch.size() == 2 &&
            reported[0].caret == finalCaret && reported[1].caret == caret && reported[2].caret == finalCaret,
            "Workspace did not receive one exact batch per completion, Undo and Redo.");
    std::puts("Verified Qt workspace completion batch, caret and revision guards, focus, and exact Undo/Redo.");
}

void verifyWorkspaceLinkedFields() {
    Editor editor("va\n");
    editor.resize(620, 260);
    editor.show();
    editor.activateWindow();
    auto *input = editor.textControl();
    input->setFocus();
    require(editor.reveal(2) && QTest::qWaitFor([&] { return editor.workspaceCaret().has_value(); }),
            "The linked fixture has no native caret.");
    std::vector<Editor::WorkspaceEdit> reported;
    require(editor.onWorkspaceEdit([&](Editor::WorkspaceEdit edit) { reported.push_back(std::move(edit)); }),
            "The linked fixture did not attach workspace edits.");
    const auto original = editor.captureSource();
    const std::vector<Editor::SourceReplacement> edits{{{0, 2}, QStringLiteral("value(arg, arg, end)")}};
    const std::vector<Editor::WorkspaceLinkedField> fields{
        {{6, 9, 1, 1, 0}, {}}, {{11, 14, 1, 2, 0}, {}}, {{16, 19, 2, 3, 0}, {}}, {{20, 20, 0, 4, 0}, {}}};
    const auto exact = [&](const QByteArray& expected, std::size_t anchor, std::size_t caret) {
        const auto selected = editor.sourceSelection();
        return selected.anchor == anchor && selected.caret == caret && hick_editor_snapshot_equal_bytes(editor.captureSource().get(),
            reinterpret_cast<const uint8_t*>(expected.constData()), expected.size());
    };
    auto rejected = fields;
    rejected[1].to = 13;
    require(!editor.completeWorkspaceSource(original.get(), 2, edits, 9, rejected) && exact("va\n", 2, 2),
            "An invalid field layout changed the source.");
    require(editor.completeWorkspaceSource(original.get(), 2, edits, 9, fields) && exact("value(arg, arg, end)\n", 6, 9),
            "The completion did not select the first field.");
    const auto firstHint = editor.workspaceCaret(true);
    require(firstHint && firstHint->linked && firstHint->offset == 9 && !editor.workspaceCaret(),
            "The first field did not expose a read-only call hint position.");
    require(editor.undo() && exact("va\n", 2, 2) && editor.redo() && exact("value(arg, arg, end)\n", 6, 9),
            "Completion Undo and Redo missed the linked selection.");
    QInputMethodEvent preedit(QStringLiteral("候"), {});
    QApplication::sendEvent(input, &preedit);
    require(hick_editor_utf16_length(editor.captureSource().get()) == 21 && !editor.workspaceCaret(true),
            "Marked text changed the source or exposed a provisional call hint position.");
    QInputMethodEvent commit;
    commit.setCommitString(QStringLiteral("猫"));
    QApplication::sendEvent(input, &commit);
    require(QTest::qWaitFor([&] { return exact(QStringLiteral("value(猫, 猫, end)\n").toUtf8(), 7, 7); }),
            "Committed input did not update both mirrors.");
    require(editor.undo() && exact("value(arg, arg, end)\n", 6, 9) && editor.redo() &&
            exact(QStringLiteral("value(猫, 猫, end)\n").toUtf8(), 7, 7), "Mirror Undo and Redo missed the linked edit.");
    const auto mirrored = QStringLiteral("value(猫, 猫, end)\n").toUtf8();
    QTest::keyClick(input, Qt::Key_Tab);
    require(exact(mirrored, 12, 15) && input->hasFocus(), "Tab did not select the second field.");
    const auto nextHint = editor.workspaceCaret(true);
    require(nextHint && nextHint->linked && nextHint->offset == 15 && !editor.workspaceCaret(),
            "Tab did not move the read-only call hint position.");
    QTest::keyClick(input, Qt::Key_Tab, Qt::ShiftModifier);
    require(exact(mirrored, 6, 7), "Shift+Tab did not return to the first field.");
    QTest::keyClick(input, Qt::Key_Tab);
    QTest::keyClick(input, Qt::Key_Tab);
    require(exact(mirrored, 16, 16) && editor.workspaceCaret(), "Tab did not exit at the final caret.");
    require(QTest::qWaitFor([&] { return reported.size() == 6; }) && reported[3].batch.size() == 2 &&
            reported[3].caret == 7, "The workspace did not receive one native mirror batch.");
    std::puts("Verified Qt completion fields, committed input, exact history, and Tab traversal.");
}

// A minimap jump moves the viewport while the source selection can stay parked
// outside it. A jump from a previous draft cannot move the new viewport.
void verifyWorkspaceMinimap() {
    const QByteArray source = QByteArray("value = 1\r\n").repeated(630) + "tail\r\n";
    Editor editor(source);
    editor.resize(620, 676);
    editor.show();
    const auto snapshot = editor.captureSource();
    require(editor.revealWorkspaceSelection(snapshot.get(), {9, 2}), "Could not set a reverse source selection.");
    require(editor.scrollWorkspaceMinimap(snapshot.get(), editor.lineCount() - 1, true) &&
            editor.workspaceView()->lastVisible == editor.lineCount() - 1,
            "Minimap End did not reveal the final source line.");
    require(editor.sourceSelection().anchor == 9 && editor.sourceSelection().caret == 2 &&
            hick_editor_snapshot_matches(snapshot.get(), editor.captureSource().get()) && !editor.canUndo(),
            "Minimap navigation changed the source selection, revision or history.");
    require(editor.scrollWorkspaceMinimap(snapshot.get(), 0) && editor.workspaceView()->firstVisible == 0,
            "Minimap Home did not reveal the first source line.");
    require(editor.synchronizeWorkspaceSource(snapshot.get(), "# draft\n" + source, {17, 10}),
            "Could not replace the minimap fixture's draft.");
    require(!editor.scrollWorkspaceMinimap(snapshot.get(), editor.lineCount() - 1, true) &&
            editor.workspaceView()->firstVisible == 0, "A stale minimap jump moved the new draft.");

    Editor wrapped(QByteArray("a longer word ").repeated(180));
    wrapped.resize(440, 180);
    wrapped.show();
    require(wrapped.setSoftWrap(Editor::SoftWrap::Prose), "Could not prepare a single soft-wrapped source line.");
    const auto wrappedSnapshot = wrapped.captureSource();
    auto* scrollbar = wrapped.textControl()->verticalScrollBar();
    require(wrapped.scrollWorkspaceMinimap(wrappedSnapshot.get(), 0, true) &&
            scrollbar->maximum() > 0 && scrollbar->value() == scrollbar->maximum(),
            "Minimap End did not reach the bottom of a single wrapped source line.");
    require(wrapped.scrollWorkspaceMinimap(wrappedSnapshot.get(), 0) && scrollbar->value() == 0,
            "Minimap Home did not return to the top of a single wrapped source line.");
    std::puts("Verified Qt minimap navigation, source selection, stale admission and soft wrap.");
}

// The web review owns focus when Apply is pressed. Native admission
// still compares the actual selection, permission and source snapshot.
void verifyReviewedWorkspaceDraft() {
    Editor editor("abc\r\ndef\n");
    editor.resize(620, 260);
    editor.show();
    auto* input = editor.textControl();
    const auto original = editor.captureSource();
    require(editor.onWorkspaceEdit([](Editor::WorkspaceEdit) {}) &&
            editor.revealWorkspaceSelection(original.get(), {2, 1}), "Could not prepare a native review selection.");
    input->clearFocus();
    require(!editor.workspaceCaret(), "The review test still has a focused caret.");
    const std::vector<Editor::SourceReplacement> edits{{{0, 1}, QStringLiteral("A+")}};
    require(!editor.applyReviewedWorkspaceSource(original.get(), {1, 1}, edits, {3, 2}),
            "A reviewed edit accepted a changed selection.");
    input->setReadOnly(true);
    require(!editor.applyReviewedWorkspaceSource(original.get(), {2, 1}, edits, {3, 2}),
            "A reviewed edit accepted read-only source.");
    input->setReadOnly(false);
    require(editor.applyReviewedWorkspaceSource(original.get(), {2, 1}, edits, {3, 2}) &&
            editor.readLine(0) == QStringLiteral("A+bc\r\n") &&
            editor.sourceSelection().anchor == 3 && editor.sourceSelection().caret == 2,
            "The reviewed edit did not preserve the reverse source selection.");
    require(!editor.applyReviewedWorkspaceSource(original.get(), {3, 2}, edits, {4, 3}),
            "A reviewed edit accepted the prior source revision.");
    require(editor.undo() && editor.readLine(0) == QStringLiteral("abc\r\n") &&
            editor.sourceSelection().anchor == 2 && editor.sourceSelection().caret == 1,
            "The reviewed batch could not be undone through native history.");
    std::puts("Verified Qt reviewed draft admission and native history without editor focus.");
}

// Opening a private batch cannot edit its pane. The host can discard the
// first prepared batch if a second pane has changed since the review.
void verifyReviewedDraftGroup() {
    Editor first("old\n"), second("old\n");
    first.resize(400, 160);
    second.resize(400, 160);
    first.show();
    second.show();
    require(first.onWorkspaceEdit([](Editor::WorkspaceEdit) {}) && second.onWorkspaceEdit([](Editor::WorkspaceEdit) {}),
            "The group could not attach native source.");
    const auto baseA = first.captureSource(), baseB = second.captureSource();
    const std::vector<Editor::SourceReplacement> edits{{{0, 3}, QStringLiteral("new")}};
    {
        auto a = first.prepareReviewedDraft(baseA.get(), {0, 0}, edits, {0, 0});
        const auto b = second.prepareReviewedDraft(baseB.get(), {1, 1}, edits, {1, 1});
        require(a && !b && first.readLine(0) == QStringLiteral("old\n") && !first.canUndo(),
                "The refused group affected its first prepared pane.");
    }
    auto a = first.prepareReviewedDraft(baseA.get(), {0, 0}, edits, {0, 0});
    auto b = second.prepareReviewedDraft(baseB.get(), {0, 0}, edits, {0, 0});
    require(a && b && second.readLine(0) == QStringLiteral("old\n"), "The group could not prepare both panes privately.");
    a();
    b();
    require(first.readLine(0) == QStringLiteral("new\n") && second.readLine(0) == QStringLiteral("new\n") &&
            first.undo() && second.undo() && first.readLine(0) == QStringLiteral("old\n") &&
            second.readLine(0) == QStringLiteral("old\n"), "Group publication missed a pane or its native history.");
    std::puts("Verified private Qt group preparation, refusal without edits, and native history.");
}

// Read the blank part of the native viewport so a passing test requires
// painted pixels and cannot succeed solely by storing an annotation.
void verifyWorkspaceInlayHints() {
    const auto text = QStringLiteral("x(🐝)\r\ny()\r\n") + QStringLiteral("next\r\n").repeated(70);
    Editor editor(text.toUtf8());
    editor.resize(620, 260);
    editor.show();
    auto* input = editor.textControl();
    require(editor.reveal(0), "Inlay fixture caret could not be revealed.");
    const auto view = editor.workspaceView();
    require(view && view->firstVisible == 0 && view->lastVisible > 1 && view->lastVisible < 71,
            "Inlay viewport did not report visible source rows.");
    const auto source = editor.captureSource();
    const auto region = QRect(80, 0, 470, QFontMetrics(input->font()).lineSpacing() * 2);
    const auto pixels = [&] { return input->viewport()->grab(region).toImage(); };
    const auto blank = pixels();
    require(!editor.setInlayHints(source.get(), {{3, QStringLiteral("split scalar")}}) &&
            !editor.setInlayHints(source.get(), {{6, QStringLiteral("split CRLF")}}),
            "The inlay renderer accepted an invalid source boundary.");
    const std::vector<Editor::InlayHint> hints{{5, QStringLiteral("quantity = 42")}};
    require(editor.setInlayHints(source.get(), hints) && pixels() != blank,
            "A source inlay did not paint beside the first row.");
    require(editor.workspaceView()->selection.caret == view->selection.caret &&
            editor.workspaceView()->origin == view->origin && !editor.canUndo() &&
            hick_editor_snapshot_matches(source.get(), editor.captureSource().get()),
            "The inlay changed the native caret, viewport, source or history.");
    require(editor.setInlayHints(source.get(), {}) && pixels() == blank,
            "Clearing an inlay left painted pixels.");
    require(editor.setInlayHints(source.get(), hints), "Could not restore the inlay.");
    require(editor.synchronizeWorkspaceSource(source.get(), ("#" + text).toUtf8(), {0, 0}) &&
            !editor.setInlayHints(source.get(), hints) && pixels() == blank,
            "An obsolete inlay remained after replacing the source.");
    std::puts("Verified Qt painted inlay hints, source boundaries, and preservation of selection and history.");
}

// Keep the diagnostic visible across caret changes, then replace the exact
// source while its tooltip is showing and confirm both surfaces retire.
void verifyWorkspaceDiagnostics() {
    Editor editor("int amount = 1;\n");
    editor.resize(620, 260);
    editor.show();
    auto* input = editor.textControl();
    require(editor.reveal(4), "The diagnostic fixture could not position the caret.");
    const auto source = editor.captureSource();
    const std::vector<Editor::Diagnostic> report{{{4, 10}, 2, QStringLiteral("Unused <amount>")}};
    require(editor.setDiagnostics(source.get(), report), "The matching provider report was refused.");
    auto visible = input->extraSelections();
    require(visible.size() == 1 && visible[0].cursor.selectedText() == QStringLiteral("amount") &&
            visible[0].format.underlineStyle() == QTextCharFormat::WaveUnderline && !editor.canUndo(),
            "The warning did not underline the exact source.");
    require(editor.reveal(0) && input->extraSelections().size() == 1, "Moving the caret cleared a source-bound diagnostic.");
    QTextCursor hit(input->document());
    hit.setPosition(6);
    const QPoint point = input->cursorRect(hit).center();
    QHelpEvent hover(QEvent::ToolTip, point, input->viewport()->mapToGlobal(point));
    QApplication::sendEvent(input->viewport(), &hover);
    require(QToolTip::text().contains(QStringLiteral("Unused &lt;amount&gt;")),
            "The native tooltip did not show escaped provider text.");
    QInputMethodEvent preedit(QStringLiteral("候"), {});
    QApplication::sendEvent(input, &preedit);
    require(input->extraSelections().empty(), "The diagnostic moved into the IME candidate text.");
    QInputMethodEvent cancel;
    QApplication::sendEvent(input, &cancel);
    require(input->extraSelections().size() == 1, "Canceling preedit did not restore the diagnostic.");
    require(editor.synchronizeWorkspaceSource(source.get(), "// draft\nint amount = 1;\n", {0, 0}) &&
            input->extraSelections().empty() && !editor.setDiagnostics(source.get(), report),
            "A previous source report remained after replacing the native draft.");
    std::puts("Verified Qt diagnostic ranges, native hover, and stale report refusal.");
}

void verifyWorkspaceOccurrences() {
    const auto text = QStringLiteral("# 🐝\r\nvalue = 1\r\nprint(value)\r\nvalue = 2\r\n");
    const auto first = std::size_t(text.indexOf(QStringLiteral("value")));
    const auto last = std::size_t(text.lastIndexOf(QStringLiteral("value")));
    const auto read = std::size_t(text.indexOf(QStringLiteral("value"), qsizetype(first + 1)));
    const std::vector<Editor::Occurrence> marks{{{first, first + 5}, 3}, {{read, read + 5}, 2}, {{last, last + 5}, 3}};
    Editor editor(text.toUtf8());
    editor.resize(620, 260);
    editor.show();
    editor.activateWindow();
    auto* input = editor.textControl();
    input->setFocus();
    require(editor.reveal(first + 2), "Occurrence caret could not be revealed.");
    require(QTest::qWaitFor([&] { return editor.workspaceCaret().has_value(); }), "Occurrence caret did not gain focus.");
    const auto source = editor.captureSource();
    const auto geometry = input->geometry();
    const auto top = editor.documentScrollBar()->value();
    require(editor.setWorkspaceOccurrences(source.get(), first + 2, marks), "Valid occurrence reading was refused.");
    const auto extra = input->extraSelections();
    require(extra.size() == 3 && extra[0].cursor.selectionStart() == int(first - 1) &&
            extra[1].cursor.selectionStart() == int(read - 2) && extra[2].cursor.selectionStart() == int(last - 3) &&
            std::all_of(extra.begin(), extra.end(), [](const auto& entry) { return entry.cursor.selectedText() == QStringLiteral("value"); }) &&
            extra[0].format.background() != extra[1].format.background(), "Projected marks missed exact read or write ranges.");
    require(editor.setWorkspaceDelimiters(source.get(), first + 2, {{{read - 1, read}, 1}, {{read + 5, read + 6}, 1}}),
            "The projected delimiter reading was refused.");
    const auto decorated = input->extraSelections();
    require(decorated.size() == 5 && decorated[0].format.background() == extra[0].format.background() &&
            decorated[3].cursor.selectedText() == QStringLiteral("(") &&
            decorated[4].cursor.selectedText() == QStringLiteral(")") && decorated[3].format.fontUnderline(),
            "Delimiter underlines displaced an existing occurrence mark.");
    QTextCharFormat authored, colored;
    auto muted = QColor(Qt::black);
    muted.setAlphaF(.76);
    authored.setForeground(muted);
    colored.setForeground(QColor(Qt::blue));
    require(editor.setSourceStyles(Editor::prepareStyles(editor.captureSource(), {{{first, first + 2}, authored}})) &&
            editor.setSemanticStyles(Editor::prepareStyles(editor.captureSource(), {{{first, first + 5}, colored}})),
            "The semantic and authorship layers did not bind to the same revision.");
    const auto firstBlock = input->document()->findBlock(int(first - 1));
    const auto colorAt = [firstBlock](int offset) {
        for (const auto& style : firstBlock.layout()->formats()) {
            if (style.start <= offset && offset < style.start + style.length) return style.format.foreground().color();
        }
        return QColor{};
    };
    require(colorAt(0).blue() == 255 && colorAt(0).alpha() == muted.alpha() &&
            colorAt(3).blue() == 255 && colorAt(3).alpha() == 255 && input->extraSelections().size() == 5,
            "Semantic colors did not retain authorship fading and caret decorations.");
    require(editor.sourceSelection().caret == first + 2 && input->geometry() == geometry &&
            editor.documentScrollBar()->value() == top && !editor.canUndo(), "Occurrence reading changed editor state.");
    require(editor.workspaceOccurrence(true) == read && editor.workspaceOccurrence(false) == last &&
            editor.moveToWorkspaceOccurrence(true) && editor.sourceSelection().caret == read &&
            input->extraSelections().isEmpty(), "Occurrence navigation did not retire the old projection.");
    require(!editor.setWorkspaceOccurrences(source.get(), first + 2, marks) &&
            !editor.setWorkspaceOccurrences(source.get(), read, {{{3, 4}, 2}}), "Old caret or split scalar reading was accepted.");
    QTest::keyClick(input, Qt::Key_X);
    require(editor.reveal(read) && !editor.setWorkspaceOccurrences(source.get(), read, marks),
            "A retired source revision restored marks.");

    const auto longSource = QByteArray("value = 1\r\n") + QByteArray("pass\r\n").repeated(140) + "print(value)\r\n";
    const auto distant = std::size_t(longSource.lastIndexOf("value"));
    Editor scrollable(longSource);
    scrollable.resize(620, 260);
    scrollable.show();
    scrollable.activateWindow();
    scrollable.textControl()->setFocus();
    require(scrollable.reveal(2) && QTest::qWaitFor([&] { return scrollable.workspaceCaret().has_value(); }),
            "Offscreen occurrence fixture did not gain focus.");
    const auto longSnapshot = scrollable.captureSource();
    require(scrollable.setWorkspaceOccurrences(longSnapshot.get(), 2, {{{0, 5}, 3}, {{distant, distant + 5}, 2}}),
            "Occurrence reading with a distant match was refused.");
    auto* bar = scrollable.documentScrollBar();
    bar->setValue(bar->maximum());
    const auto visible = scrollable.textControl()->extraSelections();
    require(visible.size() == 1 && visible.first().cursor.selectedText() == QStringLiteral("value") &&
            visible.first().format.background() == extra[1].format.background() && scrollable.sourceSelection().caret == 2,
            "Scrolling did not reproject the distant occurrence with its original caret.");
    std::puts("Verified Qt occurrence paint, exact UTF-16 projection, navigation, and stale replies.");
}

void verifyWorkspaceNavigation() {
    const auto row = QByteArray("value = 1 # ") + QByteArray(200, 'x') + "\r\n";
    const auto original = row.repeated(180);
    Editor editor(original);
    editor.resize(640, 260);
    editor.show();
    editor.activateWindow();
    auto* input = editor.textControl();
    input->setFocus();
    const auto source = editor.captureSource();
    const auto start = std::size_t(row.size()) * 42;
    require(editor.revealWorkspaceSelection(source.get(), {start + 4, start + 23}),
            "The exact source selection could not be revealed.");
    editor.documentScrollBar()->setValue(40);
    input->horizontalScrollBar()->setValue(90);
    const auto departed = editor.workspaceView();
    require(departed && departed->selection.anchor == start + 4 && departed->selection.caret == start + 23 &&
            departed->top == 40 && departed->horizontal == 90, "Could not capture the departure caret and viewport.");
    const auto target = std::size_t(row.size()) * 140 + 1;
    require(editor.revealWorkspaceSelection(source.get(), {target, target}) &&
            editor.sourceSelection().caret == target, "The destination caret did not arrive on its source boundary.");
    require(editor.revealWorkspaceSelection(source.get(), departed->selection, departed), "The captured viewport did not restore.");
    const auto restored = editor.workspaceView();
    require(restored && restored->selection.anchor == departed->selection.anchor &&
            restored->selection.caret == departed->selection.caret && restored->top == departed->top &&
            restored->origin == departed->origin && restored->horizontal == departed->horizontal &&
            !editor.canUndo(), "Returning to the origin changed the selection, viewport, or history.");
    require(editor.replaceSource(source.get(), {0, 0}, QStringLiteral("#")) &&
            !editor.revealWorkspaceSelection(source.get(), departed->selection, departed), "A retired source restored its viewport.");
    std::puts("Verified Qt source navigation, exact viewport history, and obsolete-source refusal.");
}

void verifyFind(const QByteArray& blazor) {
    const auto boundary = QByteArray(65'534, 'x');
    const auto needle = QStringLiteral("🐝Marker");
    const auto lower = QStringLiteral("🐝marker");
    const auto source = boundary + needle.toUtf8() + "\r\n" + blazor.repeated(128) + lower.toUtf8() + "\r\n";
    Editor editor(source);
    editor.resize(660, 280);
    editor.show();
    editor.activateWindow();
    auto* input = editor.textControl();
    input->setFocus();
    QApplication::processEvents();
    const auto geometry = input->geometry();
    const auto keys = QKeySequence::keyBindings(QKeySequence::Find);
    require(!keys.isEmpty(), "Qt has no standard shortcut for Find.");
    QTest::keySequence(input, keys.first());
    auto* panel = editor.findChild<QWidget*>(QStringLiteral("source-find-panel"));
    require(panel && panel->isVisible() && input->geometry() == geometry, "Find did not float over the unchanged editor.");
    auto* query = panel->findChild<QLineEdit*>(QStringLiteral("source-find-query"));
    auto* replacement = panel->findChild<QLineEdit*>(QStringLiteral("source-find-replacement"));
    auto* matchCase = panel->findChild<QCheckBox*>();
    const auto button = [panel](const QString& text) {
        for (auto* candidate : panel->findChildren<QPushButton*>())
            if (candidate->text() == text) return candidate;
        return static_cast<QPushButton*>(nullptr);
    };
    auto* replace = button(QStringLiteral("Replace"));
    auto* replaceAll = button(QStringLiteral("Replace all"));
    auto* previous = button(QStringLiteral("Previous"));
    require(query && query->hasFocus() && replacement && matchCase && replace && replaceAll && previous,
            "Find controls are unavailable.");
    const auto selectionIs = [&editor](std::size_t start, std::size_t end) {
        const auto selection = editor.sourceSelection();
        return selection.anchor == start && selection.caret == end;
    };
    query->setText(needle);
    matchCase->setChecked(true);
    constexpr std::size_t start = 65'534;
    const auto width = std::size_t(needle.size());
    QTest::keyClick(query, Qt::Key_Return);
    require(QTest::qWaitFor([&] { return selectionIs(start, start + width); }, 2'000),
            "Exact Find missed the marker crossing a search window.");
    require(input->textCursor().selectedText() == needle && input->toPlainText().size() <= 32'768,
            "The match is missing from the bounded native window.");

    matchCase->setChecked(false);
    const auto opened = editor.captureSource();
    const auto tail = hick_editor_utf16_length(opened.get()) - width - 2;
    QTest::keyClick(query, Qt::Key_Return);
    const auto* note = panel->findChild<QLabel*>();
    const auto reachedTail = QTest::qWaitFor([&] { return selectionIs(tail, tail + width); }, 4'000);
    if (!reachedTail) {
        const auto actual = editor.sourceSelection();
        std::fprintf(stderr, "Expected tail %zu, selected %zu..%zu: %s\n", tail, actual.anchor, actual.caret,
                     note ? qPrintable(note->text()) : "no status");
    }
    require(reachedTail, "Case-insensitive Find missed the distant marker.");
    previous->click();
    require(QTest::qWaitFor([&] { return selectionIs(start, start + width); }, 2'000), "Previous missed the opening marker.");
    previous->click();
    require(QTest::qWaitFor([&] { return selectionIs(tail, tail + width); }, 2'000), "Previous did not wrap to the tail.");

    input->setReadOnly(true);
    require(!replace->isEnabled(), "A read-only match allowed replacement.");
    input->setReadOnly(false);
    require(replace->isEnabled(), "Returning write permission did not restore replacement.");
    replacement->setText(QStringLiteral("é replacement"));
    replace->click();
    require(editor.readLine(editor.lineCount() - 2)->endsWith(QStringLiteral("é replacement\r\n")),
            "The replacement missed the authored match.");
    require(editor.undo() && hick_editor_snapshot_equal(editor.captureSource().get(), opened.get()),
            "Undo did not restore exact source.");

    QTest::keyClick(query, Qt::Key_Return);
    require(editor.reveal(0), "Could not move while a Find result was pending.");
    auto* status = panel->findChild<QLabel*>();
    require(status && QTest::qWaitFor([&] { return status->text().contains(QStringLiteral("changed")); }, 2'000),
            "A stale search was accepted.");
    require(selectionIs(0, 0) && !replace->isEnabled(), "A stale result moved the caret or enabled Replace.");
    QTest::keyClick(query, Qt::Key_Escape);
    require(!panel->isVisible() && input->hasFocus(), "Escape did not restore native editor focus.");

    editor.openFind();
    const auto batchBase = editor.captureSource();
    std::vector<Editor::WorkspaceEdit> delivered;
    require(editor.onWorkspaceEdit([&](Editor::WorkspaceEdit edit) { delivered.push_back(std::move(edit)); }),
            "Workspace could not subscribe to Replace All.");
    editor.textControl()->setReadOnly(true);
    require(!replaceAll->isEnabled(), "Read-only source allowed Replace All.");
    editor.textControl()->setReadOnly(false);
    const auto inserted = QStringLiteral("\uFEFFé replacement");
    replacement->setText(inserted);
    const auto changed = boundary + inserted.toUtf8() + "\r\n" + blazor.repeated(128) + inserted.toUtf8() + "\r\n";
    const auto exactSource = [&](const QByteArray& expected) {
        return hick_editor_snapshot_equal_bytes(editor.captureSource().get(),
            reinterpret_cast<const std::uint8_t*>(expected.constData()), expected.size());
    };
    replaceAll->click();
    require(QTest::qWaitFor([&] { return delivered.size() == 1; }, 4'000) && exactSource(changed),
            "Replace All missed a caseless match or failed sparse workspace delivery.");
    require(editor.undo() && !editor.canUndo() && exactSource(source) && selectionIs(0, 0),
            "A single Undo did not restore both matches and the previous selection.");
    require(editor.redo() && exactSource(changed), "Redo did not restore the complete replacement batch.");
    require(QTest::qWaitFor([&] { return delivered.size() == 3; }, 2'000), "A history operation lost its workspace batch.");
    const auto* nextBase = batchBase.get();
    for (const auto& edit : delivered) {
        require(hick_editor_snapshot_matches(nextBase, edit.base.get()) && edit.batch.size() == 2
                && edit.batch.front().range.start == start && edit.caret == 0,
                "Replace All delivered a different revision, selection or edit span.");
        nextBase = edit.result.get();
    }
    require(hick_editor_snapshot_matches(nextBase, editor.captureSource().get()) &&
            !hick_editor_snapshot_matches(batchBase.get(), nextBase), "Workspace did not receive the current revision.");

    query->setText(inserted);
    matchCase->setChecked(true);
    replacement->clear();
    replaceAll->click();
    require(editor.undo(), "Could not change source while Replace All was pending.");
    require(QTest::qWaitFor([&] { return status->text().contains(QStringLiteral("changed")); }, 2'000)
            && exactSource(source) && delivered.size() == 4, "A stale Replace All changed source.");

    Editor dense(QByteArray(10'001, 'a'));
    dense.show();
    dense.openFind();
    auto* densePanel = dense.findChild<QWidget*>(QStringLiteral("source-find-panel"));
    require(densePanel, "Could not open Find for the dense fixture.");
    auto* denseQuery = densePanel->findChild<QLineEdit*>(QStringLiteral("source-find-query"));
    auto* denseStatus = densePanel->findChild<QLabel*>();
    require(denseQuery && denseStatus, "Find controls are missing from the dense fixture.");
    denseQuery->setText(QStringLiteral("a"));
    for (auto* candidate : densePanel->findChildren<QPushButton*>()) {
        if (candidate->text() == QStringLiteral("Replace all")) candidate->click();
    }
    require(QTest::qWaitFor([&] { return denseStatus->text().contains(QStringLiteral("Too many")); }, 2'000)
            && !dense.canUndo() && hick_editor_utf16_length(dense.captureSource().get()) == 10'001,
            "Replace All changed the source after exceeding the match bound.");

    std::printf("Verified floating Qt Find, guarded replacement and exact Undo on %lld bytes.\n",
                static_cast<long long>(source.size()));
    std::puts("Verified Qt Replace All, one workspace batch per edit, exact Undo/Redo and stale and dense guards.");
}

void place(QPlainTextEdit& edit, int offset, int length = 0) {
    auto cursor = edit.textCursor();
    cursor.setPosition(offset);
    cursor.setPosition(offset + length, QTextCursor::KeepAnchor);
    edit.setTextCursor(cursor);
}

void dragPointer(QPlainTextEdit& input, const QPoint& point) {
    auto* viewport = input.viewport();
    QMouseEvent move(QEvent::MouseMove, QPointF(point), QPointF(viewport->mapToGlobal(point)),
                     Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(viewport, &move);
}

using State = std::tuple<QString, int, int, Qt::CursorShape>;

std::vector<State> replay(QWidget& surface, QPlainTextEdit& input,
                          const QDir& dir, const QString& name) {
    surface.resize(560, 216);
    surface.show();
    surface.activateWindow();
    input.setFocus();
    QApplication::processEvents();
    place(input, 3);
    const std::vector<std::pair<Qt::Key, Qt::KeyboardModifiers>> keys{
        {Qt::Key_unknown, {}}, {Qt::Key_X, {}},
        {Qt::Key_Left, {}}, {Qt::Key_Right, Qt::ShiftModifier},
        {Qt::Key_Backspace, {}}, {Qt::Key_Return, {}},
    };

    std::vector<State> states;
    const auto capture = [&] {
        QTest::mouseMove(input.viewport(), QPoint(15, 14));
        QApplication::processEvents();
        const auto cursor = input.textCursor();
        states.emplace_back(input.toPlainText(), cursor.anchor(), cursor.position(),
                            input.viewport()->cursor().shape());
        const auto path = dir.filePath(name + QString::number(states.size()) + ".png");
        require(surface.grab().save(path), "Could not save the Qt replay viewport.");
    };
    for (const auto& [key, modifiers] : keys) {
        if (key != Qt::Key_unknown) QTest::keyClick(&input, key, modifiers);
        capture();
    }
    const QPoint from(8, 8), to(54, 28);
    QTest::mousePress(input.viewport(), Qt::LeftButton, Qt::NoModifier, from);
    dragPointer(input, to);
    QTest::mouseRelease(input.viewport(), Qt::LeftButton, Qt::NoModifier, to);
    require(input.textCursor().hasSelection(), "The ordinary Qt drag did not select text.");
    capture();
    QJsonArray trace;
    for (std::size_t i = 0; i < states.size(); ++i) {
        const auto& [text, anchor, caret, shape] = states[i];
        trace.append(QJsonObject{
            {QStringLiteral("step"), int(i + 1)},
            {QStringLiteral("text"), text},
            {QStringLiteral("anchorUtf16"), anchor},
            {QStringLiteral("caretUtf16"), caret},
            {QStringLiteral("cursorShape"), int(shape)},
            {QStringLiteral("screenshot"), name + QString::number(i + 1) + QStringLiteral(".png")},
        });
    }
    QFile receipt(dir.filePath(name + QStringLiteral("states.json")));
    require(receipt.open(QIODevice::WriteOnly | QIODevice::NewOnly), "Could not create the Qt state trace.");
    const auto bytes = QJsonDocument(trace).toJson();
    require(receipt.write(bytes) == bytes.size() && receipt.flush(), "Could not write the Qt state trace.");
    surface.hide();
    return states;
}

void verifyReplay(const QDir& dir, const QFont& font) {
    const auto source = QStringLiteral("one café 😀\nsecond line\n");
    QWidget stockSurface;
    QHBoxLayout stockLayout(&stockSurface);
    stockLayout.setContentsMargins(0, 0, 0, 0);
    QPlainTextEdit native(source);
    stockLayout.addWidget(&native);
    native.setFont(font);
    native.setLineWrapMode(QPlainTextEdit::NoWrap);
    native.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    const auto stock = replay(stockSurface, native, dir, QStringLiteral("native-"));
    Editor editor(source.toUtf8());
    editor.textControl()->setFont(font);
    const auto rust = replay(editor, *editor.textControl(), dir, QStringLiteral("rust-"));
    require(stock == rust, "Qt keyboard, selection or hover traces differ.");
    require(std::get<3>(rust.front()) == Qt::IBeamCursor, "The native editor cursor is missing.");
    for (int i = 1; i <= int(stock.size()); ++i) {
        const QImage first(dir.filePath(QStringLiteral("native-%1.png").arg(i)));
        const QImage second(dir.filePath(QStringLiteral("rust-%1.png").arg(i)));
        if (first.isNull() || first != second) {
            throw std::runtime_error("The Qt viewport differs from its reference at step " + std::to_string(i));
        }
    }
    require(editor.readLine(0) == QStringLiteral("one\n"), "The source missed a native edit.");
    std::puts("Matched seven native Qt keyboard and pointer states, including pixels.");
}

void verifyCrlf(const QFont& font) {
    Editor editor(QStringLiteral("a😀\r\nb\r\n").toUtf8());
    editor.textControl()->setFont(font);
    editor.resize(560, 216);
    editor.show();
    QApplication::processEvents();
    auto& input = *editor.textControl();
    place(input, 1, 2);
    QTest::keyClick(&input, Qt::Key_X);
    QTest::keyClick(&input, Qt::Key_Return);
    QApplication::processEvents();
    require(editor.readLine(0) == QStringLiteral("ax\r\n"), "CRLF was lost after replacing emoji.");
    require(editor.readLine(1) == QStringLiteral("\r\n"), "The new CRLF row was not preserved.");
    bool menuUndo = false;
    QTimer::singleShot(0, &input, [&] {
        if (auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget())) {
            auto* action = menu->findChild<QAction*>(QStringLiteral("edit-undo"));
            menuUndo = action && action->isEnabled();
            if (menuUndo) action->trigger();
            menu->close();
        }
    });
    const auto point = input.cursorRect().center();
    QContextMenuEvent context(QContextMenuEvent::Mouse, point, input.viewport()->mapToGlobal(point));
    QApplication::sendEvent(input.viewport(), &context);
    require(menuUndo && editor.readLine(1) == QStringLiteral("b\r\n"), "Context menu Undo missed the inserted CRLF.");
    QTest::keySequence(&input, QKeySequence(QKeySequence::Undo));
    require(editor.readLine(0) == QStringLiteral("a😀\r\n") && input.textCursor().anchor() == 1
            && input.textCursor().position() == 3, "Undo did not restore the emoji and its selection.");
    require(editor.canRedo() && editor.redo() && editor.readLine(0) == QStringLiteral("ax\r\n")
            && input.textCursor().position() == 2 && !input.textCursor().hasSelection(),
            "Host redo did not restore the exact edit and caret.");
    input.setReadOnly(true);
    QTest::keySequence(&input, QKeySequence(QKeySequence::Undo));
    require(!editor.canUndo() && !editor.undo() && editor.readLine(0) == QStringLiteral("ax\r\n"),
            "A read-only history action changed source.");
}

void verifyWorkspaceSource(const QFont& font) {
    const auto source = QStringLiteral("entry 😀 café\r\n").repeated(15'000) + QStringLiteral("tail");
    Editor editor(source.toUtf8());
    auto& input = *editor.textControl();
    input.setFont(font);
    editor.resize(560, 240);
    editor.show();
    QApplication::processEvents();
    const auto last = std::size_t(source.size());
    const auto oldest = editor.captureSource();
    auto expected = editor.captureSource();
    auto draft = source;
    int delivered = 0;
    require(editor.onWorkspaceEdit([&](Editor::WorkspaceEdit edit) {
        require(hick_editor_snapshot_matches(expected.get(), edit.base.get()),
                "Workspace patches did not form an ordered revision chain.");
        require(edit.replaced.start == last && edit.replaced.end - edit.replaced.start <= 1
                && edit.inserted.size() <= 1, "A local tail edit sent more than its exact source span.");
        draft.replace(qsizetype(edit.replaced.start), qsizetype(edit.replaced.end - edit.replaced.start), edit.inserted);
        expected = std::move(edit.result);
        ++delivered;
    }), "The single-user Qt source refused workspace notifications.");
    QTest::keySequence(&input, QKeySequence(QKeySequence::MoveToEndOfDocument));
    require(editor.sourceSelection().anchor == last && editor.sourceSelection().caret == last,
            "Move to end stopped at the end of the visible window.");
    QTest::keySequence(&input, QKeySequence(QKeySequence::SelectStartOfDocument));
    require(editor.sourceSelection().anchor == last && editor.sourceSelection().caret == 0,
            "Selecting to the start lost the distant anchor.");
    QTest::keySequence(&input, QKeySequence(QKeySequence::MoveToEndOfDocument));
    QTest::keySequence(&input, QKeySequence(QKeySequence::MoveToStartOfDocument));
    require(editor.sourceSelection().anchor == 0 && editor.sourceSelection().caret == 0,
            "Move to start stopped at the start of the visible window.");
    QTest::keySequence(&input, QKeySequence(QKeySequence::MoveToEndOfDocument));
    QTest::keyClick(&input, Qt::Key_X);
    require(editor.undo() && editor.redo(), "Could not replay the local edit before workspace delivery.");
    QApplication::processEvents();
    require(delivered == 3 && draft == source + u'x' && input.toPlainText().size() <= 32'768
            && hick_editor_snapshot_matches(expected.get(), editor.captureSource().get()),
            "The workspace lost a source patch, Undo, Redo, or the viewport bound.");
    const auto incoming = QStringLiteral("😀\r\nnew\r\n").toUtf8();
    require(!editor.synchronizeWorkspaceSource(oldest.get(), incoming, {0, 0})
            && !editor.synchronizeWorkspaceSource(expected.get(), incoming, {1, 1})
            && !editor.synchronizeWorkspaceSource(expected.get(), incoming, {3, 3})
            && editor.readLine(editor.lineCount() - 1) == QStringLiteral("tailx"),
            "A stale or invalid workspace update changed the current source.");

    // Queue one more edit, then rebind to a newer workspace source before its
    // notification is dispatched. It must never appear as an edit of that source.
    require(editor.replaceSource(expected.get(), {last + 1, last + 1}, QStringLiteral("y")),
            "Could not queue the final old-source edit.");
    const auto superseded = editor.captureSource();
    require(editor.synchronizeWorkspaceSource(superseded.get(), incoming, {7, 4}),
            "The latest workspace source could not replace the old document.");
    QApplication::processEvents();
    const auto selection = editor.sourceSelection();
    require(delivered == 3 && editor.readLine(0) == QStringLiteral("😀\r\n")
            && editor.readLine(1) == QStringLiteral("new\r\n") && selection.anchor == 7 && selection.caret == 4
            && !editor.canUndo() && !editor.canRedo()
            && !editor.replaceSource(superseded.get(), {0, 0}, QStringLiteral("stale")),
            "Replacing workspace source echoed an edit or kept stale history, selection, or permissions.");
    std::puts("Verified bounded Qt workspace edit delivery, revision replacement and stale-notification retirement.");
}

void verifyKeyUndoGroups() {
    const QString seed = QStringLiteral("prefix middle tail");
    const auto caseFor = [&](const auto& drive) {
        QPlainTextEdit stock(seed);
        Editor editor(seed.toUtf8());
        auto& input = *editor.textControl();
        place(stock, 7);
        place(input, 7);
        drive(stock);
        drive(input);
        const auto compare = [&] {
            require(input.toPlainText() == stock.toPlainText(),
                    "The Rust-backed edit group differed from the stock Qt undo result.");
            QString source;
            for (std::size_t line = 0; line < editor.lineCount(); ++line) source += editor.readLine(line).value();
            require(source == stock.toPlainText(), "Qt undo matched the display without updating Rust source.");
        };
        compare();
        while (stock.document()->isUndoAvailable()) {
            stock.undo();
            require(editor.undo(), "Stock Qt could undo another key group.");
            compare();
        }
        require(!editor.canUndo(), "Qt stored extra undo steps for one native key group.");
        while (stock.document()->isRedoAvailable()) {
            stock.redo();
            require(editor.redo(), "Stock Qt could redo another key group.");
            compare();
        }
        require(!editor.canRedo(), "Qt stored extra redo steps for one native key group.");
    };
    caseFor([](auto& input) { QTest::keyClicks(&input, "red green"); });
    caseFor([](auto& input) {
        QTest::keyClicks(&input, "red");
        QTest::keyClick(&input, Qt::Key_Return);
        QTest::keyClicks(&input, "blue");
    });
    caseFor([](auto& input) {
        QTest::keyClick(&input, Qt::Key_Backspace);
        QTest::keyClick(&input, Qt::Key_Delete);
        QTest::keyClick(&input, Qt::Key_Backspace);
    });
    caseFor([](auto& input) {
        QTest::keyClicks(&input, "red");
        QTest::keyClick(&input, Qt::Key_Backspace);
        QTest::keyClicks(&input, "blue");
    });
    caseFor([](auto& input) {
        QTest::keyClicks(&input, "red");
        QTest::keyClick(&input, Qt::Key_Left);
        QTest::keyClick(&input, Qt::Key_Right);
        QTest::keyClicks(&input, "blue");
    });
    caseFor([](auto& input) {
        place(input, 9, -2);
        QTest::keyClicks(&input, "blue");
    });
    std::puts("Matched stock Qt source changes for grouped typing, deletion, selection replacement, undo and redo.");
}

#ifdef HICK_EDITOR_QT_COLLABORATION
void verifyReplicaKeyUndoGroups() {
    Editor local(std::uint32_t(71)), peer(std::uint32_t(72));
    using Update = Editor::ReplicaUpdate;
    local.onLocalUpdate([&](QByteArray packet) {
        require(peer.applyReplicaUpdate(packet) == Update::Applied, "Peer rejected the local key packet.");
    });
    peer.onLocalUpdate([&](QByteArray packet) {
        require(local.applyReplicaUpdate(packet) == Update::Applied, "Local editor rejected the peer packet.");
    });
    const auto expect = [&](const QString& text) {
        QApplication::processEvents();
        require(local.readLine(0) == text && peer.readLine(0) == text, "Qt replicas did not converge on the key run.");
    };
    auto* input = local.textControl();
    QTest::keyClick(input, Qt::Key_X);
    expect(QStringLiteral("x"));
    QTest::keyClick(input, Qt::Key_Y);
    expect(QStringLiteral("xy"));
    require(peer.reveal(1), "The peer could not place its cursor between the keys.");
    peer.textControl()->insertPlainText(QStringLiteral("!"));
    expect(QStringLiteral("x!y"));
    require(local.undo() && !local.canUndo(), "The local key run did not undo as one step.");
    expect(QStringLiteral("!"));
    require(local.redo(), "The local key run did not redo as one step.");
    expect(QStringLiteral("x!y"));
    std::puts("Two Qt replicas streamed individual keys and undid the local group while preserving a peer insertion.");
}

void verifyReplicaReplaceAll() {
    Editor local(std::uint32_t(73)), peer(std::uint32_t(74)), seedEditor(std::uint32_t(75));
    using Update = Editor::ReplicaUpdate;
    seedEditor.textControl()->insertPlainText(QStringLiteral("mark mid mark"));
    const auto vector = peer.stateVector();
    const auto seed = vector ? seedEditor.updateSince(*vector) : std::nullopt;
    require(seed && local.applyReplicaUpdate(*seed) == Update::Applied &&
            peer.applyReplicaUpdate(*seed) == Update::Applied, "Could not seed the Qt replicas.");
    int outgoing = 0;
    local.onLocalUpdate([&](QByteArray packet) {
        ++outgoing;
        require(peer.applyReplicaUpdate(packet) == Update::Applied, "Peer rejected a batch history packet.");
    });
    peer.onLocalUpdate([&](QByteArray packet) {
        require(local.applyReplicaUpdate(packet) == Update::Applied, "Local editor rejected the intervening peer edit.");
    });
    auto mirror = QStringLiteral("mark mid mark");
    int mirrored = 0;
    local.onReplicaSourceEdits([&](const auto& edits) {
        for (const auto& edit : edits) {
            require(edit.range.start <= edit.range.end && edit.range.end <= std::size_t(mirror.size()),
                    "A room mirror range was outside its sequential source.");
            mirror.replace(qsizetype(edit.range.start), qsizetype(edit.range.end - edit.range.start), edit.text);
        }
        ++mirrored;
    });
    const auto expect = [&](const QString& text, int packets, int mirrors) {
        require(QTest::qWaitFor([&] {
            return local.readLine(0) == text && peer.readLine(0) == text && mirror == text &&
                outgoing == packets && mirrored == mirrors;
        }, 2'000), "The Qt Replace All replicas or workspace mirror diverged.");
    };
    local.show();
    local.openFind();
    auto* panel = local.findChild<QWidget*>(QStringLiteral("source-find-panel"));
    require(panel, "Could not open native Find in a room.");
    auto* query = panel->findChild<QLineEdit*>(QStringLiteral("source-find-query"));
    auto* replacement = panel->findChild<QLineEdit*>(QStringLiteral("source-find-replacement"));
    require(query && replacement, "Native room Find controls were unavailable.");
    query->setText(QStringLiteral("mark"));
    replacement->setText(QStringLiteral("\uFEFFé"));
    for (auto* button : panel->findChildren<QPushButton*>()) {
        if (button->text() == QStringLiteral("Replace all")) button->click();
    }
    expect(QStringLiteral("\uFEFFé mid \uFEFFé"), 1, 1);
    require(peer.reveal(4), "Could not place the peer's caret between the matches.");
    peer.textControl()->insertPlainText(QStringLiteral("!"));
    expect(QStringLiteral("\uFEFFé m!id \uFEFFé"), 1, 2);
    require(local.undo() && !local.canUndo(), "The room did not undo Replace All in one step.");
    expect(QStringLiteral("mark m!id mark"), 2, 3);
    require(local.redo(), "Could not redo Replace All in the room.");
    expect(QStringLiteral("\uFEFFé m!id \uFEFFé"), 3, 4);
    std::puts("Qt Replace All, Undo and Redo each sent one Yrs update and preserved an intervening peer edit.");
}
#endif

void verifyComposition(const QFont& font) {
    const auto source = QStringLiteral("aa bb cc dddd 😀 eeeeee ff gggggg\r\nlast");
    const auto originalLine = source.left(source.indexOf(u'\n') + 1);
    const auto selectedText = QStringLiteral("😀");
    const auto choice = QStringLiteral("仮");
    const auto sourceAt = source.indexOf(selectedText);
    for (auto policy : {Editor::SoftWrap::Off, Editor::SoftWrap::Prose}) {
        Editor editor(source.toUtf8());
        auto& input = *editor.textControl();
        input.setFont(font);
        editor.resize(155, 180);
        editor.show();
        require(editor.setSoftWrap(policy), "Could not set the Qt composition fixture wrap mode.");
        QApplication::processEvents();
        const auto base = editor.captureSource();
        const auto expected = QString(originalLine).replace(sourceAt, selectedText.size(), choice);
        const auto selectionIsOriginal = [&] {
            const auto selected = editor.sourceSelection();
            return selected.anchor == std::size_t(sourceAt) && selected.caret == std::size_t(sourceAt + selectedText.size());
        };
        const auto start = [&] {
            const auto projected = input.document()->firstBlock().text();
            require(projected.contains(QChar::LineSeparator) == (policy == Editor::SoftWrap::Prose),
                    "Qt composition fixture lost its expected native wrap projection.");
            const auto local = projected.indexOf(selectedText);
            require(local >= 0, "Could not select the emoji in the Qt control.");
            place(input, int(local), int(selectedText.size()));
            require(selectionIsOriginal(), "Qt composition fixture selected the wrong source range.");
            for (const auto& candidate : {QStringLiteral("候補"), QStringLiteral("確認候補")}) {
                QInputMethodEvent preedit(candidate, {});
                QApplication::sendEvent(&input, &preedit);
                QApplication::processEvents();
                const auto still = editor.captureSource();
                require(hick_editor_snapshot_matches(base.get(), still.get()), "Qt preedit changed the authored revision.");
                require(selectionIsOriginal() && !editor.canUndo(), "Qt preedit changed source selection or history.");
            }
        };
        start();
        QInputMethodEvent canceled;
        QApplication::sendEvent(&input, &canceled);
        QApplication::processEvents();
        require(editor.readLine(0) == originalLine && selectionIsOriginal() && !editor.canUndo()
                && input.textCursor().selectedText() == selectedText,
                "Cancel did not restore the selected emoji.");
        start();
        QInputMethodEvent committed;
        committed.setCommitString(choice);
        QApplication::sendEvent(&input, &committed);
        QApplication::processEvents();
        require(editor.readLine(0) == expected && editor.readLine(1) == QStringLiteral("last"),
                "Qt composition committed a different source range or CRLF.");
        require(editor.undo() && editor.readLine(0) == originalLine && selectionIsOriginal() && !editor.canUndo(),
                "One Qt Undo did not restore the selected emoji and its source bytes.");
        require(editor.redo() && editor.readLine(0) == expected,
                "Qt Redo did not reapply the committed candidate.");
    }
    std::puts("Verified private Qt preedit, cancel, and a single exact commit with Undo and Redo in both wrap modes.");
}

void verifyLargeInput(const QFont& font) {
    const auto prefix = QStringLiteral("Authored café 🐝\r\n").repeated(3'000);
    const auto source = prefix + QStringLiteral("TAIL\r\nnext\r\n");
    const auto inserted = QStringLiteral("replacement 😀\r\n").repeated(3'000);
    const auto target = std::size_t(prefix.size());
    Editor editor(source.toUtf8());
    auto& input = *editor.textControl();
    input.setFont(font);
    editor.resize(560, 216);
    editor.show();
    input.setFocus();
    QApplication::processEvents();
    require(editor.reveal(target), "Could not reveal the distant commit target.");
    auto cursor = input.textCursor();
    cursor.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, 4);
    input.setTextCursor(cursor);
    require(editor.sourceSelection().anchor == target && editor.sourceSelection().caret == target + 4,
            "The native selection did not address the source tail.");
    int largestNativeInsertion = 0;
    QObject::connect(input.document(), &QTextDocument::contentsChange, &input,
                     [&](int, int, int added) { largestNativeInsertion = std::max(largestNativeInsertion, added); });
    auto readSource = [&] {
        QString result;
        for (std::size_t line = 0; line < editor.lineCount(); ++line) result += editor.readLine(line).value_or(QString{});
        return result;
    };
    QInputMethodEvent event;
    event.setCommitString(inserted);
    QApplication::sendEvent(&input, &event);
    const auto caret = target + std::size_t(inserted.size());
    require(event.isAccepted() && editor.sourceSelection().anchor == caret && editor.sourceSelection().caret == caret,
            "The oversized commit lost its source caret.");
    require(largestNativeInsertion <= 32'769 && input.document()->characterCount() <= 32'769,
            "The oversized commit entered the native text document.");
    require(readSource() == prefix + inserted + QStringLiteral("\r\nnext\r\n"),
            "The oversized commit changed Unicode or CRLF source.");
    require(editor.undo() && readSource() == source && editor.sourceSelection().anchor == target
            && editor.sourceSelection().caret == target + 4 && editor.textControl() == &input,
            "Undo did not restore the source and selection in place.");
    std::puts("Verified oversized Qt IME commit, bounded native input, exact source, and Undo.");
}

void verifyDocumentSelection(const QFont& font) {
    const auto source = QStringLiteral("First 😀 row\r\n") + QStringLiteral("Middle café row\r\n").repeated(4'000)
        + QStringLiteral("last 🐝 row\r\n");
    Editor editor(source.toUtf8());
    auto& input = *editor.textControl();
    input.setFont(font);
    editor.resize(560, 216);
    editor.show();
    input.setFocus();
    QApplication::processEvents();
    auto* clipboard = QApplication::clipboard();
    const auto command = [&input](QKeySequence::StandardKey key) { QTest::keySequence(&input, QKeySequence(key)); };
    editor.documentScrollBar()->setValue(2'000);
    const auto top = editor.documentScrollBar()->value();
    command(QKeySequence::SelectAll);
    require(editor.documentScrollBar()->value() == top && input.textCursor().hasSelection()
            && input.toPlainText().size() <= 32'768, "Select All lost the visible selection or loaded the full source.");
    command(QKeySequence::Copy);
    require(clipboard->text() == source, "Copy truncated or normalized the document selection.");
    input.insertPlainText(QStringLiteral("unscoped native insertion"));
    QApplication::processEvents();
    command(QKeySequence::Copy);
    require(clipboard->text() == source && input.textCursor().hasSelection(),
            "A bypass of source commands edited only the visible intersection.");

    bool copiedFromMenu = false;
    QTimer::singleShot(0, &input, [&] {
        if (auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget())) {
            auto* copy = menu->findChild<QAction*>(QStringLiteral("edit-copy"));
            copiedFromMenu = copy && copy->isEnabled();
            if (copiedFromMenu) copy->trigger();
            menu->close();
        }
    });
    clipboard->setText(QStringLiteral("sentinel"));
    const QPoint point(18, 18);
    QTest::mouseClick(input.viewport(), Qt::RightButton, Qt::NoModifier, point);
    QContextMenuEvent context(QContextMenuEvent::Mouse, point, input.viewport()->mapToGlobal(point));
    QApplication::sendEvent(input.viewport(), &context);
    require(copiedFromMenu && clipboard->text() == source, "The context menu copied a local window.");

    input.setReadOnly(true);
    clipboard->setText(QStringLiteral("no write"));
    command(QKeySequence::Cut);
    command(QKeySequence::Paste);
    QTest::keyClick(&input, Qt::Key_X);
    require(clipboard->text() == QStringLiteral("no write") && editor.lineCount() == 4'003,
            "A read-only document-wide selection allowed a write.");
    input.setReadOnly(false);
    QTest::keyClick(&input, Qt::Key_X);
    require(editor.lineCount() == 1 && editor.readLine(0) == QStringLiteral("x"),
            "Typing replaced the input window instead of the source selection.");
    command(QKeySequence::Undo);
    command(QKeySequence::Copy);
    require(clipboard->text() == source, "Undo lost the original document-wide selection or its bytes.");
    command(QKeySequence::Redo);
    require(editor.readLine(0) == QStringLiteral("x"), "Redo did not restore the document-wide edit.");
    command(QKeySequence::Undo);
    command(QKeySequence::Cut);
    require(editor.lineCount() == 1 && editor.readLine(0) == QString() && clipboard->text() == source,
            "Cut did not remove and copy the exact document range.");
    command(QKeySequence::Undo);
    clipboard->setText(QStringLiteral("replacement 🐾\nnext"));
    command(QKeySequence::Paste);
    require(editor.lineCount() == 2 && editor.readLine(0) == QStringLiteral("replacement 🐾\r\n")
            && editor.readLine(1) == QStringLiteral("next"), "Paste lost Unicode, CRLF, or the full replacement range.");
    std::puts("Verified document-wide Qt selection, clipboard, read-only guards, typing, and undo/redo.");
}

void verifyKeyboardSelection(const QFont& font) {
    QString source;
    std::vector<qsizetype> starts;
    for (int line = 0; line < 2'000; ++line) {
        starts.push_back(source.size());
        source += line == 63 ? QStringLiteral("z\r\n") : QStringLiteral("row %1 😀 sample text\r\n").arg(line, 4, 10, QLatin1Char('0'));
    }
    Editor editor(source.toUtf8());
    auto& input = *editor.textControl();
    input.setFont(font);
    editor.resize(560, 216);
    editor.show();
    input.setFocus();
    QApplication::processEvents();
    const auto command = [&input](QKeySequence::StandardKey key) { QTest::keySequence(&input, QKeySequence(key)); };
    constexpr int column = 14;
    place(input, column);
    for (int line = 0; line < 90; ++line) command(QKeySequence::SelectNextLine);
    command(QKeySequence::Copy);
    auto* clipboard = QApplication::clipboard();
    require(editor.documentScrollBar()->value() > 50 && input.toPlainText().size() <= 32'768,
            "Vertical selection did not cross the native input window.");
    require(clipboard->text() == source.mid(column, starts[90]),
            "Vertical selection lost its anchor or preferred column across a short row.");
    for (int line = 0; line < 32; ++line) command(QKeySequence::SelectPreviousLine);
    command(QKeySequence::Copy);
    require(clipboard->text() == source.mid(column, starts[58]),
            "Reversing vertical selection changed its anchor or preferred column.");
    command(QKeySequence::SelectEndOfDocument);
    command(QKeySequence::Copy);
    require(clipboard->text() == source.mid(column), "The document-end extension stopped at the native window.");
    command(QKeySequence::SelectStartOfDocument);
    command(QKeySequence::Copy);
    require(clipboard->text() == source.left(column), "The document-start extension lost its original anchor.");

    const auto longLine = QStringLiteral("start 😀 ") + QString(75'000, u'x') + QStringLiteral(" end 🐝");
    Editor longEditor((longLine + QStringLiteral("\r\nnext")).toUtf8());
    longEditor.resize(560, 216);
    longEditor.show();
    auto& longInput = *longEditor.textControl();
    longInput.setFocus();
    QApplication::processEvents();
    constexpr int longAnchor = 10;
    place(longInput, longAnchor);
    QTest::keySequence(&longInput, QKeySequence(QKeySequence::SelectEndOfLine));
    QTest::keySequence(&longInput, QKeySequence(QKeySequence::Copy));
    require(clipboard->text() == longLine.mid(longAnchor), "Selecting to a giant line's end stopped at the cap.");
    QTest::keySequence(&longInput, QKeySequence(QKeySequence::SelectStartOfLine));
    QTest::keySequence(&longInput, QKeySequence(QKeySequence::Copy));
    require(clipboard->text() == longLine.left(longAnchor), "Reversing a giant line selection lost its anchor.");
    std::puts("Verified Qt keyboard selection across source windows and giant line edges.");
}

void verifyDragSelection(const QFont& font) {
    QString source;
    std::vector<qsizetype> starts;
    for (int line = 0; line < 2'000; ++line) {
        starts.push_back(source.size());
        source += QStringLiteral("row %1 😀 café sample\r\n").arg(line, 4, 10, QLatin1Char('0'));
    }
    Editor editor(source.toUtf8());
    auto& input = *editor.textControl();
    input.setFont(font);
    editor.resize(560, 216);
    editor.show();
    input.setFocus();
    QApplication::processEvents();
    auto* scroll = editor.documentScrollBar();
    auto* viewport = input.viewport();
    const auto sourcePosition = [&](const QPoint& point) {
        const auto cursor = input.cursorForPosition(point);
        bool valid = false;
        const int line = cursor.block().text().mid(4, 4).toInt(&valid);
        require(valid && line >= 0 && line < int(starts.size()), "Pointer did not hit a numbered fixture row.");
        return starts[line] + cursor.positionInBlock();
    };
    const auto drag = [&](bool down) {
        const QPoint from(90, viewport->height() / 2);
        const QPoint outside(90, down ? viewport->height() + 140 : -140);
        const QPoint finish(140, down ? 24 : viewport->height() - 32);
        const auto anchor = sourcePosition(from);
        const auto top = scroll->value();
        QTest::mousePress(viewport, Qt::LeftButton, Qt::NoModifier, from);
        dragPointer(input, outside);
        QElapsedTimer wait;
        wait.start();
        const auto rowsMoved = [&] { return down ? scroll->value() - top : top - scroll->value(); };
        while (rowsMoved() < 72 && wait.elapsed() < 3'000) QTest::qWait(15);
        require(rowsMoved() >= 72, "Drag autoscroll did not cross a source window.");
        dragPointer(input, finish);
        const auto caret = sourcePosition(finish);
        QTest::mouseRelease(viewport, Qt::LeftButton, Qt::NoModifier, finish);
        const auto stopped = scroll->value();
        QTest::qWait(100);
        require(scroll->value() == stopped && input.textCursor().hasSelection()
                && input.toPlainText().size() <= 32'768, "The drag kept scrolling or lost its visible selection.");
        QTest::keySequence(&input, QKeySequence(QKeySequence::Copy));
        require(QApplication::clipboard()->text() == source.mid(std::min(anchor, caret), std::abs(caret - anchor)),
                "The drag copied a local window or moved the original anchor.");
    };
    drag(true);
    scroll->setValue(220);
    drag(false);
    std::puts("Verified Qt pointer selection and autoscroll across windows in both directions.");
}

#ifdef HICK_EDITOR_QT_COLLABORATION
void verifyReplicas(const QFont& font) {
    auto seed = QStringLiteral("head 😀\r\n");
    for (int i = 0; i < 160; ++i) seed += QStringLiteral("Shared row %1 café\r\n").arg(i, 3, 10, QLatin1Char('0'));
    const std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)> owner(
        hick_editor_replica_open(7), hick_editor_replica_close);
    const std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)> empty(
        hick_editor_replica_snapshot(owner.get()), hick_editor_release);
    const auto utf8 = seed.toUtf8();
    const std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)> packet(
        hick_editor_replica_replace(owner.get(), empty.get(), 0, 0,
            reinterpret_cast<const uint8_t*>(utf8.constData()), utf8.size()), hick_editor_blob_close);
    require(packet != nullptr, "Unable to seed the fixture room.");
    const QByteArray source(reinterpret_cast<const char*>(hick_editor_blob_data(packet.get())),
                            qsizetype(hick_editor_blob_len(packet.get())));

    Editor a(std::uint32_t(8)), b(std::uint32_t(9));
    auto* left = a.textControl();
    auto* right = b.textControl();
    left->setFont(font);
    right->setFont(font);
    a.resize(550, 220);
    b.resize(550, 220);
    a.show();
    b.show();
    const auto readSource = [](Editor& editor) {
        QString result;
        for (std::size_t line = 0; line < editor.lineCount(); ++line) result += editor.readLine(line).value();
        return result;
    };
    using Merge = Editor::ReplicaUpdate;
    require(a.applyReplicaUpdate(source) == Merge::Applied, "The first widget refused the shared seed.");
    const auto vector = b.stateVector();
    require(vector.has_value(), "The second widget returned no state vector.");
    const auto diff = a.updateSince(*vector);
    require(diff && b.applyReplicaUpdate(*diff) == Merge::Applied, "The second widget refused state-vector catch-up.");
    require(readSource(a) == seed && readSource(b) == seed && !a.canUndo() && !b.canUndo(),
            "Shared initialization changed source or created local history.");

    std::vector<QByteArray> toA, toB;
    a.onLocalUpdate([&](QByteArray update) { toB.push_back(std::move(update)); });
    b.onLocalUpdate([&](QByteArray update) { toA.push_back(std::move(update)); });
    require(a.reveal(0) && b.reveal(seed.size()), "Could not position both native carets.");
    QTest::keyClick(left, Qt::Key_A);
    QTest::keyClick(right, Qt::Key_B);
    b.documentScrollBar()->setValue(82);
    QApplication::processEvents();
    const auto displayed = right->toPlainText().indexOf(QStringLiteral("Shared row 085"));
    require(displayed >= 0, "The Qt native window did not contain the selected row.");
    auto selection = right->textCursor();
    selection.setPosition(int(displayed) + 7);
    QTest::mouseClick(right->viewport(), Qt::LeftButton, Qt::NoModifier, right->cursorRect(selection).center());
    for (int step = 0; step < 7; ++step) QTest::keyClick(right, Qt::Key_Left, Qt::ShiftModifier);
    const auto before = b.sourceSelection();
    const auto top = b.documentScrollBar()->value();
    require(before.anchor > before.caret && top > 0 && a.canUndo() && b.canUndo(),
            "The replicas did not retain their local edits and directed selection.");
    require(toA.size() == 1 && toB.size() == 1, "An edit did not produce one packet per widget.");

    QInputMethodEvent composing(QStringLiteral("候補"), {});
    QApplication::sendEvent(right, &composing);
    require(b.applyReplicaUpdate(toB.front()) == Merge::Busy, "Remote source interrupted native composition.");
    require(readSource(b) == seed + QStringLiteral("b"), "A pending composition or busy merge changed authored source.");
    QInputMethodEvent cancelComposition;
    QApplication::sendEvent(right, &cancelComposition);
    require(b.applyReplicaUpdate(QByteArray(1, char(0xff))) == Merge::Refused && b.canUndo(),
            "A corrupt packet changed the replica or invalidated its history.");
    require(b.applyReplicaUpdate(toB.front()) == Merge::Applied && a.applyReplicaUpdate(toA.front()) == Merge::Applied,
            "Peers could not integrate the concurrent edits.");
    require(b.applyReplicaUpdate(toB.front()) == Merge::Unchanged, "A duplicate update produced a visible change.");
    QApplication::processEvents();
    const auto merged = QStringLiteral("a") + seed + QStringLiteral("b");
    require(readSource(a) == merged && readSource(b) == merged, "The Qt replicas did not converge on the exact CRLF source.");
    const auto after = b.sourceSelection();
    require(a.textControl() == left && b.textControl() == right && b.documentScrollBar()->value() == top &&
            after.anchor == before.anchor + 1 && after.caret == before.caret + 1,
            "A remote edit moved the viewport, reversed the selection, or replaced a widget.");
    require(toA.size() == 1 && toB.size() == 1 && a.canUndo() && b.canUndo(),
            "Remote packets echoed or retired actor-local history.");
    require(b.reveal(0), "Could not start the committed composition at the beginning.");
    QApplication::sendEvent(right, &composing);
    QInputMethodEvent committed;
    committed.setCommitString(QStringLiteral("仮"));
    QApplication::sendEvent(right, &committed);
    QApplication::processEvents();
    require(toA.size() == 2 && a.applyReplicaUpdate(toA.back()) == Merge::Applied &&
            readSource(a) == QStringLiteral("仮") + merged && readSource(b) == readSource(a),
            "Native composition did not publish one exact committed update.");
    QTest::keySequence(left, QKeySequence(QKeySequence::Undo));
    QApplication::processEvents();
    const auto withoutLocal = QStringLiteral("仮") + seed + QStringLiteral("b");
    require(toB.size() == 2 && b.applyReplicaUpdate(toB.back()) == Merge::Applied &&
            readSource(a) == withoutLocal && readSource(b) == withoutLocal && a.canRedo() && !a.canUndo(),
            "Native Undo did not revert only this actor's edit.");
    QTest::keySequence(left, QKeySequence(QKeySequence::Redo));
    QApplication::processEvents();
    require(toB.size() == 3 && b.applyReplicaUpdate(toB.back()) == Merge::Applied &&
            readSource(a) == QStringLiteral("仮") + merged && readSource(b) == readSource(a),
            "Native Redo did not republish this actor's edit.");
    QTest::keySequence(right, QKeySequence(QKeySequence::Undo));
    QApplication::processEvents();
    require(toA.size() == 3 && a.applyReplicaUpdate(toA.back()) == Merge::Applied &&
            readSource(a) == merged && readSource(b) == merged && b.canUndo(),
            "Undo of one native IME commit did not preserve earlier edits.");
    const auto projected = b.captureSource();
    require(b.replaceSource(projected.get(), {0, 1}, QStringLiteral("Ω")),
            "The collaborative editor refused a current projected edit.");
    QApplication::processEvents();
    require(toA.size() == 4 && a.applyReplicaUpdate(toA.back()) == Merge::Applied &&
            readSource(a) == QStringLiteral("Ω") + merged.mid(1) && readSource(b) == readSource(a),
            "The projected edit did not converge between replicas.");
    require(b.undo(), "The projected update could not be undone by its author.");
    QApplication::processEvents();
    require(toA.size() == 5 && a.applyReplicaUpdate(toA.back()) == Merge::Applied &&
            readSource(a) == merged && readSource(b) == merged,
            "Undo of a projected edit changed a peer's source.");
    std::puts("Two mounted Qt replicas preserved viewport and selection, and converged through native composition, actor-local undo and redo.");
}
#endif

#ifdef HICK_EDITOR_QT_ROOMS
void verifySavedRoom(const QUrl& endpoint) {
    const auto seed = QByteArray("one 😀\r\nsecond line\r\n");
    auto stale = seed;
    stale.replace("\r\n", "\n");
    Editor correct(std::uint32_t(31), seed), obsolete(std::uint32_t(32), stale);
    correct.resize(550, 220);
    correct.show();
    obsolete.resize(550, 220);
    obsolete.show();
    auto* input = correct.textControl();
    auto* document = input->document();
    auto draft = QString::fromUtf8(seed);
    int received = 0;
    correct.onReplicaSourceEdits([&](const auto& edits) {
        for (const auto& edit : edits) draft.replace(qsizetype(edit.range.start),
            qsizetype(edit.range.end - edit.range.start), edit.text);
        ++received;
    });
    using State = hick_editor::EditorRoom::State;
    hick_editor::EditorRoom currentRoom(correct, endpoint), staleRoom(obsolete, endpoint);
    const auto exact = [](const Editor& editor, const QByteArray& bytes) {
        const auto snapshot = editor.captureSource();
        return hick_editor_snapshot_equal_bytes(snapshot.get(),
            reinterpret_cast<const std::uint8_t*>(bytes.constData()), bytes.size());
    };
    const auto wait = [](auto condition, const char* failure) {
        QElapsedTimer time;
        time.start();
        while (!condition() && time.elapsed() < 8000) QTest::qWait(20);
        require(condition(), failure);
    };
    require(correct.reveal(4) && input->isReadOnly() && exact(correct, seed) && exact(obsolete, stale),
            "The saved Qt source was unavailable before room admission.");
    QTest::keyClick(input, Qt::Key_X);
    require(exact(correct, seed), "A saved Qt preview allowed input before sync.");
    currentRoom.resume();
    staleRoom.resume();
    wait([&] { return currentRoom.state() == State::Synced && staleRoom.state() == State::Failed; },
         "The room did not distinguish equal source from changed line endings.");
    require(exact(correct, seed) && correct.sourceSelection().caret == 4 && !input->isReadOnly() &&
            input->document() == document && exact(obsolete, stale) && obsolete.textControl()->isReadOnly(),
            "Room admission replaced the mounted view, moved the caret, or lost stale source.");
    QTest::keyClick(obsolete.textControl(), Qt::Key_X);
    require(exact(obsolete, stale), "Rejected room source did not stay read-only.");
    QTest::keyClick(input, Qt::Key_X);
    require(exact(correct, QByteArray("one x") + seed.sliced(4)), "The admitted pane did not commit to its replica.");
    require(correct.undo() && correct.redo(), "The admitted pane could not replay local history.");
    wait([&] { return received == 3; }, "The pane did not report local input, undo, and redo exactly once.");
    require(exact(correct, draft.toUtf8()), "The ordered source replacements did not rebuild the authored draft.");
    currentRoom.close();
    wait([&] { return currentRoom.state() == State::Closed; }, "The room did not confirm the admitted edit.");
    std::puts("Qt admitted exact saved bytes without replacing its native view and refused stale line endings.");
}

void verifyLiveRoom(const QUrl& endpoint, const QString& output, const QFont& font) {
    require(QDir().mkdir(output), "Create each live-room capture in a fresh directory.");
    const QDir result(output);
    Editor editor(std::uint32_t(10));
    auto* input = editor.textControl();
    input->setFont(font);
    editor.resize(550, 220);
    editor.show();
    input->setFocus();
    hick_editor::EditorRoom room(editor, endpoint);
    using State = hick_editor::EditorRoom::State;
    const auto seed = QStringLiteral("one 😀\r\nsecond line\r\n");
    const auto source = [&] {
        QString text;
        for (std::size_t line = 0; line < editor.lineCount(); ++line) text += editor.readLine(line).value();
        return text;
    };
    const auto waitFor = [&](auto predicate, const char* explanation) {
        QElapsedTimer time;
        time.start();
        while (!predicate()) {
            require(time.elapsed() < 24'000 && room.state() != State::Failed, explanation);
            QTest::qWait(20);
        }
    };
    const auto write = [&](const QString& name, const QByteArray& bytes = {}) {
        QFile file(result.filePath(name));
        require(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size(), "Could not write the room receipt.");
    };
    bool timedOut = false;
    room.onStateChanged([&](State state) { if (state == State::Offline) timedOut = true; });
    QTest::keyClick(input, Qt::Key_X);
    require(input->isReadOnly() && source().isEmpty(), "An unadmitted Qt room accepted a local write.");
    room.resume();
    waitFor([&] { return room.state() == State::Synced; }, "The initial Qt room did not sync.");
    require(timedOut && source() == seed && !input->isReadOnly(), "The stalled handshake was not recovered.");
    waitFor([&] { return editor.peerCaret(20) == 4; }, "The Yjs peer's caret did not resolve.");
    QTextCursor peerCursor(input->document());
    peerCursor.setPosition(4);
    const auto peerRect = input->cursorRect(peerCursor);
    const auto view = input->viewport()->grab();
    const auto pixel = QPoint(qRound(peerRect.left() * view.devicePixelRatio()),
                              qRound(peerRect.center().y() * view.devicePixelRatio()));
    const auto observed = view.toImage().pixelColor(pixel);
    const auto expectedCaret = QColor::fromHsl((20 * 137) % 360, 205, 115);
    if (observed.rgb() != expectedCaret.rgb()) {
        std::fprintf(stderr, "Peer caret pixel at (%d, %d): %s, expected %s\n",
                     pixel.x(), pixel.y(), qPrintable(observed.name()), qPrintable(expectedCaret.name()));
    }
    require(observed.rgb() == expectedCaret.rgb(),
            "The peer caret did not paint at its native cursor geometry.");
    require(editor.reveal(0), "Could not put the native caret at the opening line.");
    QTest::keyClick(input, Qt::Key_A);
    require(source() == QStringLiteral("a") + seed, "The initial local edit missed its source offset.");
    require(editor.peerCaret(20) == 5, "A local edit moved through the peer's caret anchor.");
    write(QStringLiteral("initial-edit"));
    waitFor([&] { return room.state() == State::Offline; }, "The admitted Qt room did not detect a silent socket.");
    require(!input->isReadOnly() && editor.reveal(source().size()), "The admitted source was read-only while offline.");
    QTest::keyClick(input, Qt::Key_Z);
    require(source() == QStringLiteral("a") + seed + QStringLiteral("z"), "The Qt widget lost its offline edit.");
    room.close();
    require(room.state() == State::CloseUnconfirmed && input->isReadOnly() &&
            source() == QStringLiteral("a") + seed + QStringLiteral("z"),
            "An offline close discarded the draft or claimed confirmation.");
    write(QStringLiteral("offline-edit"));
    room.resume();
    const auto merged = QStringLiteral("Peer a") + seed + QStringLiteral("z");
    waitFor([&] { return room.state() == State::Synced && source() == merged; }, "The Qt room failed to merge on reconnect.");
    require(editor.textControl() == input, "The recovered room replaced the native control.");
    waitFor([&] { return editor.peerCaret(20) == 10; }, "The relocated peer caret did not resolve after reconnect.");
    // The local source can converge before the remote peer receives the
    // offline edit. Verify each wire result before issuing the next command.
    waitFor([&] { return result.exists(QStringLiteral("peer-merged")); }, "The peer did not confirm the offline edit.");
    QTest::keySequence(input, QKeySequence(QKeySequence::Undo));
    require(source() == QStringLiteral("Peer a") + seed, "Undo did not preserve the peer's text.");
    waitFor([&] { return result.exists(QStringLiteral("peer-undone")); }, "The peer did not confirm Undo.");
    QTest::keySequence(input, QKeySequence(QKeySequence::Redo));
    require(source() == merged, "Redo did not restore the offline edit.");
    waitFor([&] { return result.exists(QStringLiteral("peer-redone")); }, "The peer did not confirm Redo.");
    waitFor([&] { return !editor.peerCaret(20); }, "The departed peer left a caret in the editor.");
    require(editor.reveal(merged.size()), "Could not place the caret before the final native edit.");
    QTest::keyClick(input, Qt::Key_Backspace);
    const auto final = QStringLiteral("Peer a") + seed;
    require(source() == final, "Closing fixture could not delete the last edit.");
    room.close();
    require(input->isReadOnly() && room.state() == State::Closing,
            "Close reported success before the server reply.");
    waitFor([&] { return room.state() == State::Closed; }, "The room did not confirm the final delete.");
    require(input->isReadOnly() && source() == final, "Closing the room changed the mounted view.");
    write(QStringLiteral("merged.txt"), final.toUtf8());
    std::puts("The mounted Qt widget painted a Yjs peer caret, followed concurrent text, and removed it on departure.");
}
#endif

void verifySourceBlocks(const QFont& font) {
    const auto intro = QStringLiteral("introduction\r\n");
    const auto table = QStringLiteral("| City | Count |\r\n| --- | ---: |\r\n| Oslo | 3 |\r\n| Rome | 7 |\r\n");
    const auto body = QStringLiteral("body row\r\n").repeated(18'000);
    const auto equation = QStringLiteral("$$\r\nx^2 + y^2 = r^2\r\n$$\r\n");
    const auto expressionLine = std::size_t(18'005);
    Editor editor((intro + table + body + equation + QStringLiteral("conclusion\r\n")).toUtf8());
    auto* input = editor.textControl();
    input->setFont(font);
    editor.resize(560, 310);
    editor.show();
    input->setFocus();
    QApplication::processEvents();

    const auto snapshot = editor.captureSource();
    int tableMounts = 0, equationMounts = 0;
    const auto tablePreview = [&](QWidget* parent) {
        ++tableMounts;
        auto* result = new QTableWidget(2, 2, parent);
        result->setObjectName(QStringLiteral("source-table"));
        result->setHorizontalHeaderLabels({QStringLiteral("City"), QStringLiteral("Count")});
        result->setItem(0, 0, new QTableWidgetItem(QStringLiteral("Oslo")));
        result->setItem(0, 1, new QTableWidgetItem(QStringLiteral("3")));
        result->setItem(1, 0, new QTableWidgetItem(QStringLiteral("Rome")));
        result->setItem(1, 1, new QTableWidgetItem(QStringLiteral("7")));
        return result;
    };
    const auto equationPreview = [&](QWidget* parent) {
        ++equationMounts;
        auto* result = new QLabel(QStringLiteral("x² + y² = r²"), parent);
        result->setObjectName(QStringLiteral("source-equation"));
        result->setAlignment(Qt::AlignCenter);
        return result;
    };
    const std::vector<Editor::SourceBlock> blocks{
        {1, 5, QStringLiteral("table"), tablePreview},
        {expressionLine, expressionLine + 3, QStringLiteral("equation"), equationPreview},
    };
    const auto until = [](auto predicate, const char* message) {
        for (int i = 0; i < 20 && !predicate(); ++i) QTest::qWait(10);
        require(predicate(), message);
    };
    const auto rectAt = [input](int line) {
        QTextCursor cursor(input->document()->findBlockByNumber(line));
        return input->cursorRect(cursor);
    };
    const auto nextRow = rectAt(5);
    require(editor.setSourceBlocks(snapshot.get(), blocks), "The block projection was refused.");
    until([&] { return tableMounts == 1; }, "The visible table was not mounted.");
    auto* grid = input->viewport()->findChild<QTableWidget*>(QStringLiteral("source-table"));
    require(grid && grid->isVisible() && grid->item(1, 0)->text() == QStringLiteral("Rome") &&
            grid->parentWidget()->geometry().top() == rectAt(1).top() &&
            grid->parentWidget()->geometry().bottom() < nextRow.top() && rectAt(5) == nextRow &&
            equationMounts == 0 && editor.sourceSelection().caret == 0 && !editor.canUndo(),
            "The table changed text geometry or mounted an offscreen equation.");
    const auto click = QPoint(12, rectAt(2).center().y());
    QTest::mouseClick(input->viewport(), Qt::LeftButton, Qt::NoModifier, click);
    until([&] { return !grid->isVisible(); }, "Clicking the preview did not reveal the table source.");
    require(editor.sourceSelection().caret >= std::size_t(intro.size()) &&
            editor.readLine(2) == QStringLiteral("| --- | ---: |\r\n"),
            "The table preview replaced authored text instead of revealing it.");
    require(editor.reveal(0), "Could not leave the preview's source rows.");
    until([&] { return grid->isVisible(); }, "The native table did not return after leaving the source.");
    require(tableMounts == 1, "Revealing source recreated the mounted table.");

    editor.documentScrollBar()->setValue(int(expressionLine));
    until([&] { return equationMounts == 1; }, "A viewport jump did not mount the equation.");
    const QPointer<QLabel> label(input->viewport()->findChild<QLabel*>(QStringLiteral("source-equation")));
    require(label && label->isVisible() && label->text() == QStringLiteral("x² + y² = r²") &&
            editor.textControl() == input && editor.sourceSelection().caret == 0,
            "The equation changed the native editor or parked selection.");
    const auto authored = std::size_t(intro.size() + table.size() + body.size());
    require(editor.reveal(authored + 4), "Could not reveal editable source inside the equation.");
    QTest::keyClick(input, Qt::Key_Z);
    require((!label || !label->isVisible()) && !editor.setSourceBlocks(snapshot.get(), blocks) && editor.canUndo(),
            "A new source revision kept an obsolete block preview or lost history.");
    require(editor.undo() && editor.readLine(expressionLine + 1) == QStringLiteral("x^2 + y^2 = r^2\r\n") &&
            !editor.setSourceBlocks(snapshot.get(), blocks),
            "Undo lost exact equation source or admitted obsolete previews.");
    std::puts("Projected native Qt table and equation previews, revealed source, and retired obsolete views.");
}

void verifyInlineViewport(const QFont& font) {
    constexpr int formulas = 256;
    QString prose = QStringLiteral("Start ");
    std::vector<Editor::SourceBlock> blocks;
    for (int i = 0; i < formulas; ++i) {
        const auto offset = std::size_t(prose.size());
        const auto id = QStringLiteral("viewport-equation-%1").arg(i);
        prose += QStringLiteral("$x$ ");
        blocks.push_back({0, 1, id, [id](QWidget* parent) {
            auto* text = new QLabel(QStringLiteral("x"), parent);
            text->setObjectName(id);
            return text;
        }, false, HickEditorRange{offset, offset + 3}});
    }
    prose += QStringLiteral("end");
    const auto source = prose + QStringLiteral("\r\nLast 😀");
    Editor editor(source.toUtf8());
    auto* input = editor.textControl();
    input->setFont(font);
    editor.resize(300, 125);
    editor.show();
    QApplication::processEvents();
    require(editor.setSoftWrap(Editor::SoftWrap::Prose), "Could not enable wrapped inline previews.");
    auto snapshot = editor.captureSource();
    require(editor.setSourceBlocks(snapshot.get(), std::move(blocks)), "Could not submit wrapped inline spans.");
    const auto visible = [&](int index) {
        const auto id = QStringLiteral("viewport-equation-%1").arg(index);
        const auto labels = input->viewport()->findChildren<QLabel*>(id);
        return std::any_of(labels.begin(), labels.end(), [](const QLabel* label) { return label->isVisible(); });
    };
    const auto await = [](auto ready) {
        for (int i = 0; i < 100 && !ready(); ++i) QTest::qWait(5);
        return ready();
    };
    require(await([&] { return visible(0); }) && !visible(formulas - 1), "The opening continuation lost its formula.");
    require(editor.reveal(std::size_t(prose.size())) && await([&] { return visible(formulas - 1); }) && !visible(0),
            "Scrolling inside one authored row did not switch the visible formulas.");
    require(input->verticalScrollBar()->value() > 0 && editor.sourceSelection().caret == std::size_t(prose.size()) &&
            editor.readLine(0) == prose + QStringLiteral("\r\n"), "The inline preview moved the caret or changed source.");
    require(editor.reveal(0) && await([&] { return visible(0); }) && !visible(formulas - 1),
            "Returning to the opening continuation lost its formula.");
    std::puts("Verified Qt inline previews across continuations of a 256-formula authored row.");
}

#ifdef HICK_EDITOR_QT_MARKDOWN
void verifyMarkdownEquations(const QFont& font, Editor::EquationRenderer renderer) {
    const auto intro = QStringLiteral("😀 intro\r\n\r\n");
    const auto math = QStringLiteral("$$\r\nx^2 + y^2 = r^2\r\n$$\r\n");
    const auto tail = QStringLiteral("\r\n```txt\r\n$$ignored$$\r\n```\r\n");
    Editor editor((intro + math + tail).toUtf8());
    auto* input = editor.textControl();
    input->setFont(font);
    editor.resize(560, 310);
    editor.show();
    QApplication::processEvents();
    int mounted = 0;
    QString lastFormula;
    editor.setMarkdownEquationRenderer([&](const QString& formula, QWidget* parent) {
        ++mounted;
        lastFormula = formula;
        return renderer(formula, parent);
    });
    editor.setMarkdownTablesEnabled(true);
    require(mounted == 0 && input->toPlainText().contains(QStringLiteral("x^2 + y^2 = r^2")),
            "Automatic math waited before exposing source.");
    const auto until = [](auto predicate) {
        for (int i = 0; i < 150 && !predicate(); ++i) QTest::qWait(10);
        return predicate();
    };
    const auto preview = [input] {
        for (auto* widget : input->viewport()->findChildren<QWidget*>(QStringLiteral("markdown-equation-2")))
            if (widget->isVisible()) return widget;
        return static_cast<QWidget*>(nullptr);
    };
    require(until([&] { return preview() != nullptr; }) && mounted == 1 &&
            lastFormula == QStringLiteral("x^2 + y^2 = r^2"),
            "The render callback did not receive the standalone authored equation.");
#ifdef HICK_EDITOR_QT_KATEX
    if (auto* web = qobject_cast<QWebEngineView*>(preview())) {
        QSignalSpy pageLoaded(web, &QWebEngineView::loadFinished);
        if (web->page()->isLoading()) {
            require(pageLoaded.wait(10'000) && pageLoaded.last().at(0).toBool(),
                    "WebEngine did not load the local equation page.");
        }
        bool rendered = false;
        for (int attempt = 0; attempt < 30 && !rendered; ++attempt) {
            auto result = std::make_shared<std::optional<bool>>();
            web->page()->runJavaScript(QStringLiteral(
                "Boolean(document.querySelector('.katex-display .katex-html .msupsub')) && "
                "Array.from(document.fonts).some(font => font.family.includes('KaTeX_') && font.status === 'loaded')"),
                [result](const QVariant& value) { *result = value.toBool(); });
            require(until([&] { return result->has_value(); }), "The local equation page did not respond.");
            rendered = result->value();
            if (!rendered) QTest::qWait(50);
        }
        require(rendered, "KaTeX did not typeset the superscripts with its local fonts.");
    }
#endif
    require(editor.reveal(std::size_t(intro.size() + 4)) &&
            until([&] { return preview() == nullptr; }) && editor.readLine(3) == QStringLiteral("x^2 + y^2 = r^2\r\n"),
            "Entering the equation did not reveal its exact source.");
    require(editor.reveal(0) && until([&] { return preview() != nullptr; }) && mounted == 1,
            "Leaving the equation source did not reveal the same mounted renderer.");
    editor.setMarkdownEquationRenderer({});
    require(!preview(), "Disabling the renderer kept an obsolete equation preview.");
    std::puts("Discovered display equations from Rust and mounted them in the Qt viewport.");
}

void verifyMarkdownInlineEquations(const QFont& font, Editor::EquationRenderer renderer) {
    const auto source = QStringLiteral("😀 Before $x^2$ after $y$ done\r\nSecond row\r\n");
    Editor editor(source.toUtf8());
    auto* input = editor.textControl();
    input->setFont(font);
    editor.resize(560, 240);
    editor.show();
    input->setFocus();
    QApplication::processEvents();
    const auto until = [](auto predicate) {
        for (int i = 0; i < 150 && !predicate(); ++i) QTest::qWait(10);
        return predicate();
    };
    const auto first = source.indexOf(QStringLiteral("$x^2$"));
    const auto second = source.indexOf(QStringLiteral("$y$"));
    const auto preview = [&](qsizetype offset) -> QWidget* {
        const auto id = QStringLiteral("markdown-inline-equation-%1").arg(offset);
        for (auto* widget : input->viewport()->findChildren<QWidget*>(id)) {
            if (widget->isVisible()) return widget;
        }
        return nullptr;
    };
    QStringList formulas;
    editor.setMarkdownEquationRenderer({}, [&](const QString& formula, QWidget* parent) {
        formulas.append(formula);
        return renderer(formula, parent);
    });
    editor.setMarkdownTablesEnabled(true);
    require(!preview(first) && input->toPlainText().contains(QStringLiteral("$x^2$")),
            "Inline math blocked the initial readable source.");
    require(until([&] { return preview(first) && preview(second); }),
            "Both equations on the same row should be visible.");
    require(formulas == QStringList{QStringLiteral("x^2"), QStringLiteral("y")},
            "The inline renderer did not receive the exact formulas.");
    const auto firstRect = preview(first)->parentWidget()->geometry();
    const auto secondRect = preview(second)->parentWidget()->geometry();
    require(firstRect.y() == secondRect.y() && firstRect.right() < secondRect.left()
            && preview(first)->parentWidget()->testAttribute(Qt::WA_TransparentForMouseEvents),
            "The inline projection obscured neighboring text or intercepted its input.");
#ifdef HICK_EDITOR_QT_KATEX
    if (auto* web = qobject_cast<QWebEngineView*>(preview(first))) {
        bool rendered = false;
        for (int attempt = 0; attempt < 30 && !rendered; ++attempt) {
            auto result = std::make_shared<std::optional<bool>>();
            web->page()->runJavaScript(QStringLiteral(
                "Boolean(document.querySelector('.katex-html .msupsub')) && "
                "!document.querySelector('.katex-display') && "
                "Array.from(document.fonts).some(font => font.family.includes('KaTeX_') && font.status === 'loaded')"),
                [result](const QVariant& value) { *result = value.toBool(); });
            require(until([&] { return result->has_value(); }), "The inline equation page did not respond.");
            rendered = result->value();
            if (!rendered) QTest::qWait(50);
        }
        require(rendered, "KaTeX did not typeset the inline superscript with local fonts.");
    }
#endif
    QTest::mouseClick(input->viewport(), Qt::LeftButton, Qt::NoModifier, firstRect.center());
    require(until([&] { return !preview(first); }) && preview(second),
            "Clicking one equation did not reveal its source independently.");
    require(editor.reveal(std::size_t(first + 3)), "Could not place the caret in the literal formula.");
    QTest::keyClick(input, Qt::Key_3);
    require(editor.readLine(0) == QStringLiteral("😀 Before $x^32$ after $y$ done\r\n")
            && !preview(second), "The edit did not reach exact source or retire the stale previews.");
    require(editor.undo() && editor.readLine(0) == source.left(source.indexOf(QStringLiteral("Second row"))),
            "Undo lost the original formula or CRLF.");
    QTest::keySequence(input, QKeySequence(QKeySequence::SelectAll));
    QTest::keySequence(input, QKeySequence(QKeySequence::Copy));
    require(QApplication::clipboard()->text() == source, "Copy returned displayed math instead of authored text.");
    require(editor.reveal(0) && until([&] { return preview(first) && preview(second); }),
            "Latest equations did not remount after Undo.");
    std::puts("Mounted two inline equations on one Qt row and verified literal reveal, editing, Undo and Copy.");
}

void verifyWrappedInlineEquation(const QFont& font) {
    const auto intro = QStringLiteral("An earlier paragraph wraps before the equation row.\r\n");
    const auto prefix = QStringLiteral("😀 lead words before ");
    const auto math = QStringLiteral("$x + y + z + w$");
    const auto source = intro + prefix + math + QStringLiteral(" and tail.\r\n");
    Editor editor(source.toUtf8());
    auto* input = editor.textControl();
    input->setFont(font);
    editor.resize(170, 350);
    editor.show();
    QApplication::processEvents();
    require(editor.setSoftWrap(Editor::SoftWrap::Prose), "Could not enable Qt prose wrap.");
    editor.setMarkdownEquationRenderer({}, [](const QString& formula, QWidget* parent) { return new QLabel(formula, parent); });
    editor.setMarkdownTablesEnabled(true);
    const auto offset = intro.size() + prefix.size();
    const auto preview = [&]() -> QWidget* {
        const auto id = QStringLiteral("markdown-inline-equation-%1").arg(offset);
        for (auto* widget : input->viewport()->findChildren<QWidget*>(id)) {
            if (widget->isVisible()) return widget;
        }
        return nullptr;
    };
    for (const int width : {170, 220, 135}) {
        editor.resize(width, 350);
        QApplication::processEvents();
        for (int i = 0; i < 150 && !preview(); ++i) QTest::qWait(10);
        const auto native = input->document()->toRawText();
        const auto secondRow = input->document()->findBlockByNumber(1);
        QTextCursor rowStart(secondRow);
        require(preview() && native.contains(math) && native.left(secondRow.position()).contains(QChar::LineSeparator)
                && preview()->parentWidget()->y() > input->cursorRect(rowStart).top(),
                "A resize split the inline formula or moved its source offset.");
        require(editor.sourceSelection().caret == 0 && editor.readLine(1) == prefix + math + QStringLiteral(" and tail.\r\n"),
                "Attaching or reflowing inline math changed the authored line or caret.");
    }
    require(editor.reveal(std::size_t(offset + 1)), "Could not reveal the wrapped equation source.");
    QApplication::processEvents();
    require(!preview() && input->document()->toRawText().contains(math), "The wrapped formula did not reveal as editable text.");
    std::puts("Kept a Qt inline equation intact across three prose widths and a preceding wrapped CRLF row.");
}

void verifyBidiInlineEquation(const QFont& font) {
    const auto source = QStringLiteral("לפני $x^2$ אחרי\r\nLead אבג $y^3$ بعد tail\r\n");
    Editor editor(source.toUtf8());
    auto* input = editor.textControl();
    input->setFont(font);
    editor.resize(560, 240);
    editor.show();
    QApplication::processEvents();
    const auto first = source.indexOf(QStringLiteral("$x^2$"));
    const auto second = source.indexOf(QStringLiteral("$y^3$"));
    const auto preview = [&](qsizetype offset) -> QWidget* {
        const auto id = QStringLiteral("markdown-inline-equation-%1").arg(offset);
        for (auto* widget : input->viewport()->findChildren<QWidget*>(id)) {
            if (widget->isVisible()) return widget->parentWidget();
        }
        return nullptr;
    };
    editor.setMarkdownEquationRenderer({}, [](const QString& formula, QWidget* parent) {
        return new QLabel(formula, parent);
    });
    editor.setMarkdownTablesEnabled(true);
    for (int i = 0; i < 150 && (!preview(first) || !preview(second)); ++i) QTest::qWait(10);
    require(preview(first) && preview(second), "Qt did not render inline math in right-to-left and mixed prose.");
    input->clearFocus();
    QApplication::processEvents();
    auto* rtlView = preview(first);
    auto* mixedView = preview(second);
    require(rtlView && mixedView, "The previews did not survive leaving editor focus.");
    const auto rtl = rtlView->geometry();
    const auto mixed = mixedView->geometry();
    QTextCursor edge(input->document());
    edge.setPosition(int(first));
    const auto right = input->cursorRect(edge).x();
    edge.setPosition(int(first + 5));
    const auto left = input->cursorRect(edge).x();
    require(left < right && rtl.left() == left && rtl.right() + 1 == right,
            "The right-to-left preview missed the native formula bounds.");
    const auto projected = input->viewport()->grab().toImage();
    rtlView->hide();
    mixedView->hide();
    const auto literal = input->viewport()->grab().toImage();
    rtlView->show();
    mixedView->show();
    require(literal.size() == projected.size(), "The two viewport captures differed in size.");
    bool changed = false;
    const auto scale = projected.devicePixelRatio();
    for (int y = 0; y < projected.height(); ++y) {
        for (int x = 0; x < projected.width(); ++x) {
            if (literal.pixel(x, y) == projected.pixel(x, y)) continue;
            const QPoint point(int(x / scale), int(y / scale));
            require(rtl.contains(point) || mixed.contains(point), "Math changed pixels outside its preview.");
            changed = true;
        }
    }
    require(changed, "The preview did not change any formula pixels.");
    QTest::mouseClick(input->viewport(), Qt::LeftButton, Qt::NoModifier, rtl.center());
    QApplication::processEvents();
    const auto selected = editor.sourceSelection();
    require(!preview(first) && preview(second) && selected.caret >= std::size_t(first)
            && selected.caret < std::size_t(first + 5), "Clicking the right-to-left preview missed its literal formula.");
    QTest::keySequence(input, QKeySequence(QKeySequence::SelectAll));
    QTest::keySequence(input, QKeySequence(QKeySequence::Copy));
    require(QApplication::clipboard()->text() == source, "Copy changed bidirectional text or authored line endings.");

    const auto separated = QStringLiteral("Prefix abcאבג tail");
    Editor ambiguous(separated.toUtf8());
    ambiguous.resize(560, 240);
    ambiguous.show();
    QApplication::processEvents();
    int mounts = 0;
    const auto start = std::size_t(separated.indexOf(QStringLiteral("cא")));
    const auto snapshot = ambiguous.captureSource();
    require(ambiguous.setSourceBlocks(snapshot.get(), {{0, 1, QStringLiteral("split-span"),
        [&](QWidget* parent) { ++mounts; return new QLabel(QStringLiteral("preview"), parent); },
        false, HickEditorRange{start, start + 2}}}), "The valid source span was refused.");
    QApplication::processEvents();
    require(mounts == 0 && ambiguous.textControl()->toPlainText() == separated,
            "A visually split span mounted over neighboring Hebrew glyphs.");
    std::puts("Verified Qt inline previews in right-to-left and mixed prose, with literal fallback for a split span.");
}

void verifyOpeningMarkdown(const QFont& font, const QString& fixture, bool dense = false) {
    QFile demo(fixture);
    require(demo.open(QIODevice::ReadOnly), "The Blazor Markdown fixture is required.");
    const QByteArray head = QStringLiteral("😀 lead $x^2$\r\n\r\n").toUtf8();
    const QByteArray table("| City | Count |\r\n| --- | --- |\r\n| Oslo | 3 |\r\n\r\n");
    auto source = head + table + demo.readAll().repeated(128) + "\r\n\r\n";
    if (dense) {
        source += QByteArray("Synthetic row with $x^2$ and $y^3$.\r\n").repeated(60'000);
        source += "\r\nTail $tail$.\r\n\r\n";
    }
    source += table;
    Editor editor(source);
    auto* input = editor.textControl();
    input->setFont(font);
    editor.resize(620, 300);
    editor.show();
    QApplication::processEvents();
    const auto grid = [&](const QString& id) {
        for (auto* found : input->viewport()->findChildren<QTableWidget*>(id)) {
            if (found->isVisible()) return found;
        }
        return static_cast<QTableWidget*>(nullptr);
    };
    const auto waitFor = [](auto ready) {
        QElapsedTimer timeout;
        timeout.start();
        while (!ready() && timeout.elapsed() < 15'000) QTest::qWait(2);
        return ready();
    };
    const auto provisional = QStringLiteral("markdown-opening-table-2");
    const auto exact = QStringLiteral("markdown-table-2");
    const auto formula = [](const QString& tex, QWidget* parent) { return new QLabel(tex, parent); };
    editor.setMarkdownEquationRenderer({}, formula);
    QElapsedTimer timer;
    timer.start();
    editor.setMarkdownTablesEnabled(true);
    require(!grid(provisional) && input->toPlainText().contains(QStringLiteral("| City | Count |")),
            "Opening analysis delayed readable native source.");
    require(waitFor([&] { return grid(provisional); }) && !grid(exact),
            "The opening table did not mount before the full index.");
    const auto openingTime = timer.elapsed();
    const auto formulaOffset = QString::fromUtf8(head).indexOf(u'$');
    const auto formulaId = QStringLiteral("markdown-opening-inline-equation-%1").arg(formulaOffset);
    auto* equation = input->viewport()->findChild<QLabel*>(formulaId);
    require(equation && equation->isVisible() && equation->text() == QStringLiteral("x^2"),
            "The opening inline equation did not reach its source position.");
    auto* count = grid(provisional)->item(0, 1);
    require(count && !count->flags().testFlag(Qt::ItemIsEditable),
            "An opening table exposed a write range.");
    count->setText(QStringLiteral("9"));
    require(count->text() == QStringLiteral("3") &&
            editor.readLine(4) == QStringLiteral("| Oslo | 3 |\r\n"),
            "A provisional edit reached authored source.");

    auto base = editor.captureSource();
    const auto heading = std::size_t(QString::fromUtf8(head + table).indexOf(QStringLiteral("City")));
    require(editor.replaceSource(base.get(), {heading, heading}, QStringLiteral("New ")) && editor.reveal(0),
            "Could not edit the table heading during full analysis.");
    require(!grid(provisional) && !grid(exact), "A table from an obsolete source remained visible.");
    const auto selected = editor.sourceSelection();
    const auto top = editor.documentScrollBar()->value();
    require(waitFor([&] { return grid(provisional); }) &&
            grid(provisional)->horizontalHeaderItem(0)->text() == QStringLiteral("New City"),
            "The opening scan did not show the edited heading.");
    require(waitFor([&] { return grid(exact); }), "The exact table did not upgrade against the new source.");
    require(editor.sourceSelection().anchor == selected.anchor &&
            editor.sourceSelection().caret == selected.caret && editor.documentScrollBar()->value() == top,
            "Upgrading the exact table moved the source selection or viewport.");
    const auto upgradeTime = timer.elapsed();
    count = grid(exact)->item(0, 1);
    require(count->flags().testFlag(Qt::ItemIsEditable), "The full parse did not give the table its write range.");
    count->setText(QStringLiteral("27"));
    require(editor.readLine(4) == QStringLiteral("| Oslo | 27 |\r\n") && editor.undo() &&
            editor.readLine(4) == QStringLiteral("| Oslo | 3 |\r\n"),
            "The fully indexed table did not edit and undo through Rust.");
    if (dense) {
        const auto retained = editor.captureSource();
        const auto tail = QStringLiteral("markdown-table-%1").arg(editor.lineCount() - 5);
        require(editor.reveal(hick_editor_utf16_length(retained.get())), "Could not reveal the final source position.");
        require(waitFor([&] {
            const auto* last = grid(tail);
            if (!last || !last->item(0, 1)->flags().testFlag(Qt::ItemIsEditable)) return false;
            for (const auto* label : input->viewport()->findChildren<QLabel*>()) {
                if (label->isVisible() && label->text() == QStringLiteral("tail")) return true;
            }
            return false;
        }), "The exact index did not show the distant table and inline equation.");
    }
    std::printf("Qt rendered a read-only opening table in %lld ms, then upgraded after editing at %lld ms on %lld bytes.\n",
                static_cast<long long>(openingTime), static_cast<long long>(upgradeTime),
                static_cast<long long>(source.size()));
}

void verifyMarkdownTables(const QFont& font) {
    const auto intro = QStringLiteral("😀 intro\r\n\r\n");
    const auto markdown = QStringLiteral("| City | Count |\r\n| --- | ---: |\r\n| Oslo | 3 |\r\n| **Rome** | 7 |\r\n");
    const auto filler = QStringLiteral("\r\nbody row\r\n").repeated(18'000);
    Editor editor((intro + markdown + filler + QStringLiteral("\r\n") + markdown).toUtf8());
    auto* input = editor.textControl();
    input->setFont(font);
    editor.resize(560, 310);
    editor.show();
    input->setFocus();
    QApplication::processEvents();
    const auto gridAt = [input](std::size_t line) {
        for (auto* grid : input->viewport()->findChildren<QTableWidget*>(QStringLiteral("markdown-table-%1").arg(line))) {
            if (grid->isVisible()) return grid;
        }
        return static_cast<QTableWidget*>(nullptr);
    };
    const auto until = [](auto predicate) {
        for (int i = 0; i < 100 && !predicate(); ++i) QTest::qWait(10);
        return predicate();
    };
    const auto far = std::size_t(36'007);
    input->setReadOnly(true);
    editor.setMarkdownTablesEnabled(true);
    require(input->toPlainText().contains(QStringLiteral("| City | Count |")) && !gridAt(2),
            "Enabling Markdown blocked initial source or mounted a synchronous result.");
    require(until([&] { return gridAt(2) != nullptr; }), "Rust did not find the visible Markdown table.");
    auto* grid = gridAt(2);
    require(grid->item(0, 1)->text() == QStringLiteral("3") && !gridAt(far) &&
            !grid->item(1, 0)->flags().testFlag(Qt::ItemIsEditable),
            "Markdown table did not retain its bounds or exposed a markup cell as a text edit.");
    const auto lastCell = grid->visualItemRect(grid->item(grid->rowCount() - 1, 0));
    std::printf("Qt table viewport %d px, last cell bottom %d px.\n", grid->viewport()->height(), lastCell.bottom());
    require(lastCell.top() >= 0 && lastCell.bottom() < grid->viewport()->height(),
            "The native Markdown table clipped its last source row.");
    const auto columnWidth = grid->columnWidth(0);
    grid->setColumnWidth(0, grid->width() * 2);
    require(until([&] { return grid->horizontalScrollBar()->isVisible(); }),
            "The overflowing native table did not expose its horizontal scrollbar.");
    require(until([&] { return grid->verticalScrollBar()->maximum() > 0; }),
            "The overflowing native table did not publish its pixel scroll range.");
    grid->scrollToItem(grid->item(grid->rowCount() - 1, 0), QAbstractItemView::PositionAtBottom);
    std::printf("Qt overflow viewport %d px, cell %d..%d, scroll %d/%d, font %d px.\n",
                grid->viewport()->height(), grid->visualItemRect(grid->item(grid->rowCount() - 1, 0)).top(),
                grid->visualItemRect(grid->item(grid->rowCount() - 1, 0)).bottom(),
                grid->verticalScrollBar()->value(), grid->verticalScrollBar()->maximum(), grid->fontMetrics().height());
    require(until([&] {
        const auto cell = grid->visualItemRect(grid->item(grid->rowCount() - 1, 0));
        return cell.top() >= 0 && cell.bottom() < grid->viewport()->height();
    }), "The native table could not reveal its last row above the horizontal scrollbar.");
    grid->setColumnWidth(0, columnWidth);
    grid->scrollToTop();
    require(until([&] { return !grid->horizontalScrollBar()->isVisible(); }),
            "The compact native table did not release its horizontal scrollbar.");
    auto* count = grid->item(0, 1);
    grid->editItem(count);
    require(!grid->findChild<QLineEdit*>(), "A read-only source opened a table cell editor.");
    count->setText(QStringLiteral("99"));
    require(count->text() == QStringLiteral("3") && editor.readLine(4) == QStringLiteral("| Oslo | 3 |\r\n"),
            "A programmatic table change bypassed read-only source.");
    input->setReadOnly(false);
    count->setText(QStringLiteral("4 | 8"));
    require(count->text() == QStringLiteral("3") && editor.readLine(4) == QStringLiteral("| Oslo | 3 |\r\n"),
            "The shared literal-cell validator let a column separator through.");
    grid->setCurrentItem(count);
    grid->editItem(count);
    auto* field = grid->findChild<QLineEdit*>();
    require(field, "Qt did not open a parsed Markdown cell in its native editor.");
    field->selectAll();
    QTest::keyClicks(field, QStringLiteral("27"));
    QTest::keyClick(field, Qt::Key_Return);
    require(until([&] { return gridAt(2) && gridAt(2)->item(0, 1)->text() == QStringLiteral("27"); }) &&
            editor.readLine(4) == QStringLiteral("| Oslo | 27 |\r\n") && editor.canUndo(),
            "The parsed cell did not edit source and refresh its native grid.");
    require(editor.undo() && until([&] { return gridAt(2) && gridAt(2)->item(0, 1)->text() == QStringLiteral("3"); }),
            "Undo did not reindex and restore the native Markdown cell.");
    editor.documentScrollBar()->setValue(int(far));
    require(until([&] { return gridAt(far) != nullptr; }), "The distant parsed Markdown table did not mount on scroll.");
    editor.setMarkdownTablesEnabled(false);
    require(!gridAt(far) && input->toPlainText().contains(QStringLiteral("| City | Count |")),
            "Disabling Markdown obscured readable source.");
    const auto shortSource = QStringLiteral("Lead\r\n\r\n| City | Count |\r\n| --- | --- |\r\n| Oslo | 3 |\r\n\r\nTail café 🐝\r\n");
    Editor compact(shortSource.toUtf8());
    compact.textControl()->setFont(font);
    compact.resize(130, 300);
    compact.show();
    compact.setMarkdownTablesEnabled(true);
    const auto compactGrid = [&] { return compact.textControl()->viewport()->findChild<QTableWidget*>(QStringLiteral("markdown-table-2")); };
    require(until([&] { return compactGrid() != nullptr; }), "The compact native table was not constructed.");
    std::printf("Qt compact width %d, grid %dx%d, required %d, visible %d, literal %d.\n", compact.width(),
                compactGrid()->parentWidget()->width(), compactGrid()->parentWidget()->height(),
                compactGrid()->heightForWidth(compact.width()), int(compactGrid()->isVisible()),
                int(compact.textControl()->toPlainText().contains(QStringLiteral("| Oslo | 3 |"))));
    require(!compactGrid()->isVisible()
            && compact.textControl()->toPlainText().contains(QStringLiteral("| Oslo | 3 |")),
            "A table too short for readable native furniture did not reveal literal source.");
    auto directed = compact.textControl()->textCursor();
    const auto tailAt = compact.textControl()->toPlainText().indexOf(QStringLiteral("Tail"));
    directed.setPosition(int(tailAt + 4));
    directed.setPosition(int(tailAt), QTextCursor::KeepAnchor);
    compact.textControl()->setTextCursor(directed);
    const auto before = compact.sourceSelection();
    require(before.anchor > before.caret, "The compact table fixture did not create a backwards selection.");
    compact.resize(560, 300);
    require(until([&] { return compactGrid() && compactGrid()->isVisible(); }),
            "Widening the native table did not restore the retained preview.");
    auto* retainedGrid = compactGrid();
    const auto compactColumn = retainedGrid->columnWidth(0);
    retainedGrid->setColumnWidth(0, retainedGrid->width() * 2);
    require(until([&] { return !retainedGrid->isVisible(); }),
            "A column resize did not expose literal source when native furniture no longer fit.");
    retainedGrid->setColumnWidth(0, compactColumn);
    require(until([&] { return retainedGrid->isVisible() && compactGrid() == retainedGrid; }),
            "Restoring column width did not return the retained native preview.");
    QString finalSource;
    for (std::size_t line = 0; line < compact.lineCount(); ++line) finalSource += compact.readLine(line).value();
    require(compact.sourceSelection().anchor == before.anchor && compact.sourceSelection().caret == before.caret
            && finalSource == shortSource,
            "Native table fallback changed source selection or the following row.");
    std::puts("Discovered Qt Markdown tables in Rust, mounted visible grids, and reindexed committed and undone cell edits.");
}
#endif

void verifyTableEdit(const QFont& font) {
    const auto top = QStringLiteral("lead 😀\r\n| City | Count |\r\n| --- | ---: |\r\n");
    const auto row = QStringLiteral("| Oslo | 3 |\r\n");
    const auto city = QStringLiteral("| Oslo | ");
    Editor editor((top + row + QStringLiteral("| Rome | 7 |\r\nclosing\r\n")).toUtf8());
    auto* input = editor.textControl();
    input->setFont(font);
    editor.resize(560, 310);
    editor.show();
    input->setFocus();
    QApplication::processEvents();

    const auto await = [](auto predicate) {
        for (int i = 0; i < 20 && !predicate(); ++i) QTest::qWait(10);
        return predicate();
    };
    const auto mount = [&] {
        auto snapshot = editor.captureSource();
        const auto changeable = editor.readLine(3).value();
        const auto number = changeable.mid(city.size(), changeable.lastIndexOf(u'|') - city.size() - 1);
        const auto start = std::size_t(top.size() + city.size());
        const HickEditorRange range{start, start + std::size_t(number.size())};
        auto retained = std::shared_ptr<HickEditorSnapshot>(snapshot.release(), hick_editor_release);
        require(editor.setSourceBlocks(retained.get(), {{1, 5, QStringLiteral("editable-table"),
            [&, retained, range, number](QWidget* parent) {
                auto* grid = new QTableWidget(2, 2, parent);
                grid->setObjectName(QStringLiteral("editable-table"));
                grid->setHorizontalHeaderLabels({QStringLiteral("City"), QStringLiteral("Count")});
                grid->setItem(0, 0, new QTableWidgetItem(QStringLiteral("Oslo")));
                grid->setItem(0, 1, new QTableWidgetItem(number));
                grid->setItem(1, 0, new QTableWidgetItem(QStringLiteral("Rome")));
                grid->setItem(1, 1, new QTableWidgetItem(QStringLiteral("7")));
                for (auto* item : {grid->item(0, 0), grid->item(1, 0), grid->item(1, 1)})
                    item->setFlags(item->flags() & ~Qt::ItemIsEditable);
                QObject::connect(grid, &QTableWidget::itemChanged, grid, [&, retained, range, number, grid](auto* item) {
                    if (item != grid->item(0, 1)) return;
                    const auto text = item->text();
                    if (!text.isEmpty() && !text.contains(u'|') && !text.contains(u'\n') && !text.contains(u'\r') &&
                        editor.replaceSource(retained.get(), range, text)) return;
                    const QSignalBlocker blocked(grid);
                    item->setText(number);
                });
                return grid;
            }, true}}), "The editable table projection was refused.");
        return retained;
    };
    const auto gridForEdit = [input] {
        return input->viewport()->findChild<QTableWidget*>(QStringLiteral("editable-table"));
    };
    auto original = mount();
    require(await([&] { return gridForEdit() && gridForEdit()->isVisible(); }), "The editable table did not mount.");
    QPointer<QTableWidget> grid(gridForEdit());
    require(!grid->parentWidget()->testAttribute(Qt::WA_TransparentForMouseEvents),
            "The editable preview does not accept native pointer events.");
    auto* cell = grid->item(0, 1);
    grid->setCurrentItem(cell);
    grid->editItem(cell);
    auto* field = grid->findChild<QLineEdit*>();
    require(field, "Qt did not create its native cell editor.");
    field->selectAll();
    QTest::keyClicks(field, QStringLiteral("27"));
    require(field->text() == QStringLiteral("27"), "Qt's cell editor did not receive the typed value.");
    QTest::keyClick(field, Qt::Key_Return);
    require(await([&] { return editor.readLine(3) == QStringLiteral("| Oslo | 27 |\r\n"); }),
            "The native cell commit did not update the authored value.");
    require(editor.readLine(4) == QStringLiteral("| Rome | 7 |\r\n") &&
            editor.sourceSelection().caret == 0 && editor.canUndo(),
            "The native cell commit did not preserve neighboring source, caret, or history.");
    require(!editor.replaceSource(original.get(), {0, 1}, QStringLiteral("X")),
            "An old projected cell could still edit authored source.");
    require(editor.undo() && editor.readLine(3) == row &&
            !editor.replaceSource(original.get(), {0, 1}, QStringLiteral("X")),
            "Undo changed the authored row or made its old revision writable.");

    auto current = mount();
    require(await([&] { return gridForEdit() && gridForEdit()->isVisible(); }), "The refreshed table did not mount.");
    require(!editor.replaceSource(current.get(), {6, 7}, QStringLiteral("split")) &&
            !editor.replaceSource(current.get(), {8, 8}, QStringLiteral("split")),
            "A projected edit split an emoji or CRLF.");
    input->setReadOnly(true);
    gridForEdit()->item(0, 1)->setText(QStringLiteral("91"));
    require(gridForEdit()->item(0, 1)->text() == QStringLiteral("3") && editor.readLine(3) == row,
            "A read-only table write did not keep the projected and authored cells in agreement.");
    std::puts("Committed a native Qt table cell to exact source, replayed Undo, and refused stale and read-only edits.");
}

void verifySourceStyles(const QFont& font) {
    const auto row = QStringLiteral("plain 😀 cell\r\n");
    const auto units = std::size_t(row.size());
    const auto far = units * 120'000;
    Editor editor(row.repeated(240'000).toUtf8());
    auto* input = editor.textControl();
    input->setFont(font);
    editor.resize(550, 220);
    editor.show();
    input->setFocus();
    QApplication::processEvents();

    QTextCharFormat red, blue;
    red.setForeground(Qt::red);
    red.setFontWeight(QFont::Bold);
    blue.setForeground(Qt::blue);
    auto prepared = std::async(std::launch::async, [snapshot = editor.captureSource(), red, blue, units]() mutable {
        QTextCharFormat neutral;
        neutral.setForeground(Qt::darkGreen);
        std::vector<Editor::SourceStyle> spans;
        spans.reserve(240'000);
        for (std::size_t line = 0; line < 240'000; ++line) {
            const auto start = units * line + 6;
            spans.push_back({{start, start + 2}, line == 0 ? red : line == 120'000 ? blue : neutral});
        }
        return Editor::prepareStyles(std::move(snapshot), std::move(spans));
    }).get();
    require(prepared && editor.reveal(4), "Could not prepare styles or reveal the first source row.");
    const auto initialSelection = editor.sourceSelection();
    const auto initialTop = editor.documentScrollBar()->value();
    require(editor.setSourceStyles(prepared) && editor.textControl() == input &&
            editor.sourceSelection().caret == initialSelection.caret &&
            editor.documentScrollBar()->value() == initialTop && !editor.canUndo(),
            "Attaching styles moved the caret, changed the view, or added an edit.");
    const auto formatAtCaret = [input] {
        const auto* layout = input->textCursor().block().layout();
        if (!layout) return QTextLayout::FormatRange{};
        return layout->formats().value(0);
    };
    auto visible = formatAtCaret();
    require(visible.start == 6 && visible.length == 2 && visible.format.foreground().color() == Qt::red &&
            visible.format.fontWeight() == QFont::Bold,
            "The first grapheme did not get its authored format.");
    require(editor.reveal(far + 4), "Could not reveal the distant repeated source.");
    visible = formatAtCaret();
    require(visible.start == 6 && visible.length == 2 && visible.format.foreground().color() == Qt::blue,
            "Styles followed repeated viewport text instead of its source address.");
    require(!Editor::prepareStyles(editor.captureSource(), {{{far + 7, far + 8}, blue}}),
            "Style preparation accepted half of an emoji.");
    require(!Editor::prepareStyles(editor.captureSource(), {{{0, 8}, red}, {{6, 8}, blue}}),
            "Style preparation accepted overlapping spans.");

    QTest::keyClick(input, Qt::Key_X);
    QApplication::processEvents();
    require(editor.readLine(120'000) == QStringLiteral("plaixn 😀 cell\r\n") &&
            formatAtCaret().length == 0 && !editor.setSourceStyles(prepared),
            "Typing kept an obsolete style or changed the wrong source revision.");
    require(editor.undo() && editor.readLine(120'000) == row && !editor.setSourceStyles(prepared),
            "Undo admitted stale styles merely because the source bytes matched.");
    auto refreshed = Editor::prepareStyles(editor.captureSource(), {{{far + 6, far + 8}, blue}});
    require(refreshed && editor.setSourceStyles(refreshed) && formatAtCaret().format.foreground().color() == Qt::blue,
            "A fresh style result failed to attach to the mounted editor.");
    std::puts("Applied revision-bound Qt styles across repeated source windows, emoji, CRLF, typing and undo.");
}

void verifyHorizontalPan(const QFont& font) {
    const auto head = QString(40'000, u'a');
    const auto marker = QStringLiteral("😀middle ");
    const auto body = QString(55'000, u'b');
    const auto line = head + marker + body + QStringLiteral("Qt tail");
    Editor editor((line + QStringLiteral("\r\nShort row\r\n") + QStringLiteral("following\r\n").repeated(64)).toUtf8());
    auto& input = *editor.textControl();
    input.setFont(font);
    editor.resize(540, 220);
    editor.show();
    input.setFocus();
    QApplication::processEvents();
    auto* horizontal = editor.longLineScrollBar();
    require(horizontal->isVisible() && horizontal->maximum() > 90'000, "The scrollbar described only the native window.");
    require(input.toPlainText().size() <= 32'768, "The giant row was loaded in full.");
    horizontal->setValue(head.size());
    QApplication::processEvents();
    const auto priorSelection = editor.sourceSelection();
    const auto priorColumn = horizontal->value();
    QInputMethodEvent cleanup;
    QApplication::sendEvent(&input, &cleanup);
    require(horizontal->value() == priorColumn && editor.sourceSelection().anchor == priorSelection.anchor
            && editor.sourceSelection().caret == priorSelection.caret,
            "An empty input-method cleanup revealed the parked source caret.");
    const QPoint left(int(input.document()->documentMargin()), QFontMetrics(font).lineSpacing() / 2 + 5);
    const auto hit = input.cursorForPosition(left).position();
    require(input.toPlainText().mid(hit, marker.size()) == marker, "Panning missed the Unicode marker at the left edge.");
    const auto column = horizontal->value();
    const auto global = input.viewport()->mapToGlobal(left);
    QWheelEvent wheel(QPointF(left), QPointF(global), QPoint(-90, 0), QPoint(), Qt::NoButton, Qt::NoModifier,
                      Qt::ScrollUpdate, false);
    QApplication::sendEvent(input.viewport(), &wheel);
    require(horizontal->value() > column, "A horizontal wheel event did not advance source columns.");
    horizontal->setValue(horizontal->maximum());
    QApplication::processEvents();
    require(input.toPlainText().contains(QStringLiteral("Qt tail\nShort row")) && input.toPlainText().size() <= 32'768,
            "Panning to the tail did not keep the native window bounded.");
    QTest::keyClick(&input, Qt::Key_X);
    require(editor.readLine(0) == QStringLiteral("x") + line + QStringLiteral("\r\n"),
            "Panning moved the parked caret, or the edit lost its CRLF.");
    require(editor.undo() && editor.readLine(0) == line + QStringLiteral("\r\n"), "Pan editing could not undo.");
    horizontal->setValue(head.size());
    QApplication::processEvents();
    const auto priorHit = input.cursorForPosition(left).position();
    const auto priorScroll = input.horizontalScrollBar()->value();
    QTest::mouseClick(input.viewport(), Qt::LeftButton, Qt::NoModifier, left);
    if (input.toPlainText().mid(input.textCursor().position(), marker.size()) != marker) {
        std::fprintf(stderr, "Qt pan: slider %d, scrollbar %d → %d, hit %d, cursor %d, marker %lld\n",
            horizontal->value(), priorScroll, input.horizontalScrollBar()->value(), priorHit,
            input.textCursor().position(), qint64(input.toPlainText().indexOf(marker)));
    }
    require(input.toPlainText().mid(input.textCursor().position(), marker.size()) == marker,
            "The native click did not retain the marker hit after restoring a parked caret.");
    QTest::keyClick(&input, Qt::Key_Z);
    require(editor.readLine(0) == head + QStringLiteral("z") + marker + body + QStringLiteral("Qt tail\r\n"),
            "A click after a horizontal window swap edited the wrong source offset.");
    editor.documentScrollBar()->setValue(1);
    QApplication::processEvents();
    require(!horizontal->isVisible() && input.toPlainText().startsWith(QStringLiteral("Short row\n")),
            "The oversized row still controlled horizontal scrolling after leaving it.");
    std::puts("Panned and edited a 95,000-unit Qt row across native windows, with wheel input, Unicode and undo.");
}

void verifyHorizontalDrag(const QFont& font) {
    QString line;
    for (int i = 0; i < 9'000; ++i) {
        line += QStringLiteral("%1😀café ").arg(i, 5, 10, QLatin1Char('0'));
    }
    Editor editor((line + QStringLiteral("\r\nSecond row")).toUtf8());
    auto& input = *editor.textControl();
    input.setFont(font);
    editor.resize(540, 220);
    editor.show();
    input.setFocus();
    QApplication::processEvents();
    auto* viewport = input.viewport();
    auto* bar = editor.longLineScrollBar();
    const auto windowStart = [&] {
        const auto start = line.indexOf(input.toPlainText().left(96));
        require(start >= 0, "The native slice did not map to the numbered source.");
        return start;
    };
    const int y = QFontMetrics(font).lineSpacing() / 2 + 4;
    const auto run = [&](bool right) {
        const QPoint press(viewport->width() / 2, y);
        const QPoint outside(right ? viewport->width() + 300 : -300, y);
        const auto start = windowStart();
        const auto column = bar->value();
        const auto anchor = start + input.cursorForPosition(press).position();
        QTest::mousePress(viewport, Qt::LeftButton, Qt::NoModifier, press);
        dragPointer(input, outside);
        QElapsedTimer wait;
        wait.start();
        while (windowStart() == start && wait.elapsed() < 3'000) QTest::qWait(15);
        require(windowStart() != start && (right ? bar->value() > column : bar->value() < column),
                "Horizontal drag did not cross a native slice.");
        const QPoint finish(right ? viewport->width() - 14 : 14, y);
        dragPointer(input, finish);
        const auto caret = windowStart() + input.cursorForPosition(finish).position();
        QTest::mouseRelease(viewport, Qt::LeftButton, Qt::NoModifier, finish);
        const auto stopped = bar->value();
        QTest::qWait(100);
        const auto selected = editor.sourceSelection();
        require(bar->value() == stopped && selected.anchor == std::size_t(anchor)
                && selected.caret == std::size_t(caret) && (right ? caret > anchor : caret < anchor)
                && input.toPlainText().size() <= 32'768,
                "Horizontal drag lost its source direction, selection, or mounted window bound.");
        QTest::keySequence(&input, QKeySequence(QKeySequence::Copy));
        require(QApplication::clipboard()->text() == line.mid(std::min(anchor, caret), std::abs(caret - anchor)),
                "Copy after a horizontal drag did not use the complete source selection.");
    };

    const auto margin = int(input.document()->documentMargin());
    const auto columns = (viewport->width() - 2 * margin)
        / std::max(1, QFontMetrics(font).horizontalAdvance(QLatin1Char('0')));
    bar->setValue(int(windowStart() + input.toPlainText().size()) - 2 * columns - 24);
    run(true);
    bar->setValue(int(windowStart()) + 24);
    run(false);
    std::puts("Verified Qt horizontal drag selection across native slices in both directions.");
}

void verifyLongLine(const QFont& font) {
    const auto prefix = QStringLiteral("Qt long head:") + QString(40'000, u'x');
    const auto line = prefix + QStringLiteral("😀middle") + QString(55'000, u'y') + QStringLiteral("Qt long tail");
    const auto source = line + QStringLiteral("\r\nFirst short row\r\n") + QStringLiteral("Following row\r\n").repeated(80);
    Editor editor(source.toUtf8());
    auto& input = *editor.textControl();
    input.setFont(font);
    editor.resize(560, 216);
    editor.show();
    input.setFocus();
    QApplication::processEvents();
    require(input.toPlainText().startsWith(QStringLiteral("Qt long head:"))
            && input.toPlainText().size() <= 32'768, "Opening one giant row exceeded the native window.");

    const auto marker = std::size_t(prefix.size());
    require(editor.reveal(marker), "Could not reveal an offset inside the giant row.");
    require(input.toPlainText().mid(input.textCursor().position(), 8) == QStringLiteral("😀middle")
            && input.toPlainText().size() <= 32'768, "Source reveal missed the requested Unicode position.");
    require(!editor.reveal(marker + 1), "Source reveal accepted a split surrogate.");

    QTest::keySequence(&input, QKeySequence(QKeySequence::MoveToEndOfLine));
    require(input.toPlainText().left(input.textCursor().position()).endsWith(QStringLiteral("Qt long tail")),
            "The native line-end shortcut stopped at the clipped boundary.");
    QTest::keyClick(&input, Qt::Key_Z);
    require(editor.readLine(0) == line + QStringLiteral("z\r\n"), "Typing at the line end changed the wrong bytes.");
    require(editor.undo() && editor.readLine(0) == line + QStringLiteral("\r\n"),
            "Undo did not restore the giant source row.");
    QTest::keySequence(&input, QKeySequence(QKeySequence::MoveToStartOfLine));
    require(input.textCursor().position() == 0 && input.toPlainText().startsWith(QStringLiteral("Qt long head:")),
            "The native line-start shortcut stopped at the synthetic boundary.");

    editor.documentScrollBar()->setValue(1);
    QApplication::processEvents();
    require(editor.documentScrollBar()->value() == 1
            && input.toPlainText().startsWith(QStringLiteral("First short row\n")),
            "A giant preceding row starved the visible rows.");
    QTest::keyClick(&input, Qt::Key_X);
    require(editor.readLine(0) == QStringLiteral("x") + line + QStringLiteral("\r\n"),
            "Typing after a scroll failed to restore the parked start-of-line caret.");
    const QString fullWindow(32'767, u'c');
    Editor split((fullWindow + QStringLiteral("\r\nLast row")).toUtf8());
    split.resize(560, 216);
    split.show();
    auto& splitInput = *split.textControl();
    QApplication::processEvents();
    require(splitInput.toPlainText() == fullWindow, "A CRLF split at the window edge exposed its carriage return.");
    QTest::keyClick(&splitInput, Qt::Key_Return);
    require(split.readLine(0) == QStringLiteral("\r\n")
            && split.readLine(1) == fullWindow + QStringLiteral("\r\n"),
            "Inserting beside a clipped CRLF changed the line-ending convention.");
    std::puts("Revealed and edited a 95,000-unit Qt row, scrolled past it, and preserved CRLF at the cap.");
}

void verifyCodeContext(const QFont& font) {
    for (const auto padding : {0, 36'000}) {
        const auto marker = QStringLiteral("alpha,beta,").repeated(4)
            + (padding ? QStringLiteral("🐝") : QStringLiteral("\r🐝"))
            + QStringLiteral("alpha,beta,").repeated(5) + QStringLiteral("tail");
        const auto visibleMarker = QString(marker).replace(u'\r', u'\u240d');
        const auto opener = padding ? QStringLiteral("/*") : QStringLiteral("\"\"\"");
        const auto closer = padding ? QStringLiteral("*/") : opener;
        const auto prefix = opener + QStringLiteral("\r\n") + QStringLiteral("quoted, text.\r\n").repeated(padding);
        const auto source = prefix + marker + QStringLiteral("\r\n") + closer + QStringLiteral("\r\n") + marker;
        Editor editor(source.toUtf8());
        auto& input = *editor.textControl();
        input.setFont(font);
        editor.resize(220, 250);
        editor.show();
        const auto at = std::size_t(prefix.size() + 9);
        require(editor.reveal(at) && editor.setSoftWrap(Editor::SoftWrap::Code), "Could not reveal the code row.");
        const auto outside = [&] { return input.document()->lastBlock(); };
        const auto inside = [&] { return outside().previous().previous(); };
        if (padding) {
            require(inside().text().contains(QChar::LineSeparator), "The pending index hid the isolated code wrap.");
        }
        auto awaitRow = [&](bool protectedRow) {
            QElapsedTimer elapsed;
            elapsed.start();
            while (elapsed.elapsed() < 5000) {
                if (protectedRow ? inside().text() == visibleMarker && outside().text().contains(QChar::LineSeparator)
                                 : inside().text().contains(QChar::LineSeparator)) return;
                QTest::qWait(5);
            }
            require(false, "The Qt editor did not install the matching lexical context.");
        };
        awaitRow(true);
        require(editor.sourceSelection().caret == at && editor.readLine(padding + 1) == marker + QStringLiteral("\r\n"),
                "Contextual wrap changed the selection or CRLF source.");
        auto base = editor.captureSource();
        require(editor.replaceSource(base.get(), {0, std::size_t(opener.size())}, QString(opener.size(), u'x')),
                "Could not replace the distant opener.");
        awaitRow(false);
        require(editor.sourceSelection().caret == at, "The distant opener edit moved the reader's caret.");
        if (padding) {
            base = editor.captureSource();
            require(editor.replaceSource(base.get(), {0, std::size_t(opener.size())}, opener),
                    "Could not restore the opener during reindexing.");
            awaitRow(true);
            require(editor.sourceSelection().caret == at, "The replacement index moved the reader's caret.");
        }
    }
    std::puts("Qt retained multiline code context, CRLF and the source caret, including a large background index.");
}

void verifyWrapReuse(const QFont& font) {
    const auto header = QStringLiteral("Header\r\n");
    const auto wrappedCode = QStringLiteral("cache_probe(alpha, beta, gamma); ").repeated(53);
    Editor reused((header + wrappedCode).toUtf8());
    auto& reuseInput = *reused.textControl();
    reuseInput.setFont(font);
    reused.resize(300, 216);
    reused.show();
    require(reused.setSoftWrap(Editor::SoftWrap::Code), "Could not wrap the reusable code row.");
    QApplication::processEvents();
    const auto initialBreaks = reuseInput.document()->lastBlock().text();
    const auto caret = std::size_t(header.size() + 12);
    require(initialBreaks.contains(QChar::LineSeparator) && reused.reveal(caret),
            "The reusable code row did not wrap.");
    auto base = reused.captureSource();
    require(reused.replaceSource(base.get(), {0, 0}, QStringLiteral("X")),
            "Could not edit source above the wrapped code row.");
    QApplication::processEvents();
    require(reuseInput.document()->lastBlock().text() == initialBreaks
            && reused.sourceSelection().caret == caret + 1 && reused.readLine(1) == wrappedCode,
            "Reusing breaks after an earlier edit changed the code or source caret.");
    base = reused.captureSource();
    const auto from = std::size_t(header.size() + 1);
    const auto to = from + std::size_t(wrappedCode.size());
    const auto indivisible = QString(wrappedCode.size(), u'x');
    require(reused.replaceSource(base.get(), {from, to}, indivisible), "Could not replace the code row.");
    QApplication::processEvents();
    require(reuseInput.document()->lastBlock().text() == indivisible && reused.readLine(1) == indivisible,
            "A same-length code replacement reused stale breaks.");
    std::puts("Verified Qt wrap reuse after a source offset shift and invalidation for changed row text.");
}

void verifyWrapCompleteRows(const QFont& font) {
    for (const auto policy : {Editor::SoftWrap::Prose, Editor::SoftWrap::Code}) {
        const bool code = policy == Editor::SoftWrap::Code;
        const auto unit = code ? QStringLiteral("render(first, \"quoted, 😀 safe\", /* protected */ next); ")
                               : QStringLiteral("Balanced prose keeps these authored words together. ");
        const auto row = unit.repeated(480) + QStringLiteral("exactTail");
        const auto source = row + QStringLiteral("\r\nFollowing line.");
        Editor editor(source.toUtf8());
        auto& input = *editor.textControl();
        input.setFont(font);
        editor.resize(560, 216);
        editor.show();
        QApplication::processEvents();
        QElapsedTimer elapsed;
        elapsed.start();
        require(editor.setSoftWrap(policy), "Could not wrap a complete long Qt row.");
        QApplication::processEvents();
        const auto layoutMs = elapsed.elapsed();
        const QString seam = code ? QStringLiteral("\u2028  ") : QStringLiteral("\u2028");
        const auto projected = input.document()->firstBlock().text();
        require(projected.count(seam) > 100 && QString(projected).remove(seam) == row
                && input.document()->blockCount() == 2,
                "A complete long row lost authored text or its visual breaks.");
        if (code) {
            require(projected.count(QStringLiteral("\"quoted, 😀 safe\"")) == 480
                    && projected.count(QStringLiteral("/* protected */")) == 480,
                    "A layout break split a protected code token.");
        }
        const auto tail = std::size_t(row.size() - QStringLiteral("exactTail").size());
        require(editor.reveal(tail), "The source tail could not be revealed through its wrap projection.");
        QTest::keyClick(&input, Qt::Key_X);
        QApplication::processEvents();
        require(editor.readLine(0) == QString(row).insert(qsizetype(tail), u'x') + QStringLiteral("\r\n"),
                "Typing in a late wrapped continuation changed the wrong source text.");
        require(editor.undo() && editor.readLine(0) == row + QStringLiteral("\r\n"),
                "Undo did not restore the exact long row.");
        std::printf("Qt wrapped a %lld-unit %s row in %lld ms, then edited and restored its tail.\n",
            static_cast<long long>(row.size()), code ? "code" : "prose", static_cast<long long>(layoutMs));
    }
    const auto oversized = QStringLiteral("render(first, \"quoted, safe\", next); ").repeated(1200);
    Editor clipped((QStringLiteral("Header\r\n") + oversized).toUtf8());
    auto& input = *clipped.textControl();
    input.setFont(font);
    clipped.resize(560, 216);
    clipped.show();
    require(clipped.setSoftWrap(Editor::SoftWrap::Code), "Could not enable wrapping with a clipped row.");
    QApplication::processEvents();
    const auto partial = input.document()->lastBlock().text();
    require(!partial.isEmpty() && partial.size() < oversized.size() && oversized.startsWith(partial)
            && input.document()->characterCount() - 1 <= 32'768,
            "A clipped row gained display breaks or exceeded the bounded Qt source window.");
    std::puts("Qt kept a clipped code row literal inside the bounded viewport.");
}

void verifyWrapReadingPosition(QFont font, Editor::SoftWrap policy) {
    const bool code = policy == Editor::SoftWrap::Code;
    const int leadingRows = code ? 120 : 0;
    QString source;
    for (int i = 0; i < 900; ++i) {
        const auto item = code ? QStringLiteral("word%1, ") : QStringLiteral("word%1 ");
        source += item.arg(i, 4, 10, QLatin1Char('0'));
    }
    source += QStringLiteral("\r\n");
    const auto trailing = QStringLiteral("Following row.\r\n").repeated(code ? 120 : 1);
    Editor editor((QStringLiteral("Leading row.\r\n").repeated(leadingRows) + source + trailing).toUtf8());
    auto& input = *editor.textControl();
    input.setFont(font);
    editor.resize(420, 180);
    editor.show();
    require(editor.setSoftWrap(policy), "Could not configure the Qt reading-position fixture.");
    QApplication::processEvents();
    if (code) {
        require(editor.documentScrollBar()->maximum() > leadingRows, "The Qt code fixture needs a bounded window.");
        editor.documentScrollBar()->setValue(leadingRows);
        QApplication::processEvents();
    }
    auto* scroll = input.verticalScrollBar();
    require(scroll->maximum() - scroll->value() > 60, "The Qt reading-position fixture needs more than 60 visual rows.");
    scroll->setValue(scroll->value() + 45);
    QApplication::processEvents();
    const auto selected = editor.sourceSelection();
    const auto topWords = [&] {
        const auto hit = input.cursorForPosition(QPoint(0, 1));
        const auto block = hit.block();
        const auto line = block.layout()->lineForTextPosition(hit.positionInBlock());
        return block.text().mid(line.textStart(), line.textLength()).simplified().split(u' ', Qt::SkipEmptyParts);
    };
    const auto verify = [&](const QString& anchor) {
        const auto words = topWords();
        if (!words.contains(anchor))
            std::fprintf(stderr, "Qt reading position: expected %s in top row [%s]\n",
                         anchor.toUtf8().constData(), words.join(u' ').toUtf8().constData());
        require(words.contains(anchor), "Qt reflow lost the top visible source word.");
        require(editor.sourceSelection().anchor == selected.anchor && editor.sourceSelection().caret == selected.caret
                && editor.readLine(leadingRows) == source
                && editor.readLine(leadingRows + 1) == QStringLiteral("Following row.\r\n"),
                "Qt reflow changed the source or selection.");
    };
    auto words = topWords();
    require(!words.isEmpty() && words.first().startsWith(QStringLiteral("word")) &&
            !words.first().startsWith(QStringLiteral("word0000")),
            "The Qt reading-position fixture did not reach a continuation.");
    font.setPixelSize(24);
    input.setFont(font);
    QApplication::processEvents();
    verify(words.first());
    words = topWords();
    editor.resize(300, 180);
    QApplication::processEvents();
    verify(words.first());
    std::printf("Verified Qt %s reflow retains the top source word and offscreen selection.\n", code ? "code" : "prose");
}

void verifyWrapAffinity(Editor& editor, const QString& authored, const QString& projected, bool indented) {
    auto& input = *editor.textControl();
    const auto seam = projected.indexOf(QChar::LineSeparator);
    require(seam >= 0, "The Qt caret affinity fixture did not wrap.");
    auto downstream = seam + 1;
    if (indented) {
        while (downstream < projected.size() && projected[downstream] == u' ') ++downstream;
        require(downstream > seam + 1, "The Qt code continuation did not indent.");
    }
    const auto firstLine = [](const QString& text) {
        const auto lf = text.indexOf(u'\n');
        return lf < 0 ? text : text.left(lf + 1);
    };
    for (const bool upstream : {true, false}) {
        const auto local = upstream ? seam : downstream;
        place(input, local);
        const auto expected = input.cursorRect().center();
        QTest::mouseClick(input.viewport(), Qt::LeftButton, {}, expected);
        require(input.textCursor().position() == local && editor.sourceSelection().caret == std::size_t(seam),
                "Qt did not hit the requested side of the wrap break.");
        editor.resize(editor.width(), upstream ? 232 : 216);
        QApplication::processEvents();
        require(input.document()->firstBlock().text() == projected,
                "A Qt height-only resize changed the wrap points.");
        require(input.textCursor().position() == local && input.cursorRect().center().y() == expected.y(),
                "A Qt height-only resize moved the caret to the other side of the wrap.");
        QTest::keyClick(&input, Qt::Key_X);
        QApplication::processEvents();
        auto edited = authored;
        edited.insert(seam, u'x');
        require(editor.readLine(0) == firstLine(edited),
                "A Qt edit at the wrap did not use the shared source offset.");
        QTest::keySequence(&input, QKeySequence(QKeySequence::Undo));
        QApplication::processEvents();
        require(editor.readLine(0) == firstLine(authored)
                && input.textCursor().position() == local && input.cursorRect().center().y() == expected.y(),
                "Qt undo did not restore the original side of the wrap break.");
    }
}

void verifySoftWrap(const QByteArray& demo, const QFont& font) {
    auto fixed = font;
    if (!QFontInfo(fixed).fixedPitch()) {
        for (const auto& family : QFontDatabase::families()) {
            if (!QFontDatabase::isFixedPitch(family)) continue;
            QFont candidate(family, 12);
            const QFontMetricsF widths(candidate);
            if (!QFontInfo(candidate).fixedPitch() ||
                widths.horizontalAdvance(u'0') != widths.horizontalAdvance(u'a') ||
                widths.horizontalAdvance(u'0') != widths.horizontalAdvance(u' ')) continue;
            fixed = candidate;
            break;
        }
    }
    require(QFontInfo(fixed).fixedPitch(), "The Qt wrap witness needs an installed fixed-pitch font.");
    // Keep the target column width above Cocoa's minimum viewport width.
    fixed.setPixelSize(16);
    const auto authored = QStringLiteral("aa bb cc dddd eeeeee\r\nlast 😀");
    Editor editor(authored.toUtf8());
    auto& input = *editor.textControl();
    input.setFont(fixed);
    editor.resize(320, 216);
    editor.show();
    require(editor.setSoftWrap(Editor::SoftWrap::Prose), "Could not enable balanced Qt wrapping.");
    QApplication::processEvents();
    // Use the mounted paint device. Cocoa's standalone metrics can use a
    // different DPI. Leave room for rounding between ten and eleven glyphs.
    const auto advance = QFontMetricsF(input.font(), &input).horizontalAdvance(QLatin1Char('0'));
    const auto width = qRound(10.5 * advance + 2 * input.document()->documentMargin());
    editor.resize(editor.width() + width - input.viewport()->width(), 216);
    QApplication::processEvents();
    const auto projected = QStringLiteral("aa bb \u2028cc dddd \u2028eeeeee");
    const auto first = input.document()->firstBlock();
    if (first.text() != projected || first.layout()->lineCount() != 3 || input.document()->blockCount() != 2) {
        std::fprintf(stderr, "Qt wrap: viewport %d, native lines %d, blocks %d, first block %s\n",
            input.viewport()->width(), first.layout()->lineCount(), input.document()->blockCount(),
            first.text().toUtf8().toHex().constData());
    }
    require(first.text() == projected && first.layout()->lineCount() == 3
            && input.document()->blockCount() == 2,
            "Qt did not use balanced visual rows inside its native authored block.");
    verifyWrapAffinity(editor, authored, projected, false);
    QTextCursor continuation(input.document());
    continuation.setPosition(projected.indexOf(u'c') + 1);
    const auto hit = input.cursorRect(continuation).center();
    require(hit.y() > input.cursorRect(QTextCursor(input.document())).center().y(),
            "Qt cursor geometry did not move to the visual continuation.");
    QTest::mouseClick(input.viewport(), Qt::LeftButton, {}, hit);
    require(editor.sourceSelection().caret == 7, "Qt continuation click used a projected offset.");
    QTest::keyClick(&input, Qt::Key_X);
    QApplication::processEvents();
    require(editor.readLine(0) == QStringLiteral("aa bb cxc dddd eeeeee\r\n"),
            "An edit on the second visual row used the wrong source position.");
    QTest::keySequence(&input, QKeySequence(QKeySequence::Undo));
    QApplication::processEvents();
    require(editor.readLine(0) == QStringLiteral("aa bb cc dddd eeeeee\r\n"), "Undo changed authored prose.");
    place(input, projected.indexOf(u'c'));
    QTest::keyClick(&input, Qt::Key_Backspace);
    QApplication::processEvents();
    require(editor.readLine(0) == QStringLiteral("aa bbcc dddd eeeeee\r\n"),
            "Backspace removed a display seam instead of the authored space.");
    QTest::keySequence(&input, QKeySequence(QKeySequence::Undo));
    QTest::keySequence(&input, QKeySequence(QKeySequence::SelectAll));
    QTest::keySequence(&input, QKeySequence(QKeySequence::Copy));
    require(QApplication::clipboard()->text() == authored, "Copy included display line endings.");
    editor.resize(480, 216);
    QApplication::processEvents();
    require(input.document()->firstBlock().text() == QStringLiteral("aa bb cc dddd eeeeee"),
            "A wider Qt widget kept obsolete balanced breaks.");

    const auto indentedCode = QStringLiteral("render(alpha,beta,gamma,delta,epsilon,zeta,eta,theta,iota,kappa,lambda);");
    Editor codeEditor(indentedCode.toUtf8());
    auto& codeInput = *codeEditor.textControl();
    codeInput.setFont(fixed);
    codeEditor.resize(246, 216);
    codeEditor.show();
    require(codeEditor.setSoftWrap(Editor::SoftWrap::Code), "Could not enable the Qt code affinity fixture.");
    QApplication::processEvents();
    verifyWrapAffinity(codeEditor, indentedCode, codeInput.document()->firstBlock().text(), true);
    std::puts("Qt retained both sides of a prose and indented code wrap through resize and Undo.");

    verifyWrapReuse(fixed);
    verifyWrapCompleteRows(fixed);
    verifyWrapReadingPosition(fixed, Editor::SoftWrap::Prose);
    verifyWrapReadingPosition(fixed, Editor::SoftWrap::Code);

    Editor one(QStringLiteral("native scrolling ").repeated(30).toUtf8());
    one.textControl()->setFont(fixed);
    one.resize(150, 100);
    one.show();
    require(one.setSoftWrap(Editor::SoftWrap::Prose), "Could not wrap one long authored line.");
    QApplication::processEvents();
    auto* nativeScroll = one.textControl()->verticalScrollBar();
    require(nativeScroll->maximum() > 0 && one.documentScrollBar()->maximum() == 0,
            "A single wrapped line did not have a native vertical scroll range.");
    nativeScroll->setValue(nativeScroll->maximum());
    QApplication::processEvents();
    require(nativeScroll->value() > 0 && one.lineCount() == 1, "Native scrolling crossed an invented source line.");

    const auto code = QStringLiteral("send(first, \"keep, 😀 intact\", last)");
    const auto source = demo.repeated(128) + "\r\n" + code.toUtf8();
    QElapsedTimer timer;
    timer.start();
    Editor large(source);
    auto& largeInput = *large.textControl();
    largeInput.setFont(fixed);
    large.resize(240, 216);
    large.show();
    require(large.setSoftWrap(Editor::SoftWrap::Code), "Could not enable code wrapping.");
    QApplication::processEvents();
    large.grab();
    const auto mount = timer.nsecsElapsed() / 1'000'000.0;
    timer.restart();
    auto& bar = *large.documentScrollBar();
    bar.setValue(bar.maximum());
    QApplication::processEvents();
    large.grab();
    const auto seek = timer.nsecsElapsed() / 1'000'000.0;
    const auto tail = largeInput.document()->lastBlock();
    require(tail.text().contains(QStringLiteral("\u2028  ")) &&
            tail.text().contains(QStringLiteral("\"keep, 😀 intact\"")) &&
            largeInput.document()->characterCount() < 65'536,
            "The bounded native tail lost code continuation indent or split a string.");
    const auto revision = large.captureSource();
    require(large.reveal(hick_editor_utf16_length(revision.get())), "Could not reveal the authored tail.");
    QTest::keyClick(&largeInput, Qt::Key_X);
    QApplication::processEvents();
    require(large.readLine(large.lineCount() - 1) == code + QStringLiteral("x"), "Qt tail edit missed source.");
#ifdef HICK_EDITOR_QT_COLLABORATION
    using Update = Editor::ReplicaUpdate;
    Editor a(std::uint32_t(501)), b(std::uint32_t(502));
    auto& firstPeer = *a.textControl();
    auto& secondPeer = *b.textControl();
    firstPeer.setFont(fixed);
    secondPeer.setFont(fixed);
    for (auto* peer : {&a, &b}) {
        peer->resize(width + 32, 216);
        peer->show();
        require(peer->setSoftWrap(Editor::SoftWrap::Prose), "Could not wrap a Qt replica.");
    }
    QApplication::clipboard()->setText(authored);
    QTest::keySequence(&firstPeer, QKeySequence(QKeySequence::Paste));
    const auto cr = a.readLine(0);
    const auto lastLine = a.readLine(1);
    require(cr && lastLine, "Could not seed the wrapped replicas.");
    const auto emptyPeer = b.stateVector();
    const auto seed = emptyPeer ? a.updateSince(*emptyPeer) : std::nullopt;
    require(seed && b.applyReplicaUpdate(*seed) == Update::Applied, "The second wrapped replica refused the seed.");
    const auto beforeA = a.stateVector(), beforeB = b.stateVector();
    QApplication::processEvents();
    require(firstPeer.document()->firstBlock().text().contains(QChar::LineSeparator)
            && secondPeer.document()->firstBlock().text().contains(QChar::LineSeparator)
            && beforeA && beforeB && a.reveal(15) && b.reveal(cr->size() + lastLine->size()),
            "Could not place independent source carets.");
    QTest::keyClick(&firstPeer, Qt::Key_X);
    QTest::keyClick(&secondPeer, Qt::Key_Y);
    QApplication::processEvents();
    const auto seam = firstPeer.document()->firstBlock().text().indexOf(QChar::LineSeparator);
    require(seam >= 0, "The edited replica lost its wrap.");
    place(firstPeer, seam);
    const auto sourceCaret = a.sourceSelection().caret;
    const auto nativeRow = firstPeer.cursorRect().center().y();
    const auto toB = a.updateSince(*beforeB), toA = b.updateSince(*beforeA);
    require(toB && toA && b.applyReplicaUpdate(*toB) == Update::Applied && a.applyReplicaUpdate(*toA) == Update::Applied,
            "Qt replicas refused concurrent source edits while wrapped.");
    require(a.sourceSelection().caret == sourceCaret && firstPeer.textCursor().position() == seam
            && firstPeer.cursorRect().center().y() == nativeRow,
            "A remote edit on another line changed the Qt caret's wrap side.");
    const auto changed = cr->first(15) + QStringLiteral("x") + cr->sliced(15);
    require(a.readLine(0) == changed && b.readLine(0) == changed
            && a.readLine(1) == *lastLine + QStringLiteral("y") && a.readLine(1) == b.readLine(1),
            "A native wrap separator leaked into collaborative source.");
    require(a.undo() && a.readLine(0) == cr && a.readLine(1) == b.readLine(1),
            "Wrapped replica undo did not preserve the peer edit.");
    std::puts("Verified two wrapped Qt replicas converged, retained the wrap side, and preserved the peer edit through Undo.");
#endif
    std::printf("Verified native balanced Qt prose and syntax-aware code on a %lld-byte source. "
                "Mount and render %.2f ms, seek and render %.2f ms.\n",
                static_cast<long long>(source.size()), mount, seek);
}

void verifyLarge(const QByteArray& demo, const QDir& dir, const QFont& font) {
    const auto source = demo.repeated(128) + "\nQt workload end";
    QElapsedTimer clock;
    clock.start();
    Editor editor(source);
    auto& input = *editor.textControl();
    input.setFont(font);
    editor.resize(560, 216);
    editor.show();
    QApplication::processEvents();
    editor.grab();
    const auto mountMs = clock.nsecsElapsed() / 1'000'000.0;
    clock.restart();
    auto& bar = *editor.documentScrollBar();
    bar.setValue(bar.maximum());
    QApplication::processEvents();
    editor.grab();
    const auto seekMs = clock.nsecsElapsed() / 1'000'000.0;

    const auto last = editor.lineCount() - 1;
    const auto localUnits = input.toPlainText().size();
    require(localUnits <= 32'768 && input.toPlainText().endsWith(QStringLiteral("Qt workload end")),
            "The native editor did not load a bounded tail window.");
    place(input, input.document()->lastBlock().position());
    QApplication::processEvents();
    const auto hit = input.cursorRect().center();
    require(input.viewport()->rect().contains(hit), "The source tail is outside the editor viewport.");
    QTest::mouseClick(input.viewport(), Qt::LeftButton, {}, hit);
    QTest::keyClick(&input, Qt::Key_X);
    QApplication::processEvents();
    require(editor.readLine(last) == QStringLiteral("xQt workload end"), "Click and type missed the source tail.");
    require(editor.grab().save(dir.filePath("large-tail.png")), "Could not save the large tail viewport.");

    bar.setValue(0);
    QApplication::processEvents();
    require(!input.toPlainText().endsWith(QStringLiteral("Qt workload end")),
            "Scrolling did not replace the tail window.");
    QTest::keyClick(&input, Qt::Key_Y);
    QApplication::processEvents();
    require(editor.readLine(last) == QStringLiteral("xyQt workload end"), "Typing lost the parked caret.");
    bar.setValue(0);
    QApplication::processEvents();
    QTest::keySequence(&input, QKeySequence(QKeySequence::Undo));
    require(editor.readLine(last) == QStringLiteral("xQt workload end")
            && input.toPlainText().endsWith(QStringLiteral("xQt workload end")),
            "Undo did not reveal the tail after leaving its window.");
    QTest::keySequence(&input, QKeySequence(QKeySequence::Undo));
    require(editor.readLine(last) == QStringLiteral("Qt workload end"), "Undo lost the older tail edit.");
    QTest::keySequence(&input, QKeySequence(QKeySequence::Redo));
    QTest::keySequence(&input, QKeySequence(QKeySequence::Redo));
    require(editor.readLine(last) == QStringLiteral("xyQt workload end"), "Redo missed tail edits after reload.");
    QTest::keySequence(&input, QKeySequence(QKeySequence::Undo));
    QTest::keyClick(&input, Qt::Key_Z);
    require(!editor.canRedo() && editor.readLine(last) == QStringLiteral("xzQt workload end"),
            "A new edit kept the obsolete redo branch or missed the previous caret.");
    std::puts("Verified exact Qt undo and redo across viewport windows.");
    std::printf("Edited %lld bytes with a %lld-unit native window. Mount and render %.2f ms, seek and render %.2f ms.\n",
                static_cast<long long>(source.size()), static_cast<long long>(localUnits), mountMs, seekMs);
}

#ifdef HICK_EDITOR_QT_KATEX
void verifyKatexLoading(const QFont& font, const QString& assets, const QDir& output) {
    const auto original = QStringLiteral("😀 Before $x^2$ after words that wrap beside the formula.\r\nSecond row\r\n");
    Editor editor(original.toUtf8());
    auto* input = editor.textControl();
    input->setFont(font);
    editor.resize(350, 250);
    editor.show();
    input->setFocus();
    QApplication::processEvents();
    require(editor.setSoftWrap(Editor::SoftWrap::Prose), "Could not wrap the KaTeX loading fixture.");
    auto renderer = Editor::katexRenderer(assets, true);
    require(bool(renderer), "Local KaTeX assets are required.");
    QPointer<QWebEngineView> obsolete;
    bool first = true, completed = false, typed = false, pendingAtInput = false;
    editor.setMarkdownEquationRenderer({}, [&](const QString& formula, QWidget* parent) {
        auto* view = qobject_cast<QWebEngineView*>(renderer(formula, parent));
        require(view != nullptr, "The production KaTeX renderer did not return WebEngine.");
        if (std::exchange(first, false)) {
            obsolete = view;
            QObject::connect(view, &QWebEngineView::loadFinished, &editor, [&](bool) { completed = true; });
            QTimer::singleShot(0, &editor, [&] {
                pendingAtInput = !completed;
                QTest::keyClick(input, Qt::Key_Q);
                typed = true;
            });
        }
        return view;
    });
    editor.setMarkdownTablesEnabled(true);
    const auto until = [](auto ready) {
        QElapsedTimer timer; timer.start();
        while (!ready() && timer.elapsed() < 10'000) QTest::qWait(5);
        return ready();
    };
    require(until([&] { return typed; }) && pendingAtInput,
            "The native edit did not run while the first KaTeX page was pending.");
    if (obsolete) QObject::disconnect(obsolete, nullptr, &editor, nullptr);
    const auto changed = QStringLiteral("q") + original;
    require(editor.readLine(0) == changed.left(changed.indexOf(QStringLiteral("Second row")))
            && editor.sourceSelection().anchor == 1 && editor.sourceSelection().caret == 1,
            "Pending KaTeX displaced or delayed the adjacent native edit.");
    const auto start = changed.indexOf(QStringLiteral("$x^2$"));
    const auto preview = [&]() -> QWebEngineView* {
        const auto id = QStringLiteral("markdown-inline-equation-%1").arg(start);
        for (auto* view : input->viewport()->findChildren<QWebEngineView*>(id))
            if (view->isVisible()) return view;
        return nullptr;
    };
    require(until([&] { return preview() && (!obsolete || !obsolete->isVisible()); }),
            "The new source did not replace the obsolete equation page.");
    auto* current = preview();
    require(current != obsolete, "The source edit reused an obsolete equation page.");
    bool rendered = false;
    require(until([&] {
        auto result = std::make_shared<std::optional<bool>>();
        current->page()->runJavaScript(QStringLiteral(
            "Boolean(document.querySelector('.katex-html .msupsub')) && "
            "document.querySelector('.katex-mathml annotation')?.textContent === 'x^2' && "
            "Array.from(document.fonts).some(f => f.family.includes('KaTeX_') && f.status === 'loaded')"),
            [result](const QVariant& value) { *result = value.toBool(); });
        if (!until([&] { return result->has_value(); })) return false;
        rendered = result->value();
        return rendered;
    }), "The current equation did not typeset with local KaTeX fonts.");
    require(editor.sourceSelection().anchor == 1 && editor.sourceSelection().caret == 1
            && editor.documentScrollBar()->value() == 0,
            "The completed equation moved the native reading position or caret.");
    require(editor.grab().save(output.filePath(QStringLiteral("typeset.png"))), "Could not save the typeset viewport.");
    require(editor.reveal(std::size_t(start + 5)), "Could not reveal the formula selection.");
    auto cursor = input->textCursor();
    const auto local = input->toPlainText().indexOf(QStringLiteral("$x^2$"));
    require(local >= 0, "The formula source was not available for native selection.");
    cursor.setPosition(int(local + 5));
    cursor.setPosition(int(local), QTextCursor::KeepAnchor);
    input->setTextCursor(cursor);
    const auto selection = editor.sourceSelection();
    require(selection.anchor == std::size_t(start + 5) && selection.caret == std::size_t(start),
            "The backwards native selection missed authored formula syntax.");
    for (int width : {220, 430}) {
        editor.resize(width, 250);
        QApplication::processEvents();
        const auto selected = editor.sourceSelection();
        require(selected.anchor == selection.anchor && selected.caret == selection.caret,
                "KaTeX reflow changed directed source selection.");
        QTest::keySequence(input, QKeySequence(QKeySequence::Copy));
        require(QApplication::clipboard()->text() == QStringLiteral("$x^2$"), "Copy returned projected formula content.");
    }
    require(editor.grab().save(output.filePath(QStringLiteral("selected.png"))), "Could not save the source selection.");
    require(editor.undo() && editor.readLine(0) == original.left(original.indexOf(QStringLiteral("Second row"))),
            "Undo did not restore the authored CRLF formula row.");
    QTest::keySequence(input, QKeySequence(QKeySequence::SelectAll));
    QTest::keySequence(input, QKeySequence(QKeySequence::Copy));
    require(QApplication::clipboard()->text() == original, "Final Copy did not restore exact authored bytes.");
    QFile source(output.filePath(QStringLiteral("source.txt")));
    require(source.open(QIODevice::WriteOnly) && source.write(original.toUtf8()) == original.toUtf8().size(),
            "Could not retain the exact final source.");
    QFile receipt(output.filePath(QStringLiteral("result.json")));
    require(receipt.open(QIODevice::WriteOnly), "Could not retain the KaTeX loading receipt.");
    receipt.write(QJsonDocument(QJsonObject{{"pendingAtInput", pendingAtInput}, {"typeset", rendered},
        {"selectionAnchor", qint64(selection.anchor)}, {"selectionCaret", qint64(selection.caret)},
        {"exactUndoCopy", true}}).toJson());
    std::puts("Typed before local KaTeX finished, retired its stale page, and preserved source selection through resize and Undo.");
}
#endif

class ServiceImeTrace final : public QObject {
public:
    QJsonArray events;
    QJsonArray keys;
protected:
    bool eventFilter(QObject*, QEvent* event) override {
        if (event->type() == QEvent::InputMethod) {
            const auto* input = static_cast<QInputMethodEvent*>(event);
            events.append(QJsonObject{{"preedit", input->preeditString()}, {"commit", input->commitString()},
                {"replacementStart", input->replacementStart()}, {"replacementLength", input->replacementLength()}});
        } else if (event->type() == QEvent::KeyPress) {
            const auto* key = static_cast<QKeyEvent*>(event);
            keys.append(QJsonObject{{"key", key->key()}, {"text", key->text()}, {"spontaneous", event->spontaneous()}});
        }
        return false;
    }
};

int serviceImeClient(QApplication& app, const QString& profile, const QDir& directory, const QUrl& endpoint = {}, std::uint32_t actor = 0) {
    require(QStringList{"stock", "rust", "rust-prose", "rust-code", "stock-wide", "rust-wide"}.contains(profile), "Unknown service IME profile.");
    const bool stockProfile = profile == "stock" || profile == "stock-wide";
    const bool wide = profile == "stock-wide" || profile == "rust-wide";
    require(!wide || endpoint.isEmpty(), "The wide service IME fixture is standalone.");
    const auto prefix = wide ? QStringLiteral("α🐝 ").repeated(15000) : QString{};
    QString suffix;
    if (wide) {
        for (int block = 0; suffix.size() < 60000; ++block) suffix += QStringLiteral("block %1 ").arg(block) + QString(48, u'b') + u' ';
        suffix.truncate(60000);
    }
    const auto source = prefix + QStringLiteral("one café 🐝 with alpha, beta, gamma, delta, epsilon, zeta, eta, theta, iota, kappa, lambda.")
        + suffix + QStringLiteral("\r\nsecond line\r\n");
    QWidget stockSurface;
    QHBoxLayout layout(&stockSurface);
    layout.setContentsMargins(0, 0, 0, 0);
    QPlainTextEdit stock(stockProfile ? source : QString{});
    stock.setLineWrapMode(QPlainTextEdit::NoWrap);
    layout.addWidget(&stock);
    std::unique_ptr<Editor> editor;
#ifdef HICK_EDITOR_QT_ROOMS
    if (!endpoint.isEmpty()) editor = std::make_unique<Editor>(actor);
    else
#else
    require(endpoint.isEmpty(), "The IME room replay requires Qt room support.");
#endif
    if (!stockProfile) editor = std::make_unique<Editor>(source.toUtf8());
#ifdef HICK_EDITOR_QT_ROOMS
    std::unique_ptr<hick_editor::EditorRoom> room;
#endif
    auto* surface = editor ? static_cast<QWidget*>(editor.get()) : &stockSurface;
    auto* input = editor ? editor->textControl() : &stock;
    input->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    surface->resize(320, 216);
    surface->setWindowTitle("Hickory IME " + profile);
    surface->show();
    if (profile == "rust-prose") require(editor->setSoftWrap(Editor::SoftWrap::Prose), "Could not enable IME prose wrapping.");
    if (profile == "rust-code") require(editor->setSoftWrap(Editor::SoftWrap::Code), "Could not enable IME code wrapping.");
    surface->activateWindow();
    input->setFocus();
    ServiceImeTrace trace;
    input->installEventFilter(&trace);
    const auto save = [&](const QString& name, const QJsonObject& state) {
        QSaveFile output(directory.filePath(name));
        require(output.open(QIODevice::WriteOnly) && output.write(QJsonDocument(state).toJson()) > 0 && output.commit(),
                "Could not retain the service IME state.");
    };
    QApplication::processEvents();
#ifdef HICK_EDITOR_QT_ROOMS
    if (!endpoint.isEmpty()) {
        room = std::make_unique<hick_editor::EditorRoom>(*editor, endpoint);
        room->resume();
        QElapsedTimer elapsed; elapsed.start();
        while (room->state() != hick_editor::EditorRoom::State::Synced) {
            require(elapsed.elapsed() < 20'000 && room->state() != hick_editor::EditorRoom::State::Failed, "Qt IME room admission failed.");
            QTest::qWait(10);
        }
    }
#endif
    save("ready.json", QJsonObject{{"window", qint64(surface->winId())}, {"profile", profile}, {"source", source},
        {"selectionStart", wide ? 60004 : 4}, {"selectionEnd", wide ? 60008 : 8}});
    int serial = 0;
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &app, [&] {
        QFile command(directory.filePath("command.json"));
        if (!command.open(QIODevice::ReadOnly)) return;
        const auto object = QJsonDocument::fromJson(command.readAll()).object();
        const auto next = object.value("serial").toInt();
        if (next <= serial) return;
        serial = next;
        const auto action = object.value("action").toString();
        if (action == "quit") { app.quit(); return; }
        if (action == "select") {
            int at = wide ? 60004 : 4;
            if (wide && editor) {
                require(editor->reveal(60004), "Could not reveal the distant Qt IME selection.");
                at = input->toPlainText().indexOf(QStringLiteral("café"));
                require(at >= 0, "The distant Qt window did not contain the source word.");
            }
            place(*input, at, 4);
        }
        if (action == "pan-resize") {
            if (editor) {
                editor->longLineScrollBar()->setValue(85000);
                editor->longLineScrollBar()->setValue(90000);
            }
            surface->resize(640, 280);
            QApplication::processEvents();
        }
#ifdef HICK_EDITOR_QT_ROOMS
        if (action == "offline") { require(bool(room), "No IME room to suspend."); room->suspend(); }
        if (action == "online") { require(bool(room), "No IME room to resume."); room->resume(); }
        if (action == "peer-edit") {
            require(editor && editor->reveal(0), "Could not reveal peer prefix.");
            input->insertPlainText(QStringLiteral("Peer "));
            const auto snapshot = editor->captureSource();
            require(editor->reveal(hick_editor_utf16_length(snapshot.get()) - 2), "Could not reveal peer suffix.");
            input->insertPlainText(QStringLiteral("!"));
        }
#endif
        QString authored;
        if (editor) for (std::size_t line = 0; line < editor->lineCount(); ++line) authored += editor->readLine(line).value_or(QString{});
        else authored = input->toPlainText();
        const auto selection = editor ? editor->sourceSelection()
            : Editor::Selection{std::size_t(input->textCursor().anchor()), std::size_t(input->textCursor().position())};
        QJsonValue roomState, peerCaret;
#ifdef HICK_EDITOR_QT_ROOMS
        if (room) {
            roomState = int(room->state());
            if (const auto at = editor->peerCaret(actor == 10001 ? 10002 : 10001)) peerCaret = qint64(*at);
        }
#endif
        const auto state = QJsonObject{{"serial", serial}, {"profile", profile}, {"source", authored},
            {"nativeText", input->toPlainText()}, {"anchor", qint64(selection.anchor)}, {"caret", qint64(selection.caret)},
            {"width", surface->width()}, {"sourceColumn", editor ? QJsonValue(editor->longLineScrollBar()->value()) : QJsonValue()},
            {"visibleNativeUtf16", input->cursorForPosition(QPoint(int(input->document()->documentMargin()), int(input->document()->documentMargin()))).position()},
            {"focused", input->hasFocus()}, {"control", QString::number(quintptr(input), 16)},
            {"events", trace.events}, {"keys", trace.keys}, {"roomState", roomState}, {"peerCaret", peerCaret},
            {"visualRows", input->toPlainText().count(u'\n') + 1}, {"logicalRows", source.count(u'\n') + 1}};
        require(input->viewport()->grab().save(directory.filePath(QStringLiteral("frame-%1.png").arg(serial))),
                "Could not capture the service IME viewport.");
        save(QStringLiteral("state-%1.json").arg(serial), state);
    });
    poll.start(10);
    return app.exec();
}

void verifyAccessible(const QDir& directory, const QFont& font) {
    const auto source = QStringLiteral("one café 🐝 e\u0301 אבג\r\nsecond\r\n");
    const auto display = QString(source).replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    const auto fullSource = [](Editor& editor) {
        QString result;
        for (std::size_t line = 0; line < editor.lineCount(); ++line) result += editor.readLine(line).value_or(QString{});
        return result;
    };
    const auto replay = [&](QWidget& surface, QPlainTextEdit& input, Editor* editor, const QString& profile) {
        surface.resize(560, 216);
        surface.show();
        surface.activateWindow();
        input.setFocus();
        input.setAccessibleName(QStringLiteral("Source editor"));
        QApplication::processEvents();
        auto* interface = QAccessible::queryAccessibleInterface(&input);
        require(interface && interface->isValid(), "Qt has no accessible editor interface.");
        auto* text = interface->textInterface();
        auto* editable = interface->editableTextInterface();
        require(text && editable, "Qt accessible text or editing interface is missing.");
        const auto identity = QAccessible::uniqueId(interface);
        QJsonArray states;
        const auto capture = [&](const QString& label) {
            QApplication::processEvents();
            require(QAccessible::uniqueId(QAccessible::queryAccessibleInterface(&input)) == identity,
                    "Qt replaced the native accessible editor.");
            const auto flags = interface->state();
            QJsonArray ranges;
            for (int i = 0; i < text->selectionCount(); ++i) {
                int start = -1, end = -1;
                text->selection(i, &start, &end);
                ranges.append(QJsonArray{start, end});
            }
            int start = -1, end = -1;
            const auto word = text->textAtOffset(5, QAccessible::WordBoundary, &start, &end);
            const auto rectangle = text->characterRect(4);
            const auto origin = input.viewport()->mapToGlobal(QPoint{});
            QJsonObject state{{"label", label}, {"role", int(interface->role())},
                {"name", interface->text(QAccessible::Name)}, {"value", interface->text(QAccessible::Value)},
                {"text", text->text(0, text->characterCount())}, {"countUtf16", text->characterCount()},
                {"caretUtf16", text->cursorPosition()}, {"selections", ranges},
                {"word", word}, {"wordRange", QJsonArray{start, end}},
                {"characterRect", QJsonArray{rectangle.x() - origin.x(), rectangle.y() - origin.y(), rectangle.width(), rectangle.height()}},
                {"pointOffsetUtf16", text->offsetAtPoint(rectangle.center())},
                {"focused", bool(flags.focused)}, {"focusable", bool(flags.focusable)},
                {"readonly", bool(flags.readOnly)}, {"editable", bool(flags.editable)},
                {"multiline", bool(flags.multiLine)}, {"selectableText", bool(flags.selectableText)}};
            QFile output(directory.filePath(profile + "-" + label + ".json"));
            require(output.open(QIODevice::WriteOnly) && output.write(QJsonDocument(state).toJson()) > 0,
                    "Could not save Qt accessible state.");
            require(input.viewport()->grab().save(directory.filePath(profile + "-" + label + ".png")),
                    "Could not capture Qt accessible viewport.");
            states.append(state);
            require(state.value("text").toString() == input.toPlainText()
                    && text->characterCount() == input.toPlainText().size(), "Qt accessible text differs from its native window.");
            require(interface->role() == QAccessible::EditableText && flags.focusable && flags.multiLine,
                    "Qt did not expose a focusable multiline text editor.");
        };
        text->setCursorPosition(0);
        capture(QStringLiteral("initial"));
        require(text->text(0, text->characterCount()) == display, "Qt lost Unicode or normalized line endings incorrectly.");
        text->addSelection(4, 11);
        capture(QStringLiteral("selection"));
        editable->replaceText(4, 11, QStringLiteral("X"));
        capture(QStringLiteral("replace"));
        if (editor) require(fullSource(*editor) == QString(source).replace(4, 7, QStringLiteral("X")),
                            "Accessible replacement missed exact authored CRLF/Unicode source.");
        QTest::keyClick(&input, Qt::Key_Z, Qt::ControlModifier);
        capture(QStringLiteral("undo-insert"));
        QTest::keyClick(&input, Qt::Key_Z, Qt::ControlModifier);
        capture(QStringLiteral("undo-delete"));
        if (editor) require(fullSource(*editor) == source, "Accessible replacement Undo lost source bytes.");
        QTest::keyClick(&input, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
        capture(QStringLiteral("redo-delete"));
        QTest::keyClick(&input, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
        capture(QStringLiteral("redo-insert"));
        if (editor) require(fullSource(*editor) == QString(source).replace(4, 7, QStringLiteral("X")),
                            "Accessible replacement Redo lost source bytes.");
        QTest::keyClick(&input, Qt::Key_Z, Qt::ControlModifier);
        QTest::keyClick(&input, Qt::Key_Z, Qt::ControlModifier);
        text->setCursorPosition(text->characterCount());
        capture(QStringLiteral("tail"));
        const auto couldUndo = editor && editor->canUndo();
        const auto couldRedo = editor && editor->canRedo();
        input.setReadOnly(true);
        capture(QStringLiteral("readonly"));
        if (editor) {
            // A caller may retain an editing interface obtained before readonly.
            editable->insertText(0, QStringLiteral("blocked"));
            require(QTest::qWaitFor([&] { return input.toPlainText() == display; }, 2000),
                    "A cached accessible write left a readonly native draft changed.");
            require(fullSource(*editor) == source, "A cached accessible write bypassed source readonly.");
            // History commands are masked while readonly. Restore editability
            // before checking that the refused call preserved the redo branch.
            input.setReadOnly(false);
            require(editor->canUndo() == couldUndo && editor->canRedo() == couldRedo,
                    "A cached readonly accessible write changed source history.");
            input.setReadOnly(true);
            capture(QStringLiteral("refused"));
            states.removeLast(); // The stock comparison ends at readonly.
        }
        surface.hide();
        QApplication::processEvents();
        return states;
    };
    QWidget stockSurface;
    QHBoxLayout layout(&stockSurface);
    layout.setContentsMargins(0, 0, 0, 0);
    QPlainTextEdit stock(display);
    stock.setFont(font);
    stock.setLineWrapMode(QPlainTextEdit::NoWrap);
    stock.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    layout.addWidget(&stock);
    const auto native = replay(stockSurface, stock, nullptr, QStringLiteral("native"));
    Editor editor(source.toUtf8());
    editor.textControl()->setFont(font);
    const auto embedded = replay(editor, *editor.textControl(), &editor, QStringLiteral("rust"));
    require(native == embedded, "Qt accessible text, selection, geometry or state differs from stock.");
    for (const auto& state : native) {
        const auto label = state.toObject().value("label").toString();
        require(QImage(directory.filePath("native-" + label + ".png")) == QImage(directory.filePath("rust-" + label + ".png")),
                "Qt accessible viewport pixels differ from stock.");
    }
    QString large;
    for (int i = 0; i < 5000; ++i) large += QStringLiteral("row %1 café 🐝\r\n").arg(i);
    large += QStringLiteral("document tail");
    Editor windowed(large.toUtf8());
    windowed.textControl()->setFont(font);
    windowed.resize(560, 216);
    windowed.show();
    windowed.activateWindow();
    windowed.textControl()->setFocus();
    QApplication::processEvents();
    auto* interface = QAccessible::queryAccessibleInterface(windowed.textControl());
    require(interface && interface->textInterface(), "Qt windowed accessibility is missing.");
    const auto identity = QAccessible::uniqueId(interface);
    QJsonArray windows;
    for (const auto offset : {std::size_t(0), std::size_t(large.size()), std::size_t(0)}) {
        require(windowed.reveal(offset), "Qt could not reveal the accessible source location.");
        QApplication::processEvents();
        require(QAccessible::uniqueId(QAccessible::queryAccessibleInterface(windowed.textControl())) == identity,
                "Qt window rebasing replaced its accessible node.");
        auto* text = interface->textInterface();
        const auto value = text->text(0, text->characterCount());
        require(value == windowed.textControl()->toPlainText() && value.size() <= 32768 && value.size() < large.size(),
                "Qt accessible window was inaccurate or unbounded.");
        require(offset ? value.endsWith("document tail") : value.startsWith("row 0"), "Qt accessible value did not follow the source window.");
        QPlainTextEdit reference(value);
        auto* stockInterface = QAccessible::queryAccessibleInterface(&reference);
        require(stockInterface && stockInterface->textInterface()
                && stockInterface->textInterface()->text(0, stockInterface->textInterface()->characterCount()) == value,
                "The window differs from stock accessible text.");
        require(windowed.textControl()->viewport()->grab().save(directory.filePath(QStringLiteral("window-%1.png").arg(windows.size()))),
                "Could not retain the accessible window viewport.");
        windows.append(QJsonObject{{"sourceOffsetUtf16", qint64(offset)}, {"text", value}, {"caretUtf16", text->cursorPosition()}});
    }
    require(fullSource(windowed) == large, "Accessible window navigation changed authored bytes.");
    QFile output(directory.filePath("windows.json"));
    require(output.open(QIODevice::WriteOnly) && output.write(QJsonDocument(windows).toJson()) > 0, "Could not retain accessible windows.");
    std::puts("Matched nine Qt accessible text/selection/geometry states and pixels; refused cached readonly writes and retained three bounded windows.");
}

void verifyUnicodeWindow() {
    const auto source = QStringLiteral("café 🐝 e\u0301 ").repeated(20'000);
    const auto bytes = source.toUtf8();
    Editor editor(bytes);
    auto *input = editor.textControl();
    input->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    editor.resize(800, 500);
    editor.show();
    QApplication::processEvents();
    for (const auto at : {qsizetype(0), source.size() / 2, source.size()}) {
        require(editor.reveal(std::size_t(at)), "Could not reveal the Unicode source boundary.");
        QApplication::processEvents();
        require(input->toPlainText().size() <= 4096, "The Unicode line mounted excessive native shaping work.");
        for (const auto key : {Qt::Key_X, Qt::Key_Y, Qt::Key_Z}) {
            QTest::keyClick(input, key);
            QApplication::processEvents();
        }
        const auto expected = QString(source).insert(at, QStringLiteral("xyz")).toUtf8();
        auto snapshot = editor.captureSource();
        require(hick_editor_snapshot_equal_bytes(snapshot.get(), reinterpret_cast<const uint8_t *>(expected.constData()), expected.size()),
                "Typing in the Unicode window changed the wrong source bytes.");
        require(editor.undo() && editor.sourceSelection().caret == std::size_t(at), "Unicode Undo lost the source caret.");
        snapshot = editor.captureSource();
        require(hick_editor_snapshot_equal_bytes(snapshot.get(), reinterpret_cast<const uint8_t *>(bytes.constData()), bytes.size()),
                "Unicode Undo did not restore the exact source.");
    }
    std::puts("Verified bounded Unicode shaping and exact edits/Undo at the head, middle and tail.");
}

// Timings include native layout and a synchronous paint, but exclude byte verification.
QJsonValue residentMemory(const char *field) {
    QFile status(QStringLiteral("/proc/self/status"));
    if (!status.open(QIODevice::ReadOnly)) return QJsonValue::Null;
    for (const auto &line : status.readAll().split('\n')) {
        if (!line.startsWith(field)) continue;
        const auto columns = line.simplified().split(' ');
        if (columns.size() >= 2) return double(columns[1].toLongLong()) * 1024;
    }
    return QJsonValue::Null;
}

void benchmarkEditor(const QString &path, const QDir &output, bool wheelReplay = false) {
    const auto baselineRss = residentMemory("VmRSS:");
    QFile file(path);
    require(file.open(QIODevice::ReadOnly), "Open an existing UTF-8 benchmark file.");
    QElapsedTimer elapsed;
    elapsed.start();
    const auto source = file.readAll();
    const auto readMs = elapsed.nsecsElapsed() / 1e6;
    QJsonObject observations;
    const auto measure = [&](const char *name, auto action) {
        elapsed.restart();
        action();
        const auto ms = elapsed.nsecsElapsed() / 1e6;
        auto values = observations.value(name).toArray();
        values.append(ms);
        observations.insert(name, values);
    };
    std::unique_ptr<Editor> editor;
    measure("openPaintMs", [&] {
        editor = std::make_unique<Editor>(source);
        editor->textControl()->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        editor->resize(800, 500);
        editor->show();
        QApplication::processEvents();
        editor->grab();
    });
    const auto mountedRss = residentMemory("VmRSS:");
    auto *input = editor->textControl();
    const auto length = hick_editor_utf16_length(editor->captureSource().get());
    const auto paint = [&] { QApplication::processEvents(); editor->grab(); };
    for (int sample = 0; sample < 20; ++sample) {
        measure("seekPaintMs", [&] { require(editor->reveal(sample % 2 ? 0 : length), "Benchmark seek refused."); paint(); });
        require(editor->reveal(length), "Benchmark tail refused.");
        paint();
        measure("typePaintMs", [&] { QTest::keyClick(input, Qt::Key_X); paint(); });
        const auto typed = editor->captureSource();
        HickEditorRange inserted{};
        uint8_t byte = 0;
        require(hick_editor_utf16_length(typed.get()) == length + 1
                && editor->sourceSelection().caret == length + 1
                && hick_editor_utf8_range(typed.get(), length, length + 1, &inserted) == HICK_EDITOR_OK
                && inserted.end - inserted.start == 1
                && hick_editor_read_utf8(typed.get(), inserted.start, inserted.end, &byte, 1) == HICK_EDITOR_OK && byte == 'x',
                "Benchmark typing missed the source tail.");
        require(editor->undo(), "Benchmark Undo refused.");
        paint();
        measure("scrollPaintMs", [&] {
            auto *bar = editor->documentScrollBar();
            if (bar->maximum() == 0) bar = editor->longLineScrollBar();
            require(bar->maximum() > 0 && bar->value() > bar->minimum(), "Benchmark needs a scrollable tail.");
            bar->setValue(bar->minimum());
            paint();
        });
        const auto selected = editor->sourceSelection();
        measure("resizePaintMs", [&] { editor->resize(sample % 2 ? 800 : 560, sample % 2 ? 500 : 360); paint(); });
        const auto after = editor->sourceSelection();
        require(after.anchor == selected.anchor && after.caret == selected.caret, "Benchmark resize changed source selection.");
        const auto snapshot = editor->captureSource();
        require(hick_editor_snapshot_equal_bytes(snapshot.get(), reinterpret_cast<const uint8_t *>(source.constData()), source.size()),
                "Benchmark changed source bytes after Undo or layout.");
        require(input->toPlainText().size() <= 32768, "Benchmark exceeded the native text window.");
    }
    QJsonObject wheelReceipt;
    if (wheelReplay) {
        require(editor->reveal(0), "Wheel replay could not reveal source start.");
        paint();
        const bool horizontal = editor->documentScrollBar()->maximum() == 0;
        auto *bar = horizontal ? editor->longLineScrollBar() : editor->documentScrollBar();
        const auto origin = bar->value();
        const auto selection = editor->sourceSelection();
        int maximumNativeUnits = input->toPlainText().size();
        int reached = origin;
        int clampedReverseUpdates = 0;
        for (const auto direction : {-1, 1}) {
            for (int tick = 0; tick < 128; ++tick) {
                const auto before = bar->value();
                measure(direction < 0 ? "wheelForwardPaintMs" : "wheelReversePaintMs", [&] {
                    const QPoint local(20, 20);
                    QWheelEvent wheel(QPointF(local), QPointF(input->viewport()->mapToGlobal(local)),
                        horizontal ? QPoint(direction * 240, 0) : QPoint(),
                        horizontal ? QPoint() : QPoint(0, direction * 120), Qt::NoButton, Qt::NoModifier,
                        Qt::ScrollUpdate, false);
                    QApplication::sendEvent(input->viewport(), &wheel);
                    paint();
                });
                const auto after = bar->value();
                const bool clamped = direction > 0 && before == bar->minimum() && after == before;
                if (clamped) ++clampedReverseUpdates;
                if (!(direction < 0 ? after > before : after < before || clamped)) {
                    std::fprintf(stderr, "Wheel axis=%s direction=%d tick=%d before=%d after=%d maximum=%d\n",
                        horizontal ? "horizontal" : "vertical", direction, tick, before, after, bar->maximum());
                    editor->grab().save(output.filePath("wheel-failed.png"));
                    require(false, "Wheel update stalled, reversed direction or failed to cross a native window.");
                }
                const auto selected = editor->sourceSelection();
                require(selected.anchor == selection.anchor && selected.caret == selection.caret,
                        "Wheel replay moved the logical source selection.");
                maximumNativeUnits = std::max(maximumNativeUnits, int(input->toPlainText().size()));
                require(maximumNativeUnits <= 32768, "Wheel replay exceeded the native text window.");
            }
            if (direction < 0) {
                reached = bar->value();
                require(editor->grab().save(output.filePath("wheel-forward.png")), "Could not capture forward wheel position.");
            }
            const auto snapshot = editor->captureSource();
            require(hick_editor_snapshot_equal_bytes(snapshot.get(), reinterpret_cast<const uint8_t *>(source.constData()), source.size()),
                    "Wheel replay changed source bytes.");
        }
        require(bar->value() == origin, "Reverse wheel updates lost the original reading position.");
        wheelReceipt = QJsonObject{{"axis", horizontal ? "horizontal-pixels" : "vertical-angle"},
            {"eventsPerDirection", 128}, {"origin", origin}, {"forwardPosition", reached},
            {"returnedPosition", bar->value()}, {"clampedReverseUpdates", clampedReverseUpdates},
            {"maximumNativeUtf16Units", maximumNativeUnits}};
    }
    require(editor->grab().save(output.filePath("viewport.png")), "Could not save benchmark viewport.");
    QJsonObject summary;
    for (auto it = observations.begin(); it != observations.end(); ++it) {
        auto samples = it.value().toArray();
        std::vector<double> sorted;
        for (const auto &sample : samples) sorted.push_back(sample.toDouble());
        std::sort(sorted.begin(), sorted.end());
        summary.insert(it.key(), QJsonObject{{"samples", samples}, {"p50", sorted[(sorted.size() - 1) / 2]},
            {"p95", sorted[(sorted.size() * 95 + 99) / 100 - 1]}, {"max", sorted.back()}});
    }
    QJsonObject receipt{{"source", path}, {"sourceBytes", double(source.size())}, {"sourceUtf16", double(length)},
        {"qtVersion", qVersion()}, {"platform", QApplication::platformName()}, {"policy", "off"},
        {"scrollAxis", editor->documentScrollBar()->maximum() > 0 ? "source-rows" : "long-line"},
        {"fileReadMs", readMs}, {"baselineRssBytes", baselineRss}, {"mountedRssBytes", mountedRss},
        {"finalRssBytes", residentMemory("VmRSS:")}, {"processPeakRssBytes", residentMemory("VmHWM:")},
        {"nativeUtf16Units", input->toPlainText().size()}, {"operations", summary}, {"wheelReplay", wheelReceipt}};
    QFile result(output.filePath("benchmark.json"));
    require(result.open(QIODevice::WriteOnly | QIODevice::NewOnly), "Use a fresh benchmark output directory.");
    const auto bytes = QJsonDocument(receipt).toJson();
    require(result.write(bytes) == bytes.size() && result.flush(), "Could not persist benchmark measurements.");
}

#ifdef HICK_EDITOR_QT_ROOMS
void verifyRoomProcess(bool first, const QUrl& endpoint, const QDir& markers, const QFont& font) {
    Editor editor(std::uint32_t(first ? 10001 : 10002));
    const auto source = [&] {
        QString text;
        for (std::size_t line = 0; line < editor.lineCount(); ++line) text += editor.readLine(line).value();
        return text;
    };
    auto* input = editor.textControl();
    input->setFont(font);
    editor.resize(800, 400);
    editor.show();
    input->setFocus();
    hick_editor::EditorRoom room(editor, endpoint);
    using State = hick_editor::EditorRoom::State;
    const auto wait = [&](auto condition, const char* failure) {
        QElapsedTimer elapsed;
        elapsed.start();
        while (!condition()) {
            require(elapsed.elapsed() < 40'000 && room.state() != State::Failed, failure);
            QTest::qWait(10);
        }
    };
    const auto phase = [&](const char* name) { return markers.exists(QString::fromLatin1(name)); };
    const auto mark = [&](const char* name) {
        QFile file(markers.filePath(QString::fromLatin1(name)));
        require(file.open(QIODevice::WriteOnly | QIODevice::NewOnly), "Could not publish Qt room phase");
    };
    const auto selectEmoji = [&](int offset) {
        require(editor.reveal(std::size_t(offset)), "Could not reveal independent Qt emoji");
        auto cursor = input->textCursor();
        cursor.setPosition(offset + 2);
        cursor.setPosition(offset, QTextCursor::KeepAnchor);
        input->setTextCursor(cursor);
    };
    const auto capture = [&](const char* name) {
        QTest::qWait(60);
        require(input->viewport()->grab().save(markers.filePath(QString::fromLatin1(name))), "Could not capture independent Qt viewport");
    };
    const auto initial = QStringLiteral("one 😀\r\nsecond line\r\n");
    const auto merged = QStringLiteral("Offline one 😀\r\nsecond line!\r\n");
    const auto undone = QStringLiteral("one 😀\r\nsecond line!\r\n");
    const auto finalSource = QStringLiteral("Offline one 😀\r\nsecond line\r\n");
    require(input->isReadOnly(), "Independent Qt editor accepted input before admission");
    room.resume();
    wait([&] { return room.state() == State::Synced && source() == initial; }, "Independent Qt admission failed");
    if (first) {
        selectEmoji(4);
        wait([&] { return phase("second-ready"); }, "Independent Qt peer did not observe initial caret");
        mark("cut-socket");
        wait([&] { return room.state() == State::Offline; }, "Independent Qt socket interruption was not detected");
        require(!input->isReadOnly() && editor.reveal(0), "Disconnected Qt draft was not editable");
        QTest::keyClicks(input, QStringLiteral("Offline "));
        require(source() == QStringLiteral("Offline ") + initial, "Independent Qt lost offline prefix");
        selectEmoji(12);
        mark("offline-selected");
        wait([&] { return phase("online-edited"); }, "Independent Qt peer did not publish its edit");
        require(editor.sourceSelection().anchor == 14 && editor.sourceSelection().caret == 12,
                "Independent online edit cleared the offline Qt selection");
        mark("offline-edits");
        wait([&] { return room.state() == State::Synced && source() == merged; }, "Independent Qt reconnect did not converge");
        require(editor.sourceSelection().anchor == 14 && editor.sourceSelection().caret == 12,
                "Independent Qt reconnect changed the directed source selection");
        wait([&] { return phase("merge-observed"); }, "Independent Qt peer did not observe merged text");
        capture("first-merged.png");
        require(editor.undo() && source() == undone, "Independent Qt Undo removed peer source");
        mark("undone");
        wait([&] { return phase("undo-observed"); }, "Independent Qt peer did not observe local Undo");
        require(editor.redo() && source() == merged, "Independent Qt Redo lost local source");
        mark("redone");
        wait([&] { return phase("redo-observed"); }, "Independent Qt peer did not observe local Redo");
        require(editor.reveal(std::size_t(merged.size() - 2)), "Could not reveal independent Qt final deletion");
        QTest::keyClick(input, Qt::Key_Backspace);
        require(source() == finalSource, "Independent Qt final deletion missed its source");
        room.close();
        require(input->isReadOnly() && room.state() == State::Closing, "Independent Qt close skipped confirmation");
        wait([&] { return room.state() == State::Closed; }, "Independent Qt final deletion was not confirmed");
        mark("first-closed");
    } else {
        wait([&] { return editor.peerCaret(10001) == 4; }, "Independent Qt initial peer caret was absent");
        mark("second-ready");
        wait([&] { return phase("offline-selected"); }, "Independent Qt offline actor did not edit");
        require(editor.reveal(std::size_t(initial.size() - 2)), "Could not reveal independent Qt online insertion");
        QTest::keyClick(input, Qt::Key_Exclam);
        require(source() == undone, "Independent Qt online suffix missed its source");
        mark("online-edited");
        wait([&] { return source() == merged && editor.peerCaret(10001) == 12; }, "Independent Qt peer caret did not follow reconnect");
        capture("second-merged.png");
        QTextCursor cursor(input->document());
        cursor.setPosition(12);
        const auto geometry = input->cursorRect(cursor);
        const auto image = input->viewport()->grab();
        const auto pixel = QPoint(qRound(geometry.left() * image.devicePixelRatio()),
                                  qRound(geometry.center().y() * image.devicePixelRatio()));
        require(image.toImage().pixelColor(pixel).rgb() == QColor::fromHsl((10001 * 137) % 360, 205, 115).rgb(),
                "Independent Qt peer caret did not paint at native source geometry");
        mark("merge-observed");
        wait([&] { return phase("undone"); }, "Independent Qt author did not Undo");
        wait([&] { return source() == undone && editor.peerCaret(10001) == 4; }, "Independent Qt local Undo did not reach peer");
        mark("undo-observed");
        wait([&] { return phase("redone"); }, "Independent Qt author did not Redo");
        wait([&] { return source() == merged && editor.peerCaret(10001) == 12; }, "Independent Qt local Redo did not reach peer");
        mark("redo-observed");
        wait([&] { return phase("first-closed"); }, "Independent Qt author did not confirm close");
        wait([&] { return source() == finalSource && !editor.peerCaret(10001); }, "Independent Qt final source or peer departure was lost");
        capture("second-final.png");
        room.close();
        wait([&] { return room.state() == State::Closed; }, "Independent Qt observer did not confirm close");
    }
    std::puts("Independent Qt process verified real-room edits, painted presence, local history and confirmed source.");
}
#endif

} // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    try {
        const auto args = app.arguments();
        if (args == QStringList{args.first(), QStringLiteral("--source-multiple-selections-only")}) {
            verifySourceSelectionGroup();
            verifySourceColumns();
            std::puts("Verified Qt Find selections, grouped input, CRLF history, and literal IME commit.");
            return 0;
        }
        if (args == QStringList{args.first(), QStringLiteral("--source-pairs-only")}) {
            verifySourcePairs();
            std::puts("Verified Qt delimiter typing, tracked closers, exact CRLF history, clipboard, and IME input.");
            return 0;
        }
        if (args == QStringList{args.first(), QStringLiteral("--completion-only")}) {
            verifyWorkspaceCompletion();
            verifyWorkspaceLinkedFields();
            verifyReviewedWorkspaceDraft();
            verifyReviewedDraftGroup();
            return 0;
        }
        if (args == QStringList{args.first(), QStringLiteral("--occurrences-only")}) {
            verifyWorkspaceOccurrences();
            return 0;
        }
        if (args == QStringList{args.first(), QStringLiteral("--inlays-only")}) {
            verifyWorkspaceInlayHints();
            return 0;
        }
        if (args == QStringList{args.first(), QStringLiteral("--minimap-only")}) {
            verifyWorkspaceMinimap();
            return 0;
        }
        if (args == QStringList{args.first(), QStringLiteral("--diagnostics-only")}) {
            verifyWorkspaceDiagnostics();
            return 0;
        }
        if (args == QStringList{args.first(), QStringLiteral("--navigation-only")}) {
            verifyWorkspaceNavigation();
            return 0;
        }
#ifdef HICK_EDITOR_QT_ROOMS
        if (args.size() == 5 && args.at(1) == QStringLiteral("--room-process")) {
            require(args.at(2) == QStringLiteral("first") || args.at(2) == QStringLiteral("second"), "Supply first or second as room actor");
            verifyRoomProcess(args.at(2) == QStringLiteral("first"), QUrl(args.at(3)), QDir(args.at(4)),
                              QFontDatabase::systemFont(QFontDatabase::FixedFont));
            return 0;
        }
#endif
        if (args == QStringList{args.first(), QStringLiteral("--unicode-window-only")}) {
            verifyUnicodeWindow();
            return 0;
        }
        if (args.size() == 6 && args.at(1) == QStringLiteral("--ime-room-client")) {
            require(QApplication::platformName() == QStringLiteral("xcb") && QDir().mkdir(args.at(3)), "Use private X11 and a fresh IME room directory.");
            app.setCursorFlashTime(0);
            return serviceImeClient(app, args.at(2), QDir(args.at(3)), QUrl(args.at(4)), args.at(5).toUInt());
        }
        if (args.size() == 4 && args.at(1) == QStringLiteral("--ime-client")) {
            require(QApplication::platformName() == QStringLiteral("xcb"), "Run the service IME witness on its private X11 display.");
            require(QDir().mkdir(args.at(3)), "Use a fresh service IME profile directory.");
            app.setCursorFlashTime(0);
            return serviceImeClient(app, args.at(2), QDir(args.at(3)));
        }
        if (args.size() == 3 && args.at(1) == QStringLiteral("--accessibility-only")) {
            require(QApplication::platformName() != QStringLiteral("offscreen"), "Mount Qt accessibility on a desktop.");
            require(QDir().mkdir(args.at(2)), "Use a fresh accessibility capture directory.");
            app.setCursorFlashTime(0);
            verifyAccessible(QDir(args.at(2)), QFontDatabase::systemFont(QFontDatabase::FixedFont));
            return 0;
        }
        if (args.size() == 4 && (args.at(1) == QStringLiteral("--benchmark") || args.at(1) == QStringLiteral("--benchmark-wheel"))) {
            require(QDir().mkdir(args.at(3)), "Use a fresh benchmark output directory.");
            benchmarkEditor(args.at(2), QDir(args.at(3)), args.at(1) == QStringLiteral("--benchmark-wheel"));
            return 0;
        }
        if (args.size() == 3 && args.at(1) == QStringLiteral("--find-only")) {
            QFile demo(args.at(2));
            require(demo.open(QIODevice::ReadOnly), "Could not read the .NET benchmark source.");
            verifyFind(demo.readAll());
#ifdef HICK_EDITOR_QT_COLLABORATION
            verifyReplicaReplaceAll();
#endif
            return 0;
        }
        if (args == QStringList{args.first(), QStringLiteral("--workspace-source-only")}) {
            verifyWorkspaceSource(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            return 0;
        }
        if (args == QStringList{args.first(), QStringLiteral("--key-undo-only")}) {
            verifyKeyUndoGroups();
#ifdef HICK_EDITOR_QT_COLLABORATION
            verifyReplicaKeyUndoGroups();
#endif
            return 0;
        }
        if (args == QStringList{args.first(), QStringLiteral("--composition-only")}) {
            verifyComposition(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            return 0;
        }
        if (args == QStringList{args.first(), QStringLiteral("--large-input-only")}) {
            verifyLargeInput(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            return 0;
        }
        if (args.size() == 3 && args.at(1) == QStringLiteral("--wrap-only")) {
            QFile demo(args.at(2));
            require(demo.open(QIODevice::ReadOnly), "Could not read the .NET benchmark source.");
            verifySoftWrap(demo.readAll(), QFontDatabase::systemFont(QFontDatabase::FixedFont));
            return 0;
        }
        if (args == QStringList{args.first(), QStringLiteral("--wrap-reuse-only")}) {
            verifyWrapReuse(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            return 0;
        }
        if (args == QStringList{args.first(), QStringLiteral("--code-context-only")}) {
            verifyCodeContext(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            return 0;
        }
#ifdef HICK_EDITOR_QT_ROOMS
        if (args.size() == 3 && args.at(1) == QStringLiteral("--saved-room-only")) {
            verifySavedRoom(QUrl(args.at(2)));
            return 0;
        }
        if (args.size() == 4 && args.at(1) == QStringLiteral("--room-only")) {
            verifyLiveRoom(QUrl(args.at(2)), args.at(3), QFontDatabase::systemFont(QFontDatabase::FixedFont));
            return 0;
        }
#endif
#ifdef HICK_EDITOR_QT_COLLABORATION
        if (args == QStringList{args.first(), QStringLiteral("--replicas-only")}) {
            verifyReplicas(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            return 0;
        }
#endif
        if (args == QStringList{args.first(), QStringLiteral("--styles-only")}) {
            verifySourceStyles(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            return 0;
        }
        if (args == QStringList{args.first(), QStringLiteral("--blocks-only")}) {
            verifySourceBlocks(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            verifyTableEdit(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            return 0;
        }
        if (args == QStringList{args.first(), QStringLiteral("--inline-viewport-only")}) {
            const auto font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
            verifyInlineViewport(font);
#ifdef HICK_EDITOR_QT_MARKDOWN
            verifyWrappedInlineEquation(font);
            verifyBidiInlineEquation(font);
#endif
            return 0;
        }
#ifdef HICK_EDITOR_QT_MARKDOWN
        if (args == QStringList{args.first(), QStringLiteral("--equations-only")}) {
            const auto font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
            const auto renderer = [](const QString& formula, QWidget* parent) { return new QLabel(formula, parent); };
            verifyMarkdownEquations(font, renderer);
            verifyMarkdownInlineEquations(font, renderer);
            verifyWrappedInlineEquation(font);
            verifyBidiInlineEquation(font);
            return 0;
        }
#ifdef HICK_EDITOR_QT_KATEX
        if (args.size() == 4 && args.at(1) == QStringLiteral("--katex-loading-only")) {
            const QDir output(args.at(3));
            require(!output.exists() && QDir().mkpath(output.path()), "Use a new KaTeX capture directory.");
            verifyKatexLoading(QFontDatabase::systemFont(QFontDatabase::FixedFont), args.at(2), output);
            return 0;
        }
        if (args.size() == 3 && args.at(1) == QStringLiteral("--equations-only")) {
            auto renderer = Editor::katexRenderer(args.at(2));
            const auto font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
            require(bool(renderer), "Use the directory containing local KaTeX assets.");
            verifyMarkdownEquations(font, std::move(renderer));
            verifyMarkdownInlineEquations(font, Editor::katexRenderer(args.at(2), true));
            verifyWrappedInlineEquation(font);
            verifyBidiInlineEquation(font);
            return 0;
        }
#endif
        if (args.size() == 3 && (args.at(1) == QStringLiteral("--opening-markdown-only") ||
                                args.at(1) == QStringLiteral("--dense-markdown-only"))) {
            verifyOpeningMarkdown(QFontDatabase::systemFont(QFontDatabase::FixedFont), args.at(2),
                                  args.at(1) == QStringLiteral("--dense-markdown-only"));
            return 0;
        }
        if (args == QStringList{args.first(), QStringLiteral("--markdown-only")}) {
            verifyMarkdownTables(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            return 0;
        }
#endif
        if (args == QStringList{args.first(), QStringLiteral("--horizontal-only")}) {
            const auto font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
            verifyHorizontalPan(font);
            verifyHorizontalDrag(font);
            return 0;
        }
        if (args.size() == 3 && args.at(1) == QStringLiteral("--native-parity-only")) {
            require(QApplication::platformName() != QStringLiteral("offscreen"),
                    "Use a mounted desktop for the Qt native pixel comparison.");
            require(QDir().mkdir(args.at(2)), "Create each capture in a new output directory.");
            app.setCursorFlashTime(0);
            verifyReplay(QDir(args.at(2)), QFontDatabase::systemFont(QFontDatabase::FixedFont));
            return 0;
        }
        require(args.size() == 3, "Usage: hick-editor-qt-verify BLAZOR_README NEW_OUTPUT_DIRECTORY");
        require(QDir().mkdir(args.at(2)), "Create each capture in a new output directory.");
        const QDir output(args.at(2));
        QFile demo(args.at(1));
        require(demo.open(QIODevice::ReadOnly), "The Blazor fixture could not be read.");
        const auto font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        app.setCursorFlashTime(0);
        if (QApplication::platformName() == QStringLiteral("offscreen")) {
            verifyDocumentSelection(font);
            verifyKeyboardSelection(font);
            verifyDragSelection(font);
            return 0;
        }
        verifyReplay(output, font);
        verifyCrlf(font);
        verifyLongLine(font);
        verifyHorizontalPan(font);
        verifyHorizontalDrag(font);
        verifyLarge(demo.readAll(), output, font);
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
