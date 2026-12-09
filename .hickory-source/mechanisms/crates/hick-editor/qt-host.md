<qthost:doc xmlns:qthost="http://www.hickorydocs.com/1.0">
# Embed the Rust editor as a Qt Widget

For maintainers mounting a C++ editor in Qt or KDE. Rust owns the source
and the native Qt control supplies editing, selection and pointer behavior
for the active source window. The parent application mounts the editor
as a QWidget.

## Compose an embeddable widget

Expose a QWidget and retain the Rust buffer and snapshot with RAII. The Qt
document can be discarded and reloaded without releasing the Rust source or
the selection's absolute source offsets.

<qthost:copy id="editor-qt-widget-interface">
#pragma once

#include "hick_editor.h"

#include <QByteArray>
#include <QCache>
#include <QFont>
#include <cstdint>
#include <functional>
#include <QHash>
#include <QKeySequence>
#include <QPlainTextEdit>
#include <QPointer>
#include <QString>
#include <QTextCharFormat>
#include <QTextOption>
#include <QTimer>
#include <QWidget>
#include <QJsonArray>
#include <QJsonValue>

#include <memory>
#include <optional>
#include <variant>
#include <utility>
#include <vector>
#ifdef HICK_EDITOR_QT_ROOMS
#include <QElapsedTimer>
#include <QQueue>
#include <QUrl>
class QWebSocket;
#endif

class QJsonObject;
class QKeyEvent;
class QScrollBar;

namespace hick_editor {

class Editor final : public QWidget {
public:
    struct Selection {
        std::size_t anchor;
        std::size_t caret;
        bool beforeWrap = false;
    };

    using SourceSnapshot = std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)>;
    struct SourceReplacement { HickEditorRange range; QString text; };
    struct WorkspaceLinkedField : HickEditorLinkedFieldV2 {
        QJsonValue transform;
        bool scopeExit = false;
        bool editable() const { return transform.isNull() && !scopeExit; }
    };
    static std::optional<std::vector<WorkspaceLinkedField>> readLinkedFields(const QJsonArray& fields);
    struct WorkspaceEdit {
        SourceSnapshot base;
        SourceSnapshot result;
        HickEditorRange replaced;
        QString inserted;
        std::vector<SourceReplacement> batch{};
        std::size_t caret = 0;
        bool keyboard = false;
    };
    bool onWorkspaceEdit(std::function<void(WorkspaceEdit)> notify);
    void setSourcePairPath(const QString& path);
    bool synchronizeWorkspaceSource(const HickEditorSnapshot* expected, const QByteArray& utf8, Selection selection);
    struct WorkspaceCaret { std::size_t offset; QRect rect; bool linked = false; std::size_t anchor = 0; };
    std::optional<WorkspaceCaret> workspaceCaret(bool includeLinked = false) const;
    std::optional<WorkspaceCaret> workspacePointerHover(const QPoint& viewportPoint) const;
    QString workspaceDiagnosticText(std::size_t offset) const;
    struct Occurrence { HickEditorRange range; int kind; };
    bool setWorkspaceOccurrences(const HickEditorSnapshot* source, std::size_t caret, std::vector<Occurrence> marks);
    bool setWorkspaceDelimiters(const HickEditorSnapshot* source, std::size_t caret, std::vector<Occurrence> marks);
    void clearWorkspaceCaretMarks();
    std::optional<std::size_t> workspaceOccurrence(bool forward) const;
    bool moveToWorkspaceOccurrence(bool forward);
    bool completeWorkspaceSource(const HickEditorSnapshot* expected, std::size_t caret,
        const std::vector<SourceReplacement>& edits, std::size_t selected,
        const std::vector<WorkspaceLinkedField>& fields = {});
    QByteArray workspaceLinkedCompletion() const;
    bool continueWorkspaceCompletion(const HickEditorSnapshot* expected, Selection before,
        const std::vector<SourceReplacement>& edits, std::size_t caret,
        const std::vector<WorkspaceLinkedField>& fields, const QJsonObject& metadata);
    bool applyReviewedWorkspaceSource(const HickEditorSnapshot* expected, Selection selection,
        const std::vector<SourceReplacement>& edits, Selection after);
    std::function<void()> prepareReviewedDraft(const HickEditorSnapshot* expected, Selection selection,
        const std::vector<SourceReplacement>& edits, Selection after);

    struct SourceStyle {
        HickEditorRange range;
        QTextCharFormat format;
    };
    class SourceStyles {
        friend class Editor;
        SourceSnapshot source_{nullptr, hick_editor_release};
        std::vector<SourceStyle> spans_;
    };
    SourceSnapshot captureSource() const;
    static std::shared_ptr<const SourceStyles> prepareStyles(SourceSnapshot source, std::vector<SourceStyle> spans);
    bool setSourceStyles(std::shared_ptr<const SourceStyles> styles);
    bool setSemanticStyles(std::shared_ptr<const SourceStyles> styles);
    struct InlayHint { std::size_t end; QString label; };
    bool setInlayHints(const HickEditorSnapshot* source, std::vector<InlayHint> hints);
    struct Diagnostic { HickEditorRange range; int severity; QString message; };
    bool setFileReferences(const HickEditorSnapshot* source, std::vector<HickEditorRange> ranges);
    bool fileReferenceAt(std::size_t offset) const;
    bool setDiagnostics(const HickEditorSnapshot* source, std::vector<Diagnostic> diagnostics);
    struct SourceBlock {
        std::size_t firstLine;
        std::size_t endLine;
        QString id;
        std::function<QWidget*(QWidget*)> makePreview;
        bool interactive = false;
        std::optional<HickEditorRange> inlineRange = std::nullopt;
    };
    bool setSourceBlocks(const HickEditorSnapshot* source, std::vector<SourceBlock> blocks);
    bool replaceSource(const HickEditorSnapshot* source, HickEditorRange range, const QString& replacement);
#ifdef HICK_EDITOR_QT_MARKDOWN
    using EquationRenderer = std::function<QWidget*(const QString&, QWidget*)>;
    void setMarkdownTablesEnabled(bool enabled);
    void setMarkdownProseFont(const QFont& prose, const QFont& code);
    void setMarkdownEquationRenderer(EquationRenderer renderer, EquationRenderer inlineRenderer = {});
#ifdef HICK_EDITOR_QT_KATEX
    static EquationRenderer katexRenderer(const QString& directory, bool inlineEquation = false);
#endif
#endif

    explicit Editor(const QByteArray& utf8, QWidget* parent = nullptr);
    // The owning handle can be prepared without touching Qt widgets.
    using PreparedSource = std::unique_ptr<HickEditorBuffer, decltype(&hick_editor_close)>;
    static PreparedSource prepareSource(const QByteArray& utf8);
    explicit Editor(PreparedSource source, QWidget* parent = nullptr);
#ifdef HICK_EDITOR_QT_COLLABORATION
    enum class ReplicaUpdate { Applied, Unchanged, Busy, Refused };
    explicit Editor(std::uint32_t actor, QWidget* parent = nullptr);
    Editor(std::uint32_t actor, const QByteArray& savedUtf8, QWidget* parent = nullptr);
    Editor(std::uint32_t actor, PreparedSource saved, QWidget* parent = nullptr);
    void onLocalUpdate(std::function<void(QByteArray)> notify);
    void onReplicaSourceEdits(std::function<void(std::vector<SourceReplacement>)> notify);
    std::optional<QByteArray> stateVector() const;
    std::optional<QByteArray> updateSince(const QByteArray& vector) const;
    ReplicaUpdate applyReplicaUpdate(const QByteArray& update);
    std::optional<std::size_t> peerCaret(std::uint32_t actor) const;
#endif
    ~Editor() override;

    QPlainTextEdit* textControl() const;
    enum class SoftWrap { Off, Prose, Code };
    bool setSoftWrap(SoftWrap policy);
    QScrollBar* documentScrollBar() const;
    QScrollBar* longLineScrollBar() const;
    std::size_t lineCount() const;
    std::optional<QString> readLine(std::size_t line) const;
    Selection sourceSelection() const;
    bool selectSourceRectangle();
    bool addSourceCursor(int direction);
    struct WorkspaceView {
        Selection selection;
        int top;
        std::size_t origin;
        int horizontal;
        int column;
        std::size_t firstVisible = 0;
        std::size_t lastVisible = 0;
    };
    std::optional<WorkspaceView> workspaceView() const;
    bool scrollWorkspaceMinimap(const HickEditorSnapshot* source, std::size_t line, bool end = false);
    bool revealWorkspaceSelection(const HickEditorSnapshot* source, Selection selected,
                                  std::optional<WorkspaceView> viewport = std::nullopt);
    bool reveal(std::size_t offset);
    void openFind();
    void selectAll();
    bool canUndo() const;
    bool canRedo() const;
    bool undo();
    bool redo();

protected:
    bool eventFilter(QObject* target, QEvent* event) override;

private:
    class TextControl;
    class StyleHighlighter;
    class FindPanel;
    using Buffer = PreparedSource;

    struct Edit {
        std::size_t start;
        QString removed;
        QString inserted;
        Selection before;
        Selection after;
    };
    struct LinkedState {
        std::vector<WorkspaceLinkedField> fields;
        std::size_t active;
        QJsonArray scopes;
        QJsonObject metadata(std::size_t anchor) const;
    };
    using Linked = std::shared_ptr<const LinkedState>;
    bool validateLinked(const LinkedState& state, const QByteArray& bytes = {}, std::size_t count = 0) const;
    struct SelectionGroup {
        std::vector<Selection> ranges;
        std::size_t primary = 0;
        std::optional<std::size_t> goalColumn;
    };
    struct BatchEdit {
        std::vector<SourceReplacement> forward;
        std::vector<SourceReplacement> inverse;
        Selection before;
        Selection after;
        Linked linkedBefore{}, linkedAfter{};
        std::optional<SelectionGroup> groupBefore{}, groupAfter{};
    };
    using HistoryEdit = std::variant<Edit, BatchEdit>;

    struct Window {
        int first = 0;
        int last = 0;
        std::size_t start = 0;
        QString text;
        std::vector<qsizetype> removedCr;
        bool clippedCrlf = false;
        struct Seam { qsizetype raw, begin, end; };
        std::vector<Seam> seams;

        std::size_t source(qsizetype local) const;
        std::size_t rawSource(qsizetype raw) const;
        std::optional<int> local(std::size_t offset, bool beforeSeam = false) const;
        const Seam* seam(qsizetype local) const;
    };

    std::optional<QString> read(HickEditorRange units) const;
    void mount();
    Window readWindow(int first, int last, std::size_t start) const;
    void projectSoftWrap(Window& window);
    void prepareCodeWrapIndex();
    QString nativeWindowText() const;
    bool editWrapBoundary(QKeyEvent& key);
    bool moveToLongLineEdge(bool end, bool extend);
    bool extendVertically(bool down);
    int visibleRows() const;
    Selection selection() const;
    void projectSelection(Selection selected);
    bool commandEnabled(QKeySequence::StandardKey key) const;
    bool runCommand(QKeySequence::StandardKey key);
    bool replaceSelectedText(QString replacement, bool cut = false);
    bool selectionGroupAvailable() const;
    bool selectSourceMatches(const HickEditorSnapshot* source, const std::vector<HickEditorRange>& ranges);
    void showSourceSelections(SelectionGroup group);
    std::optional<std::size_t> offsetAtSourceColumn(std::size_t line, std::size_t column) const;
    void clearSourceSelections();
    bool editSourceSelections(const QString& replacement, int direction = 0);
    bool editSourceSelectionKey(const QKeyEvent& key);
    std::optional<HickEditorRange> adjacentGrapheme(std::size_t caret, int direction) const;
    std::optional<SelectionGroup> sourceSelections_;
    struct KeyEditRun {
        bool insertion;
        std::size_t start;
        std::size_t units;
    };
    void record(Edit edit, bool joinPrevious = false);
    void appendHistory(HistoryEdit edit);
    void install(int top, Selection selection, bool force = false, bool followCaret = false,
                 std::optional<std::size_t> reading = std::nullopt);
    void refreshViewport(std::optional<std::size_t> reading = std::nullopt);
    void finishCompositionViewport();
    void resizeRange();
    int horizontalColumns() const;
    std::size_t horizontalBudget() const;
    void configureHorizontal(int top, Selection selected, bool followCaret);
    void panHorizontal(int column, Selection selected);
    void revealParkedSelection();
    void installNearSelection(Selection selected);
    void queueWindowRepair(Selection selected, bool followCaret = false);
    void commit(int offset, int removed, int added);
    bool replace(HickEditorRange range, const QString& replacement, bool joinPrevious = false);
    bool replaceAll(const HickEditorSnapshot* source, const std::vector<HickEditorRange>& ranges, const QString& text);
    bool splitsCrlf(std::size_t offset) const;
    bool writeBatch(const std::vector<SourceReplacement>& edits, Selection& selected,
        const Linked& prepared = {}, QChar typed = {});
    bool applyWorkspaceBatch(const std::vector<SourceReplacement>& edits, Selection after,
        const std::vector<WorkspaceLinkedField>& fields, const Linked& supplied = {}, QChar typed = {});
    bool pairWorkspaceKey(const QKeyEvent& key);
    void mapSourcePairs(HickEditorRange edit, std::size_t inserted);
    std::optional<BatchEdit> prepareWorkspaceBatch(const std::vector<SourceReplacement>& edits, Selection after,
        const std::vector<WorkspaceLinkedField>& fields, const Linked& supplied = {}) const;
    static std::optional<QByteArray> packWorkspaceBatch(const std::vector<SourceReplacement>& edits);
    bool linkedContains(HickEditorRange range) const;
    bool linkedKey(const QKeyEvent& event, bool pressed);
    bool editLinked(HickEditorRange range, const QString& text, Selection before, bool deferProjection);
    Linked linked_;
    bool replay(bool backward);
    void refreshStyles();
    void refreshCaretMarks();
    void scheduleBlocks();
    void refreshBlocks();
    void clearBlocks(bool reflow = false);
#ifdef HICK_EDITOR_QT_MARKDOWN
    void scheduleMarkdownTables();
    void parseMarkdownTables();
    void startMarkdownReading(bool opening);
#endif

    Buffer buffer_{nullptr, hick_editor_close};
#ifdef HICK_EDITOR_QT_COLLABORATION
    friend class EditorRoom;
    using Replica = std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)>;
    bool admitSavedPreview();
    static void collectReplicaEdit(void* context, HickEditorRange range, const std::uint8_t* text, std::size_t length);
    void publishReplicaSourceEdits(std::vector<SourceReplacement> edits);
    ReplicaUpdate applyReplicaChange(const std::function<ReplicaUpdate()>& change);
    void publishReplicaPacket(QByteArray packet);
    Replica replica_{nullptr, hick_editor_replica_close};
    struct RelativeSelection { QByteArray anchor, caret; bool beforeWrap; };
    struct CompositionHistory { RelativeSelection before, after; };
    std::optional<RelativeSelection> relativeSelection(Selection selected) const;
    std::optional<RelativeSelection> compositionBefore_;
    QHash<quint64, CompositionHistory> compositionHistory_;
    std::uint32_t actor_ = 0;
    QHash<std::uint32_t, QByteArray> peerCarets_;
    std::function<void(QByteArray)> localUpdate_;
    std::function<void(std::vector<SourceReplacement>)> replicaSourceEdits_;
    std::size_t replicaSourceEpoch_ = 0;
    std::function<void()> localSelectionChanged_;
    bool replicaEdited_ = false;
#endif
    SourceSnapshot snapshot_{nullptr, hick_editor_release};
    FindPanel* find_ = nullptr;
    std::function<void(WorkspaceEdit)> workspaceEdit_;
    std::size_t workspaceGeneration_ = 0;
    QByteArray sourcePairPath_;
    std::vector<HickEditorSourcePair> sourcePairs_;
    std::shared_ptr<const SourceStyles> sourceStyles_;
    std::shared_ptr<const SourceStyles> semanticStyles_;
    SourceSnapshot inlaySource_{nullptr, hick_editor_release};
    std::vector<InlayHint> inlayHints_;
    SourceSnapshot fileReferenceSource_{nullptr, hick_editor_release};
    std::vector<HickEditorRange> fileReferences_;
    SourceSnapshot diagnosticSource_{nullptr, hick_editor_release};
    std::vector<Diagnostic> diagnostics_;
    bool styleRefreshPending_ = false;
    SourceSnapshot occurrenceSource_{nullptr, hick_editor_release};
    std::vector<Occurrence> occurrences_;
    std::vector<Occurrence> delimiters_;
    std::size_t occurrenceCaret_ = 0;
    std::unique_ptr<StyleHighlighter> highlighter_;
    std::optional<QFont> proseFont_;
    QFont literalFont_;
    SourceSnapshot typographySource_{nullptr, hick_editor_release};
    std::vector<HickEditorRange> literalRanges_;
    struct ProjectedBlock {
        SourceBlock source;
        HickEditorRange range;
        std::size_t lastStart;
    };
    struct BlockProjection {
        std::vector<ProjectedBlock> entries;
        bool hasInline = false;
        std::vector<HickEditorRange> literals;
    };
    static std::optional<BlockProjection> projectSourceBlocks(const HickEditorSnapshot* source,
                                                              std::vector<SourceBlock> blocks);
    void installSourceBlocks(BlockProjection projection);
    SourceSnapshot blockSource_{nullptr, hick_editor_release};
    std::vector<ProjectedBlock> blocks_;
    QHash<QString, QPointer<QWidget>> blockViews_;
    std::size_t blocksGeneration_ = 0;
    bool blocksQueued_ = false;
    bool hasInlineBlocks_ = false;
#ifdef HICK_EDITOR_QT_MARKDOWN
    QTimer* markdownTimer_ = nullptr;
    bool markdownEnabled_ = false;
    bool markdownOpeningRequested_ = false;
    bool markdownExactRequested_ = false;
    bool markdownOpeningPending_ = false;
    bool markdownExactPending_ = false;
    EquationRenderer equationRenderer_;
    EquationRenderer inlineEquationRenderer_;
    std::size_t markdownConfiguration_ = 0;
#endif
    TextControl* control_ = nullptr;
    QScrollBar* scroll_ = nullptr;
    QScrollBar* longScroll_ = nullptr;
    std::optional<int> horizontalRow_;
    SoftWrap softWrap_ = SoftWrap::Off;
    struct WrapSettings {
        QFont font;
        QTextOption option;
        std::uint32_t width, indent;
        int dpiX, dpiY;
        qreal scale;
        SoftWrap policy;
        bool operator==(const WrapSettings& other) const;
    };
    struct RowBreaks {
        struct Break { qsizetype offset; bool indent; };
        QString projection;
        std::vector<int> inlineOffsets;
        std::vector<Break> breaks;
    };
    mutable std::optional<WrapSettings> wrapSettings_;
    mutable QCache<QString, RowBreaks> measuredWraps_{192 * 1024};
    using CodeWrapIndex = std::shared_ptr<HickEditorCodeWrapIndex>;
    std::shared_ptr<HickEditorSnapshot> codeWrapSource_;
    CodeWrapIndex codeWrapIndex_;
    bool codeWrapPending_ = false;
    QCache<std::size_t, RowBreaks> contextualWraps_{192 * 1024};
    Window window_;
    std::optional<Selection> parked_;
    std::optional<Selection> beforeEdit_;
    std::optional<Selection> repairSelection_;
    std::size_t windowGeneration_ = 0;
    std::optional<int> selectionGoalX_;
    std::vector<HistoryEdit> history_;
    std::size_t historyPosition_ = 0;
    std::optional<KeyEditRun> keyEditRun_;
    bool nativeKeyEdit_ = false;
    bool installing_ = false;
    bool resizeQueued_ = false;
    bool resizeDeferred_ = false;
    std::optional<int> deferredHorizontal_;
};

#ifdef HICK_EDITOR_QT_ROOMS
class EditorRoom final : public QObject {
public:
    enum class State { Connecting, Synced, Offline, Closing, CloseUnconfirmed, Failed, Closed };
    EditorRoom(Editor& editor, QUrl address, QObject* parent = nullptr);
    ~EditorRoom() override;
    State state() const { return state_; }
    void onStateChanged(std::function<void(State)> notify);
    void onAdmissionRequested(std::function<void(int)> request);
    void decideAdmission(int ticket, bool allow);
    void resume();
    void suspend();
    void close();

private:
    struct Message { int kind; QByteArray data; };
    void connectSocket();
    void retireSocket();
    void finishClose();
    void unconfirmedClose();
    void disconnected(QWebSocket* socket);
    void send(int kind, const QByteArray& data);
    void receive(const QByteArray& frame);
    void receivePresence(QByteArrayView data);
    void sendPresence(bool departing = false, bool force = false);
    void schedulePresence();
    void refreshPresence();
    void drain();
    void admit();
    void transition(State state);
    void fail();

    QPointer<Editor> editor_;
    QUrl address_;
    QPointer<QWebSocket> socket_;
    QQueue<Message> pending_;
    qsizetype pendingSize_ = 0;
    QTimer reconnect_, admissionDeadline_, probe_, pongDeadline_, drainTimer_, closeDeadline_;
    QTimer presenceUpdate_, presenceLease_;
    QElapsedTimer presenceTime_;
    struct Presence { std::uint32_t clock; qint64 lastSeen; };
    QHash<std::uint32_t, Presence> peerPresence_;
    QByteArray publishedCaret_;
    std::uint32_t presenceClock_ = 0;
    qint64 lastPresence_ = 0;
    std::optional<QByteArray> serverVector_;
    QByteArray pingToken_;
    quint64 pingSequence_ = 0;
    std::function<void(State)> changed_;
    std::function<void(int)> requestAdmission_;
    int admissionTicket_ = 0;
    bool admissionPending_ = false;
    bool admitted_ = false;
    State state_ = State::Offline;
    bool suspended_ = true;
};
#endif

} // namespace hick_editor
</qthost:copy>

## Translate native Qt edits without flattening the source

Qt reports the changed positions in UTF-16. Prefer its reported span so
editing repeated text keeps the actual source location. If Qt reports a
broader document change, compare the old and new bounded text and keep
both endpoints on Unicode scalar boundaries.

An active completion field sends committed input to Rust before publishing
the edit. Rust returns the replacements and their new source ranges. Qt
projects every mirror together and records the field selection with the
batch. Uncommitted input stays in the native control.

Occurrence marks use QTextEdit extra selections bound to the retained
source and caret. Qt paints them over the projected text and keeps the
actual selection, syntax formatting and history intact.

<qthost:copy id="editor-qt-edit-span">
#include "rust_editor.hpp"

#include <QEvent>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QFontMetrics>
#include <QFrame>
#include <QFutureWatcher>
#include <QGlyphRun>
#include <QTextBoundaryFinder>
#include <QTextLayout>
#include <QGridLayout>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPromise>
#include <QPushButton>
#include <QRegularExpression>
#include <QScopedValueRollback>
#include <QScrollBar>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSet>
#include <QStringConverter>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QThreadPool>
#include <QVBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#ifdef HICK_EDITOR_QT_MARKDOWN
#include <QTableWidget>
#include <QHeaderView>
#endif
#ifdef HICK_EDITOR_QT_KATEX
#include <QDir>
#include <QFileInfo>
#include <QUrl>
#include <QWebEnginePage>
#include <QWebEngineSettings>
#include <QWebEngineView>
#endif
#include <QTextCursor>
#include <QToolTip>
#include <QTextDocument>
#include <QTimer>
#include <QWheelEvent>
#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <utility>

namespace hick_editor {

namespace {
constexpr int overscan = 24;
constexpr std::size_t windowLimit = 32'768;
std::optional<QString> readSnapshot(const HickEditorSnapshot* source, HickEditorRange range) {
    HickEditorRange bytes{};
    if (hick_editor_utf8_range(source, range.start, range.end, &bytes) != HICK_EDITOR_OK) return std::nullopt;
    QByteArray data(qsizetype(bytes.end - bytes.start), Qt::Uninitialized);
    if (hick_editor_read_utf8(source, bytes.start, bytes.end,
                             reinterpret_cast<uint8_t*>(data.data()), data.size()) != HICK_EDITOR_OK) return std::nullopt;
    QStringDecoder decoder(QStringDecoder::Utf8, QStringDecoder::Flag::ConvertInitialBom);
    const QString text = decoder(data);
    return text;
}

using FindResult = std::optional<HickEditorRange>;

FindResult findLiteral(const HickEditorSnapshot* source, const QString& query, std::size_t origin,
                       bool backward, Qt::CaseSensitivity matchCase, const QPromise<FindResult>& promise) {
    const auto length = hick_editor_utf16_length(source);
    const auto width = std::size_t(query.size());
    if (width == 0 || width > length || origin > length) return {};
    const auto needle = query.toUtf8();
    const bool insensitive = matchCase == Qt::CaseInsensitive;
    // The lookahead visits overlapping candidates and keeps the matched UTF-16 span.
    const auto folded = insensitive
        ? QRegularExpression(QStringLiteral("(?=(") + QRegularExpression::escape(query) + QStringLiteral("))"),
                             QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption)
        : QRegularExpression();
    const auto scalarFloor = [source](std::size_t point) {
        HickEditorRange bytes{};
        return hick_editor_utf8_range(source, point, point, &bytes) == HICK_EDITOR_OK ? point : point - 1;
    };
    const auto scan = [&](std::size_t from, std::size_t to, std::size_t limit) -> FindResult {
        auto edge = backward ? to : from;
        while (!promise.isCanceled() && (backward ? edge > from : edge < to)) {
            constexpr std::size_t size = 65'536;
            const auto first = backward ? scalarFloor(edge - std::min(size, edge - from)) : edge;
            const auto last = backward ? edge : scalarFloor(edge + std::min(size, to - edge));
            const auto lookahead = (insensitive ? 2 * width : width) - 1;
            const auto end = scalarFloor(last + std::min(lookahead, limit - last));
            if (!backward && !insensitive) {
                FindResult result;
                hick_editor_visit_literal_utf16(source, first, end,
                    reinterpret_cast<const uint8_t*>(needle.constData()), needle.size(), &result,
                    [](void* context, HickEditorRange match) {
                        *static_cast<FindResult*>(context) = match;
                        return false;
                    });
                if (result && result->start < last) return result;
            } else if (const auto text = readSnapshot(source, {first, end})) {
                if (insensitive) {
                    FindResult result;
                    auto matches = folded.globalMatch(*text);
                    while (matches.hasNext() && !promise.isCanceled()) {
                        const auto match = matches.next();
                        const auto start = first + std::size_t(match.capturedStart(1));
                        if (start >= last) break;
                        result = HickEditorRange{start, first + std::size_t(match.capturedEnd(1))};
                        if (!backward) return result;
                    }
                    if (result) return result;
                } else if (const auto offset = text->lastIndexOf(query, qsizetype(last - first - 1)); offset >= 0) {
                    const auto start = first + std::size_t(offset);
                    return HickEditorRange{start, start + width};
                }
            }
            edge = backward ? first : last;
        }
        return {};
    };
    origin = scalarFloor(origin);
    if (backward) {
        if (auto result = scan(0, origin, origin)) return result;
        return scan(0, length, length);
    }
    if (auto result = scan(origin, length, length)) return result;
    return scan(0, origin, length);
}
constexpr std::size_t replaceLimit = 10'000;
constexpr std::size_t selectionLimit = 256;

struct ReplaceMatches {
    std::vector<HickEditorRange> ranges;
    bool excess = false;
};

ReplaceMatches allLiteralMatches(const HickEditorSnapshot* source, const QString& query, bool matchCase,
                                 const QPromise<ReplaceMatches>& promise, std::size_t limit = replaceLimit) {
    constexpr std::size_t window = 65'536;
    const auto length = hick_editor_utf16_length(source);
    const auto width = std::size_t(query.size());
    const auto needle = query.toUtf8();
    const QRegularExpression folded(QRegularExpression::escape(query),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    const auto isBoundary = [source](std::size_t edge) {
        std::size_t line = 0;
        return hick_editor_line_at(source, edge, &line) == HICK_EDITOR_OK;
    };
    ReplaceMatches result;
    for (std::size_t start = 0; start < length && !result.excess && !promise.isCanceled();) {
        auto cut = start + std::min(window, length - start);
        if (!isBoundary(cut)) --cut;
        auto end = cut + std::min((matchCase ? width : 2 * width) - 1, length - cut);
        if (!isBoundary(end)) --end;
        struct Collector {
            ReplaceMatches& result;
            const QPromise<ReplaceMatches>& promise;
            std::size_t cut;
            std::size_t limit;
            bool add(HickEditorRange range) const {
                if (range.start >= cut || promise.isCanceled()) return false;
                if (result.ranges.size() == limit) {
                    result.excess = true;
                    return false;
                }
                result.ranges.push_back(range);
                return true;
            }
        } collector{result, promise, cut, limit};

        if (matchCase) {
            hick_editor_visit_literal_utf16(source, start, end,
                reinterpret_cast<const uint8_t*>(needle.constData()), needle.size(), &collector,
                [](void* context, HickEditorRange range) { return static_cast<Collector*>(context)->add(range); });
        } else if (const auto text = readSnapshot(source, {start, end})) {
            auto matches = folded.globalMatch(*text);
            while (matches.hasNext()) {
                const auto match = matches.next();
                if (!collector.add({start + std::size_t(match.capturedStart()), start + std::size_t(match.capturedEnd())})) break;
            }
        }
        start = result.ranges.empty() ? cut : std::max(cut, result.ranges.back().end);
    }
    return result;
}

struct Command {
    const char* objectName;
    QKeySequence::StandardKey key;
};
constexpr Command commands[]{
    {"edit-undo", QKeySequence::Undo},
    {"edit-redo", QKeySequence::Redo},
    {"edit-select-all", QKeySequence::SelectAll},
    {"edit-copy", QKeySequence::Copy},
    {"edit-cut", QKeySequence::Cut},
    {"edit-paste", QKeySequence::Paste},
    {"edit-delete", QKeySequence::Delete},
};

std::size_t units(int offset) {
    return static_cast<std::size_t>(offset);
}

bool splitsPair(const QString& text, qsizetype i) {
    return i > 0 && i < text.size() && text.at(i - 1).isHighSurrogate()
        && text.at(i).isLowSurrogate();
}

struct Delta {
    qsizetype start;
    qsizetype end;
    QString text;
};

Delta differentSpan(const QString& prior, const QString& next,
                    int offset, int removed, int added) {
    const auto oldEnd = qsizetype(offset) + removed;
    const auto newEnd = qsizetype(offset) + added;
    if (offset >= 0 && removed >= 0 && added >= 0
        && oldEnd <= prior.size() && newEnd <= next.size()
        && prior.first(offset) == next.first(offset)
        && prior.sliced(oldEnd) == next.sliced(newEnd)
        && !splitsPair(prior, offset) && !splitsPair(next, offset)
        && !splitsPair(prior, oldEnd) && !splitsPair(next, newEnd)) {
        return {offset, oldEnd, next.mid(offset, added)};
    }

    qsizetype start = 0;
    const auto shared = std::min(prior.size(), next.size());
    while (start < shared && prior.at(start) == next.at(start)) ++start;
    if (splitsPair(prior, start) || splitsPair(next, start)) --start;
    qsizetype suffix = 0;
    while (suffix < shared - start
           && prior.at(prior.size() - suffix - 1) == next.at(next.size() - suffix - 1)) {
        ++suffix;
    }
    if (splitsPair(prior, prior.size() - suffix) || splitsPair(next, next.size() - suffix)) --suffix;
    return {start, prior.size() - suffix, next.mid(start, next.size() - start - suffix)};
}
} // namespace

</qthost:copy>

Mount a QPlainTextEdit beside a document-wide native scroll bar. Qt still
owns keyboard editing inside its window. The Rust shared library supplies
snapshot lifetimes, line positions and the requested text.

Find floats above the text control and uses Qt's standard shortcuts. Retain
one snapshot on the search worker and scan windows with lookahead for a
match across a boundary. Rust searches forward exact literals. Qt matches
escaped case-insensitive literals, including a supplementary scalar beside a
case change, and takes the rightmost occurrence for Previous.
Discard results after a changed selection, query or source revision. A
visible match can be replaced through the ordinary guarded source edit.
Replace All scans nonoverlapping matches on a retained snapshot and refuses
to use a partial result above 10,000 matches. It publishes one sparse Rust
batch with inverse ranges for native Undo. Workspace notifications carry one
revision for the batch. Live rooms emit one Yrs update and mirror its source
ranges from right to left, so each offset remains valid during delivery.

The Qt syntax highlighter applies source styles without editing the native
document. A worker can validate ordered, disjoint spans against an owned
Rust snapshot. The UI attaches them only while that exact revision is
current, then looks up the spans that intersect each mounted block.
Refresh the formats when a source window moves, even if its text is repeated
and Qt can reuse the blocks already on screen.

Block previews are small native widgets clipped to the authored source rows.
Keep the text in the Qt document so cursor movement and pointer hit testing can
reveal the original block. Mount previews on demand for the viewport. Treat
their IDs as stable for the attached revision and retire stale windows before
source edits can display the old view.

Use an interactive preview for native controls that accept their own input.
A workspace stays responsible for file identity, permission, and saving.
The single-user host can supply a new source against a retained revision, and
receives accepted local replacements and history changes as UTF-16 ranges
with retained before and after snapshots. The callback runs after Qt finishes
the edit event. It does not copy the full document. Replacing the source
retires its old history and queued edit notifications, and rejects a selection splitting an
emoji or CRLF before changing the editor. Replica hosts exchange Yrs updates.

Bind every write to the snapshot that supplied its source offsets. A source
replacement follows the same local history and collaboration path as a
keyboard edit, and a view never inherits permission from a stale projection.

Inline previews occupy disjoint UTF-16 spans within a logical source row.
Use Qt's glyph bounds to place each preview inside one visual row, including
right-to-left rows. A logically contiguous source range can split in visual
order. Keep it literal if an overlay would cover glyphs outside the range.
Selection, clipboard and edits continue to use the authored bytes. When source changes, retire the preview before the Markdown
worker supplies ranges for the new revision. In prose mode, reflow when the
ranges arrive. The wrap search sees one object in place of each formula,
but the measured width and selected offsets come from the original Qt line.
This lets a formula move as a unit while keeping its literal text editable.

For Markdown, a bounded worker publishes the opening reading before the
exact scan. A new edit can start another opening reading while the old
exact scan finishes on its retained snapshot. Each editor keeps at most
one request in flight for each stage. The opening pool stays available
even if the global pool is busy with exact scans. Only the full reading returns
cell write ranges. The opening widgets use distinct keys so a parked table
upgrades to the exact edit delegates when the full reading arrives.
Prepare and validate each reading's source spans on its worker against the
retained snapshot. The view checks source and renderer configuration for
each delivery, then adopts the prepared index and mounts visible widgets.
When an authored row spans several display lines, use QTextLayout's visible
line extents to look up the corresponding source offsets. Geometry checks
still decide which glyphs a preview can cover, including in bidirectional
text.
Mounting plain text, scrolling, and selecting never wait for either parse.

Markdown tables occupy the existing source-row rectangle. Native default row
heights can exceed that allocation and clip the last body row, even in a small
table. Size the column heading from its native font plus padding instead of a
large style default. Let the vertical header distribute the available viewport height across
body rows, retaining a minimum based on the native font. If furniture such as a
horizontal scrollbar leaves too little room for every row, pixel scrolling must
still reveal the final row fully. For an allocation too short even for one
readable row and the required native furniture, hide the table wrapper to reveal
literal source. The existing wrapper can return on a wider allocation. Tables
opt into this check through QWidget's heightForWidth; unrelated preview factories
keep their existing behavior. Recheck when native column widths or scrollbar
ranges change as well as on editor resize. Neither case enlarges the source
block or moves neighboring source lines.

Install the base font immediately. The exact Markdown worker provides the
code runs with the same revision check used for preview blocks. Qt paints
those runs through its highlighter, where authorship and semantic colors
compose with the font attributes.

<qthost:copy id="editor-qt-mount">
class Editor::TextControl final : public QPlainTextEdit {
public:
    explicit TextControl(Editor* owner) : QPlainTextEdit(owner), owner_(owner) {
        dragTimer_.setInterval(40);
        connect(&dragTimer_, &QTimer::timeout, this, [this] { updateDrag(true); });
    }

    int topLine() const { return firstVisibleBlock().blockNumber(); }
    std::optional<int> topVisualOffset() const {
        const auto block = firstVisibleBlock();
        const auto* layout = block.layout();
        const auto visual = verticalScrollBar()->value() - block.firstLineNumber();
        if (!layout || visual < 0 || visual >= layout->lineCount()) return std::nullopt;
        return block.position() + layout->lineAt(visual).textStart();
    }
    int viewportHeight() const { return viewport()->height(); }
    void cancelPointerSelection() { stopDrag(); }

    std::optional<HickEditorRange> visiblePreviewOffsets() const {
        const auto rect = viewport()->rect();
        const auto boundary = [&](const QTextBlock& block, int y, bool end) -> std::optional<std::size_t> {
            const auto* layout = block.layout();
            if (!layout || layout->lineCount() == 0) return std::nullopt;
            const auto localY = y - blockBoundingGeometry(block).top() - contentOffset().y();
            int low = 0, high = layout->lineCount();
            while (low < high) {
                const auto middle = low + (high - low) / 2;
                const auto line = layout->lineAt(middle);
                const auto edge = line.y() + (end ? 0 : line.height());
                if (edge <= localY) low = middle + 1;
                else high = middle;
            }
            const auto line = layout->lineAt(std::clamp(low - int(end), 0, layout->lineCount() - 1));
            return units(block.position() + line.textStart() + (end ? line.textLength() : 0));
        };
        // Allow a pixel for native rectangle rounding at either edge.
        const auto first = boundary(firstVisibleBlock(), rect.top() - 1, false);
        const auto last = boundary(cursorForPosition(rect.bottomLeft()).block(), rect.bottom() + 1, true);
        if (!first || !last || *last < *first) return std::nullopt;
        return HickEditorRange{*first, *last};
    }

    std::optional<QRect> inlinePreviewRect(int from, int until) const {
        QTextCursor cursor(document());
        cursor.setPosition(from);
        const auto block = cursor.block();
        const auto* layout = block.layout();
        const int first = from - block.position();
        const int end = until - block.position();
        const auto visual = layout->lineForTextPosition(first);
        if (!visual.isValid() || end > visual.textStart() + visual.textLength()
            || first >= end || !layout->isValidCursorPosition(first) || !layout->isValidCursorPosition(end)) return std::nullopt;

        const auto viewportRect = viewport()->rect();
        const auto caret = cursorRect(cursor);
        if (caret.bottom() < viewportRect.top() || caret.top() > viewportRect.bottom()) return std::nullopt;

        const auto inside = visual.glyphRuns(first, end - first);
        QRectF bounds;
        for (const auto& run : inside) bounds = bounds.united(run.boundingRect());
        if (bounds.width() <= 0) return std::nullopt;
        const auto origin = blockBoundingGeometry(block).left() + contentOffset().x();
        const auto left = qRound(origin + bounds.left());
        const auto right = qRound(origin + bounds.right());
        const QRect placed(left, caret.top(), right - left, caret.height());
        if (!placed.intersects(viewportRect)) return std::nullopt;

        // A logical range can cover separated pieces in visual order. Refuse
        // an overlay if the combined rectangle would cover other source text.
        const auto overlaps = [&](int start, int count) {
            if (count <= 0) return false;
            const auto neighbors = visual.glyphRuns(start, count);
            return std::any_of(neighbors.begin(), neighbors.end(), [&](const QGlyphRun& run) {
                const auto neighbor = run.boundingRect();
                return neighbor.width() > 0 && neighbor.left() < bounds.right() - 1.0 / 64
                    && neighbor.right() > bounds.left() + 1.0 / 64;
            });
        };
        if (overlaps(visual.textStart(), first - visual.textStart())
            || overlaps(end, visual.textStart() + visual.textLength() - end)) return std::nullopt;

        return placed;
    }

    bool composing() const { return composing_; }
    std::optional<Selection> compositionSelection() const { return compositionSelection_; }

protected:
    void keyPressEvent(QKeyEvent* event) override {
        QScopedValueRollback key(owner_->nativeKeyEdit_, true);
        QPlainTextEdit::keyPressEvent(event);
    }

    QMimeData* createMimeDataFromSelection() const override {
        if (owner_->window_.seams.empty()) return QPlainTextEdit::createMimeDataFromSelection();
        const auto selected = owner_->selection();
        const auto text = owner_->read({std::min(selected.anchor, selected.caret),
                                        std::max(selected.anchor, selected.caret)});
        auto* data = new QMimeData;
        if (text) data->setText(*text);
        return data;
    }

    void paintEvent(QPaintEvent* event) override {
        QPlainTextEdit::paintEvent(event);
        if (composing_) return;
        if (const auto& group = owner_->sourceSelections_) {
            QPainter painter(viewport());
            const auto ink = palette().color(QPalette::Text);
            for (std::size_t i = 0; i < group->ranges.size(); ++i) {
                const auto& selected = group->ranges[i];
                if (i == group->primary || selected.anchor != selected.caret) continue;
                const auto local = owner_->window_.local(selected.caret);
                if (!local) continue;
                QTextCursor cursor(document());
                cursor.setPosition(*local);
                auto rect = cursorRect(cursor);
                rect.setWidth(2);
                if (viewport()->rect().intersects(rect)) painter.fillRect(rect, ink);
            }
        }
        if (hick_editor_snapshot_matches(owner_->inlaySource_.get(), owner_->snapshot_.get())) paintInlayHints();
#ifdef HICK_EDITOR_QT_COLLABORATION
        if (owner_->peerCarets_.empty()) return;
        QPainter painter(viewport());
        for (auto peer = owner_->peerCarets_.cbegin(); peer != owner_->peerCarets_.cend(); ++peer) {
            const auto actor = peer.key();
            const auto offset = owner_->peerCaret(actor);
            if (!offset) continue;
            const auto local = owner_->window_.local(*offset);
            if (!local) continue;
            QTextCursor cursor(document());
            cursor.setPosition(*local);
            auto rect = cursorRect(cursor);
            rect.setWidth(2);
            if (viewport()->rect().intersects(rect)) {
                painter.fillRect(rect, QColor::fromHsl(int((std::uint64_t(actor) * 137) % 360), 205, 115));
            }
        }
#endif
    }

    void paintInlayHints() {
        QPainter painter(viewport());
        const auto area = viewport()->rect();
        auto color = palette().color(QPalette::Text);
        color.setAlpha(184);
        painter.setPen(color);
        const auto metrics = painter.fontMetrics();
        for (const auto& hint : owner_->inlayHints_) {
            const auto local = owner_->window_.local(hint.end, true);
            if (!local || owner_->window_.source(*local) != hint.end) continue;
            QTextCursor cursor(document());
            cursor.setPosition(*local);
            auto rect = cursorRect(cursor);
            if (!area.intersects(rect) || rect.right() + 24 >= area.right()) continue;
            rect.setLeft(rect.right() + 8);
            rect.setRight(area.right() - 4);
            painter.drawText(rect, Qt::AlignLeft | Qt::AlignVCenter,
                             metrics.elidedText(hint.label, Qt::ElideRight, rect.width()));
        }
    }

    void inputMethodEvent(QInputMethodEvent* event) override {
        const bool next = !event->preeditString().isEmpty();
        if (!composing_ && !next && event->replacementStart() == 0 && event->replacementLength() == 0) {
            const auto cursor = textCursor();
            const auto retained = units(document()->characterCount() - 1 - (cursor.selectionEnd() - cursor.selectionStart()));
            if (!event->commitString().isEmpty() && retained + std::size_t(event->commitString().size()) > windowLimit) {
                event->setAccepted(owner_->replaceSelectedText(event->commitString()));
                return;
            }
        }
        if (composing_ || next) {
            const auto selected = compositionSelection_.value_or(owner_->selection());
            const auto top = owner_->scroll_->value();
            compositionSelection_ = selected;
            {
                QScopedValueRollback guard(owner_->installing_, true);
                QPlainTextEdit::inputMethodEvent(event);
            }
            composing_ = next;
            const bool committed = !event->commitString().isEmpty() || event->replacementLength() != 0;
            compositionSelection_.reset();
            if (committed) {
#ifdef HICK_EDITOR_QT_COLLABORATION
                QScopedValueRollback composition(owner_->compositionBefore_, owner_->replica_
                    ? owner_->relativeSelection(selected) : std::nullopt);
#endif
                owner_->beforeEdit_ = selected;
                const auto from = owner_->window_.local(std::min(selected.anchor, selected.caret));
                const auto until = owner_->window_.local(std::max(selected.anchor, selected.caret));
                if (from && until && event->replacementStart() == 0 && event->replacementLength() == 0) {
                    owner_->commit(*from, *until - *from, int(event->commitString().size()));
                } else {
                    owner_->commit(-1, 0, 0);
                }
                if (next) compositionSelection_ = owner_->selection();
            } else if (next) {
                compositionSelection_ = selected;
            } else {
                owner_->beforeEdit_.reset();
                owner_->install(top, selected, true);
            }
            if (!composing_) owner_->finishCompositionViewport();
            if (owner_->diagnosticSource_) {
                if (composing_) QToolTip::hideText();
                owner_->refreshCaretMarks();
            }
            return;
        }
        QPlainTextEdit::inputMethodEvent(event);
        composing_ = next;
        if (!composing_) owner_->finishCompositionViewport();
    }

    void focusOutEvent(QFocusEvent* event) override {
        QPlainTextEdit::focusOutEvent(event);
        composing_ = false;
        if (const auto selected = std::exchange(compositionSelection_, std::nullopt)) {
            owner_->beforeEdit_.reset();
            owner_->install(owner_->scroll_->value(), *selected, true);
        }
        owner_->finishCompositionViewport();
    }

    void mousePressEvent(QMouseEvent* event) override {
        stopDrag();
        const auto point = event->position().toPoint();
        const auto previous = textCursor();
        const auto hit = cursorForPosition(point).position();
        const bool selectsText = event->button() == Qt::LeftButton && event->modifiers() == Qt::NoModifier;
        const bool dragsExistingText = previous.hasSelection()
            && hit >= previous.selectionStart() && hit < previous.selectionEnd();
        QPlainTextEdit::mousePressEvent(event);
        if (selectsText && !dragsExistingText && !textCursor().hasSelection()) {
            drag_ = Drag{owner_->window_.source(textCursor().anchor()), point};
        }
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        if (!drag_ || !(event->buttons() & Qt::LeftButton)) {
            stopDrag();
            QPlainTextEdit::mouseMoveEvent(event);
            return;
        }
        const auto point = event->position().toPoint();
        const auto bounds = viewport()->rect();
        const bool outside = point.y() < bounds.top() || point.y() > bounds.bottom()
            || (owner_->horizontalRow_ && (point.x() < bounds.left() || point.x() > bounds.right()));
        if (!outside && !drag_->extended) {
            QPlainTextEdit::mouseMoveEvent(event);
            return;
        }
        drag_->point = point;
        drag_->extended = true;
        updateDrag(false);
        if (outside) {
            if (!dragTimer_.isActive()) dragTimer_.start();
        } else {
            dragTimer_.stop();
        }
        event->accept();
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        if (event->button() != Qt::LeftButton) {
            QPlainTextEdit::mouseReleaseEvent(event);
            return;
        }
        if (!drag_ || !drag_->extended) {
            stopDrag();
            QPlainTextEdit::mouseReleaseEvent(event);
            return;
        }
        drag_->point = event->position().toPoint();
        updateDrag(false);
        const auto selected = owner_->selection();
        stopDrag();
        QScopedValueRollback guard(owner_->installing_, true);
        const auto top = verticalScrollBar()->value();
        const auto left = horizontalScrollBar()->value();
        QPlainTextEdit::mouseReleaseEvent(event);
        owner_->projectSelection(selected);
        verticalScrollBar()->setValue(top);
        horizontalScrollBar()->setValue(left);
    }

    void mouseDoubleClickEvent(QMouseEvent* event) override {
        stopDrag();
        QPlainTextEdit::mouseDoubleClickEvent(event);
    }

    bool viewportEvent(QEvent* event) override {
        if (event->type() == QEvent::UngrabMouse || event->type() == QEvent::Hide) stopDrag();
        if (event->type() == QEvent::ToolTip && !composing_ && !owner_->installing_ && !owner_->repairSelection_ &&
            hick_editor_snapshot_matches(owner_->diagnosticSource_.get(), owner_->snapshot_.get())) {
            auto* help = static_cast<QHelpEvent*>(event);
            auto cursor = cursorForPosition(help->pos());
            const auto rect = cursorRect(cursor);
            if (help->pos().x() < rect.left() && cursor.positionInBlock() > 0)
                cursor.movePosition(QTextCursor::PreviousCharacter);
            if (help->pos().y() >= rect.top() && help->pos().y() <= rect.bottom() && help->pos().x() <= rect.right() + 4) {
                const auto at = owner_->window_.source(cursor.position());
                QStringList messages;
                for (const auto& [range, severity, message] : owner_->diagnostics_) {
                    if (range.start > at || messages.size() == 4) break;
                    if (range.end > at || range.start == at) messages.push_back(message.toHtmlEscaped().replace(u'\n', QStringLiteral("<br/>")));
                }
                if (!messages.empty()) {
                    QToolTip::showText(help->globalPos(), QStringLiteral("<qt>") + messages.join(QStringLiteral("<hr/>"))
                        + QStringLiteral("</qt>"), viewport());
                    return true;
                }
            }
        }
        return QPlainTextEdit::viewportEvent(event);
    }

    void contextMenuEvent(QContextMenuEvent* event) override {
        std::unique_ptr<QMenu> menu(createStandardContextMenu(event->pos()));
        if (!menu) return;
        for (auto* action : menu->actions()) {
            // Qt names its standard edit actions independently of the locale.
            const auto binding = std::find_if(std::begin(commands), std::end(commands),
                [action](const Command& command) { return action->objectName() == QLatin1String(command.objectName); });
            if (binding == std::end(commands)) continue;
            QObject::disconnect(action, SIGNAL(triggered(bool)), nullptr, nullptr);
            connect(action, &QAction::triggered, owner_, [owner = owner_, key = binding->key] { owner->runCommand(key); });
            action->setEnabled(owner_->commandEnabled(binding->key));
        }
        if (owner_->selectionGroupAvailable()) {
            menu->addSeparator();
            menu->addAction(tr("Column selection"), owner_, [owner = owner_] { owner->selectSourceRectangle(); });
            menu->addAction(tr("Add cursor above"), owner_, [owner = owner_] { owner->addSourceCursor(-1); });
            menu->addAction(tr("Add cursor below"), owner_, [owner = owner_] { owner->addSourceCursor(1); });
        }
        menu->exec(event->globalPos());
        event->accept();
    }

private:
    struct Drag {
        std::size_t anchor;
        QPoint point;
        bool extended = false;
    };

    void stopDrag() {
        dragTimer_.stop();
        drag_.reset();
    }

    void updateDrag(bool scroll) {
        const auto bounds = viewport()->rect();
        if (!drag_ || bounds.isEmpty()) return;
        const auto point = drag_->point;
        if (scroll && (point.y() < bounds.top() || point.y() > bounds.bottom())) {
            const int distance = point.y() < bounds.top() ? point.y() - bounds.top() : point.y() - bounds.bottom();
            const int lineHeight = std::max(1, QFontMetrics(font()).lineSpacing());
            const int step = std::clamp(distance / lineHeight, -7, 7) + (distance < 0 ? -1 : 1);
            const auto top = std::clamp<qint64>(qint64(owner_->scroll_->value()) + step, 0, owner_->scroll_->maximum());
            owner_->install(int(top), owner_->selection());
        }
        if (!drag_) return;
        if (scroll && owner_->horizontalRow_ && (point.x() < bounds.left() || point.x() > bounds.right())) {
            const int distance = point.x() < bounds.left() ? point.x() - bounds.left() : point.x() - bounds.right();
            const int glyphWidth = std::max(1, QFontMetrics(font()).horizontalAdvance(QLatin1Char('0')));
            // A one-unit step can land inside a surrogate pair and snap back.
            const int step = std::clamp(distance / glyphWidth, -7, 7) + (distance < 0 ? -2 : 2);
            auto* bar = owner_->longScroll_;
            const auto column = std::clamp<qint64>(qint64(bar->value()) + step, bar->minimum(), bar->maximum());
            owner_->panHorizontal(int(column), owner_->selection());
        }
        if (!drag_) return;
        const QPoint within(std::clamp(point.x(), bounds.left(), bounds.right()),
                            std::clamp(point.y(), bounds.top(), bounds.bottom()));
        const auto caret = owner_->window_.source(cursorForPosition(within).position());
        QScopedValueRollback guard(owner_->installing_, true);
        const auto top = verticalScrollBar()->value();
        const auto left = horizontalScrollBar()->value();
        owner_->projectSelection({drag_->anchor, caret});
        verticalScrollBar()->setValue(top);
        horizontalScrollBar()->setValue(left);
    }

    Editor* owner_;
    std::optional<Drag> drag_;
    QTimer dragTimer_;
    bool composing_ = false;
    std::optional<Selection> compositionSelection_;
};

class Editor::StyleHighlighter final : public QSyntaxHighlighter {
public:
    explicit StyleHighlighter(Editor* owner)
        : QSyntaxHighlighter(owner->control_->document()), owner_(owner) {}

protected:
    void highlightBlock(const QString& text) override {
        if (text.isEmpty()) return;
        const auto& window = owner_->window_;
        const int local = currentBlock().position();
        if (local < 0 || local + text.size() > window.text.size() ||
            QStringView(window.text).sliced(local, text.size()) != text) return;
        const auto start = window.source(local);
        const auto end = window.source(local + text.size());
        const auto paint = [&](const auto& styles, bool semantic) {
            if (!styles) return;
            const auto& spans = styles->spans_;
            auto span = std::upper_bound(spans.begin(), spans.end(), start,
                [](std::size_t offset, const SourceStyle& entry) { return offset < entry.range.end; });
            for (; span != spans.end() && span->range.start < end; ++span) {
                const auto left = window.local(std::max(start, span->range.start));
                const auto right = window.local(std::min(end, span->range.end), true);
                if (!left || !right || *left >= *right) continue;
                for (int from = *left - local; from < *right - local;) {
                    auto styled = format(from);
                    const auto previous = styled;
                    auto to = from + 1;
                    while (to < *right - local && format(to) == previous) ++to;
                    styled.merge(span->format);
                    const auto authored = previous.foreground();
                    if (semantic && authored.style() != Qt::NoBrush) {
                        auto color = styled.foreground().color();
                        color.setAlphaF(authored.color().alphaF());
                        styled.setForeground(color);
                    }
                    setFormat(from, to - from, styled);
                    from = to;
                }
            }
        };
        if (owner_->proseFont_ && hick_editor_snapshot_matches(owner_->typographySource_.get(), owner_->snapshot_.get())) {
            const auto& ranges = owner_->literalRanges_;
            auto range = std::upper_bound(ranges.begin(), ranges.end(), start,
                [](std::size_t offset, const HickEditorRange& entry) { return offset < entry.end; });
            QTextCharFormat literal;
            literal.setFont(owner_->literalFont_);
            for (; range != ranges.end() && range->start < end; ++range) {
                const auto left = window.local(std::max(start, range->start));
                const auto right = window.local(std::min(end, range->end), true);
                if (left && right && *left < *right) setFormat(*left - local, *right - *left, literal);
            }
        }
        paint(owner_->sourceStyles_, false);
        paint(owner_->semanticStyles_, true);
    }

private:
    Editor* owner_;
};

class Editor::FindPanel final : public QFrame {
public:
    explicit FindPanel(Editor* editor)
        : QFrame(editor), editor_(editor), query_(new QLineEdit(this)), replacement_(new QLineEdit(this)),
          matchCase_(new QCheckBox(tr("Match case"), this)), status_(new QLabel(this)),
          replace_(new QPushButton(tr("Replace"), this)) {
        setObjectName(QStringLiteral("source-find-panel"));
        setAutoFillBackground(true);
        setFrameShape(QFrame::StyledPanel);
        auto* layout = new QGridLayout(this);
        auto* previous = new QPushButton(tr("Previous"), this);
        auto* next = new QPushButton(tr("Next"), this);
        auto* close = new QPushButton(QStringLiteral("×"), this);
        replaceAll_ = new QPushButton(tr("Replace all"), this);
        selectMatches_ = new QPushButton(tr("Select all matches"), this);
        selectMatches_->setObjectName(QStringLiteral("source-find-select-matches"));
        close->setAccessibleName(tr("Close Find"));
        query_->setPlaceholderText(tr("Find"));
        query_->setAccessibleName(tr("Find"));
        query_->setObjectName(QStringLiteral("source-find-query"));
        query_->setMaxLength(1024);
        replacement_->setPlaceholderText(tr("Replace with"));
        replacement_->setAccessibleName(tr("Replace with"));
        replacement_->setObjectName(QStringLiteral("source-find-replacement"));
        layout->addWidget(query_, 0, 0);
        layout->addWidget(previous, 0, 1);
        layout->addWidget(next, 0, 2);
        layout->addWidget(close, 0, 3);
        layout->addWidget(replacement_, 1, 0);
        layout->addWidget(matchCase_, 1, 1);
        layout->addWidget(replace_, 1, 2);
        layout->addWidget(replaceAll_, 1, 3);
        layout->addWidget(status_, 2, 0, 1, 3);
        layout->addWidget(selectMatches_, 2, 3);
        connect(query_, &QLineEdit::textChanged, this, [this] { invalidate(); });
        connect(matchCase_, &QCheckBox::toggled, this, [this] { invalidate(); });
        connect(replacement_, &QLineEdit::textChanged, this, [this] {
            if (auto* old = std::exchange(job_, nullptr)) old->cancel();
            status_->clear();
            updateReplace();
        });
        connect(query_, &QLineEdit::returnPressed, this, [this] { find(false); });
        connect(previous, &QPushButton::clicked, this, [this] { find(true); });
        connect(next, &QPushButton::clicked, this, [this] { find(false); });
        connect(replace_, &QPushButton::clicked, this, [this] { replaceCurrent(); });
        connect(replaceAll_, &QPushButton::clicked, this, [this] { findAll(false); });
        connect(selectMatches_, &QPushButton::clicked, this, [this] { findAll(true); });
        connect(editor_->control_, &QPlainTextEdit::textChanged, this, [this] { updateReplace(); });
        connect(close, &QPushButton::clicked, this, [this] { dismiss(); });
        connect(editor_->control_, &QPlainTextEdit::selectionChanged, this, [this] { updateReplace(); });
        auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
        escape->setContext(Qt::WidgetWithChildrenShortcut);
        connect(escape, &QShortcut::activated, this, [this] { dismiss(); });
        invalidate();
    }

    ~FindPanel() override { if (job_) job_->cancel(); }

    void open() {
        align();
        updateReplace();
        show();
        raise();
        query_->setFocus(Qt::ShortcutFocusReason);
        query_->selectAll();
    }

    void align() {
        const auto canvas = editor_->control_->geometry();
        const auto width = std::min(sizeHint().width(), std::max(0, canvas.width() - 12));
        resize(width, sizeHint().height());
        move(canvas.right() - width - 5, canvas.top() + 6);
    }

    void find(bool backward) {
        invalidate();
        if (query_->text().isEmpty() || !query_->text().isValidUtf16() || editor_->control_->composing()) return;
        const auto selected = editor_->selection();
        const auto origin = backward ? std::min(selected.anchor, selected.caret) : std::max(selected.anchor, selected.caret);
        auto source = std::shared_ptr<HickEditorSnapshot>(editor_->captureSource());
        auto promise = std::make_shared<QPromise<FindResult>>();
        auto* job = new QFutureWatcher<FindResult>(this);
        job_ = job;
        status_->setText(tr("Finding…"));
        promise->start();
        connect(job, &QFutureWatcher<FindResult>::finished, this, [this, job, source, selected] {
            job->deleteLater();
            if (job_ != job) return;
            job_ = nullptr;
            updateReplace();
            if (job->isCanceled() || editor_->control_->composing()) return;
            const auto now = editor_->selection();
            if (now.anchor != selected.anchor || now.caret != selected.caret
                || !hick_editor_snapshot_matches(source.get(), editor_->snapshot_.get())) {
                status_->setText(tr("Source or selection changed. Find again."));
                return;
            }
            const auto result = job->result();
            if (!result) { status_->setText(tr("No matches.")); return; }
            match_ = result;
            matchedSource_ = source;
            editor_->clearSourceSelections();
            editor_->installNearSelection({result->start, result->end});
            status_->clear();
            updateReplace();
        });
        job->setFuture(promise->future());
        const auto sensitivity = matchCase_->isChecked() ? Qt::CaseSensitive : Qt::CaseInsensitive;
        QThreadPool::globalInstance()->start([promise, source, query = query_->text(), origin, backward, sensitivity] {
            if (!promise->isCanceled()) promise->addResult(findLiteral(source.get(), query, origin, backward, sensitivity, *promise));
            promise->finish();
        });
    }

    void updateReplace() {
        replace_->setEnabled(canReplace());
        const bool canSearch = !job_ && !query_->text().isEmpty() && !editor_->control_->isReadOnly();
        replaceAll_->setEnabled(canSearch);
        selectMatches_->setEnabled(canSearch && bool(editor_->buffer_));
    }

protected:
    void hideEvent(QHideEvent* event) override {
        invalidate();
        QFrame::hideEvent(event);
    }

private:
    bool canReplace() const {
        if (!match_ || editor_->control_->isReadOnly() || editor_->control_->composing()
            || !hick_editor_snapshot_matches(matchedSource_.get(), editor_->snapshot_.get())) return false;
        const auto selected = editor_->selection();
        return selected.anchor == match_->start && selected.caret == match_->end;
    }

    void replaceCurrent() {
        const bool accepted = canReplace() && editor_->replaceSource(matchedSource_.get(), *match_, replacement_->text());
        invalidate();
        status_->setText(accepted ? tr("Replaced match.") : tr("Source or selection changed. Find again."));
    }

    void findAll(bool select) {
        invalidate();
        const auto before = editor_->selection();
        const auto query = query_->text();
        const auto replacement = replacement_->text();
        if (editor_->control_->isReadOnly()) {
            status_->setText(tr("This source is read-only."));
            return;
        }
        if (query.isEmpty() || !query.isValidUtf16() || (!select && !replacement.isValidUtf16()) ||
            editor_->control_->composing()) return;
        auto source = std::shared_ptr<HickEditorSnapshot>(editor_->captureSource());
        auto promise = std::make_shared<QPromise<ReplaceMatches>>();
        auto* job = new QFutureWatcher<ReplaceMatches>(this);
        job_ = job;
        updateReplace();
        status_->setText(tr("Finding matches…"));
        promise->start();
        connect(job, &QFutureWatcher<ReplaceMatches>::finished, this, [this, job, source, replacement, select, before] {
            job->deleteLater();
            if (job_ != job) return;
            job_ = nullptr;
            updateReplace();
            if (job->isCanceled()) return;
            if (!hick_editor_snapshot_matches(source.get(), editor_->snapshot_.get()) ||
                editor_->control_->isReadOnly() || editor_->control_->composing()) {
                status_->setText(tr("Source changed or is unavailable. Find again."));
                return;
            }
            const auto result = job->result();
            if (result.excess) status_->setText(tr("Too many matches. Narrow your search."));
            else if (result.ranges.empty()) status_->setText(tr("No matches."));
            else if (select) {
                const auto current = editor_->selection();
                if (current.anchor == before.anchor && current.caret == before.caret &&
                    editor_->selectSourceMatches(source.get(), result.ranges)) dismiss();
                else status_->setText(tr("Source or selection changed. Find again."));
            } else if (editor_->replaceAll(source.get(), result.ranges, replacement))
                status_->setText(tr("Replaced %1 matches.").arg(result.ranges.size()));
            else status_->setText(tr("The replacement could not be applied."));
        });
        job->setFuture(promise->future());
        const bool matchCase = matchCase_->isChecked();
        QThreadPool::globalInstance()->start([promise, source, query, matchCase, select] {
            if (!promise->isCanceled()) promise->addResult(
                allLiteralMatches(source.get(), query, matchCase, *promise, select ? selectionLimit : replaceLimit));
            promise->finish();
        });
    }

    void invalidate() {
        if (auto* old = std::exchange(job_, nullptr)) old->cancel();
        matchedSource_.reset();
        match_.reset();
        status_->clear();
        updateReplace();
    }

    void dismiss() {
        hide();
        editor_->control_->setFocus(Qt::ShortcutFocusReason);
    }

    Editor* editor_;
    QLineEdit* query_;
    QLineEdit* replacement_;
    QCheckBox* matchCase_;
    QLabel* status_;
    QPushButton* replace_;
    QPushButton* replaceAll_ = nullptr;
    QPushButton* selectMatches_ = nullptr;
    QFutureWatcherBase* job_ = nullptr;
    std::shared_ptr<HickEditorSnapshot> matchedSource_;
    FindResult match_;
};

void Editor::openFind() {
    if (control_->composing()) return;
    if (!find_) find_ = new FindPanel(this);
    find_->open();
}

Editor::Editor(const QByteArray& utf8, QWidget* parent)
    : Editor(prepareSource(utf8), parent) {}

Editor::PreparedSource Editor::prepareSource(const QByteArray& utf8) {
    return {hick_editor_open(reinterpret_cast<const uint8_t*>(utf8.constData()), utf8.size()), hick_editor_close};
}

Editor::Editor(PreparedSource source, QWidget* parent) : QWidget(parent), buffer_(std::move(source)) {
    snapshot_.reset(hick_editor_snapshot(buffer_.get()));
    if (!snapshot_) throw std::invalid_argument("The editor requires valid UTF-8 source.");
    mount();
}

void Editor::mount() {
    control_ = new TextControl(this);
    scroll_ = new QScrollBar(Qt::Vertical, this);
    longScroll_ = new QScrollBar(Qt::Horizontal, this);
    auto* layout = new QGridLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(control_, 0, 0);
    layout->addWidget(scroll_, 0, 1);
    layout->addWidget(longScroll_, 1, 0);
    longScroll_->hide();
    longScroll_->setAccessibleName(tr("Horizontal source position"));
    control_->setLineWrapMode(QPlainTextEdit::NoWrap);
    control_->setUndoRedoEnabled(false);
    control_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    control_->installEventFilter(this);
    control_->viewport()->installEventFilter(this);
    setFocusProxy(control_);
    auto bindFind = [this](QKeySequence::StandardKey key, auto action) {
        auto* shortcut = new QShortcut(key, this);
        shortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(shortcut, &QShortcut::activated, this, action);
    };
    bindFind(QKeySequence::Find, [this] { openFind(); });
    const auto repeatFind = [this](bool backward) {
        if (control_->composing()) return;
        if (!find_ || !find_->isVisible()) openFind();
        find_->find(backward);
    };
    bindFind(QKeySequence::FindNext, [repeatFind] { repeatFind(false); });
    bindFind(QKeySequence::FindPrevious, [repeatFind] { repeatFind(true); });

    connect(scroll_, &QScrollBar::valueChanged, this, [this](int top) {
        if (!installing_) install(top, selection());
    });
    connect(control_->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] {
        if (installing_) return;
        const auto top = window_.first + control_->topLine();
        if (softWrap_ == SoftWrap::Off) {
            scroll_->setValue(top);
            return;
        }
        // A native scroll inside a wrapped block must retain its visual inset.
        {
            const QSignalBlocker mirror(scroll_);
            scroll_->setValue(top);
        }
        if (window_.last + 1 < int(lineCount()) && top + visibleRows() + 4 > window_.last) {
            install(top, selection());
        }
    });
    connect(longScroll_, &QScrollBar::valueChanged, this, [this](int column) {
        if (!installing_ && horizontalRow_) panHorizontal(column, selection());
    });
    connect(control_->horizontalScrollBar(), &QScrollBar::valueChanged, this, [this] {
        if (installing_ || !horizontalRow_ || window_.first != *horizontalRow_) return;
        HickEditorRange row{};
        if (hick_editor_line_utf16(snapshot_.get(), units(*horizontalRow_), &row) != HICK_EDITOR_OK) return;
        const auto position = window_.source(control_->cursorForPosition(QPoint(0, 0)).position());
        if (position < row.start) return;
        const QSignalBlocker block(longScroll_);
        longScroll_->setValue(int(std::min(units(longScroll_->maximum()), position - row.start)));
    });
    connect(control_->document(), &QTextDocument::contentsChange, this, &Editor::commit);
    connect(control_, &QPlainTextEdit::updateRequest, this, &Editor::scheduleBlocks);
    connect(control_, &QPlainTextEdit::cursorPositionChanged, this, &Editor::scheduleBlocks);
    connect(control_, &QPlainTextEdit::selectionChanged, this, &Editor::scheduleBlocks);
    const auto verifyOccurrenceCaret = [this] {
        if (installing_) return;
        const auto selected = selection();
        if (sourceSelections_) {
            const auto primary = sourceSelections_->ranges[sourceSelections_->primary];
            if (primary.anchor != selected.anchor || primary.caret != selected.caret) clearSourceSelections();
        }
        if (occurrences_.empty() && delimiters_.empty()) return;
        if (selected.anchor != occurrenceCaret_ || selected.caret != occurrenceCaret_) clearWorkspaceCaretMarks();
    };
    connect(control_, &QPlainTextEdit::cursorPositionChanged, this, verifyOccurrenceCaret);
    connect(control_, &QPlainTextEdit::selectionChanged, this, verifyOccurrenceCaret);
    resizeRange();
    install(0, {0, 0}, true);
}

Editor::~Editor() { delete std::exchange(find_, nullptr); }

Editor::SourceSnapshot Editor::captureSource() const {
#ifdef HICK_EDITOR_QT_COLLABORATION
    if (replica_ && !buffer_) return SourceSnapshot(hick_editor_replica_snapshot(replica_.get()), hick_editor_release);
#endif
    return SourceSnapshot(hick_editor_snapshot(buffer_.get()), hick_editor_release);
}

bool Editor::onWorkspaceEdit(std::function<void(WorkspaceEdit)> notify) {
#ifdef HICK_EDITOR_QT_COLLABORATION
    if (replica_) return false;
#endif
    ++workspaceGeneration_;
    workspaceEdit_ = std::move(notify);
    return true;
}

void Editor::setSourcePairPath(const QString& path) {
    const auto bytes = path.size() <= 4096 && path.isValidUtf16() ? path.toUtf8() : QByteArray{};
    if (sourcePairPath_ == bytes) return;
    sourcePairPath_ = bytes;
    sourcePairs_.clear();
}

bool Editor::synchronizeWorkspaceSource(const HickEditorSnapshot* expected, const QByteArray& utf8, Selection selected) {
#ifdef HICK_EDITOR_QT_COLLABORATION
    if (replica_) return false;
#endif
    if (installing_ || control_->composing() || !hick_editor_snapshot_matches(expected, snapshot_.get())) return false;
    Buffer incoming(hick_editor_open(reinterpret_cast<const uint8_t*>(utf8.constData()), utf8.size()), hick_editor_close);
    if (!incoming) return false;
    SourceSnapshot source(hick_editor_snapshot(incoming.get()), hick_editor_release);
    if (!source) return false;
    const auto valid = [&](std::size_t offset) {
        HickEditorRange bytes{};
        if (hick_editor_utf8_range(source.get(), offset, offset, &bytes) != HICK_EDITOR_OK) return false;
        uint16_t adjacent[2]{};
        return offset == 0 || offset == hick_editor_utf16_length(source.get())
            || hick_editor_read_utf16(source.get(), offset - 1, offset + 1, adjacent, 2) != HICK_EDITOR_OK
            || adjacent[0] != u'\r' || adjacent[1] != u'\n';
    };
    if (!valid(selected.anchor) || !valid(selected.caret)) return false;

    QScopedValueRollback guard(installing_, true);
    ++workspaceGeneration_;
    buffer_ = std::move(incoming);
    snapshot_ = std::move(source);
    sourcePairs_.clear();
    sourceSelections_.reset();
    control_->cancelPointerSelection();
    beforeEdit_.reset();
    repairSelection_.reset();
    keyEditRun_.reset();
    selectionGoalX_.reset();
    history_.clear();
    linked_.reset();
    historyPosition_ = 0;
    longScroll_->setValue(0);
    setSourceStyles({});
    clearBlocks();
    installNearSelection(selected);
#ifdef HICK_EDITOR_QT_MARKDOWN
    scheduleMarkdownTables();
#endif
    return true;
}

std::shared_ptr<const Editor::SourceStyles> Editor::prepareStyles(SourceSnapshot source, std::vector<SourceStyle> spans) {
    if (!source) return {};
    std::size_t through = 0;
    for (const auto& span : spans) {
        HickEditorRange bytes{};
        if (span.range.start < through || span.range.start >= span.range.end ||
            hick_editor_utf8_range(source.get(), span.range.start, span.range.end, &bytes) != HICK_EDITOR_OK) return {};
        through = span.range.end;
    }
    auto styles = std::make_shared<SourceStyles>();
    styles->source_ = std::move(source);
    styles->spans_ = std::move(spans);
    return styles;
}

bool Editor::setSourceStyles(std::shared_ptr<const SourceStyles> styles) {
    if (styles && !hick_editor_snapshot_matches(styles->source_.get(), snapshot_.get())) return false;
    if (styles == sourceStyles_) return true;
    sourceStyles_ = std::move(styles);
    refreshStyles();
    return true;
}

bool Editor::setSemanticStyles(std::shared_ptr<const SourceStyles> styles) {
    if (styles && !hick_editor_snapshot_matches(styles->source_.get(), snapshot_.get())) return false;
    if (styles == semanticStyles_) return true;
    semanticStyles_ = std::move(styles);
    refreshStyles();
    return true;
}

// Keep provider labels outside the document so native drawing owns clipping
// and the input control retains its selection, composition and undo stack.
bool Editor::setInlayHints(const HickEditorSnapshot* source, std::vector<InlayHint> hints) {
    if (!hick_editor_snapshot_matches(source, snapshot_.get()) || hints.size() > 512) return false;
    for (const auto& [end, label] : hints) {
        std::size_t line = 0;
        if (label.isEmpty() || label.size() > 320 || !label.isValidUtf16() ||
            hick_editor_line_at(source, end, &line) != HICK_EDITOR_OK || splitsCrlf(end)) return false;
    }
    inlaySource_ = hints.empty() ? SourceSnapshot{nullptr, hick_editor_release} : captureSource();
    inlayHints_ = std::move(hints);
    control_->viewport()->update();
    return true;
}

bool Editor::setFileReferences(const HickEditorSnapshot* source, std::vector<HickEditorRange> ranges) {
    if (!hick_editor_snapshot_matches(source, snapshot_.get()) || ranges.size() > 4096) return false;
    std::size_t previous = 0;
    for (const auto range : ranges) {
        std::size_t first = 0, last = 0;
        if (range.start < previous || range.end <= range.start ||
            hick_editor_line_at(source, range.start, &first) != HICK_EDITOR_OK ||
            hick_editor_line_at(source, range.end, &last) != HICK_EDITOR_OK || first != last) return false;
        previous = range.end;
    }
    fileReferenceSource_ = ranges.empty() ? SourceSnapshot{nullptr, hick_editor_release} : captureSource();
    fileReferences_ = std::move(ranges);
    refreshCaretMarks();
    return true;
}

bool Editor::fileReferenceAt(std::size_t offset) const {
    if (control_->composing() || !hick_editor_snapshot_matches(fileReferenceSource_.get(), snapshot_.get())) return false;
    return std::any_of(fileReferences_.begin(), fileReferences_.end(),
        [offset](const auto range) { return offset >= range.start && offset < range.end; });
}

// Use an independent snapshot for provider diagnostics. Their styles coexist
// with caret marks and the tooltip resolves against the visible source window.
bool Editor::setDiagnostics(const HickEditorSnapshot* source, std::vector<Diagnostic> diagnostics) {
    if (!hick_editor_snapshot_matches(source, snapshot_.get()) || diagnostics.size() > 4096) return false;
    for (const auto& [range, severity, message] : diagnostics) {
        std::size_t line = 0;
        if (range.start > range.end || severity < 1 || severity > 4 || message.isEmpty() ||
            message.size() > 2048 || !message.isValidUtf16() ||
            hick_editor_line_at(source, range.start, &line) != HICK_EDITOR_OK ||
            hick_editor_line_at(source, range.end, &line) != HICK_EDITOR_OK ||
            splitsCrlf(range.start) || splitsCrlf(range.end)) return false;
    }
    std::stable_sort(diagnostics.begin(), diagnostics.end(), [](const auto& a, const auto& b) {
        return a.range.start < b.range.start;
    });
    if (diagnosticSource_) QToolTip::hideText();
    diagnosticSource_ = diagnostics.empty() ? SourceSnapshot{nullptr, hick_editor_release} : captureSource();
    diagnostics_ = std::move(diagnostics);
    refreshCaretMarks();
    return true;
}

void Editor::refreshStyles() {
    if (control_->composing()) { styleRefreshPending_ = true; return; }
    styleRefreshPending_ = false;
    if (inlaySource_ && !hick_editor_snapshot_matches(inlaySource_.get(), snapshot_.get())) {
        inlaySource_.reset();
        inlayHints_.clear();
        control_->viewport()->update();
    }
    if (diagnosticSource_ && !hick_editor_snapshot_matches(diagnosticSource_.get(), snapshot_.get())) {
        diagnosticSource_.reset();
        diagnostics_.clear();
        QToolTip::hideText();
        refreshCaretMarks();
    }
    if (sourceStyles_ && !hick_editor_snapshot_matches(sourceStyles_->source_.get(), snapshot_.get())) sourceStyles_.reset();
    if (semanticStyles_ && !hick_editor_snapshot_matches(semanticStyles_->source_.get(), snapshot_.get())) semanticStyles_.reset();
    QScopedValueRollback guard(installing_, true);
    if (proseFont_ && control_->font() != *proseFont_) control_->setFont(*proseFont_);
    if (!highlighter_ && (proseFont_ || sourceStyles_ || semanticStyles_)) highlighter_ = std::make_unique<StyleHighlighter>(this);
    if (!highlighter_) return;
    highlighter_->rehighlight();
}

bool Editor::setWorkspaceOccurrences(const HickEditorSnapshot* source, std::size_t caret,
                                     std::vector<Occurrence> marks) {
    const auto native = workspaceCaret();
    if (!native || native->offset != caret || marks.size() > 4000 ||
        !hick_editor_snapshot_matches(source, snapshot_.get())) return false;
    for (const auto& [range, kind] : marks) {
        std::size_t line = 0;
        if (range.start >= range.end || kind < 1 || kind > 3 ||
            hick_editor_line_at(source, range.start, &line) != HICK_EDITOR_OK ||
            hick_editor_line_at(source, range.end, &line) != HICK_EDITOR_OK ||
            splitsCrlf(range.start) || splitsCrlf(range.end)) return false;
    }
    if (occurrenceCaret_ != caret || !hick_editor_snapshot_matches(occurrenceSource_.get(), source)) clearWorkspaceCaretMarks();
    std::stable_sort(marks.begin(), marks.end(), [](const Occurrence& left, const Occurrence& right) {
        return left.range.start < right.range.start;
    });
    occurrenceSource_ = captureSource();
    occurrenceCaret_ = caret;
    occurrences_ = std::move(marks);
    refreshCaretMarks();
    return true;
}

bool Editor::setWorkspaceDelimiters(const HickEditorSnapshot* source, std::size_t caret, std::vector<Occurrence> marks) {
    const auto native = workspaceCaret();
    if (!native || native->offset != caret || marks.size() > 2 ||
        !hick_editor_snapshot_matches(source, snapshot_.get())) return false;
    for (const auto& [range, kind] : marks) {
        if (range.start >= range.end || range.end - range.start != 1 || kind < 1 || kind > 2) return false;
        const auto character = read(range);
        if (!character || !QStringLiteral("()[]{}").contains(*character)) return false;
    }
    if (occurrenceCaret_ != caret || !hick_editor_snapshot_matches(occurrenceSource_.get(), source)) clearWorkspaceCaretMarks();
    occurrenceSource_ = captureSource();
    occurrenceCaret_ = caret;
    delimiters_ = std::move(marks);
    refreshCaretMarks();
    return true;
}

void Editor::clearWorkspaceCaretMarks() {
    occurrences_.clear();
    delimiters_.clear();
    if (!occurrenceSource_) return;
    occurrenceSource_.reset();
    refreshCaretMarks();
}

void Editor::refreshCaretMarks() {
    QList<QTextEdit::ExtraSelection> projected;
    const auto selected = selection();
    if (occurrenceSource_ && (!hick_editor_snapshot_matches(occurrenceSource_.get(), snapshot_.get()) ||
        selected.anchor != occurrenceCaret_ || selected.caret != occurrenceCaret_)) {
        clearWorkspaceCaretMarks();
        return;
    }
    const auto start = window_.start;
    const auto end = window_.source(window_.text.size());
    const auto appendMark = [&](HickEditorRange range, const QTextCharFormat& format) {
        if (range.end <= start || range.start >= end) return;
        const auto from = window_.local(std::max(start, range.start));
        const auto to = window_.local(std::min(end, range.end), true);
        if (!from || !to || *to <= *from) return;
        QTextCursor cursor(control_->document());
        cursor.setPosition(*from);
        cursor.setPosition(*to, QTextCursor::KeepAnchor);
        projected.push_back({cursor, format});
    };
    for (const auto& [range, kind] : occurrences_) {
        if (range.start >= end) break;
        auto color = kind == 3 ? QColor(190, 125, 55) : control_->palette().color(QPalette::Highlight);
        color.setAlpha(kind == 1 ? 40 : 65);
        QTextCharFormat format;
        format.setBackground(color);
        appendMark(range, format);
    }
    for (const auto& [range, kind] : delimiters_) {
        auto color = kind == 2 ? QColor(195, 45, 63) : control_->palette().color(QPalette::Text);
        QTextCharFormat format;
        format.setUnderlineColor(color);
        format.setUnderlineStyle(QTextCharFormat::SingleUnderline);
        appendMark(range, format);
    }
    if (hick_editor_snapshot_matches(fileReferenceSource_.get(), snapshot_.get()) && !control_->composing()) {
        QTextCharFormat format;
        format.setForeground(control_->palette().color(QPalette::Link));
        format.setUnderlineStyle(QTextCharFormat::SingleUnderline);
        for (const auto range : fileReferences_) {
            if (range.start >= end) break;
            appendMark(range, format);
        }
    }
    if (hick_editor_snapshot_matches(diagnosticSource_.get(), snapshot_.get()) && !control_->composing()) {
        for (const auto& [range, severity, message] : diagnostics_) {
            if (range.start >= end) break;
            QTextCharFormat format;
            format.setUnderlineColor(severity == 1 ? QColor(216, 67, 83) : severity == 2 ? QColor(185, 129, 34)
                                     : control_->palette().color(QPalette::Text));
            format.setUnderlineStyle(QTextCharFormat::WaveUnderline);
            appendMark(range, format);
        }
    }
    if (sourceSelections_) {
        QTextCharFormat format;
        format.setBackground(control_->palette().color(QPalette::Highlight));
        format.setForeground(control_->palette().color(QPalette::HighlightedText));
        for (std::size_t i = 0; i < sourceSelections_->ranges.size(); ++i) {
            if (i == sourceSelections_->primary) continue;
            const auto range = sourceSelections_->ranges[i];
            if (range.anchor != range.caret)
                appendMark({std::min(range.anchor, range.caret), std::max(range.anchor, range.caret)}, format);
        }
    }
    control_->setExtraSelections(projected);
    control_->viewport()->update();
}

std::optional<std::size_t> Editor::workspaceOccurrence(bool forward) const {
    const auto native = workspaceCaret();
    if (!native || native->offset != occurrenceCaret_ ||
        !hick_editor_snapshot_matches(occurrenceSource_.get(), snapshot_.get())) return std::nullopt;
    std::optional<std::size_t> wrap, previous;
    for (const auto& mark : occurrences_) {
        const auto& range = mark.range;
        if (range.start <= occurrenceCaret_ && occurrenceCaret_ < range.end) continue;
        if (forward && range.start > occurrenceCaret_) return range.start;
        if (!wrap || !forward) wrap = range.start;
        if (range.start < occurrenceCaret_) previous = range.start;
    }
    return !forward && previous ? previous : wrap;
}

bool Editor::moveToWorkspaceOccurrence(bool forward) {
    const auto target = workspaceOccurrence(forward);
    if (!target) return false;
    clearWorkspaceCaretMarks();
    installNearSelection({*target, *target});
    return true;
}

bool Editor::setSourceBlocks(const HickEditorSnapshot* source, std::vector<SourceBlock> blocks) {
    if (!hick_editor_snapshot_matches(source, snapshot_.get())) return false;
    auto next = projectSourceBlocks(source, std::move(blocks));
    if (!next) return false;
    installSourceBlocks(std::move(*next));
    return true;
}

std::optional<Editor::BlockProjection> Editor::projectSourceBlocks(const HickEditorSnapshot* source,
                                                                  std::vector<SourceBlock> blocks) {
    BlockProjection projection;
    projection.entries.reserve(blocks.size());
    QSet<QString> ids;
    std::size_t through = 0;
    const auto lines = hick_editor_line_count(source);
    for (auto& block : blocks) {
        HickEditorRange first{}, last{};
        if (block.endLine <= block.firstLine || block.endLine > lines ||
            block.id.isEmpty() || !block.makePreview || ids.contains(block.id) ||
            hick_editor_line_utf16(source, block.firstLine, &first) != HICK_EDITOR_OK ||
            hick_editor_line_utf16(source, block.endLine - 1, &last) != HICK_EDITOR_OK) return std::nullopt;
        const auto range = block.inlineRange.value_or(HickEditorRange{first.start, last.end});
        if (range.start < through) return std::nullopt;
        if (!projection.entries.empty() && block.firstLine < projection.entries.back().source.endLine
            && !(block.inlineRange && projection.entries.back().source.inlineRange)) return std::nullopt;
        if (block.inlineRange) {
            if (block.endLine != block.firstLine + 1 || range.start < first.start || range.end > first.end
                || range.start >= range.end || range.end - range.start > windowLimit) return std::nullopt;
            const auto literal = readSnapshot(source, range);
            if (!literal || literal->contains(u'\n') || literal->contains(u'\r')
                || literal->contains(QChar::LineSeparator) || literal->contains(QChar::ParagraphSeparator)) return std::nullopt;
            projection.hasInline = true;
        }
        through = range.end;
        ids.insert(block.id);
        projection.entries.push_back({std::move(block), range, last.start});
    }
    return projection;
}

void Editor::installSourceBlocks(BlockProjection projection) {
    const bool hadInline = hasInlineBlocks_;
    hasInlineBlocks_ = projection.hasInline;
    ++blocksGeneration_;
    blocks_ = std::move(projection.entries);
    blockSource_ = captureSource();
    if (softWrap_ == SoftWrap::Prose && (hasInlineBlocks_ || hadInline)) refreshViewport();
    scheduleBlocks();
}

void Editor::clearBlocks(bool reflow) {
    const bool hadInline = std::exchange(hasInlineBlocks_, false);
    ++blocksGeneration_;
    blocks_.clear();
    blockSource_.reset();
    const auto views = std::exchange(blockViews_, {});
    for (const auto& view : views) {
        if (!view) continue;
        view->hide();
        view->deleteLater();
    }
    if (reflow && hadInline && softWrap_ == SoftWrap::Prose) refreshViewport();
}

void Editor::scheduleBlocks() {
    if (!blockSource_) return;
    if (!hick_editor_snapshot_matches(blockSource_.get(), snapshot_.get())) {
        clearBlocks();
        return;
    }
    if (blocksQueued_) return;
    blocksQueued_ = true;
    QTimer::singleShot(0, this, [this] {
        blocksQueued_ = false;
        refreshBlocks();
    });
}

void Editor::refreshBlocks() {
    if (!blockSource_) return;
    auto* viewport = control_->viewport();
    const auto viewRect = viewport->rect();
    QSet<QString> visible;
    const auto active = selection();
    const auto selectionStart = std::min(active.anchor, active.caret);
    const auto selectionEnd = std::max(active.anchor, active.caret);
    const auto first = units(window_.first + control_->topLine());
    const auto last = units(window_.first + control_->cursorForPosition(viewRect.bottomLeft()).blockNumber());
    auto block = std::upper_bound(blocks_.begin(), blocks_.end(), first,
        [](std::size_t line, const ProjectedBlock& entry) { return line < entry.source.endLine; });
    HickEditorRange offsets{window_.source(0), window_.source(window_.text.size())};
    if (hasInlineBlocks_) {
        if (const auto local = control_->visiblePreviewOffsets(); local && local->end <= units(window_.text.size()))
            offsets = {window_.source(qsizetype(local->start)), window_.source(qsizetype(local->end))};
        block = std::lower_bound(block, blocks_.end(), offsets.start,
            [](const ProjectedBlock& entry, std::size_t offset) { return entry.range.end < offset; });
    }
    for (; block != blocks_.end() && block->source.firstLine <= last; ++block) {
        const bool isInline = block->source.inlineRange.has_value();
        if (hasInlineBlocks_ && block->range.start > offsets.end) break;
        if (isInline && (block->range.start < offsets.start || block->range.end > offsets.end)) continue;
        const auto start = window_.local(block->range.start);
        const auto end = window_.local(isInline ? block->range.end : block->lastStart, isInline);
        if (!start || !end || !window_.local(block->range.end)) continue;
        QRect rect;
        if (isInline) {
            const auto bounds = control_->inlinePreviewRect(*start, *end);
            if (!bounds) continue;
            rect = *bounds;
        } else {
            QTextCursor cursor(control_->document());
            cursor.setPosition(*start);
            const auto top = control_->cursorRect(cursor).top();
            cursor.setPosition(*end);
            const auto bottom = control_->cursorRect(cursor).bottom();
            rect = QRect(0, top, viewRect.width(), bottom - top + 1);
        }
        if (!rect.intersects(viewRect)) continue;
        const auto id = block->source.id;
        visible.insert(id);
        auto view = blockViews_.value(id);
        const bool terminal = !isInline && block->source.endLine == lineCount() && selectionStart == block->range.end;
        const bool reveals = terminal || (selectionStart < block->range.end && selectionEnd >= block->range.start);
        if (reveals || control_->composing()) {
            if (view) view->hide();
            continue;
        }
        if (!view) {
            const auto factory = block->source.makePreview;
            const auto generation = blocksGeneration_;
            const QPointer<Editor> owner(this);
            view = new QWidget(viewport);
            view->setBackgroundRole(QPalette::Base);
            view->setAutoFillBackground(true);
            auto* content = factory(view);
            if (!owner) return;
            if (generation != blocksGeneration_ || !view || !content || content == view ||
                content->parentWidget() != view) {
                if (view) view->deleteLater();
                if (generation != blocksGeneration_) return;
                continue;
            }
            auto* layout = new QVBoxLayout(view);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSizeConstraint(QLayout::SetNoConstraint);
            layout->addWidget(content);
            blockViews_.insert(id, view);
        }
        const auto* content = view->layout()->itemAt(0)->widget();
        if (content->property("hickorySourceHeightForWidth").toBool() && content->heightForWidth(rect.width()) > rect.height()) {
            view->hide();
            continue;
        }
        view->setAttribute(Qt::WA_TransparentForMouseEvents, isInline || !block->source.interactive);
        if (view->geometry() != rect) view->setGeometry(rect);
        if (view->isHidden()) view->show();
    }
    for (auto view = blockViews_.begin(); view != blockViews_.end();) {
        if (visible.contains(view.key())) { ++view; continue; }
        if (*view) {
            (*view)->hide();
            (*view)->deleteLater();
        }
        view = blockViews_.erase(view);
    }
}

#ifdef HICK_EDITOR_QT_MARKDOWN
namespace {
// A table may mount while the workspace is still checking source authority.
// Ask the current source control before opening a delegate in a literal cell.
class MarkdownTable final : public QTableWidget {
public:
    MarkdownTable(int rows, int columns, QPlainTextEdit& source, QWidget* parent, std::function<void()> changed)
        : QTableWidget(rows, columns, parent), source_(source) {
        setProperty("hickorySourceHeightForWidth", true);
        horizontalHeader()->setFixedHeight(horizontalHeader()->fontMetrics().height() + 6);
        verticalHeader()->setMinimumSectionSize(fontMetrics().height() + 2);
        verticalHeader()->setDefaultAlignment(Qt::AlignRight | Qt::AlignVCenter);
        verticalHeader()->setStyleSheet(QStringLiteral(
            "QHeaderView { background: palette(alternate-base); border: 1px solid palette(mid); }"
            "QHeaderView::section { background: palette(alternate-base); border: none; padding-right: 4px; }"
            "QHeaderView::section:checked { color: palette(highlight); font-weight: bold; }"));
        verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        connect(horizontalHeader(), &QHeaderView::sectionResized, this, changed);
        connect(horizontalScrollBar(), &QScrollBar::rangeChanged, this, std::move(changed));
    }

    int heightForWidth(int width) const override {
        const auto frame = 2 * frameWidth();
        const auto columns = width - frame - verticalHeader()->sizeHint().width()
            - (rowCount() > 1 ? verticalScrollBar()->sizeHint().width() : 0);
        const auto horizontal = horizontalHeader()->length() > columns ? horizontalScrollBar()->sizeHint().height() : 0;
        return frame + horizontalHeader()->height() + horizontal
            + (rowCount() ? verticalHeader()->minimumSectionSize() : 0);
    }

protected:
    bool edit(const QModelIndex& index, EditTrigger trigger, QEvent* event) override {
        return !source_.isReadOnly() && QTableWidget::edit(index, trigger, event);
    }

private:
    QPlainTextEdit& source_;
};
}

void Editor::setMarkdownProseFont(const QFont& prose, const QFont& code) {
    if (proseFont_ == prose && literalFont_ == code) return;
    proseFont_ = prose;
    literalFont_ = code;
    refreshStyles();
}

void Editor::setMarkdownTablesEnabled(bool enabled) {
    if (markdownEnabled_ == enabled) return;
    markdownEnabled_ = enabled;
    ++markdownConfiguration_;
    if (enabled) scheduleMarkdownTables();
    else {
        if (markdownTimer_) markdownTimer_->stop();
        clearBlocks(true);
    }
}

void Editor::setMarkdownEquationRenderer(EquationRenderer renderer, EquationRenderer inlineRenderer) {
    equationRenderer_ = std::move(renderer);
    inlineEquationRenderer_ = std::move(inlineRenderer);
    ++markdownConfiguration_;
    if (!markdownEnabled_) return;
    clearBlocks(true);
    scheduleMarkdownTables();
}

#ifdef HICK_EDITOR_QT_KATEX
namespace {
class EquationPage final : public QWebEnginePage {
public:
    explicit EquationPage(QUrl base, QObject* parent) : QWebEnginePage(parent), base_(std::move(base)) {}

protected:
    bool acceptNavigationRequest(const QUrl& url, NavigationType type, bool main) override {
        if (loaded_ || !main || (type != NavigationTypeTyped && type != NavigationTypeOther) ||
            (url.scheme() != QStringLiteral("data") && url != base_)) return false;
        // setHtml issues a synthetic top-level navigation. The preview has no
        // editor actions that navigate after that initial load.
        loaded_ = true;
        return true;
    }

private:
    QUrl base_;
    bool loaded_ = false;
};
}

Editor::EquationRenderer Editor::katexRenderer(const QString& directory, bool inlineEquation) {
    const QDir assets(directory);
    if (!QFileInfo(assets.filePath(QStringLiteral("katex.min.js"))).isReadable() ||
        !QFileInfo(assets.filePath(QStringLiteral("katex.min.css"))).isReadable()) return {};
    const auto base = QUrl::fromLocalFile(assets.absolutePath() + u'/');
    return [base, inlineEquation](const QString& formula, QWidget* parent) {
        auto* view = new QWebEngineView(parent);
        view->setFocusPolicy(Qt::NoFocus);
        view->setContextMenuPolicy(Qt::NoContextMenu);
        view->setPage(new EquationPage(base, view));
        view->page()->setBackgroundColor(Qt::transparent);
        auto* settings = view->settings();
        settings->setAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls, false);
        settings->setAttribute(QWebEngineSettings::JavascriptCanOpenWindows, false);
        settings->setAttribute(QWebEngineSettings::DnsPrefetchEnabled, false);
        settings->setAttribute(QWebEngineSettings::NavigateOnDropEnabled, false);
        const auto encoded = QString::fromLatin1(formula.toUtf8().toBase64());
        const auto color = parent->palette().color(QPalette::Text).name();
        view->setHtml(QString::fromUtf8(R"html(<!doctype html>
<html><head><meta charset="utf-8">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; script-src file: 'nonce-hickory-equation'; style-src file: 'unsafe-inline'; font-src file:">
<link rel="stylesheet" href="katex.min.css"><style>
html,body { margin:0; width:100%; height:100%; overflow:hidden; background:transparent; color:%2 }
body { display:flex; justify-content:center; align-items:center; font:15px system-ui }
#formula { width:max-content; flex-shrink:0; }
.katex-display { margin:0 }
</style></head><body><div id="formula"></div>
<script src="katex.min.js"></script><script nonce="hickory-equation">
const output = document.querySelector('#formula');
const formula = new TextDecoder().decode(Uint8Array.from(atob('%1'), ch => ch.charCodeAt(0)));
output.textContent = formula;
if (globalThis.katex) {
    katex.render(formula, output, {displayMode:%3, trust:false, maxExpand:1000, throwOnError:false});
}
function fit() {
    output.style.transform = 'scale(' + Math.min(1,
        innerWidth / Math.max(1, output.offsetWidth),
        innerHeight / Math.max(1, output.offsetHeight)) + ')';
}
addEventListener('resize', fit);
document.fonts.ready.then(fit);
fit();
</script></body></html>)html").arg(encoded, color,
            inlineEquation ? QStringLiteral("false") : QStringLiteral("true")), base);
        return view;
    };
}
#endif

void Editor::scheduleMarkdownTables() {
    if (!markdownEnabled_) return;
    markdownOpeningRequested_ = true;
    markdownExactRequested_ = true;
    if (!markdownTimer_) {
        markdownTimer_ = new QTimer(this);
        markdownTimer_->setSingleShot(true);
        connect(markdownTimer_, &QTimer::timeout, this, &Editor::parseMarkdownTables);
    }
    markdownTimer_->start(100);
}

void Editor::parseMarkdownTables() {
    if (!markdownEnabled_ || markdownOpeningPending_) return;
    if (std::exchange(markdownOpeningRequested_, false)) {
        startMarkdownReading(true);
    } else if (!markdownExactPending_ && std::exchange(markdownExactRequested_, false)) {
        startMarkdownReading(false);
    }
}

void Editor::startMarkdownReading(bool opening) {
    using Reading = std::shared_ptr<BlockProjection>;
    auto captured = captureSource();
    auto revision = std::shared_ptr<HickEditorSnapshot>(captured.release(), hick_editor_release);
    auto promise = std::make_shared<QPromise<Reading>>();
    auto* watcher = new QFutureWatcher<Reading>(this);
    const auto configuration = markdownConfiguration_;
    const bool includeEquations = bool(equationRenderer_);
    const bool includeInline = bool(inlineEquationRenderer_);
    (opening ? markdownOpeningPending_ : markdownExactPending_) = true;
    promise->start();
    const auto current = [this, revision, configuration] {
        return markdownEnabled_ && configuration == markdownConfiguration_ &&
            hick_editor_snapshot_matches(revision.get(), snapshot_.get());
    };
    connect(watcher, &QFutureWatcher<Reading>::resultReadyAt, this, [this, watcher, current, opening](int index) {
        if (!current()) return;
        if (auto reading = watcher->resultAt(index)) {
            if (!opening && proseFont_) {
                typographySource_ = captureSource();
                literalRanges_ = std::move(reading->literals);
                refreshStyles();
            }
            installSourceBlocks(std::move(*reading));
        }
    });
    connect(watcher, &QFutureWatcher<Reading>::finished, this, [this, watcher, opening] {
        watcher->deleteLater();
        (opening ? markdownOpeningPending_ : markdownExactPending_) = false;
        if (!markdownTimer_->isActive()) parseMarkdownTables();
    });
    watcher->setFuture(promise->future());
    static QThreadPool openingWorkers;
    auto* workers = opening ? &openingWorkers : QThreadPool::globalInstance();
    workers->start([promise, revision, includeEquations, includeInline, owner = this, opening] {
        const auto read = [](HickEditorMarkdownTables* source) {
            const std::unique_ptr<HickEditorMarkdownTables, decltype(&hick_editor_markdown_tables_close)>
                index(source, hick_editor_markdown_tables_close);
            std::size_t size = 0;
            const auto* data = hick_editor_markdown_tables_data(index.get(), &size);
            return QJsonDocument::fromJson(QByteArray::fromRawData(
                reinterpret_cast<const char*>(data), qsizetype(size))).array();
        };
        const auto parse = includeInline ? hick_editor_markdown_rich
            : includeEquations ? hick_editor_markdown_blocks : hick_editor_markdown_tables;
        auto reading = read(opening ? hick_editor_markdown_opening(revision.get(), includeEquations, includeInline)
                                    : parse(revision.get()));
        if (opening && reading.isEmpty()) {
            promise->finish();
            return;
        }
        const auto label = opening ? QStringLiteral("markdown-opening-") : QStringLiteral("markdown-");
        std::vector<SourceBlock> blocks;
        blocks.reserve(std::size_t(reading.size()));
        for (const auto& entry : reading) {
            const auto table = entry.toObject();
            const auto rows = table.value(QStringLiteral("rows")).toArray();
            const auto first = std::size_t(table.value(QStringLiteral("first")).toInteger());
            const auto end = std::size_t(table.value(QStringLiteral("end")).toInteger());
            const auto equation = table.value(QStringLiteral("equation")).toString();
            if (!equation.isEmpty()) {
                const auto span = table.value(QStringLiteral("inline")).toArray();
                const bool inlined = !span.isEmpty();
                if (inlined ? !includeInline : !includeEquations) continue;
                std::optional<HickEditorRange> range;
                auto id = label + QStringLiteral("equation-%1").arg(first);
                if (span.size() == 2) {
                    range = HickEditorRange{std::size_t(span.at(0).toInteger()), std::size_t(span.at(1).toInteger())};
                    id = label + QStringLiteral("inline-equation-%1").arg(range->start);
                }
                blocks.push_back({first, end, id, [owner, equation, id, inlined](QWidget* parent) {
                    const auto renderer = inlined ? owner->inlineEquationRenderer_ : owner->equationRenderer_;
                    auto* view = renderer ? renderer(equation, parent) : nullptr;
                    if (view) view->setObjectName(id);
                    return view;
                }, false, range});
                continue;
            }
            const auto id = label + QStringLiteral("table-%1").arg(first);
            blocks.push_back({first, end, id, [owner, revision, rows, id](QWidget* parent) {
                const auto header = rows.at(0).toArray();
                auto* grid = new MarkdownTable(int(rows.size()) - 1, int(header.size()), *owner->control_, parent,
                    [owner] { if (owner) owner->scheduleBlocks(); });
                grid->setObjectName(id);
                QStringList headings;
                for (const auto& cell : header) headings.push_back(cell.toObject().value(QStringLiteral("text")).toString());
                grid->setHorizontalHeaderLabels(headings);
                QStringList rowNumbers;
                for (int i = 1; i < rows.size(); ++i) rowNumbers.push_back(QString::number(i + 1));
                grid->setVerticalHeaderLabels(rowNumbers);
                for (int i = 1; i < rows.size(); ++i) {
                    const auto row = rows.at(i).toArray();
                    for (int j = 0; j < row.size(); ++j) {
                        const auto cell = row.at(j).toObject();
                        auto* item = new QTableWidgetItem(cell.value(QStringLiteral("text")).toString());
                        if (!cell.value(QStringLiteral("range")).isArray())
                            item->setFlags(item->flags() & ~Qt::ItemIsEditable);
                        grid->setItem(i - 1, j, item);
                    }
                }
                connect(grid, &QTableWidget::itemChanged, grid, [owner, revision, rows, grid](QTableWidgetItem* item) {
                    const auto cell = rows.at(item->row() + 1).toArray().at(item->column()).toObject();
                    const auto range = cell.value(QStringLiteral("range")).toArray();
                    const auto text = item->text();
                    const auto utf8 = text.toUtf8();
                    const auto plain = hick_editor_markdown_cell_is_literal(
                        reinterpret_cast<const uint8_t*>(utf8.constData()), std::size_t(utf8.size()));
                    if (range.size() == 2 && plain && owner->replaceSource(revision.get(),
                        {std::size_t(range.at(0).toInteger()), std::size_t(range.at(1).toInteger())}, text)) return;
                    const QSignalBlocker blocked(grid);
                    item->setText(cell.value(QStringLiteral("text")).toString());
                });
                return grid;
            }, true});
        }
        if (auto projection = projectSourceBlocks(revision.get(), std::move(blocks))) {
            if (!opening) {
                const auto literals = read(hick_editor_markdown_literals(revision.get()));
                for (const auto& value : literals) {
                    const auto range = value.toArray();
                    if (range.size() == 2)
                        projection->literals.push_back({std::size_t(range.at(0).toInteger()), std::size_t(range.at(1).toInteger())});
                }
            }
            promise->addResult(std::make_shared<BlockProjection>(std::move(*projection)));
        }
        promise->finish();
    });
}
#endif

QPlainTextEdit* Editor::textControl() const { return control_; }
bool Editor::setSoftWrap(SoftWrap policy) {
    if (installing_ || control_->composing()) return false;
    if (softWrap_ == policy) return true;
    const auto selected = selection();
    const auto top = scroll_->value();
    softWrap_ = policy;
    if (policy != SoftWrap::Code) {
        codeWrapSource_.reset();
        codeWrapIndex_.reset();
        contextualWraps_.clear();
    }
    selectionGoalX_.reset();
    resizeRange();
    install(std::min(top, scroll_->maximum()), selected, true);
    return true;
}
QScrollBar* Editor::documentScrollBar() const { return scroll_; }
QScrollBar* Editor::longLineScrollBar() const { return longScroll_; }
Editor::Selection Editor::sourceSelection() const { return selection(); }

std::optional<Editor::WorkspaceView> Editor::workspaceView() const {
    if (installing_ || repairSelection_ || control_->composing()) return std::nullopt;
    const auto top = scroll_->value();
    HickEditorRange row{};
    if (hick_editor_line_utf16(snapshot_.get(), units(top), &row) != HICK_EDITOR_OK) return std::nullopt;
    const auto origin = window_.seams.empty() ? row.start
        : window_.source(control_->cursorForPosition(QPoint(0, 0)).position());
    const auto rect = control_->viewport()->rect();
    const auto sourceAt = [this](QPoint point) {
        return window_.source(control_->cursorForPosition(point).position());
    };
    std::size_t firstVisible = units(top), lastVisible = units(top);
    hick_editor_line_at(snapshot_.get(), sourceAt(rect.topLeft()), &firstVisible);
    hick_editor_line_at(snapshot_.get(), sourceAt(rect.bottomLeft()), &lastVisible);
    return WorkspaceView{selection(), top, origin,
        control_->horizontalScrollBar()->value(), horizontalRow_ ? longScroll_->value() : 0, firstVisible, lastVisible};
}

bool Editor::revealWorkspaceSelection(const HickEditorSnapshot* source, Selection selected,
                                      std::optional<WorkspaceView> viewport) {
    if (installing_ || repairSelection_ || control_->composing() ||
        !hick_editor_snapshot_matches(source, snapshot_.get())) return false;
    const auto lineAt = [this, source](std::size_t offset) -> std::optional<std::size_t> {
        std::size_t line = 0;
        if (hick_editor_line_at(source, offset, &line) != HICK_EDITOR_OK || splitsCrlf(offset)) return std::nullopt;
        return line;
    };
    if (!lineAt(selected.anchor) || !lineAt(selected.caret)) return false;
    if (viewport && (viewport->top < 0 || viewport->horizontal < 0 || viewport->column < 0 ||
        lineAt(viewport->origin) != units(viewport->top))) return false;
    selectionGoalX_.reset();
    clearWorkspaceCaretMarks();
    if (!viewport) {
        installNearSelection(selected);
        return !parked_;
    }
    resizeRange();
    install(std::min(viewport->top, scroll_->maximum()), selected, true, false, viewport->origin);
    if (horizontalRow_)
        panHorizontal(std::min(viewport->column, longScroll_->maximum()), selected);
    else
        control_->horizontalScrollBar()->setValue(viewport->horizontal);
    return true;
}

// The overview moves the existing projection. Native layout decides the
// last scroll position, including a partial row or a wrapped final line.
bool Editor::scrollWorkspaceMinimap(const HickEditorSnapshot* source, std::size_t line, bool end) {
    if (!workspaceView() || !hick_editor_snapshot_matches(source, snapshot_.get()) || line >= lineCount()) return false;
    const auto cap = scroll_->maximum();
    const auto top = softWrap_ != SoftWrap::Off && cap == 0 ? line : std::min(line, units(cap));
    install(int(top), selection());
    if (end) {
        auto* vertical = control_->verticalScrollBar();
        vertical->setValue(vertical->maximum());
    }
    return true;
}

// Linked field traversal can read a call signature at the moving end of the
// selection. Edit commands still require the ordinary unselected caret.
std::optional<Editor::WorkspaceCaret> Editor::workspaceCaret(bool includeLinked) const {
    if (installing_ || parked_ || repairSelection_ || sourceSelections_ || control_->composing() ||
        !control_->hasFocus() || !control_->isVisible()) return std::nullopt;
    const auto selected = selection();
    const auto [from, to] = std::minmax(selected.anchor, selected.caret);
    const bool linked = linkedContains({from, to});
    if (!linked ? from != to : !includeLinked) return std::nullopt;
    const auto rect = control_->cursorRect();
    if (!rect.intersects(control_->viewport()->rect())) return std::nullopt;
    return WorkspaceCaret{selected.caret, rect, linked, selected.anchor};
}

std::optional<Editor::WorkspaceCaret> Editor::workspacePointerHover(const QPoint& point) const {
    if (installing_ || repairSelection_ || control_->composing() || !control_->isVisible() ||
        !control_->viewport()->rect().contains(point)) return std::nullopt;
    auto cursor = control_->cursorForPosition(point);
    auto rect = control_->cursorRect(cursor);
    if (point.x() < rect.left() && cursor.positionInBlock() > 0) {
        cursor.movePosition(QTextCursor::PreviousCharacter);
        rect = control_->cursorRect(cursor);
    }
    if (cursor.atBlockEnd() || point.y() < rect.top() || point.y() > rect.bottom() || point.x() < rect.left())
        return std::nullopt;
    auto next = cursor;
    if (!next.movePosition(QTextCursor::NextCharacter)) return std::nullopt;
    const auto right = control_->cursorRect(next);
    const auto end = right.top() == rect.top() ? right.left() : rect.left() + control_->fontMetrics().averageCharWidth();
    if (point.x() >= end) return std::nullopt;
    const auto at = window_.source(cursor.position());
    return WorkspaceCaret{at, rect, false, at};
}

QString Editor::workspaceDiagnosticText(std::size_t at) const {
    if (!hick_editor_snapshot_matches(diagnosticSource_.get(), snapshot_.get())) return {};
    QStringList messages;
    for (const auto& [range, severity, message] : diagnostics_) {
        if (range.start > at || messages.size() == 4) break;
        if (range.end > at || range.start == at) messages.push_back(message);
    }
    return messages.join(QStringLiteral("\n\n"));
}

std::size_t Editor::lineCount() const { return hick_editor_line_count(snapshot_.get()); }

std::optional<QString> Editor::read(HickEditorRange range) const {
    return readSnapshot(snapshot_.get(), range);
}

std::optional<QString> Editor::readLine(std::size_t line) const {
    HickEditorRange range{};
    if (hick_editor_line_utf16(snapshot_.get(), line, &range) != HICK_EDITOR_OK) return std::nullopt;
    return read(range);
}

</qthost:copy>

## Load the viewport and preserve line endings

Read the viewport and nearby rows under a 32,768 UTF-16 unit cap. Qt uses
line feeds internally, so retain the positions of CR bytes removed from CRLF.
A standalone CR is displayed as a control character to keep it on its
source row. The map translates native ranges back to the raw source.

Measure actual window coverage after the UTF-16 cap and drop overscan when
it would consume the viewport. A source jump can load a bounded part of one
long logical line around its destination. Qt's line-start and line-end
commands use that same path for oversized lines. Preserve CRLF when the
window ends before the authored line ending or at a possible split.
Remember relative visual breaks for recently measured authored rows. An
edit before a row can move its source offset without changing its shape.
Use exact row text and the inline projection as the cache key. A new font,
viewport width, device scale, wrap policy or text option retires the cache.
Contextual code uses the authored row and its revision as the cache key,
since identical text may appear both inside and outside a multiline token.
The wrap-reuse replay shifts a row, then replaces it with a same-length
unbroken token to check that the old breaks disappear.

A plain drag starts with Qt's regular mouse selection. When the pointer
leaves the viewport vertically, a timer scrolls the source window and Qt
hit-tests the new visible rows. Keep the original source anchor until the
gesture ends, including when the pointer returns inside the viewport. A drag at
a horizontal edge of an oversized line pans those same source coordinates.
Remount the line slice before hit testing the clamped pointer so the caret
follows the new text while the anchor stays at the original press.

Qt's selection shortcuts reach the authored document edges and the true
ends of oversized lines. Vertical extension keeps the initial caret's pixel
column when Qt needs a different source window. Use Qt's cursor hit-testing
on the destination row so tabs and Unicode are measured by the same control.

Select All stores the complete source range and projects its intersection
into Qt's cursor while leaving the viewport in place. Clipboard commands and
the standard context menu use that range. A replacement of a parked selection
records the exact old slice and new text in the same history as native edits.

When the embedder enables balanced prose or code wrapping, Qt supplies native
glyph advances and Rust supplies the break offsets. The viewport inserts Qt
line separators inside an authored block so it keeps its block number and native
caret geometry. A separator and its indentation occupy one source boundary.
A collapsed selection can retain the preceding visual row when a refresh
or Undo restores that boundary. Clipboard and undo continue to use the
original source range.
Shape complete authored rows throughout the bounded native window. A row
that crosses a window edge keeps the horizontal slice of its literal text.
In code mode, build a Rust lexical index over the snapshot. Delegate a large
snapshot to one worker, keep isolated wrapping available until it finishes,
and compare the revision before reflowing the current source and selection.
Qt measures the visible row, and the Rust window also includes its authored
ending. Give the ending zero display width while retaining its source units.

<qthost:copy id="editor-qt-window">
std::size_t Editor::Window::source(qsizetype local) const {
    const auto found = std::upper_bound(seams.begin(), seams.end(), local,
        [](qsizetype value, const Seam& point) { return value < point.begin; });
    if (found != seams.begin()) {
        const auto& point = *std::prev(found);
        local = point.raw + std::max<qsizetype>(0, local - point.end);
    }
    return rawSource(local);
}

std::size_t Editor::Window::rawSource(qsizetype raw) const {
    const auto crs = std::lower_bound(removedCr.begin(), removedCr.end(), raw) - removedCr.begin();
    return start + raw + crs;
}

std::optional<int> Editor::Window::local(std::size_t offset, bool beforeSeam) const {
    qsizetype low = 0;
    auto high = text.size();
    while (low < high) {
        const auto middle = low + (high - low) / 2;
        if (source(middle) < offset) low = middle + 1;
        else high = middle;
    }
    if (source(low) != offset) return std::nullopt;
    if (!beforeSeam) {
        if (const auto* point = seam(low)) return int(point->end);
    }
    return int(low);
}

const Editor::Window::Seam* Editor::Window::seam(qsizetype local) const {
    const auto found = std::upper_bound(seams.begin(), seams.end(), local,
        [](qsizetype value, const Seam& point) { return value < point.begin; });
    if (found == seams.begin()) return nullptr;
    const auto& point = *std::prev(found);
    return local <= point.end ? &point : nullptr;
}

Editor::Window Editor::readWindow(int first, int last, std::size_t start) const {
    HickEditorRange tail{};
    if (hick_editor_line_utf16(snapshot_.get(), units(last), &tail) != HICK_EDITOR_OK || start > tail.end) {
        return {};
    }
    HickEditorRange head{};
    const auto budget = softWrap_ == SoftWrap::Off
        && hick_editor_line_utf16(snapshot_.get(), units(first), &head) == HICK_EDITOR_OK
        && head.end - head.start > windowLimit ? horizontalBudget() : windowLimit;
    auto stop = start + std::min(tail.end - start, budget);
    auto raw = read({start, stop});
    if (!raw && stop > start) raw = read({start, --stop});
    Window result{first, first, start, {}, {}};
    if (!raw) return result;
    if (raw->endsWith(u'\r') && stop < hick_editor_utf16_length(snapshot_.get())
        && read({stop, stop + 1}) == QStringLiteral("\n")) {
        raw->chop(1);
        --stop;
    }
    std::size_t actualLast = 0;
    if (hick_editor_line_at(snapshot_.get(), stop, &actualLast) == HICK_EDITOR_OK) {
        result.last = int(std::min(actualLast, units(last)));
    }
    HickEditorRange firstLine{};
    if (hick_editor_line_utf16(snapshot_.get(), units(first), &firstLine) == HICK_EDITOR_OK
        && stop < firstLine.end && firstLine.end - firstLine.start >= 2) {
        result.clippedCrlf = read({firstLine.end - 2, firstLine.end}) == QStringLiteral("\r\n");
    }
    const auto input = QStringView(*raw);
    for (qsizetype i = 0; i < input.size(); ++i) {
        if (input.at(i) == u'\r') {
            if (i + 1 < input.size() && input.at(i + 1) == u'\n') {
                result.removedCr.push_back(result.text.size());
                result.text.append(u'\n');
                ++i;
            } else {
                result.text.append(u'\u240d');
            }
        } else {
            result.text.append(input.at(i));
        }
    }
    return result;
}

namespace {
std::optional<std::uint32_t> wrapUnits(qreal pixels) {
    const auto scaled = std::round(pixels * 64);
    if (!std::isfinite(scaled) || scaled < 0 || scaled > std::numeric_limits<std::uint32_t>::max()) return std::nullopt;
    return std::uint32_t(scaled);
}

struct QtWrapMeasure {
    QTextLine line;
    qreal origin;
    std::vector<int> offsets;
};

bool wrapAdvance(void* data, std::size_t byte, std::uint32_t* value) {
    const auto& measure = *static_cast<QtWrapMeasure*>(data);
    if (byte >= measure.offsets.size()) return false;
    const auto offset = measure.offsets[byte];
    if (offset < 0) return false;
    const auto units = wrapUnits(measure.line.cursorToX(offset) - measure.origin);
    if (!units) return false;
    *value = *units;
    return true;
}
} // namespace

bool Editor::WrapSettings::operator==(const WrapSettings& other) const {
    return font == other.font && width == other.width && indent == other.indent
        && dpiX == other.dpiX && dpiY == other.dpiY && scale == other.scale && policy == other.policy
        && option.alignment() == other.option.alignment() && option.textDirection() == other.option.textDirection()
        && option.wrapMode() == other.option.wrapMode() && option.flags() == other.option.flags()
        && option.tabStopDistance() == other.option.tabStopDistance() && option.tabs() == other.option.tabs()
        && option.useDesignMetrics() == other.option.useDesignMetrics();
}

void Editor::prepareCodeWrapIndex() {
    if (softWrap_ != SoftWrap::Code) return;
    if (hick_editor_snapshot_matches(codeWrapSource_.get(), snapshot_.get())) return;
    codeWrapSource_.reset();
    codeWrapIndex_.reset();
    contextualWraps_.clear();
    if (lineCount() <= 1) return;
    const auto size = hick_editor_utf16_length(snapshot_.get());
    const auto build = [size](const HickEditorSnapshot* source) {
        return CodeWrapIndex(hick_editor_code_wrap_index_snapshot(source, 0, size), hick_editor_code_wrap_index_close);
    };
    if (size <= 262'144) {
        codeWrapSource_ = std::shared_ptr<HickEditorSnapshot>(captureSource());
        codeWrapIndex_ = build(codeWrapSource_.get());
        return;
    }
    if (codeWrapPending_) return;
    auto source = std::shared_ptr<HickEditorSnapshot>(captureSource());
    if (!source) return;
    auto promise = std::make_shared<QPromise<CodeWrapIndex>>();
    auto* job = new QFutureWatcher<CodeWrapIndex>(this);
    codeWrapPending_ = true;
    promise->start();
    connect(job, &QFutureWatcher<CodeWrapIndex>::finished, this, [this, job, source] {
        job->deleteLater();
        codeWrapPending_ = false;
        if (softWrap_ != SoftWrap::Code) return;
        if (!hick_editor_snapshot_matches(source.get(), snapshot_.get())) {
            prepareCodeWrapIndex();
            return;
        }
        codeWrapSource_ = source;
        codeWrapIndex_ = job->result();
        contextualWraps_.clear();
        if (!codeWrapIndex_) return;
        const auto position = control_->topVisualOffset();
        refreshViewport(position && !control_->composing() ? std::optional(window_.source(*position)) : std::nullopt);
    });
    job->setFuture(promise->future());
    QThreadPool::globalInstance()->start([source, promise, build] {
        promise->addResult(build(source.get()));
        promise->finish();
    });
}

void Editor::projectSoftWrap(Window& window) {
    if (softWrap_ == SoftWrap::Off || window.text.isEmpty()) return;
    const auto margin = control_->document()->documentMargin();
    const auto option = control_->document()->defaultTextOption();
    const auto width = wrapUnits(control_->viewport()->width() - 2 * margin);
    const QFontMetricsF metrics(control_->font(), control_);
    const bool code = softWrap_ == SoftWrap::Code;
    const bool inlineProse = !code && hasInlineBlocks_
        && hick_editor_snapshot_matches(blockSource_.get(), snapshot_.get());
    const auto indent = wrapUnits(code ? metrics.horizontalAdvance(QStringLiteral("  ")) : 0);
    if (!width || !indent || *width <= *indent || *width < 24 * 64) return;
    if (code) prepareCodeWrapIndex();
    const bool hasContext = code && codeWrapIndex_
        && hick_editor_snapshot_matches(codeWrapSource_.get(), snapshot_.get());
    WrapSettings settings{control_->font(), option, *width, *indent, control_->logicalDpiX(),
        control_->logicalDpiY(), control_->devicePixelRatioF(), softWrap_};
    if (!wrapSettings_ || !(*wrapSettings_ == settings)) {
        measuredWraps_.clear();
        contextualWraps_.clear();
        wrapSettings_ = std::move(settings);
    }
    const auto content = QStringView(window.text);
    QString display;
    qsizetype begin = 0;
    auto sourceRow = units(window.first);
    while (begin < content.size()) {
        const auto newline = content.indexOf(u'\n', begin);
        const auto end = newline < 0 ? content.size() : newline;
        const auto next = newline < 0 ? end : end + 1;
        const auto row = content.mid(begin, end - begin);
        auto consumed = begin;
        // The interior rows already include both authored boundaries. Check
        // only the two edges, where the native window can cut a line short.
        bool complete = true;
        if (begin == 0 || newline < 0) {
            HickEditorRange authored{};
            complete = hick_editor_line_utf16(snapshot_.get(), sourceRow, &authored) == HICK_EDITOR_OK
                && (begin != 0 || window.start == authored.start)
                && (newline >= 0 || window.rawSource(end) == authored.end);
        }
        if (!row.isEmpty() && complete
            && !row.contains(QChar::LineSeparator) && !row.contains(QChar::ParagraphSeparator)) {
            const auto text = row.toString();
            QString projection;
            std::vector<int> projectedOffsets;
            if (inlineProse) {
                const auto sourceStart = window.rawSource(begin);
                const auto sourceEnd = sourceStart + units(row.size());
                auto entry = std::lower_bound(blocks_.begin(), blocks_.end(), sourceStart,
                    [](const ProjectedBlock& block, std::size_t offset) { return block.range.start < offset; });
                int through = 0;
                auto appendLiteral = [&](int to) {
                    projection.append(row.mid(through, to - through));
                    for (int at = through; at < to; ++at) projectedOffsets.push_back(at);
                };
                for (; entry != blocks_.end() && entry->range.start < sourceEnd; ++entry) {
                    if (!entry->source.inlineRange || entry->range.end > sourceEnd) continue;
                    const auto start = int(entry->range.start - sourceStart);
                    appendLiteral(start);
                    projection.append(QChar::ObjectReplacementCharacter);
                    projectedOffsets.push_back(start);
                    through = int(entry->range.end - sourceStart);
                }
                if (!projectedOffsets.empty()) appendLiteral(int(row.size()));
            }
            // A displayed control symbol can stand for a one-byte authored CR.
            const bool mayContainCr = hasContext && row.contains(QChar(0x240d));
            const auto authored = mayContainCr ? read({window.rawSource(begin), window.rawSource(end)}) : std::nullopt;
            const bool contextual = hasContext && (!mayContainCr || (authored && authored->size() == row.size()));
            const auto* cached = contextual ? contextualWraps_.object(sourceRow) : measuredWraps_.object(text);
            std::vector<RowBreaks::Break> measured;
            const bool reuse = cached && cached->projection == projection && cached->inlineOffsets == projectedOffsets;
            if (!reuse && metrics.horizontalAdvance(text, option) * 64 > *width) {
                const auto breakText = !projectedOffsets.empty() ? QStringView(projection)
                    : contextual && authored ? QStringView(*authored) : row;
                const auto utf8 = breakText.toUtf8();
                QTextLayout shape(text, control_->font(), control_);
                shape.setTextOption(option);
                shape.beginLayout();
                auto line = shape.createLine();
                if (line.isValid()) line.setNumColumns(int(row.size()));
                shape.endLayout();
                if (line.isValid()) {
                    QtWrapMeasure measure{line, line.cursorToX(0), std::vector<int>(std::size_t(utf8.size() + 1), -1)};
                    qsizetype byte = 0;
                    for (int offset = 0; offset < breakText.size();) {
                        measure.offsets[std::size_t(byte)] = projectedOffsets.empty() ? offset : projectedOffsets[offset];
                        const auto scalar = breakText.at(offset).unicode();
                        if (breakText.at(offset).isHighSurrogate() && offset + 1 < breakText.size()
                            && breakText.at(offset + 1).isLowSurrogate()) {
                            offset += 2;
                            byte += 4;
                        } else {
                            ++offset;
                            byte += scalar < 0x80 ? 1 : scalar < 0x800 ? 2 : 3;
                        }
                    }
                    measure.offsets[std::size_t(byte)] = int(row.size());
                    if (contextual) {
                        const auto ending = window.rawSource(next) - window.rawSource(end);
                        measure.offsets.resize(measure.offsets.size() + ending, int(row.size()));
                    }
                    const auto* bytes = reinterpret_cast<const uint8_t*>(utf8.constData());
                    auto* layout = contextual
                        ? hick_editor_code_wrap_window(codeWrapIndex_.get(), window.rawSource(begin),
                            window.rawSource(next), *width, *indent, &measure, wrapAdvance)
                        : nullptr;
                    if (!layout) {
                        layout = code ? hick_editor_wrap_code(bytes, utf8.size(), *width, *indent, &measure, wrapAdvance)
                            : hick_editor_wrap_prose(bytes, utf8.size(), *width, true, &measure, wrapAdvance);
                    }
                    const std::unique_ptr<HickEditorWrap, decltype(&hick_editor_wrap_close)> wrapped(layout, hick_editor_wrap_close);
                    const auto count = hick_editor_wrap_count(wrapped.get());
                    // The break before a continuation uses that row's own indent.
                    for (std::size_t index = 1; index < count; ++index) {
                        HickEditorWrapRow continuation{};
                        if (!hick_editor_wrap_row(wrapped.get(), index, &continuation)) break;
                        measured.push_back({measure.offsets[continuation.start], continuation.indent != 0});
                    }
                }
            }
            for (const auto& fragment : reuse ? cached->breaks : measured) {
                const auto at = begin + fragment.offset;
                if (at <= consumed || at >= end) break;
                display.append(content.mid(consumed, at - consumed));
                const auto start = display.size();
                display.append(QChar::LineSeparator);
                if (fragment.indent) display.append(QStringLiteral("  "));
                window.seams.push_back({at, start, display.size()});
                consumed = at;
            }
            if (!reuse) {
                const auto charge = text.size() + projection.size() + qsizetype(projectedOffsets.size())
                    + 2 * qsizetype(measured.size());
                auto* entry = new RowBreaks{std::move(projection), std::move(projectedOffsets), std::move(measured)};
                if (contextual) contextualWraps_.insert(sourceRow, entry, charge);
                else measuredWraps_.insert(text, entry, charge);
            }
        }
        display.append(content.mid(consumed, next - consumed));
        begin = next;
        ++sourceRow;
    }
    if (!window.seams.empty()) window.text = std::move(display);
}

QString Editor::nativeWindowText() const {
    if (window_.seams.empty()) return control_->toPlainText();
    return control_->document()->toRawText().replace(QChar::ParagraphSeparator, u'\n');
}

</qthost:copy>

Move the native control's internal scroll within the loaded window. When a
scroll leaves the window, rebase it around the new top line and keep a
selection outside the window in source coordinates. A pointer press can
place a new caret. Typing resumes a parked selection by revealing its source.
Resolve Qt's document-start and document-end shortcuts against the Rust
snapshot. A move collapses the selection at that endpoint. A selection
shortcut keeps the original anchor even when it falls outside the new window.

Before Qt handles a font or viewport change, convert its first visible
visual row to a source offset. A queued resize can reuse that offset while
the old window generation is current. Lay out the projected block at the new
width, locate the visual row containing the offset, and restore the native
scrollbar there independently of the selection.

When the top visible line exceeds the native text window, give it one
scrollbar over its source columns. Reuse the loaded span for nearby motion
and reload around a distant destination. Qt still supplies the pixel
geometry for that span. Keep the authored selection while panning and leave
ordinary lines on the platform's own horizontal scrollbar.

A fixed 32,768-unit native slice is still too expensive for an oversized line
with many color emoji: Qt can decode glyph PNGs while recomputing advances for
each key. In unwrapped oversized rows, budget four viewport widths with a
512-unit floor and retain nearby source context. Steady horizontal wheel
replay showed that the earlier 1,024-unit floor still shaped too many color
glyphs per paint on narrow viewports; four viewport widths retain room for
panning while the smaller floor bounds that work more tightly. Center distant carets using
that same budget and pan with a quarter-window overlap. Keep the 32,768-unit
ceiling and existing wrapped-row policy. Source selection and history remain
in the Rust document, independently of the smaller native shaping window.

The horizontal source scrollbar can request a different native text slice while
an IME owns preedit. Do not replace that composing document. Coalesce the latest
horizontal request and apply it after commit, cancellation or focus-out cleanup.
Refresh deferred viewport geometry first, then use the current source selection
for the pan. Moving the scrollbar is display state; it does not authorize a
source edit or publish a candidate before the input method commits it. The
platform may send a trailing empty cleanup after commit. When there is no active
composition, text, replacement or attribute request, accept it without revealing
a parked source caret or disturbing the viewport the user requested.

<qthost:copy id="editor-qt-scroll">
int Editor::visibleRows() const {
    const int height = std::max(1, QFontMetrics(control_->font()).lineSpacing());
    return std::max(1, (control_->viewportHeight() - 2 * int(control_->document()->documentMargin())) / height);
}

Editor::Selection Editor::selection() const {
    if (const auto composing = control_->compositionSelection()) return *composing;
    if (repairSelection_) return *repairSelection_;
    if (parked_) return *parked_;
    const auto cursor = control_->textCursor();
    const auto* seam = cursor.hasSelection() ? nullptr : window_.seam(cursor.position());
    return {window_.source(cursor.anchor()), window_.source(cursor.position()),
            seam && cursor.position() == seam->begin};
}

void Editor::projectSelection(Selection selected) {
    if (sourceSelections_) {
        const auto& primary = sourceSelections_->ranges[sourceSelections_->primary];
        if (primary.anchor != selected.anchor || primary.caret != selected.caret) clearSourceSelections();
    }
    const bool collapsed = selected.anchor == selected.caret;
    const auto anchor = window_.local(selected.anchor, collapsed ? selected.beforeWrap : selected.anchor > selected.caret);
    const auto caret = collapsed ? anchor : window_.local(selected.caret, selected.caret > selected.anchor);
    parked_ = anchor && caret ? std::nullopt : std::optional(selected);
    const auto edge = [this](std::size_t offset) { return offset <= window_.start ? 0 : int(window_.text.size()); };
    auto cursor = control_->textCursor();
    cursor.setPosition(anchor.value_or(edge(selected.anchor)));
    cursor.setPosition(caret.value_or(edge(selected.caret)), QTextCursor::KeepAnchor);
    control_->setTextCursor(cursor);
    scheduleBlocks();
#ifdef HICK_EDITOR_QT_COLLABORATION
    if (localSelectionChanged_) localSelectionChanged_();
#endif
}

void Editor::selectAll() {
    clearSourceSelections();
    selectionGoalX_.reset();
    QScopedValueRollback guard(installing_, true);
    const auto v = control_->verticalScrollBar()->value();
    const auto h = control_->horizontalScrollBar()->value();
    projectSelection({0, hick_editor_utf16_length(snapshot_.get())});
    control_->verticalScrollBar()->setValue(v);
    control_->horizontalScrollBar()->setValue(h);
}

void Editor::finishCompositionViewport() {
    if (control_->composing()) return;
    if (styleRefreshPending_) refreshStyles();
    const auto column = std::exchange(deferredHorizontal_, std::nullopt);
    if (resizeDeferred_) refreshViewport();
    if (column) panHorizontal(*column, selection());
}

void Editor::refreshViewport(std::optional<std::size_t> reading) {
    resizeDeferred_ = control_->composing();
    if (resizeDeferred_) return;
    const auto selected = selection();
    std::size_t line = 0;
    if (reading && hick_editor_line_at(snapshot_.get(), *reading, &line) != HICK_EDITOR_OK) reading.reset();
    resizeRange();
    const auto top = reading ? int(std::min(line, units(scroll_->maximum()))) : scroll_->value();
    install(top, selected, true, !parked_ && !reading, reading);
}

void Editor::resizeRange() {
    QScopedValueRollback guard(installing_, true);
    const int rows = visibleRows();
    const auto total = std::min<std::size_t>(lineCount(), std::numeric_limits<int>::max());
    const bool nativeOnly = softWrap_ != SoftWrap::Off && total <= units(rows)
        && hick_editor_utf16_length(snapshot_.get()) <= windowLimit;
    const auto maximum = nativeOnly ? 0 : std::max(0, int(total) - (softWrap_ == SoftWrap::Off ? rows : 1));
    control_->setVerticalScrollBarPolicy(nativeOnly ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
    scroll_->setRange(0, maximum);
    scroll_->setPageStep(rows);
    scroll_->setVisible(maximum != 0);
}

int Editor::horizontalColumns() const {
    const auto width = std::max(1, QFontMetrics(control_->font()).horizontalAdvance(QLatin1Char('0')));
    return std::max(1, (control_->viewport()->width() - 2 * int(control_->document()->documentMargin())) / width);
}

std::size_t Editor::horizontalBudget() const {
    return std::min(windowLimit, std::max<std::size_t>(512, units(horizontalColumns()) * 4));
}

void Editor::configureHorizontal(int top, Selection selected, bool followCaret) {
    HickEditorRange row{};
    const bool oversized = hick_editor_line_utf16(snapshot_.get(), units(top), &row) == HICK_EDITOR_OK
        && row.end - row.start > windowLimit;
    if (!oversized) {
        if (!horizontalRow_) return;
        horizontalRow_.reset();
        longScroll_->hide();
        control_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        control_->horizontalScrollBar()->setValue(0);
        return;
    }
    const auto columns = horizontalColumns();
    const bool changedRow = horizontalRow_ != top;
    auto column = changedRow ? 0 : longScroll_->value();
    horizontalRow_ = top;
    if (changedRow) {
        control_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        longScroll_->show();
    }
    const auto length = row.end - row.start;
    const auto maximum = int(std::min(units(std::numeric_limits<int>::max()), length - std::min(length, units(columns))));
    longScroll_->setRange(0, maximum);
    longScroll_->setPageStep(columns);
    if (followCaret && selected.caret >= row.start && selected.caret <= row.end) {
        const auto caret = selected.caret - row.start;
        if (caret < units(column)) column = int(caret);
        if (caret >= units(column) + units(columns)) column = int(std::min(units(maximum), caret - units(columns) + 1));
    }
    panHorizontal(std::clamp(column, 0, maximum), selected);
}

void Editor::panHorizontal(int column, Selection selected) {
    if (control_->composing()) { deferredHorizontal_ = column; return; }
    QScopedValueRollback guard(installing_, true);
    if (!horizontalRow_) return;
    const auto top = *horizontalRow_;
    HickEditorRange row{};
    if (hick_editor_line_utf16(snapshot_.get(), units(top), &row) != HICK_EDITOR_OK) return;
    auto origin = row.start + units(column);
    std::size_t line = 0;
    if (hick_editor_line_at(snapshot_.get(), origin, &line) != HICK_EDITOR_OK) --origin;
    const auto windowEnd = window_.source(window_.text.size());
    const auto needed = origin + std::min(row.end - origin, units(horizontalColumns()) * 2);
    if (repairSelection_ || window_.first != top || !window_.local(origin) || windowEnd < needed) {
        const auto distance = origin - row.start;
        auto start = origin - std::min(distance, horizontalBudget() / 4);
        if (hick_editor_line_at(snapshot_.get(), start, &line) != HICK_EDITOR_OK) ++start;
        const auto last = int(std::min<qint64>(qint64(lineCount() - 1), qint64(top) + visibleRows() + overscan));
        window_ = readWindow(top, last, start);
        if (control_->toPlainText() != window_.text) {
            keyEditRun_.reset();
            control_->setPlainText(window_.text);
        }
        if (proseFont_ || sourceStyles_ || semanticStyles_ || diagnosticSource_ || inlaySource_) refreshStyles();
        ++windowGeneration_;
        repairSelection_.reset();
        projectSelection(selected);
        refreshCaretMarks();
    }
    if (const auto local = window_.local(origin)) {
        QTextCursor cursor(control_->document());
        cursor.setPosition(*local);
        auto* native = control_->horizontalScrollBar();
        const auto pixel = control_->cursorRect(cursor).x() + native->value() - int(control_->document()->documentMargin());
        native->setValue(pixel);
    }
    control_->verticalScrollBar()->setValue(0);
    scroll_->setValue(top);
    longScroll_->setValue(int(origin - row.start));
}

void Editor::install(int top, Selection selected, bool force, bool followCaret,
                     std::optional<std::size_t> reading) {
    QScopedValueRollback guard(installing_, true);
    const int rows = visibleRows();
    const auto end = int(std::min<std::size_t>(lineCount(), std::numeric_limits<int>::max())) - 1;
    const bool fits = (window_.first == 0 || qint64(top) > qint64(window_.first) + 4)
        && (window_.last == end || qint64(top) + rows + 4 <= window_.last);
    if (force || !fits || repairSelection_) {
        int first = std::max(0, top - overscan);
        const int last = int(std::min<qint64>(end, qint64(top) + rows + overscan));
        HickEditorRange head{}, visible{};
        if (hick_editor_line_utf16(snapshot_.get(), units(first), &head) != HICK_EDITOR_OK
            || hick_editor_line_utf16(snapshot_.get(), units(top), &visible) != HICK_EDITOR_OK) return;
        auto start = head.start;
        const bool wide = softWrap_ == SoftWrap::Off && visible.end - visible.start > windowLimit;
        const auto budget = wide ? horizontalBudget() : windowLimit;
        // Earlier overscan must leave space for the requested visible rows.
        if (wide || visible.start - start >= budget / 2) {
            first = top;
            start = visible.start;
        }
        std::size_t caretLine = 0;
        if (followCaret && selected.caret >= start && selected.caret - start >= budget - 2
            && hick_editor_line_at(snapshot_.get(), selected.caret, &caretLine) == HICK_EDITOR_OK
            && caretLine >= units(top) && caretLine < units(top) + units(rows)) {
            HickEditorRange row{};
            if (hick_editor_line_utf16(snapshot_.get(), caretLine, &row) != HICK_EDITOR_OK) return;
            first = int(caretLine);
            start = std::max(row.start, selected.caret - budget / 2);
            std::size_t unused = 0;
            if (hick_editor_line_at(snapshot_.get(), start, &unused) != HICK_EDITOR_OK) ++start;
        }
        window_ = readWindow(first, last, start);
        projectSoftWrap(window_);
        if (nativeWindowText() != window_.text) {
            keyEditRun_.reset();
            control_->setPlainText(window_.text);
        }
        if (proseFont_ || sourceStyles_ || semanticStyles_ || diagnosticSource_ || inlaySource_) refreshStyles();
        ++windowGeneration_;
        repairSelection_.reset();
        projectSelection(selected);
        refreshCaretMarks();
    }
    auto nativeTop = top - window_.first;
    if (!window_.seams.empty()) {
        auto* document = control_->document();
        auto* layout = static_cast<QPlainTextDocumentLayout*>(document->documentLayout());
        const auto local = reading ? window_.local(*reading) : std::nullopt;
        const auto target = local ? document->findBlock(*local) : document->findBlockByNumber(nativeTop);
        if (target.isValid()) {
            for (auto block = document->begin(); block.isValid() && block != target; block = block.next()) {
                layout->ensureBlockLayout(block);
            }
            nativeTop = target.firstLineNumber();
            if (local) {
                layout->ensureBlockLayout(target);
                const auto row = target.layout()->lineForTextPosition(*local - target.position());
                if (row.isValid()) nativeTop = target.firstLineNumber() + row.lineNumber();
            }
        }
    }
    control_->verticalScrollBar()->setValue(nativeTop);
    if (followCaret && !window_.seams.empty() && !parked_) control_->ensureCursorVisible();
    scroll_->setValue(window_.first + control_->topLine());
    configureHorizontal(scroll_->value(), selected, followCaret);
}

bool Editor::reveal(std::size_t offset) {
    selectionGoalX_.reset();
    std::size_t line = 0;
    if (hick_editor_line_at(snapshot_.get(), offset, &line) != HICK_EDITOR_OK
        || line >= std::size_t(std::numeric_limits<int>::max())) return false;
    const auto top = int(std::min(line, units(scroll_->maximum())));
    install(top, {offset, offset}, true, true);
    return !parked_;
}

bool Editor::moveToLongLineEdge(bool end, bool extend) {
    const auto selected = selection();
    std::size_t line = 0;
    HickEditorRange row{};
    if (hick_editor_line_at(snapshot_.get(), selected.caret, &line) != HICK_EDITOR_OK
        || hick_editor_line_utf16(snapshot_.get(), line, &row) != HICK_EDITOR_OK
        || row.end - row.start < windowLimit) return false;
    auto destination = end ? row.end : row.start;
    if (end && read({destination - 1, destination}) == QStringLiteral("\n")) {
        --destination;
        if (read({destination - 1, destination}) == QStringLiteral("\r")) --destination;
    }
    if (!extend) return reveal(destination);
    installNearSelection({selected.anchor, destination});
    return true;
}

bool Editor::extendVertically(bool down) {
    const auto selected = selection();
    std::size_t line = 0;
    if (hick_editor_line_at(snapshot_.get(), selected.caret, &line) != HICK_EDITOR_OK
        || (down ? line + 1 >= lineCount() : line == 0)) return false;
    const auto targetLine = down ? line + 1 : line - 1;
    HickEditorRange target{};
    if (hick_editor_line_utf16(snapshot_.get(), targetLine, &target) != HICK_EDITOR_OK) return false;

    auto caret = window_.local(selected.caret, selected.beforeWrap);
    if (!caret && !selectionGoalX_) {
        installNearSelection(selected);
        caret = window_.local(selected.caret, selected.beforeWrap);
    }
    auto cursor = QTextCursor(control_->document());
    if (!selectionGoalX_ && caret) {
        cursor.setPosition(*caret);
        selectionGoalX_ = control_->cursorRect(cursor).x() + control_->horizontalScrollBar()->value();
    }
    const auto first = window_.local(target.start);
    if (!parked_ && first && window_.local(target.end)) return false;
    // Load the destination row before asking the native view to hit-test it.
    // Keep the source anchor even when Qt can show only its intersection.
    installNearSelection({selected.anchor, target.start});
    if (const auto start = window_.local(target.start)) {
        cursor = QTextCursor(control_->document());
        cursor.setPosition(*start);
        const auto horizontal = control_->horizontalScrollBar()->value();
        const auto x = selectionGoalX_.value_or(control_->cursorRect(cursor).x() + horizontal) - horizontal;
        const auto y = control_->cursorRect(cursor).center().y();
        const auto hit = window_.source(control_->cursorForPosition(QPoint(x, y)).position());
        std::size_t actual = 0;
        if (hick_editor_line_at(snapshot_.get(), hit, &actual) == HICK_EDITOR_OK && actual == targetLine) {
            QScopedValueRollback guard(installing_, true);
            projectSelection({selected.anchor, hit});
            scroll_->setValue(window_.first + control_->topLine());
        }
    }
    return true;
}

void Editor::revealParkedSelection() {
    if (!parked_) return;
    std::size_t line = 0;
    if (hick_editor_line_at(snapshot_.get(), parked_->caret, &line) != HICK_EDITOR_OK) return;
    const int top = int(std::min(line, units(scroll_->maximum())));
    const auto saved = *parked_;
    {
        QScopedValueRollback guard(installing_, true);
        scroll_->setValue(top);
    }
    install(top, saved, true, true);
}

bool Editor::editWrapBoundary(QKeyEvent& key) {
    if (parked_ || control_->composing() || key.modifiers() != Qt::NoModifier) return false;
    auto cursor = control_->textCursor();
    if (cursor.hasSelection()) return false;
    const auto local = cursor.position();
    const auto* seam = window_.seam(local);
    if (!seam) return false;
    if (key.key() == Qt::Key_Left || key.key() == Qt::Key_Right) {
        const auto edge = key.key() == Qt::Key_Left ? seam->begin : seam->end;
        if (edge == local) return false;
        cursor.setPosition(int(edge));
        control_->setTextCursor(cursor);
        return true;
    }
    const bool backward = key.key() == Qt::Key_Backspace;
    if ((!backward && key.key() != Qt::Key_Delete) || control_->isReadOnly()
        || (backward ? local <= seam->begin : local >= seam->end)) return false;

    const auto at = window_.source(local);
    std::size_t line = 0;
    HickEditorRange row{};
    if (hick_editor_line_at(snapshot_.get(), at, &line) != HICK_EDITOR_OK
        || hick_editor_line_utf16(snapshot_.get(), line, &row) != HICK_EDITOR_OK) return false;
    const auto text = read(row);
    if (!text) return false;
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, *text);
    finder.setPosition(qsizetype(at - row.start));
    const auto neighbor = backward ? finder.toPreviousBoundary() : finder.toNextBoundary();
    if (neighbor < 0) return false;
    const auto edge = row.start + std::size_t(neighbor);
    const HickEditorRange range{std::min(edge, at), std::max(edge, at)};
    const auto original = read(range);
    if (!original) return false;
    if (linkedContains(range)) return editLinked(range, {}, {at, at}, false);
    if (!replace(range, {})) return false;
    beforeEdit_.reset();
    record({range.start, *original, {}, {at, at}, {range.start, range.start}});
    installNearSelection({range.start, range.start});
    return true;
}

bool Editor::eventFilter(QObject* target, QEvent* event) {
    if (target == control_ && event->type() == QEvent::ReadOnlyChange) {
        if (control_->isReadOnly()) clearSourceSelections();
        if (find_) find_->updateReplace();
    }
    if (find_ && target == control_->viewport() && event->type() == QEvent::Resize) find_->align();
    if (target == control_ && (softWrap_ != SoftWrap::Off || linked_) && repairSelection_ && !control_->composing()
        && (event->type() == QEvent::KeyPress || event->type() == QEvent::InputMethod)) {
        installNearSelection(*repairSelection_);
    }
    const bool remeasure = (target == control_->viewport() && event->type() == QEvent::Resize)
        || (target == control_ && softWrap_ != SoftWrap::Off && event->type() == QEvent::FontChange);
    if (remeasure && !resizeQueued_) {
        std::optional<std::size_t> reading;
        if (!installing_ && softWrap_ != SoftWrap::Off && !control_->composing()) {
            if (const auto local = control_->topVisualOffset()) reading = window_.source(*local);
        }
        const auto generation = windowGeneration_;
        resizeQueued_ = true;
        QTimer::singleShot(0, this, [this, generation, reading] {
            resizeQueued_ = false;
            refreshViewport(generation == windowGeneration_ ? reading : std::nullopt);
        });
    }
    if (target == control_->viewport()) {
        if (event->type() == QEvent::Wheel && horizontalRow_) {
            const auto* wheel = static_cast<QWheelEvent*>(event);
            const auto pixels = wheel->pixelDelta().x();
            const auto angle = wheel->angleDelta().x();
            if ((pixels || angle) && !wheel->angleDelta().y() && !wheel->pixelDelta().y()) {
                const auto width = std::max(1, QFontMetrics(control_->font()).horizontalAdvance(QLatin1Char('0')));
                const auto delta = pixels ? qRound(double(pixels) / width)
                    : qRound(double(angle) * QApplication::wheelScrollLines() / 120);
                const auto horizontal = qint64(longScroll_->value()) - (delta ? delta : (pixels + angle < 0 ? -1 : 1));
                longScroll_->setValue(int(std::clamp<qint64>(horizontal, 0, longScroll_->maximum())));
                event->accept();
                return true;
            }
        }
        if (event->type() == QEvent::MouseButtonPress) {
            const auto* mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button() == Qt::LeftButton &&
                !(mouse->modifiers() & (Qt::ControlModifier | Qt::MetaModifier))) {
                if (parked_ && mouse->modifiers() == Qt::NoModifier) {
                    const auto hit = control_->cursorForPosition(mouse->position().toPoint()).position();
                    const auto caret = window_.source(hit);
                    QScopedValueRollback guard(installing_, true);
                    const auto left = control_->horizontalScrollBar()->value();
                    const auto top = control_->verticalScrollBar()->value();
                    projectSelection({caret, caret});
                    control_->horizontalScrollBar()->setValue(left);
                    control_->verticalScrollBar()->setValue(top);
                } else {
                    parked_.reset();
                }
            }
            beforeEdit_.reset();
            selectionGoalX_.reset();
        }
    }
    if (sourceSelections_ && ((target == control_ && event->type() == QEvent::InputMethod) ||
        ((target == control_ || target == control_->viewport()) && event->type() == QEvent::MouseButtonPress)))
        clearSourceSelections();
    if (target == control_ && (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (linkedKey(*key, event->type() == QEvent::KeyPress)) {
            key->accept();
            return true;
        }
        for (const auto& command : commands) {
            if (!key->matches(command.key)
                || (command.key == QKeySequence::Delete && (!parked_ || parked_->anchor == parked_->caret))) continue;
            key->accept();
            if (event->type() == QEvent::KeyPress) runCommand(command.key);
            return true;
        }
    }
    if (target == control_ && event->type() == QEvent::KeyPress) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (editSourceSelectionKey(*key) || pairWorkspaceKey(*key) || editWrapBoundary(*key)) {
            key->accept();
            return true;
        }
        // A modifier pressed before a shortcut must leave the parked caret alone.
        if (key->key() == Qt::Key_Control || key->key() == Qt::Key_Meta || key->key() == Qt::Key_Shift
            || key->key() == Qt::Key_Alt || key->key() == Qt::Key_AltGr) {
            return QWidget::eventFilter(target, event);
        }
        const bool down = key->matches(QKeySequence::SelectNextLine);
        if (down || key->matches(QKeySequence::SelectPreviousLine)) {
            if (extendVertically(down)) {
                key->accept();
                return true;
            }
        } else {
            selectionGoalX_.reset();
        }
        const bool selectDocumentEnd = key->matches(QKeySequence::SelectEndOfDocument);
        const bool extendDocument = selectDocumentEnd || key->matches(QKeySequence::SelectStartOfDocument);
        const bool documentEnd = selectDocumentEnd || key->matches(QKeySequence::MoveToEndOfDocument);
        if (extendDocument || documentEnd || key->matches(QKeySequence::MoveToStartOfDocument)) {
            const auto destination = documentEnd ? hick_editor_utf16_length(snapshot_.get()) : 0;
            installNearSelection({extendDocument ? selection().anchor : destination, destination});
            key->accept();
            return true;
        }
        const bool extendEnd = key->matches(QKeySequence::SelectEndOfLine);
        const bool moveEnd = key->matches(QKeySequence::MoveToEndOfLine);
        if (((extendEnd || key->matches(QKeySequence::SelectStartOfLine)) && moveToLongLineEdge(extendEnd, true))
            || ((moveEnd || key->matches(QKeySequence::MoveToStartOfLine)) && moveToLongLineEdge(moveEnd, false))) {
            key->accept();
            return true;
        }
        if (parked_ && parked_->anchor != parked_->caret) {
            if (key->matches(QKeySequence::MoveToPreviousChar)) {
                reveal(std::min(parked_->anchor, parked_->caret));
            } else if (key->matches(QKeySequence::MoveToNextChar)) {
                reveal(std::max(parked_->anchor, parked_->caret));
            } else if (key->key() == Qt::Key_Backspace) {
                replaceSelectedText({});
            } else if (key->matches(QKeySequence::InsertParagraphSeparator)) {
                replaceSelectedText(QStringLiteral("\n"));
            } else {
                const auto modifiers = key->modifiers();
                const auto text = key->text();
                if (!(modifiers & (Qt::ControlModifier | Qt::MetaModifier)) && !text.isEmpty()
                    && (text.front().isPrint() || text.front().isHighSurrogate() || text == QStringLiteral("\t"))) {
                    replaceSelectedText(text);
                }
            }
            key->accept();
            return true;
        }
    }
    if (target == control_ && event->type() == QEvent::InputMethod && !control_->composing()) {
        const auto *input = static_cast<QInputMethodEvent *>(event);
        if (input->preeditString().isEmpty() && input->commitString().isEmpty() && input->attributes().isEmpty()
            && input->replacementStart() == 0 && input->replacementLength() == 0) {
            event->accept();
            return true;
        }
    }
    if (target == control_ && (event->type() == QEvent::KeyPress || event->type() == QEvent::InputMethod)) {
        revealParkedSelection();
        if (parked_) return true;
        beforeEdit_ = selection();
    }
    return QWidget::eventFilter(target, event);
}

</qthost:copy>

Pass the replacement to the snapshot that the user saw. Keep the Qt document
when it agrees with the source, and reconcile after Qt completes its native
cursor update when the window must be replaced. Record the exact removed and
inserted text with the before and after selections in document coordinates.
Changing the viewport can replace the entire Qt document without touching this
history. Use Qt's standard key sequences and menu actions, and expose history
commands for hosts with their own Edit menus.

Keep the native window's undo disabled. Group consecutive key edits only
when their source ranges can be represented by a single guarded replacement.
A newline, guarded command, user navigation/window remount or history replay
ends the group. A deferred display repair after native input retains the key
run current when that repair executes, under the existing generation check.
It must not turn a continuous typing run into one Undo step per key, or
resurrect a run that an intervening user action already ended.
Keep the selection before the first edit and after the last edit so Undo
can restore the directed source range even after it leaves the viewport.
Replica editors pass the same boundary to Yrs while broadcasting each key as
it arrives. A received source change ends the local key run. Undo uses the
replica's actor-local history to preserve peer edits between those keys.

Accessible and other direct QTextCursor changes bypass keyboard dispatch. Qt's
accessible replacement emits separate delete and insert history entries. Without
a captured input selection, native Undo of the deletion collapses at its restored
end; it does not reselect the removed text. Use that collapsed fallback while
keeping explicit keyboard/IME selections authoritative.

Find visits matches in its worker-owned snapshot. Select all matches
uses the same scan with a 256-match limit and admits the result while the
source and original selection still agree. One selection stays native
and secondary ranges are painted against the current projection.

Column selection uses the two endpoint columns across logical source rows.
Short rows stop before their line ending. A column that crosses a surrogate
pair maps to the start of that scalar. Adjacent-caret commands extend from the
outermost occupied row and preserve the requested column across short rows,
so a clamped caret does not change the next longer row's target.

A grouped key or paste prepares non-overlapping source replacements for
every selection. Native history stores both selection groups with the
batch. Pointer input and IME retire the group before the native control
handles the gesture. The workspace still receives one ordinary batch.

For a workspace with a known file path, try a typed delimiter or Backspace
after linked fields and keyboard commands have had their turn. Plan against
the retained snapshot and apply a single history batch. The full-revision
handoff clears tracking, and exact ordinary edits and batches map the
remaining pairs through their original ranges. The workspace receives the
typed opener and final caret with the batch so it can request call hints.

<qthost:copy id="editor-qt-commit">
void Editor::queueWindowRepair(Selection selected, bool followCaret) {
    repairSelection_ = selected;
    const auto generation = ++windowGeneration_;
    QTimer::singleShot(0, this, [this, selected, followCaret, generation] {
        if (generation == windowGeneration_) {
            const auto run = keyEditRun_;
            install(scroll_->value(), selected, true, followCaret);
            keyEditRun_ = run;
        }
    });
}

void Editor::commit(int offset, int removed, int added) {
    if (installing_) return;
    const auto priorSelection = std::exchange(beforeEdit_, std::nullopt);
    if ((softWrap_ != SoftWrap::Off || linked_) && repairSelection_) {
        queueWindowRepair(*repairSelection_, true);
        return;
    }
    const auto next = nativeWindowText();
    if (next == window_.text) return;
    clearWorkspaceCaretMarks();
    if (parked_) {
        // A native insertion path may bypass keyboard and menu dispatch. It
        // cannot commit a local substitution for a selection outside the window.
        queueWindowRepair(selection());
        return;
    }
    const auto delta = differentSpan(window_.text, next, offset, removed, added);
    const auto start = window_.source(delta.start);
    const auto end = window_.source(delta.end);
    auto replacement = delta.text;
    if (!window_.seams.empty() && (replacement.contains(QChar::LineSeparator)
        || (start == end && replacement.isEmpty()))) {
        // A native substitution that carries a projected separator is ambiguous.
        // Reproject the source instead of serializing a display representation.
        queueWindowRepair(priorSelection.value_or(Selection{start, start}));
        return;
    }
    if (!window_.removedCr.empty() || window_.clippedCrlf) replacement.replace(u'\n', QStringLiteral("\r\n"));
    if (linkedContains({start, end})) {
        const auto before = priorSelection.value_or(Selection{start, end});
        if (!editLinked({start, end}, replacement, before, true)) queueWindowRepair(before, true);
        return;
    }
    const auto original = read({start, end});
    if (!original) {
        queueWindowRepair({start, start});
        return;
    }
    const auto inlineText = [](const QString& text) {
        return !text.contains(u'\r') && !text.contains(u'\n')
            && !text.contains(QChar::LineSeparator) && !text.contains(QChar::ParagraphSeparator);
    };
    std::optional<KeyEditRun> run;
    if (nativeKeyEdit_ && inlineText(*original) && inlineText(replacement)) {
        if (!replacement.isEmpty()) run = KeyEditRun{true, start, std::size_t(replacement.size())};
        else if (priorSelection && priorSelection->anchor == priorSelection->caret) {
            run = KeyEditRun{false, start, std::size_t(original->size())};
        }
    }
    bool joinPrevious = false;
    if (run && keyEditRun_ && keyEditRun_->insertion == run->insertion
        && keyEditRun_->units + run->units <= windowLimit) {
        joinPrevious = run->insertion
            ? original->isEmpty() && keyEditRun_->start + keyEditRun_->units == start
            : start == keyEditRun_->start || end == keyEditRun_->start;
        if (joinPrevious) {
            run->start = std::min(run->start, keyEditRun_->start);
            run->units += keyEditRun_->units;
        }
    }
    if (!replace({start, end}, replacement, joinPrevious)) {
        queueWindowRepair({start, start});
        return;
    }
    keyEditRun_ = run;
    const auto changedRows = next.count(u'\n') - window_.text.count(u'\n');
    const auto last = int(std::clamp<qsizetype>(window_.last + changedRows, window_.first,
                                                 qsizetype(lineCount() - 1)));
    window_ = readWindow(window_.first, last, window_.start);
    projectSoftWrap(window_);
    ++windowGeneration_;
    repairSelection_.reset();
    const auto caret = start + replacement.size();
    const auto after = window_.text == next ? selection() : Selection{caret, caret};
    record({start, *original, replacement, priorSelection.value_or(Selection{end, end}), after}, joinPrevious);
    if (window_.text != next) {
        // Reconcile after QTextControl finishes updating its native cursor.
        queueWindowRepair({caret, caret}, true);
    }
    resizeRange();
}

bool Editor::commandEnabled(QKeySequence::StandardKey key) const {
    const auto selected = selection();
    const bool hasSelection = selected.anchor != selected.caret;
    switch (key) {
    case QKeySequence::Undo: return canUndo();
    case QKeySequence::Redo: return canRedo();
    case QKeySequence::SelectAll: return hick_editor_utf16_length(snapshot_.get()) != 0;
    case QKeySequence::Copy: return hasSelection;
    case QKeySequence::Cut:
    case QKeySequence::Delete: return hasSelection && !control_->isReadOnly();
    case QKeySequence::Paste: {
        const auto* clipboard = QApplication::clipboard()->mimeData();
        return !control_->isReadOnly() && clipboard && clipboard->hasText();
    }
    default: return false;
    }
}

bool Editor::runCommand(QKeySequence::StandardKey key) {
    if (installing_ || !commandEnabled(key)) return false;
    if (key != QKeySequence::Copy) selectionGoalX_.reset();
    switch (key) {
    case QKeySequence::Undo: return undo();
    case QKeySequence::Redo: return redo();
    case QKeySequence::SelectAll: selectAll(); return true;
    case QKeySequence::Copy: {
        const auto selected = selection();
        const auto source = read({std::min(selected.anchor, selected.caret), std::max(selected.anchor, selected.caret)});
        if (!source) return false;
        QApplication::clipboard()->setText(*source);
        return true;
    }
    case QKeySequence::Cut: return replaceSelectedText({}, true);
    case QKeySequence::Delete: return sourceSelections_ ? editSourceSelections({}, 1) : replaceSelectedText({});
    case QKeySequence::Paste: return sourceSelections_ ? editSourceSelections(QApplication::clipboard()->text())
                                                     : replaceSelectedText(QApplication::clipboard()->text());
    default: return false;
    }
}

bool Editor::replaceSelectedText(QString replacement, bool cut) {
    if (installing_ || control_->isReadOnly() || control_->composing()) return false;
    const auto selected = selection();
    const HickEditorRange range{std::min(selected.anchor, selected.caret), std::max(selected.anchor, selected.caret)};
    if (replacement.contains(u'\n')) {
        std::size_t line = 0;
        HickEditorRange row{};
        if (hick_editor_line_at(snapshot_.get(), range.start, &line) == HICK_EDITOR_OK
            && hick_editor_line_utf16(snapshot_.get(), line, &row) == HICK_EDITOR_OK
            && row.end - row.start >= 2 && read({row.end - 2, row.end}) == QStringLiteral("\r\n")) {
            replacement.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
            replacement.replace(u'\n', QStringLiteral("\r\n"));
        }
    }
    const auto original = read(range);
    if (!original || !replacement.isValidUtf16()) return false;
    if (linkedContains(range)) {
        if (!editLinked(range, replacement, selected, false)) return false;
        if (cut && !original->isEmpty()) QApplication::clipboard()->setText(*original);
        return true;
    }
    const auto caret = range.start + std::size_t(replacement.size());
    if (*original != replacement) {
        if (!replace(range, replacement)) return false;
        record({range.start, *original, replacement, selected, {caret, caret}});
    }
    beforeEdit_.reset();
    installNearSelection({caret, caret});
    if (cut && !original->isEmpty()) QApplication::clipboard()->setText(*original);
    return true;
}

bool Editor::splitsCrlf(std::size_t offset) const {
    return offset > 0 && offset < hick_editor_utf16_length(snapshot_.get()) &&
        read({offset - 1, offset + 1}) == QStringLiteral("\r\n");
}

bool Editor::replaceSource(const HickEditorSnapshot* source, HickEditorRange range, const QString& replacement) {
    if (installing_ || control_->isReadOnly() || control_->composing() || !replacement.isValidUtf16()
        || !hick_editor_snapshot_matches(source, snapshot_.get())) return false;
    if (splitsCrlf(range.start) || splitsCrlf(range.end)) return false;
    const auto original = read(range);
    if (!original) return false;
    if (*original == replacement) return true;
    const auto before = selection();
    const auto newEnd = range.start + std::size_t(replacement.size());
    const auto map = [&](std::size_t offset) {
        if (offset <= range.start) return offset;
        return offset < range.end ? newEnd : newEnd + (offset - range.end);
    };
    Selection after{map(before.anchor), map(before.caret)};
    QScopedValueRollback guard(installing_, true);
    if (!replace(range, replacement)) return false;
    if (splitsCrlf(after.anchor)) ++after.anchor;
    if (splitsCrlf(after.caret)) ++after.caret;
    record({range.start, *original, replacement, before, after});
    beforeEdit_.reset();
    resizeRange();
    install(scroll_->value(), after, true);
    return true;
}

void Editor::record(Edit edit, bool joinPrevious) {
#ifdef HICK_EDITOR_QT_COLLABORATION
    if (replica_) return;
#endif
    if (joinPrevious && historyPosition_ == history_.size() && !history_.empty()) {
        if (auto* prior = std::get_if<Edit>(&history_.back())) {
            if (!edit.inserted.isEmpty()) {
                prior->inserted += edit.inserted;
            } else if (edit.start == prior->start) {
                prior->removed += edit.removed;
            } else {
                prior->start = edit.start;
                prior->removed.prepend(edit.removed);
            }
            prior->after = edit.after;
            return;
        }
    }
    appendHistory(std::move(edit));
}

void Editor::appendHistory(HistoryEdit edit) {
    history_.resize(historyPosition_);
    history_.push_back(std::move(edit));
    if (history_.size() > 256) history_.erase(history_.begin());
    historyPosition_ = history_.size();
}

bool Editor::replace(HickEditorRange range, const QString& replacement, bool joinPrevious) {
    if (control_->isReadOnly() || !replacement.isValidUtf16()) return false;
    const auto utf8 = replacement.toUtf8();
#ifdef HICK_EDITOR_QT_COLLABORATION
    if (replica_) {
        if (buffer_) return false;
        const auto write = joinPrevious ? hick_editor_replica_replace_joining_history : hick_editor_replica_replace;
        const auto packet = copyReplicaBlob(write(replica_.get(), snapshot_.get(),
            range.start, range.end, reinterpret_cast<const uint8_t*>(utf8.constData()), utf8.size()));
        if (!packet) return false;
        keyEditRun_.reset();
        snapshot_.reset(hick_editor_replica_snapshot(replica_.get()));
        if (compositionBefore_) {
            const auto caret = range.start + std::size_t(replacement.size());
            const auto after = relativeSelection({caret, caret});
            const auto token = hick_editor_replica_history_token(replica_.get(), true);
            if (token && after) compositionHistory_.insert(token, {*compositionBefore_, *after});
        }
        if (proseFont_ || sourceStyles_ || semanticStyles_ || diagnosticSource_ || inlaySource_) refreshStyles();
        scheduleBlocks();
#ifdef HICK_EDITOR_QT_MARKDOWN
        scheduleMarkdownTables();
#endif
        publishReplicaPacket(*packet);
        if (replicaSourceEdits_) publishReplicaSourceEdits({{range, replacement}});
        return true;
    }
#endif
    auto base = workspaceEdit_ ? captureSource() : SourceSnapshot(nullptr, hick_editor_release);
    if (hick_editor_replace(buffer_.get(), snapshot_.get(), range.start, range.end,
                            reinterpret_cast<const uint8_t*>(utf8.constData()), utf8.size()) != HICK_EDITOR_OK) return false;
    linked_.reset();
    keyEditRun_.reset();
    snapshot_.reset(hick_editor_snapshot(buffer_.get()));
    sourceSelections_.reset();
    mapSourcePairs(range, std::size_t(replacement.size()));
    if (base) {
        const auto generation = workspaceGeneration_;
        QMetaObject::invokeMethod(this, [this, generation,
            edit = WorkspaceEdit{std::move(base), captureSource(), range, replacement, {}, 0, nativeKeyEdit_}]() mutable {
            if (generation != workspaceGeneration_) return;
            const auto receiver = workspaceEdit_;
            if (receiver) receiver(std::move(edit));
        }, Qt::QueuedConnection);
    }
    if (proseFont_ || sourceStyles_ || semanticStyles_ || diagnosticSource_ || inlaySource_) refreshStyles();
    scheduleBlocks();
#ifdef HICK_EDITOR_QT_MARKDOWN
    scheduleMarkdownTables();
#endif
    return true;
}

std::optional<std::vector<Editor::WorkspaceLinkedField>> Editor::readLinkedFields(const QJsonArray& fields) {
    if (fields.size() > 4096) return std::nullopt;
    std::vector<WorkspaceLinkedField> linked;
    linked.reserve(std::size_t(fields.size()));
    for (const auto& entry : fields) {
        const auto field = entry.toObject();
        const auto from = field.value(QStringLiteral("from")).toInteger(-1);
        const auto to = field.value(QStringLiteral("to")).toInteger(-1);
        const auto index = field.value(QStringLiteral("index")).toInteger(-1);
        const auto identity = field.value(QStringLiteral("id"));
        const auto id = identity.isUndefined() ? qint64(linked.size() + 1) : identity.toInteger(-1);
        const auto owner = field.value(QStringLiteral("parent"));
        const auto parent = owner.isUndefined() ? 0 : owner.toInteger(-1);
        const auto program = field.value(QStringLiteral("transform"));
        if (from < 0 || to < from || index < 0 || id <= 0 || parent < 0 ||
            !(program.isUndefined() || program.isNull() || program.isObject())) return std::nullopt;
        linked.push_back({{std::size_t(from), std::size_t(to), std::size_t(index), std::size_t(id), std::size_t(parent)},
            program.isObject() ? program : QJsonValue(), field.value(QStringLiteral("scopeExit")).toBool()});
    }
    return linked;
}

static QJsonArray writeLinkedFields(const std::vector<Editor::WorkspaceLinkedField>& fields) {
    QJsonArray rows;
    for (const auto& field : fields) {
        rows.append(QJsonObject{{QStringLiteral("from"), qint64(field.from)}, {QStringLiteral("to"), qint64(field.to)},
            {QStringLiteral("index"), qint64(field.index)}, {QStringLiteral("id"), qint64(field.id)},
            {QStringLiteral("parent"), qint64(field.parent)}, {QStringLiteral("transform"), field.transform},
            {QStringLiteral("scopeExit"), field.scopeExit}});
    }
    return rows;
}

static QByteArray linkedPrograms(const std::vector<Editor::WorkspaceLinkedField>& fields) {
    if (std::all_of(fields.begin(), fields.end(), [](const auto& field) { return field.editable(); })) return {};
    return QJsonDocument(writeLinkedFields(fields)).toJson(QJsonDocument::Compact);
}

QJsonObject Editor::LinkedState::metadata(std::size_t anchor) const {
    return {{QStringLiteral("anchor"), qint64(anchor)}, {QStringLiteral("active"), qint64(active)},
        {QStringLiteral("fields"), writeLinkedFields(fields)}, {QStringLiteral("scopes"), scopes}};
}

QByteArray Editor::workspaceLinkedCompletion() const {
    if (!linked_ || !workspaceCaret(true).value_or(WorkspaceCaret{}).linked) return {};
    return QJsonDocument(linked_->metadata(selection().anchor)).toJson(QJsonDocument::Compact);
}

static std::optional<QJsonObject> linkedStep(const HickEditorSnapshot* source, const QJsonObject& state,
        HickEditorRange range, int direction) {
    const auto input = QJsonDocument(state).toJson(QJsonDocument::Compact);
    using Plan = std::unique_ptr<HickEditorTransformedPlan, decltype(&hick_editor_transformed_edit_release)>;
    const Plan result(hick_editor_step_linked_fields(source, reinterpret_cast<const uint8_t*>(input.constData()),
        input.size(), range, direction), hick_editor_transformed_edit_release);
    if (!result) return std::nullopt;
    std::size_t len = 0;
    const auto* data = hick_editor_transformed_edit_json(result.get(), &len);
    return QJsonDocument::fromJson(QByteArray::fromRawData(reinterpret_cast<const char*>(data), qsizetype(len))).object();
}

bool Editor::validateLinked(const LinkedState& state, const QByteArray& bytes, std::size_t count) const {
    const auto* data = reinterpret_cast<const uint8_t*>(bytes.constData());
    if (const auto programs = linkedPrograms(state.fields); !programs.isEmpty())
        return hick_editor_validate_transformed_fields(snapshot_.get(), data, bytes.size(), count,
            reinterpret_cast<const uint8_t*>(programs.constData()), programs.size());
    const std::vector<HickEditorLinkedFieldV2> fields(state.fields.begin(), state.fields.end());
    return hick_editor_validate_linked_fields_v2(snapshot_.get(), data, bytes.size(), count, fields.data(), fields.size());
}

bool Editor::linkedContains(HickEditorRange range) const {
    return linked_ && std::any_of(linked_->fields.begin(), linked_->fields.end(), [&](const auto& field) {
        return field.editable() && field.index == linked_->active && field.from <= range.start && range.end <= field.to;
    });
}

bool Editor::linkedKey(const QKeyEvent& event, bool pressed) {
    if (!linked_ || control_->isReadOnly() || control_->composing()) return false;
    if (event.key() == Qt::Key_Escape && event.modifiers() == Qt::NoModifier) {
        if (pressed) linked_.reset();
        return true;
    }
    const bool backward = (event.key() == Qt::Key_Tab || event.key() == Qt::Key_Backtab) && event.modifiers() == Qt::ShiftModifier;
    if (!backward && !(event.key() == Qt::Key_Tab && event.modifiers() == Qt::NoModifier)) return false;
    const auto current = selection();
    if (!linkedContains({std::min(current.anchor, current.caret), std::max(current.anchor, current.caret)})) return false;
    if (!linked_->scopes.isEmpty()) {
        const auto range = HickEditorRange{std::min(current.anchor, current.caret), std::max(current.anchor, current.caret)};
        const auto next = linkedStep(snapshot_.get(), linked_->metadata(current.anchor), range, backward ? -1 : 1);
        if (!next) return false;
        if (pressed) {
            const auto fields = readLinkedFields(next->value(QStringLiteral("fields")).toArray());
            if (!fields || fields->empty()) return false;
            linked_ = std::make_shared<LinkedState>(LinkedState{*fields, std::size_t(next->value(QStringLiteral("active")).toInteger()),
                next->value(QStringLiteral("scopes")).toArray()});
            installNearSelection({std::size_t(next->value(QStringLiteral("anchor")).toInteger()),
                std::size_t(next->value(QStringLiteral("caret")).toInteger())});
        }
        return true;
    }
    const WorkspaceLinkedField* next = nullptr;
    const WorkspaceLinkedField* exit = nullptr;
    for (const auto& field : linked_->fields) {
        if (!field.editable()) continue;
        if (field.index == 0) exit = &field;
        else if (backward && field.index < linked_->active && (!next || field.index > next->index)) next = &field;
        else if (!backward && field.index > linked_->active && (!next || field.index < next->index)) next = &field;
    }
    if (!next && !backward) next = exit;
    if (!next) return false;
    if (pressed) {
        const Selection selected{next->from, next->to};
        linked_ = next->index ? std::make_shared<LinkedState>(LinkedState{linked_->fields, next->index, {}}) : Linked{};
        installNearSelection(selected);
    }
    return true;
}

bool Editor::editLinked(HickEditorRange range, const QString& text, Selection before, bool deferProjection) {
    if (!linked_ || control_->isReadOnly() || !text.isValidUtf16()) return false;
    const auto utf8 = text.toUtf8();
    auto next = std::make_shared<LinkedState>(*linked_);
    std::vector<SourceReplacement> changes;
    std::size_t caret = 0;
    if (const auto programs = linkedPrograms(linked_->fields); !programs.isEmpty()) {
        using Plan = std::unique_ptr<HickEditorTransformedPlan, decltype(&hick_editor_transformed_edit_release)>;
        const Plan plan(hick_editor_plan_transformed_edit(snapshot_.get(), reinterpret_cast<const uint8_t*>(programs.constData()),
            programs.size(), linked_->active, range, reinterpret_cast<const uint8_t*>(utf8.constData()), utf8.size()),
            hick_editor_transformed_edit_release);
        if (!plan) return false;
        std::size_t len = 0;
        const auto* bytes = hick_editor_transformed_edit_json(plan.get(), &len);
        const auto payload = QJsonDocument::fromJson(QByteArray::fromRawData(reinterpret_cast<const char*>(bytes), qsizetype(len))).object();
        const auto fields = readLinkedFields(payload.value(QStringLiteral("fields")).toArray());
        const auto offset = payload.value(QStringLiteral("caret")).toInteger(-1);
        if (!fields || fields->empty() || offset < 0) return false;
        next->fields = *fields;
        caret = std::size_t(offset);
        for (const auto& entry : payload.value(QStringLiteral("edits")).toArray()) {
            const auto edit = entry.toObject();
            const auto from = edit.value(QStringLiteral("from")).toInteger(-1);
            const auto to = edit.value(QStringLiteral("to")).toInteger(-1);
            if (from < 0 || to < from) return false;
            changes.push_back({{std::size_t(from), std::size_t(to)}, edit.value(QStringLiteral("text")).toString()});
        }
        if (changes.empty()) return false;
    } else {
        const std::vector<HickEditorLinkedFieldV2> fields(linked_->fields.begin(), linked_->fields.end());
        std::vector<HickEditorLinkedFieldV2> updated(fields.size());
        std::vector<HickEditorLinkedReplacement> mapped(fields.size());
        std::size_t retained = 0;
        const auto count = hick_editor_plan_linked_edit_v2(snapshot_.get(), fields.data(), fields.size(), linked_->active,
            range, reinterpret_cast<const uint8_t*>(utf8.constData()), utf8.size(), updated.data(), &retained, mapped.data(), &caret);
        if (!count) return false;
        next->fields.clear();
        for (std::size_t i = 0; i < retained; ++i) next->fields.push_back({updated[i], {}});
        for (std::size_t i = 0; i < count; ++i) {
            const auto& edit = mapped[i];
            changes.push_back({{edit.from, edit.to}, text.repeated(qsizetype(edit.copies))});
        }
    }
    BatchEdit batch{std::move(changes), {}, before, {caret, caret}, linked_, next};
    std::int64_t shift = 0;
    for (const auto& edit : batch.forward) {
        const auto original = read(edit.range);
        if (!original) return false;
        const auto start = std::size_t(std::int64_t(edit.range.start) + shift);
        const auto end = start + std::size_t(edit.text.size());
        shift = std::int64_t(end) - std::int64_t(edit.range.end);
        batch.inverse.push_back({{start, end}, *original});
    }
    QScopedValueRollback guard(installing_, true);
    if (!writeBatch(batch.forward, batch.after)) return false;
    linked_ = batch.linkedAfter;
    const auto selected = batch.after;
    appendHistory(std::move(batch));
    if (deferProjection) queueWindowRepair(selected, true);
    else installNearSelection(selected);
    return true;
}

bool Editor::completeWorkspaceSource(const HickEditorSnapshot* expected, std::size_t caret,
                                      const std::vector<SourceReplacement>& edits, std::size_t selected,
                                      const std::vector<WorkspaceLinkedField>& fields) {
    const auto current = workspaceCaret();
    if (!current || current->offset != caret || control_->isReadOnly() || !workspaceEdit_ ||
        !hick_editor_snapshot_matches(expected, snapshot_.get())) return false;
    if (std::any_of(fields.begin(), fields.end(), [](const auto& field) { return field.scopeExit; })) return false;
    return applyWorkspaceBatch(edits, {selected, selected}, fields);
}

bool Editor::continueWorkspaceCompletion(const HickEditorSnapshot* expected, Selection before,
        const std::vector<SourceReplacement>& edits, std::size_t caret,
        const std::vector<WorkspaceLinkedField>& fields, const QJsonObject& metadata) {
    const auto current = workspaceCaret(true);
    if (!current || !current->linked || current->anchor != before.anchor || current->offset != before.caret ||
        control_->isReadOnly() || !workspaceEdit_ || !hick_editor_snapshot_matches(expected, snapshot_.get())) return false;
    const auto anchor = metadata.value(QStringLiteral("anchor")).toInteger(-1);
    const auto active = metadata.value(QStringLiteral("active")).toInteger(-1);
    const auto scopes = metadata.value(QStringLiteral("scopes"));
    if (anchor < 0 || std::size_t(anchor) > caret || active <= 0 || !scopes.isArray()) return false;
    const auto next = std::make_shared<LinkedState>(LinkedState{fields, std::size_t(active), scopes.toArray()});
    if (!linkedStep(nullptr, next->metadata(std::size_t(anchor)), {std::size_t(anchor), caret}, 0)) return false;
    return applyWorkspaceBatch(edits, {std::size_t(anchor), caret}, {}, next);
}

// A review panel owns focus while applying. Validate the current native view
// and source without focusing the editor, then use its ordinary batch history.
bool Editor::applyReviewedWorkspaceSource(const HickEditorSnapshot* expected, Selection selected,
                                          const std::vector<SourceReplacement>& edits, Selection after) {
    const auto view = workspaceView();
    if (!view || view->selection.anchor != selected.anchor || view->selection.caret != selected.caret ||
        control_->isReadOnly() || !workspaceEdit_ || edits.empty() ||
        !hick_editor_snapshot_matches(expected, snapshot_.get())) return false;
    return applyWorkspaceBatch(edits, after, {});
}

// A group prepares every resulting rope before publishing any of them. The
// bridge calls these closures in the same UI dispatch that checked all bases.
// Only the host's group reply publishes the draft changes to the workspace.
std::function<void()> Editor::prepareReviewedDraft(const HickEditorSnapshot* expected, Selection selected,
    const std::vector<SourceReplacement>& edits, Selection after) {
    const auto view = workspaceView();
    if (!view || view->selection.anchor != selected.anchor || view->selection.caret != selected.caret ||
        control_->isReadOnly() || !workspaceEdit_ || !buffer_ || edits.empty() ||
        !hick_editor_snapshot_matches(expected, snapshot_.get())) return {};
    auto batch = prepareWorkspaceBatch(edits, after, {});
    const auto packed = packWorkspaceBatch(edits);
    if (!batch || !packed) return {};
    auto prepared = SourceSnapshot(hick_editor_preview_replace_utf16_many(snapshot_.get(),
        reinterpret_cast<const uint8_t*>(packed->constData()), packed->size(), edits.size()), hick_editor_release);
    if (!prepared || hick_editor_snapshot_matches(prepared.get(), snapshot_.get())) return {};
    return [this, batch = std::move(*batch), source = std::shared_ptr<HickEditorSnapshot>(std::move(prepared))]() mutable {
        QScopedValueRollback guard(installing_, true);
        const auto restored = hick_editor_restore(buffer_.get(), snapshot_.get(), source.get());
        Q_ASSERT(restored == HICK_EDITOR_OK);
        Q_UNUSED(restored);
        snapshot_.reset(hick_editor_snapshot(buffer_.get()));
        sourceSelections_.reset();
        for (auto edit = batch.forward.rbegin(); edit != batch.forward.rend(); ++edit)
            mapSourcePairs(edit->range, std::size_t(edit->text.size()));
        if (splitsCrlf(batch.after.anchor)) ++batch.after.anchor;
        if (splitsCrlf(batch.after.caret)) ++batch.after.caret;
        const auto selected = batch.after;
        linked_.reset();
        keyEditRun_.reset();
        beforeEdit_.reset();
        if (proseFont_ || sourceStyles_ || semanticStyles_ || diagnosticSource_ || inlaySource_) refreshStyles();
        scheduleBlocks();
#ifdef HICK_EDITOR_QT_MARKDOWN
        scheduleMarkdownTables();
#endif
        appendHistory(std::move(batch));
        installNearSelection(selected);
    };
}

std::optional<Editor::BatchEdit> Editor::prepareWorkspaceBatch(const std::vector<SourceReplacement>& edits,
    Selection after, const std::vector<WorkspaceLinkedField>& fields, const Linked& supplied) const {
    BatchEdit batch{{}, {}, selection(), after};
    batch.linkedBefore = linked_;
    batch.linkedAfter = supplied;
    if (!fields.empty()) {
        const WorkspaceLinkedField* first = nullptr;
        for (const auto& field : fields) {
            if (field.editable() && field.index && (!first || field.index < first->index)) first = &field;
        }
        if (!first || first->to != after.caret) return std::nullopt;
        batch.after.anchor = first->from;
        batch.linkedAfter = std::make_shared<LinkedState>(LinkedState{fields, first->index, {}});
    }
    std::int64_t delta = 0;
    std::size_t through = 0;
    for (const auto& edit : edits) {
        const auto [from, to] = edit.range;
        if (from < through || from > to || !edit.text.isValidUtf16() || splitsCrlf(from) || splitsCrlf(to)) return std::nullopt;
        const auto old = read(edit.range);
        if (!old) return std::nullopt;
        const auto start = std::size_t(std::int64_t(from) + delta);
        const auto end = start + std::size_t(edit.text.size());
        for (const auto selected : {batch.after.anchor, batch.after.caret}) {
            if (selected < start && selected >= std::size_t(std::int64_t(through) + delta) &&
                !read({std::size_t(std::int64_t(selected) - delta), std::size_t(std::int64_t(selected) - delta)})) return std::nullopt;
            if (start < selected && selected < end) {
                const auto at = qsizetype(selected - start);
            if (edit.text.at(at - 1).isHighSurrogate() && edit.text.at(at).isLowSurrogate()) return std::nullopt;
            }
        }
        batch.forward.push_back(edit);
        batch.inverse.push_back({{start, end}, *old});
        through = to;
        delta = std::int64_t(end) - std::int64_t(to);
    }
    for (const auto selected : {batch.after.anchor, batch.after.caret}) {
        if (selected < std::size_t(std::int64_t(through) + delta)) continue;
        const auto at = std::size_t(std::int64_t(selected) - delta);
        if (!read({at, at})) return std::nullopt;
    }
    return batch;
}

bool Editor::applyWorkspaceBatch(const std::vector<SourceReplacement>& edits, Selection after,
                                 const std::vector<WorkspaceLinkedField>& fields, const Linked& supplied, QChar typed) {
    auto prepared = prepareWorkspaceBatch(edits, after, fields, supplied);
    if (!prepared) return false;
    auto& batch = *prepared;
    if (batch.forward.empty()) {
        if (batch.linkedAfter && !validateLinked(*batch.linkedAfter)) return false;
        linked_ = batch.linkedAfter;
        installNearSelection(batch.after);
        return true;
    }
    QScopedValueRollback guard(installing_, true);
    if (!writeBatch(batch.forward, batch.after, batch.linkedAfter, typed)) return false;
    linked_ = batch.linkedAfter;
    after = batch.after;
    appendHistory(std::move(batch));
    installNearSelection(after);
    return true;
}

bool Editor::replaceAll(const HickEditorSnapshot* source, const std::vector<HickEditorRange>& ranges,
                        const QString& text) {
    if (installing_ || control_->isReadOnly() || control_->composing() || !text.isValidUtf16() ||
        !hick_editor_snapshot_matches(source, snapshot_.get())) return false;
    const auto before = selection();
    BatchEdit batch{{}, {}, before, before};
    std::int64_t shift = 0;
    for (auto range : ranges) {
        if (splitsCrlf(range.start) || splitsCrlf(range.end)) return false;
        const auto old = read(range);
        if (!old) return false;
        if (*old == text) continue;
        const auto start = std::size_t(std::int64_t(range.start) + shift);
        const auto end = start + std::size_t(text.size());
        batch.forward.push_back({range, text});
        batch.inverse.push_back({{start, end}, *old});
        shift = std::int64_t(end) - std::int64_t(range.end);
    }
    if (batch.forward.empty()) return true;
    const auto map = [&](std::size_t offset) {
        std::int64_t delta = 0;
        for (std::size_t i = 0; i < batch.forward.size(); ++i) {
            const auto range = batch.forward[i].range;
            if (offset <= range.start) break;
            if (offset < range.end) return batch.inverse[i].range.end;
            delta = std::int64_t(batch.inverse[i].range.end) - std::int64_t(range.end);
        }
        return std::size_t(std::int64_t(offset) + delta);
    };
    batch.after = {map(before.anchor), map(before.caret)};
    QScopedValueRollback guard(installing_, true);
    if (!writeBatch(batch.forward, batch.after)) return false;
    linked_.reset();
    const auto after = batch.after;
#ifdef HICK_EDITOR_QT_COLLABORATION
    if (!replica_)
#endif
        appendHistory(std::move(batch));
    installNearSelection(after);
    return true;
}

std::optional<QByteArray> Editor::packWorkspaceBatch(const std::vector<SourceReplacement>& edits) {
    QByteArray table, payload;
    for (const auto& edit : edits) {
        const auto bytes = edit.text.toUtf8();
        const std::size_t words[] = {edit.range.start, edit.range.end, std::size_t(payload.size()), std::size_t(bytes.size())};
        for (auto value : words) {
            if (value > std::numeric_limits<std::uint32_t>::max()) return std::nullopt;
            const auto encoded = qToLittleEndian(std::uint32_t(value));
            table.append(reinterpret_cast<const char*>(&encoded), sizeof(encoded));
        }
        payload.append(bytes);
    }
    table.append(payload);
    return table;
}

bool Editor::selectionGroupAvailable() const {
    return buffer_ && !installing_ && !control_->isReadOnly() && !control_->composing();
}

std::optional<std::size_t> Editor::offsetAtSourceColumn(std::size_t line, std::size_t column) const {
    HickEditorRange row{};
    if (hick_editor_line_utf16(snapshot_.get(), line, &row) != HICK_EDITOR_OK) return std::nullopt;
    auto end = row.end;
    if (end > row.start && read({end - 1, end}) == QStringLiteral("\n")) {
        --end;
        if (end > row.start && read({end - 1, end}) == QStringLiteral("\r")) --end;
    }
    const auto at = row.start + std::min(column, end - row.start);
    std::size_t checkedLine = 0;
    if (hick_editor_line_at(snapshot_.get(), at, &checkedLine) == HICK_EDITOR_OK) return at;
    return at > row.start ? std::optional{at - 1} : std::nullopt;
}

bool Editor::selectSourceRectangle() {
    if (!selectionGroupAvailable()) return false;
    const auto selected = selection();
    std::size_t anchorLine = 0, headLine = 0;
    HickEditorRange anchorRow{}, headRow{};
    if (hick_editor_line_at(snapshot_.get(), selected.anchor, &anchorLine) != HICK_EDITOR_OK ||
        hick_editor_line_at(snapshot_.get(), selected.caret, &headLine) != HICK_EDITOR_OK ||
        hick_editor_line_utf16(snapshot_.get(), anchorLine, &anchorRow) != HICK_EDITOR_OK ||
        hick_editor_line_utf16(snapshot_.get(), headLine, &headRow) != HICK_EDITOR_OK) return false;
    const auto [first, last] = std::minmax(anchorLine, headLine);
    if (last == first || last - first >= selectionLimit) return false;
    const auto anchorColumn = selected.anchor - anchorRow.start;
    const auto headColumn = selected.caret - headRow.start;
    SelectionGroup group;
    group.primary = headLine - first;
    for (auto line = first; line <= last; ++line) {
        const auto anchor = offsetAtSourceColumn(line, anchorColumn);
        const auto head = offsetAtSourceColumn(line, headColumn);
        if (!anchor || !head) return false;
        group.ranges.push_back({*anchor, *head});
    }
    showSourceSelections(std::move(group));
    return true;
}

bool Editor::addSourceCursor(int direction) {
    if (!selectionGroupAvailable() || (direction != -1 && direction != 1)) return false;
    auto group = sourceSelections_.value_or(SelectionGroup{{selection()}});
    if (group.ranges.size() >= selectionLimit) return false;
    const auto edge = direction < 0 ? group.ranges.front() : group.ranges.back();
    const auto limit = direction < 0 ? std::min(edge.anchor, edge.caret) : std::max(edge.anchor, edge.caret);
    std::size_t line = 0, caretLine = 0;
    HickEditorRange row{};
    if (hick_editor_line_at(snapshot_.get(), limit, &line) != HICK_EDITOR_OK ||
        hick_editor_line_at(snapshot_.get(), edge.caret, &caretLine) != HICK_EDITOR_OK ||
        hick_editor_line_utf16(snapshot_.get(), caretLine, &row) != HICK_EDITOR_OK ||
        (direction < 0 ? line == 0 : line + 1 >= lineCount())) return false;
    const auto column = group.goalColumn.value_or(edge.caret - row.start);
    const auto destination = offsetAtSourceColumn(direction < 0 ? line - 1 : line + 1, column);
    if (!destination) return false;
    group.goalColumn = column;
    if (direction < 0) {
        group.ranges.insert(group.ranges.begin(), {*destination, *destination});
        group.primary = 0;
    } else {
        group.primary = group.ranges.size();
        group.ranges.push_back({*destination, *destination});
    }
    showSourceSelections(std::move(group));
    return true;
}

bool Editor::selectSourceMatches(const HickEditorSnapshot* source, const std::vector<HickEditorRange>& ranges) {
    if (!selectionGroupAvailable() ||
        !hick_editor_snapshot_matches(source, snapshot_.get()) || ranges.empty() || ranges.size() > selectionLimit)
        return false;

    SelectionGroup group;
    const auto origin = selection().caret;
    for (const auto& range : ranges) {
        if (range.start >= range.end || (!group.ranges.empty() && range.start < group.ranges.back().caret) ||
            splitsCrlf(range.start) || splitsCrlf(range.end) || !read(range)) return false;
        group.ranges.push_back({range.start, range.end});
    }
    const auto first = std::lower_bound(ranges.begin(), ranges.end(), origin,
        [](const auto& range, std::size_t offset) { return range.end <= offset; });
    group.primary = first == ranges.end() ? 0 : std::size_t(first - ranges.begin());
    showSourceSelections(std::move(group));
    return true;
}

void Editor::showSourceSelections(SelectionGroup group) {
    const auto selected = group.ranges[group.primary];
    linked_.reset();
    sourceSelections_ = group.ranges.size() > 1 ? std::optional{std::move(group)} : std::nullopt;
    clearWorkspaceCaretMarks();
    installNearSelection(selected);
}

void Editor::clearSourceSelections() {
    if (!sourceSelections_) return;
    sourceSelections_.reset();
    refreshCaretMarks();
}

std::optional<HickEditorRange> Editor::adjacentGrapheme(std::size_t caret, int direction) const {
    if (direction < 0 ? caret == 0 : caret == hick_editor_utf16_length(snapshot_.get()))
        return HickEditorRange{caret, caret};
    std::size_t line = 0;
    HickEditorRange row{};
    if (hick_editor_line_at(snapshot_.get(), caret, &line) != HICK_EDITOR_OK ||
        hick_editor_line_utf16(snapshot_.get(), line, &row) != HICK_EDITOR_OK) return std::nullopt;
    if (direction < 0 && row.start == caret &&
        (!line || hick_editor_line_utf16(snapshot_.get(), line - 1, &row) != HICK_EDITOR_OK)) return std::nullopt;
    if (row.end - row.start > 65'536) return std::nullopt;
    const auto text = read(row);
    if (!text) return std::nullopt;
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, *text);
    finder.setPosition(qsizetype(caret - row.start));
    const auto next = direction < 0 ? finder.toPreviousBoundary() : finder.toNextBoundary();
    if (next < 0) return std::nullopt;
    const auto edge = row.start + std::size_t(next);
    return HickEditorRange{std::min(caret, edge), std::max(caret, edge)};
}

bool Editor::editSourceSelections(const QString& replacement, int direction) {
    if (!sourceSelections_ || installing_ || control_->isReadOnly() || control_->composing() ||
        !replacement.isValidUtf16()) return false;
    const auto before = *sourceSelections_;
    const auto primary = before.ranges[before.primary];
    const auto current = selection();
    if (primary.anchor != current.anchor || primary.caret != current.caret) return false;

    std::vector<SourceReplacement> edits;
    SelectionGroup after;
    std::int64_t shift = 0;
    for (std::size_t i = 0; i < before.ranges.size(); ++i) {
        const auto selected = before.ranges[i];
        const auto [from, to] = std::minmax(selected.anchor, selected.caret);
        auto range = std::optional{HickEditorRange{from, to}};
        if (from == to && direction) range = adjacentGrapheme(from, direction);
        if (!range || (!edits.empty() && edits.back().range.end > range->start)) return false;
        // Convert replacement line separators per target just as the single
        // edit path does, without changing separators already in the draft.
        auto text = replacement;
        if (text.contains(u'\n')) {
            std::size_t line = 0;
            if (hick_editor_line_at(snapshot_.get(), range->start, &line) != HICK_EDITOR_OK) return false;
            HickEditorRange row{};
            if (hick_editor_line_utf16(snapshot_.get(), line, &row) != HICK_EDITOR_OK) return false;
            const auto ending = row.end - row.start >= 2 ? read({row.end - 2, row.end}) : std::nullopt;
            text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
            if (ending == QStringLiteral("\r\n")) text.replace(QStringLiteral("\n"), QStringLiteral("\r\n"));
        }
        const auto caret = std::size_t(std::int64_t(range->start) + shift) + std::size_t(text.size());
        if (range->start != range->end || !text.isEmpty()) {
            shift += std::int64_t(text.size()) - std::int64_t(range->end - range->start);
            edits.push_back({*range, std::move(text)});
        }
        if (after.ranges.empty() || after.ranges.back().caret != caret) after.ranges.push_back({caret, caret});
        if (i == before.primary) after.primary = after.ranges.size() - 1;
    }
    if (edits.empty()) return true;
    auto batch = prepareWorkspaceBatch(edits, after.ranges[after.primary], {});
    if (!batch) return false;

    QScopedValueRollback guard(installing_, true);
    if (!writeBatch(batch->forward, batch->after)) return false;
    for (auto& selected : after.ranges) {
        if (splitsCrlf(selected.caret)) selected.anchor = ++selected.caret;
    }
    const auto selected = after.ranges[after.primary];
    batch->groupBefore = before;
    if (after.ranges.size() > 1) {
        batch->groupAfter = after;
        sourceSelections_ = std::move(after);
    }
    appendHistory(std::move(*batch));
    installNearSelection(selected);
    return true;
}

bool Editor::editSourceSelectionKey(const QKeyEvent& key) {
    if (!sourceSelections_) return false;
    if (key.key() == Qt::Key_Escape) {
        clearSourceSelections();
        return true;
    }
    const auto modifiers = key.modifiers() & ~Qt::KeypadModifier;
    if (modifiers == Qt::NoModifier && (key.key() == Qt::Key_Backspace || key.key() == Qt::Key_Delete)) {
        editSourceSelections({}, key.key() == Qt::Key_Backspace ? -1 : 1);
        return true;
    }
    const auto text = key.text();
    if (text.isEmpty() || !text.isValidUtf16() || (!text.front().isPrint() && !text.front().isHighSurrogate()) ||
        modifiers.testFlag(Qt::MetaModifier) ||
        (modifiers.testFlag(Qt::ControlModifier) && !modifiers.testFlag(Qt::GroupSwitchModifier))) return false;
    editSourceSelections(text);
    return true;
}

void Editor::mapSourcePairs(HickEditorRange edit, std::size_t inserted) {
    const auto replaced = [edit](std::size_t offset) { return edit.start <= offset && offset < edit.end; };
    sourcePairs_.erase(std::remove_if(sourcePairs_.begin(), sourcePairs_.end(), [&](const auto& pair) {
        return replaced(pair.open) || replaced(pair.close);
    }), sourcePairs_.end());
    for (auto& pair : sourcePairs_) {
        if (pair.open >= edit.end) pair.open = pair.open - edit.end + edit.start + inserted;
        if (pair.close >= edit.end) pair.close = pair.close - edit.end + edit.start + inserted;
    }
}

bool Editor::pairWorkspaceKey(const QKeyEvent& key) {
    if (sourcePairPath_.isEmpty() || !buffer_ || installing_ || control_->isReadOnly() ||
        control_->composing() || !control_->hasFocus() || linked_) return false;
    const auto modifiers = key.modifiers() & ~Qt::KeypadModifier;
    const bool backward = key.key() == Qt::Key_Backspace && modifiers == Qt::NoModifier;
    const auto text = key.text();
    if (!backward && (text.size() != 1 || !QStringLiteral("()[]{}\"'").contains(text) ||
        modifiers.testFlag(Qt::MetaModifier) ||
        (modifiers.testFlag(Qt::ControlModifier) && !modifiers.testFlag(Qt::GroupSwitchModifier)))) return false;

    if (repairSelection_) installNearSelection(*repairSelection_);
    if (repairSelection_) return false;
    const auto selected = selection();
    const auto tracked = std::find_if(sourcePairs_.rbegin(), sourcePairs_.rend(),
        [&](const auto& pair) { return pair.close == selected.caret; });
    if (backward && tracked == sourcePairs_.rend()) return false;
    const QChar typed = backward ? QChar{} : QChar(text.front().unicode());
    HickEditorSourcePairPlan plan{};
    if (hick_editor_plan_source_pair(snapshot_.get(),
        reinterpret_cast<const uint8_t*>(sourcePairPath_.constData()), std::size_t(sourcePairPath_.size()),
        selected.anchor, selected.caret, typed.unicode(),
        tracked == sourcePairs_.rend() ? nullptr : &*tracked, &plan) != HICK_EDITOR_OK) return false;

    const Selection after{plan.selection.start, plan.selection.end};
    if (plan.kind == HICK_EDITOR_PAIR_SKIP) {
        if (!revealWorkspaceSelection(snapshot_.get(), after)) return false;
        sourcePairs_.erase(std::prev(tracked.base()));
        return true;
    }

    QString replacement;
    const bool insert = plan.kind == HICK_EDITOR_PAIR_INSERT;
    if (insert) {
        const auto content = read(plan.edit);
        if (!content) return false;
        replacement = QString(typed) + *content + QChar(ushort(plan.closing));
    }
    if (!applyWorkspaceBatch({{plan.edit, replacement}}, after, {}, {},
        insert && after.anchor == after.caret ? typed : QChar{})) return false;
    if (insert) {
        if (sourcePairs_.size() == 256) sourcePairs_.erase(sourcePairs_.begin());
        sourcePairs_.push_back({plan.edit.start, plan.edit.end + 1, typed.unicode(), plan.closing});
    }
    return true;
}

bool Editor::writeBatch(const std::vector<SourceReplacement>& edits, Selection& selected,
                        const Linked& prepared, QChar typed) {
    const auto packed = packWorkspaceBatch(edits);
    if (!packed) return false;
    const auto& table = *packed;
    const auto* bytes = reinterpret_cast<const uint8_t*>(table.constData());
    if (prepared && !validateLinked(*prepared, table, edits.size())) return false;
    const auto normalizeSelection = [&] {
        if (splitsCrlf(selected.anchor)) ++selected.anchor;
        if (splitsCrlf(selected.caret)) ++selected.caret;
    };
#ifdef HICK_EDITOR_QT_COLLABORATION
    if (replica_) {
        if (buffer_) return false;
        const auto packet = copyReplicaBlob(hick_editor_replica_replace_utf16_many(
            replica_.get(), snapshot_.get(), bytes, table.size(), edits.size()));
        if (!packet) return false;
        snapshot_.reset(hick_editor_replica_snapshot(replica_.get()));
        normalizeSelection();
        publishReplicaPacket(*packet);
        // The room protocol applies sequential ranges. Right-to-left keeps
        // each original source position valid after the preceding edit.
        if (replicaSourceEdits_) publishReplicaSourceEdits(std::vector<SourceReplacement>(edits.rbegin(), edits.rend()));
    } else
#endif
    {
        auto base = workspaceEdit_ ? captureSource() : SourceSnapshot(nullptr, hick_editor_release);
        if (hick_editor_replace_utf16_many(buffer_.get(), snapshot_.get(), bytes, table.size(), edits.size()) != HICK_EDITOR_OK)
            return false;
        snapshot_.reset(hick_editor_snapshot(buffer_.get()));
        sourceSelections_.reset();
        for (auto edit = edits.rbegin(); edit != edits.rend(); ++edit)
            mapSourcePairs(edit->range, std::size_t(edit->text.size()));
        normalizeSelection();
        if (base) {
            const auto generation = workspaceGeneration_;
            QMetaObject::invokeMethod(this, [this, generation,
                edit = WorkspaceEdit{std::move(base), captureSource(), {},
                    typed.isNull() ? QString{} : QString(typed), edits, selected.caret, !typed.isNull()}]() mutable {
                if (generation == workspaceGeneration_ && workspaceEdit_) {
                    const auto receiver = workspaceEdit_;
                    receiver(std::move(edit));
                }
            }, Qt::QueuedConnection);
        }
    }
    keyEditRun_.reset();
    beforeEdit_.reset();
    if (proseFont_ || sourceStyles_ || semanticStyles_ || diagnosticSource_ || inlaySource_) refreshStyles();
    scheduleBlocks();
#ifdef HICK_EDITOR_QT_MARKDOWN
    scheduleMarkdownTables();
#endif
    return true;
}

bool Editor::canUndo() const {
    if (control_->isReadOnly() || control_->composing()) return false;
#ifdef HICK_EDITOR_QT_COLLABORATION
    if (replica_) return hick_editor_replica_can_replay_history(replica_.get(), true);
#endif
    return historyPosition_ > 0;
}

bool Editor::canRedo() const {
    if (control_->isReadOnly() || control_->composing()) return false;
#ifdef HICK_EDITOR_QT_COLLABORATION
    if (replica_) return hick_editor_replica_can_replay_history(replica_.get(), false);
#endif
    return historyPosition_ < history_.size();
}
bool Editor::undo() { return replay(true); }
bool Editor::redo() { return replay(false); }

bool Editor::replay(bool backward) {
    if (installing_ || !(backward ? canUndo() : canRedo())) return false;
#ifdef HICK_EDITOR_QT_COLLABORATION
    if (replica_) {
        std::vector<SourceReplacement> edits;
        const auto result = applyReplicaChange([this, backward, &edits] {
            const auto packet = copyReplicaBlob(replicaSourceEdits_
                ? hick_editor_replica_replay_history_observed(replica_.get(), backward, &edits, collectReplicaEdit)
                : hick_editor_replica_replay_history(replica_.get(), backward));
            if (!packet) return ReplicaUpdate::Refused;
            if (packet->isEmpty()) return ReplicaUpdate::Unchanged;
            publishReplicaPacket(*packet);
            return ReplicaUpdate::Applied;
        });
        if (result == ReplicaUpdate::Applied) {
            const auto found = compositionHistory_.constFind(hick_editor_replica_replayed_history_token(replica_.get()));
            if (found != compositionHistory_.cend()) {
                const auto& saved = backward ? found->before : found->after;
                std::size_t anchor, caret;
                if (hick_editor_replica_resolve(replica_.get(), reinterpret_cast<const uint8_t*>(saved.anchor.constData()), saved.anchor.size(), &anchor) == HICK_EDITOR_OK
                    && hick_editor_replica_resolve(replica_.get(), reinterpret_cast<const uint8_t*>(saved.caret.constData()), saved.caret.size(), &caret) == HICK_EDITOR_OK)
                    installNearSelection({anchor, caret, saved.beforeWrap});
            }
            publishReplicaSourceEdits(std::move(edits));
        }
        return result == ReplicaUpdate::Applied;
    }
#endif
    const auto& entry = history_[backward ? historyPosition_ - 1 : historyPosition_];
    if (const auto* batch = std::get_if<BatchEdit>(&entry)) {
        const auto& edits = backward ? batch->inverse : batch->forward;
        const auto& expected = backward ? batch->forward : batch->inverse;
        auto selection = backward ? batch->before : batch->after;
        for (std::size_t i = 0; i < edits.size(); ++i) {
            const auto current = read(edits[i].range);
            if (!current || *current != expected[i].text) return false;
        }
        QScopedValueRollback guard(installing_, true);
        const auto& restored = backward ? batch->linkedBefore : batch->linkedAfter;
        if (!writeBatch(edits, selection, restored)) return false;
        linked_ = restored;
        sourceSelections_ = backward ? batch->groupBefore : batch->groupAfter;
        if (backward) --historyPosition_;
        else ++historyPosition_;
        installNearSelection(selection);
        return true;
    }
    const auto& edit = std::get<Edit>(entry);
    const auto& expected = backward ? edit.inserted : edit.removed;
    const auto& replacement = backward ? edit.removed : edit.inserted;
    const HickEditorRange range{edit.start, edit.start + std::size_t(expected.size())};
    const auto current = read(range);
    if (!current || *current != expected || !replace(range, replacement)) return false;
    if (backward) --historyPosition_;
    else ++historyPosition_;
    keyEditRun_.reset();
    beforeEdit_.reset();
    installNearSelection(backward ? edit.before : edit.after);
    return true;
}

void Editor::installNearSelection(Selection selected) {
    resizeRange();
    int top = scroll_->value();
    std::size_t line = 0;
    if (hick_editor_line_at(snapshot_.get(), selected.caret, &line) == HICK_EDITOR_OK
        && (line < units(top) || line >= units(top) + units(visibleRows()))) {
        top = int(std::min(line, units(scroll_->maximum())));
    }
    QScopedValueRollback guard(installing_, true);
    scroll_->setValue(top);
    install(top, selected, true, true);
}

} // namespace hick_editor
</qthost:copy>

## Exchange snapshots through a Qt replica

The optional replica constructor uses the same native widget. Seed only one
actor and give the other actor its state-vector diff. The embedding host
delivers updates on the Qt UI thread. If native composition is active,
the host can retry the incoming packet after the composition ends.
Qt may remove the selected display text at the start of preedit. The same
widget path keeps the source and selection private in ordinary documents and
rooms. A commit becomes one source edit and produces a packet in a room.
Cancel restores the rendered source and selection.

Use Yrs anchors for the selection and the left edge of the visible source.
Resolve both after a merge or a local history command. The replica's undo
manager tracks the actor's own changes by identity, so the same native undo
shortcut continues to work after peer text arrives.
Duplicate packets produce neither a new view nor an outgoing update.

A composition also retains its before/after selection under the actual Yrs
history token. Capture outward-facing boundaries on surviving neighbors before
publishing the candidate; references into the deleted word cannot identify both
ends after Undo. Associate the record immediately after the guarded replacement,
before host callbacks, and resolve it after the item actually replayed by Yrs.
This restores the selected word after peer prefixes without restoring old source
or undoing peer edits. Ordinary replica history keeps its existing selection
policy when no composition record exists.

<qthost:copy id="editor-qt-replica">
#ifdef HICK_EDITOR_QT_COLLABORATION
namespace {
std::optional<QByteArray> copyReplicaBlob(HickEditorBlob* packet) {
    const std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)> blob(packet, hick_editor_blob_close);
    if (!blob) return std::nullopt;
    const auto length = hick_editor_blob_len(blob.get());
    if (length == 0) return QByteArray();
    return QByteArray(reinterpret_cast<const char*>(hick_editor_blob_data(blob.get())), qsizetype(length));
}
}

Editor::Editor(std::uint32_t actor, QWidget* parent)
    : QWidget(parent), replica_(hick_editor_replica_open_with_history(actor), hick_editor_replica_close), actor_(actor) {
    snapshot_.reset(hick_editor_replica_snapshot(replica_.get()));
    if (!snapshot_) throw std::runtime_error("The editor replica could not open.");
    mount();
}

Editor::Editor(std::uint32_t actor, const QByteArray& savedUtf8, QWidget* parent)
    : Editor(actor, prepareSource(savedUtf8), parent) {}

Editor::Editor(std::uint32_t actor, PreparedSource saved, QWidget* parent)
    : Editor(std::move(saved), parent) {
    replica_.reset(hick_editor_replica_open_with_history(actor));
    if (!replica_) throw std::runtime_error("The editor replica could not open.");
    actor_ = actor;
    control_->setReadOnly(true);
}

bool Editor::admitSavedPreview() {
    if (!buffer_) return true;
    SourceSnapshot live(hick_editor_replica_snapshot(replica_.get()), hick_editor_release);
    if (!live || !hick_editor_snapshot_equal(snapshot_.get(), live.get())) return false;
    snapshot_ = std::move(live);
    buffer_.reset();
    setSourceStyles({});
    clearBlocks(true);
#ifdef HICK_EDITOR_QT_MARKDOWN
    scheduleMarkdownTables();
#endif
    return true;
}

void Editor::onLocalUpdate(std::function<void(QByteArray)> notify) { localUpdate_ = std::move(notify); }

void Editor::onReplicaSourceEdits(std::function<void(std::vector<SourceReplacement>)> notify) {
    ++replicaSourceEpoch_;
    replicaSourceEdits_ = std::move(notify);
}

void Editor::collectReplicaEdit(void* context, HickEditorRange range, const std::uint8_t* text, std::size_t length) {
    auto& edits = *static_cast<std::vector<SourceReplacement>*>(context);
    QStringDecoder decoder(QStringDecoder::Utf8, QStringDecoder::Flag::ConvertInitialBom);
    edits.push_back({range, decoder(QByteArrayView(reinterpret_cast<const char*>(text), qsizetype(length)))});
}

void Editor::publishReplicaSourceEdits(std::vector<SourceReplacement> edits) {
    if (edits.empty()) return;
    const auto epoch = replicaSourceEpoch_;
    QMetaObject::invokeMethod(this, [this, epoch, edits = std::move(edits)]() mutable {
        if (epoch != replicaSourceEpoch_) return;
        if (const auto notify = replicaSourceEdits_) notify(std::move(edits));
    }, Qt::QueuedConnection);
}

std::optional<std::size_t> Editor::peerCaret(std::uint32_t actor) const {
    const auto caret = peerCarets_.constFind(actor);
    if (!replica_ || buffer_ || caret == peerCarets_.cend()) return std::nullopt;
    std::size_t offset = 0;
    if (hick_editor_replica_resolve(replica_.get(), reinterpret_cast<const uint8_t*>(caret->constData()),
                                    caret->size(), &offset) != HICK_EDITOR_OK) return std::nullopt;
    return offset;
}

std::optional<QByteArray> Editor::stateVector() const {
    return replica_ ? copyReplicaBlob(hick_editor_replica_vector(replica_.get())) : std::nullopt;
}

std::optional<QByteArray> Editor::updateSince(const QByteArray& vector) const {
    return replica_ ? copyReplicaBlob(hick_editor_replica_diff(replica_.get(),
        reinterpret_cast<const uint8_t*>(vector.constData()), vector.size())) : std::nullopt;
}

Editor::ReplicaUpdate Editor::applyReplicaUpdate(const QByteArray& update) {
    if (!replica_) return ReplicaUpdate::Refused;
    if (installing_ || control_->composing()) return ReplicaUpdate::Busy;
    std::vector<SourceReplacement> edits;
    const auto integrate = [this, &update, &edits] {
        const auto* bytes = reinterpret_cast<const uint8_t*>(update.constData());
        const auto result = replicaSourceEdits_ && !buffer_
            ? hick_editor_replica_apply_observed(replica_.get(), bytes, update.size(), &edits, collectReplicaEdit)
            : hick_editor_replica_apply(replica_.get(), bytes, update.size());
        if (result < 0) return ReplicaUpdate::Refused;
        return result == 0 ? ReplicaUpdate::Unchanged : ReplicaUpdate::Applied;
    };
    const auto result = buffer_ ? integrate() : applyReplicaChange(integrate);
    if (result == ReplicaUpdate::Applied) publishReplicaSourceEdits(std::move(edits));
    return result;
}

void Editor::publishReplicaPacket(QByteArray packet) {
    if (packet.isEmpty()) return;
    replicaEdited_ = true;
    QTimer::singleShot(0, this, [this, packet = std::move(packet)] {
        // Let Qt finish the window and cursor update before delivery.
        if (localUpdate_) localUpdate_(packet);
    });
}

std::optional<Editor::RelativeSelection> Editor::relativeSelection(Selection selected) const {
    const bool forward = selected.anchor <= selected.caret;
    auto anchor = copyReplicaBlob(hick_editor_replica_anchor(replica_.get(), snapshot_.get(), selected.anchor,
        selected.anchor == selected.caret || !forward));
    auto caret = copyReplicaBlob(hick_editor_replica_anchor(replica_.get(), snapshot_.get(), selected.caret, forward));
    if (!anchor || !caret) return std::nullopt;
    return RelativeSelection{std::move(*anchor), std::move(*caret), selected.beforeWrap};
}

Editor::ReplicaUpdate Editor::applyReplicaChange(const std::function<ReplicaUpdate()>& change) {
    const auto before = selection();
    const auto top = scroll_->value();
    const auto makeAnchor = [this](std::size_t offset, bool right) -> std::optional<QByteArray> {
        if (hick_editor_utf16_length(snapshot_.get()) == 0) return std::nullopt;
        return copyReplicaBlob(hick_editor_replica_anchor(replica_.get(), snapshot_.get(), offset, right));
    };
    const auto anchorRight = before.anchor <= before.caret;
    const auto anchor = makeAnchor(before.anchor, anchorRight);
    const auto caret = before.anchor == before.caret ? anchor : makeAnchor(before.caret, !anchorRight);
    HickEditorRange row{};
    const bool wasHorizontal = horizontalRow_.has_value();
    const bool hasViewport = hick_editor_utf16_length(snapshot_.get()) != 0
        && hick_editor_line_utf16(snapshot_.get(), units(top), &row) == HICK_EDITOR_OK;
    const auto viewport = hasViewport ? makeAnchor(row.start + (wasHorizontal ? units(longScroll_->value()) : 0), true)
                                      : std::nullopt;
    const auto result = change();
    if (result != ReplicaUpdate::Applied) return result;
    keyEditRun_.reset();
    snapshot_.reset(hick_editor_replica_snapshot(replica_.get()));
    if (proseFont_ || sourceStyles_ || semanticStyles_ || diagnosticSource_ || inlaySource_) refreshStyles();
    scheduleBlocks();
#ifdef HICK_EDITOR_QT_MARKDOWN
    scheduleMarkdownTables();
#endif
    const auto resolve = [this](const std::optional<QByteArray>& position, std::size_t fallback, bool right) {
        auto offset = fallback;
        if (position) {
            hick_editor_replica_resolve(replica_.get(),
                reinterpret_cast<const uint8_t*>(position->constData()), position->size(), &offset);
        }
        offset = std::min(offset, hick_editor_utf16_length(snapshot_.get()));
        std::size_t ignored = 0;
        if (offset > 0 && offset < hick_editor_utf16_length(snapshot_.get()) &&
            (hick_editor_line_at(snapshot_.get(), offset, &ignored) != HICK_EDITOR_OK ||
             read({offset - 1, offset + 1}) == QStringLiteral("\r\n"))) {
            if (right) ++offset;
            else --offset;
        }
        return offset;
    };
    const auto start = resolve(anchor, before.anchor, anchorRight);
    const auto end = before.anchor == before.caret ? start : resolve(caret, before.caret, !anchorRight);
    const auto left = resolve(viewport, row.start, true);
    std::size_t line = units(top);
    hick_editor_line_at(snapshot_.get(), left, &line);
    beforeEdit_.reset();
    selectionGoalX_.reset();
    resizeRange();
    install(int(std::min(line, units(scroll_->maximum()))), {start, end, before.beforeWrap}, true);
    if (wasHorizontal && horizontalRow_ &&
        hick_editor_line_utf16(snapshot_.get(), units(*horizontalRow_), &row) == HICK_EDITOR_OK &&
        left >= row.start && left <= row.end) {
        longScroll_->setValue(int(std::min(left - row.start, units(longScroll_->maximum()))));
    }
    return ReplicaUpdate::Applied;
}
#endif
</qthost:copy>

## Connect the Qt replica to a Hickory room

The room owns a Qt WebSocket on the UI thread. Admit writes after initial
sync. Keep an admitted replica editable through a disconnect and exchange
state vectors on a fresh socket. Discard callbacks from retired sockets.
Bound the initial handshake and require a pong from the active socket.
Queue a remote source packet while the native input method is busy. On
overflow, reconnect and request missing history from the replica's vector.

A mounted saved preview holds its own source snapshot while initial room
packets update the hidden replica. Compare their exact bytes at sync before
admitting writes. A different saved source stays visible and read-only.
The `--saved-room-only ENDPOINT` replay opens matching and mismatched CRLF
previews against the same disposable room before making a native edit.
Native hosts can observe ordered UTF-16 replacements for local keys, peer
updates, and history replay. Queue each transaction once after the native
view updates. Admission changes the source owner without emitting an edit.

Close freezes editing and sends the latest snapshot history before asking the
server for a full Yjs update. Verify both integrated clocks and deleted ranges
before closing. A delete can leave the state vector unchanged. If the server
cannot confirm, leave the mounted draft available and require an explicit
resume. This is an in-memory room receipt. Disk persistence has its own checks.

Send the authored caret as a Yjs relative position through awareness. Draw
received carets inside the native viewport at the resolved source offset.
Keep caret traffic separate from source changes and drop departed or expired
carets. The local editor stays the only input and accessibility surface.

<qthost:copy id="editor-qt-room">
#ifdef HICK_EDITOR_QT_ROOMS
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QWebSocket>

namespace hick_editor {
namespace {
constexpr int syncStepOne = 0;
constexpr int syncStepTwo = 1;
constexpr int syncUpdate = 2;
constexpr qsizetype pendingLimit = 16 * 1024 * 1024;
constexpr qsizetype frameOverhead = 16;
constexpr auto caretField = "hickoryRustCaret";
constexpr int maxRoomPeers = 128;

void writeUnsigned(QByteArray& into, std::uint32_t value) {
    while (value >= 128) {
        into.append(char((value & 127) | 128));
        value >>= 7;
    }
    into.append(char(value));
}

class RoomReader {
public:
    explicit RoomReader(QByteArrayView bytes) : bytes_(bytes) {}
    bool more() const { return at_ < bytes_.size(); }

    std::optional<std::uint32_t> number() {
        std::uint32_t value = 0;
        for (int shift = 0; shift <= 28 && more(); shift += 7) {
            const auto byte = std::uint8_t(bytes_.at(at_++));
            if (shift == 28 && byte > 15) return std::nullopt;
            value |= std::uint32_t(byte & 127) << shift;
            if (!(byte & 128)) return value;
        }
        return std::nullopt;
    }

    std::optional<QByteArrayView> payload() {
        const auto length = number();
        if (!length || *length > bytes_.size() - at_) return std::nullopt;
        const auto payload = bytes_.sliced(at_, *length);
        at_ += *length;
        return payload;
    }

private:
    QByteArrayView bytes_;
    qsizetype at_ = 0;
};
}

EditorRoom::EditorRoom(Editor& editor, QUrl address, QObject* parent)
    : QObject(parent), editor_(&editor), address_(std::move(address)) {
    if (!address_.isValid() || address_.host().isEmpty() ||
        (address_.scheme() != QStringLiteral("ws") && address_.scheme() != QStringLiteral("wss"))) {
        throw std::invalid_argument("A Hickory room requires a WebSocket endpoint.");
    }
    const Editor::SourceSnapshot live(editor.replica_ ? hick_editor_replica_snapshot(editor.replica_.get()) : nullptr,
                                      hick_editor_release);
    if (!live || hick_editor_utf16_length(live.get()) != 0) {
        throw std::invalid_argument("A Hickory room must open on an empty Qt replica.");
    }
    editor.textControl()->setReadOnly(true);
    editor.onLocalUpdate([this](const QByteArray& packet) {
        if (state_ != State::Closing) send(syncUpdate, packet);
        schedulePresence();
    });
    editor.localSelectionChanged_ = [this] { schedulePresence(); };
    connect(editor.textControl(), &QPlainTextEdit::cursorPositionChanged, this, &EditorRoom::schedulePresence);
    connect(&editor, &QObject::destroyed, this, [this] { editor_.clear(); finishClose(); });
    for (auto* timer : {&reconnect_, &admissionDeadline_, &pongDeadline_, &drainTimer_, &closeDeadline_}) timer->setSingleShot(true);
    connect(&reconnect_, &QTimer::timeout, this, &EditorRoom::connectSocket);
    connect(&admissionDeadline_, &QTimer::timeout, this, [this] { disconnected(socket_); });
    connect(&pongDeadline_, &QTimer::timeout, this, [this] { disconnected(socket_); });
    connect(&drainTimer_, &QTimer::timeout, this, &EditorRoom::drain);
    connect(&closeDeadline_, &QTimer::timeout, this, &EditorRoom::unconfirmedClose);
    presenceTime_.start();
    presenceUpdate_.setSingleShot(true);
    connect(&presenceUpdate_, &QTimer::timeout, this, [this] { sendPresence(); });
    connect(&presenceLease_, &QTimer::timeout, this, &EditorRoom::refreshPresence);
    connect(&probe_, &QTimer::timeout, this, [this] {
        if (!socket_ || state_ != State::Synced || pongDeadline_.isActive()) return;
        pingToken_ = QByteArray::number(++pingSequence_);
        pongDeadline_.start(5000);
        socket_->ping(pingToken_);
    });
}

EditorRoom::~EditorRoom() {
    changed_ = {};
    finishClose();
}

void EditorRoom::onStateChanged(std::function<void(State)> notify) { changed_ = std::move(notify); }

void EditorRoom::onAdmissionRequested(std::function<void(int)> request) { requestAdmission_ = std::move(request); }

void EditorRoom::decideAdmission(int ticket, bool allow) {
    if (!admissionPending_ || ticket != admissionTicket_) return;
    admissionPending_ = false;
    if (!allow) { fail(); return; }
    admit();
    drain();
}

void EditorRoom::transition(State state) {
    if (state_ == state) return;
    state_ = state;
    if (const auto notify = changed_) notify(state);
}

void EditorRoom::resume() {
    if (state_ == State::Closing) return;
    suspended_ = false;
    connectSocket();
}

void EditorRoom::suspend() {
    if (state_ == State::Closed || state_ == State::Failed) return;
    if (state_ == State::Closing) { unconfirmedClose(); return; }
    suspended_ = true;
    sendPresence(true);
    retireSocket();
    transition(State::Offline);
}

void EditorRoom::close() {
    if (state_ == State::Closed || state_ == State::Closing) return;
    if (editor_ && editor_->control_->composing()) return;
    sendPresence(true);
    if (!editor_ || !editor_->replicaEdited_) { finishClose(); return; }
    editor_->textControl()->setReadOnly(true);
    if (state_ != State::Synced || !socket_ || !serverVector_ || !pending_.isEmpty()) {
        unconfirmedClose();
        return;
    }
    const auto diff = editor_->updateSince(*serverVector_);
    if (!diff) { unconfirmedClose(); return; }
    auto* connection = socket_.data();
    probe_.stop();
    pongDeadline_.stop();
    transition(State::Closing);
    if (state_ != State::Closing || socket_ != connection) return;
    closeDeadline_.start(8000);
    send(syncStepTwo, *diff);
    if (socket_ == connection) send(syncStepOne, QByteArray(1, char(0)));
}

void EditorRoom::finishClose() {
    if (state_ == State::Closed) return;
    retireSocket();
    if (editor_) {
        editor_->textControl()->setReadOnly(true);
        editor_->onLocalUpdate({});
        editor_->localSelectionChanged_ = {};
    }
    transition(State::Closed);
}

void EditorRoom::unconfirmedClose() {
    suspended_ = true;
    retireSocket();
    transition(State::CloseUnconfirmed);
}

void EditorRoom::connectSocket() {
    if (!editor_ || suspended_ || socket_ || state_ == State::Closed || state_ == State::Failed) return;
    transition(State::Connecting);
    if (state_ != State::Connecting || !editor_ || suspended_ || socket_) return;
    auto* connection = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    socket_ = connection;
    connection->setMaxAllowedIncomingMessageSize(pendingLimit);
    connect(connection, &QWebSocket::connected, this, [this, connection] {
        if (socket_ != connection || !editor_) return;
        const auto vector = editor_->stateVector();
        if (vector) send(syncStepOne, *vector);
        else fail();
    });
    connect(connection, &QWebSocket::binaryMessageReceived, this, [this, connection](const QByteArray& frame) {
        if (socket_ == connection) receive(frame);
    });
    connect(connection, &QWebSocket::pong, this, [this, connection](quint64, const QByteArray& payload) {
        if (socket_ == connection && payload == pingToken_) pongDeadline_.stop();
    });
    connect(connection, &QWebSocket::disconnected, this, [this, connection] { disconnected(connection); });
    connect(connection, &QWebSocket::errorOccurred, this, [this, connection] { disconnected(connection); });
    admissionDeadline_.start(8000);
    connection->open(address_);
}

void EditorRoom::retireSocket() {
    admissionPending_ = false;
    for (auto* timer : {&reconnect_, &admissionDeadline_, &probe_, &pongDeadline_, &drainTimer_, &closeDeadline_}) timer->stop();
    auto* old = socket_.data();
    socket_.clear();
    if (old) {
        old->disconnect(this);
        old->abort();
        old->deleteLater();
    }
    pending_.clear();
    pendingSize_ = 0;
    serverVector_.reset();
    presenceUpdate_.stop();
    presenceLease_.stop();
    peerPresence_.clear();
    publishedCaret_.clear();
    if (editor_ && !editor_->peerCarets_.empty()) {
        editor_->peerCarets_.clear();
        editor_->control_->viewport()->update();
    }
}

void EditorRoom::disconnected(QWebSocket* connection) {
    if (!connection || socket_ != connection) return;
    if (state_ == State::Closing) { unconfirmedClose(); return; }
    retireSocket();
    transition(State::Offline);
    if (!suspended_ && state_ == State::Offline) reconnect_.start(1000);
}

void EditorRoom::fail() {
    if (state_ == State::Closing) { unconfirmedClose(); return; }
    retireSocket();
    if (editor_) editor_->textControl()->setReadOnly(true);
    transition(State::Failed);
}

void EditorRoom::send(int kind, const QByteArray& data) {
    auto* connection = socket_.data();
    if (!connection || connection->state() != QAbstractSocket::ConnectedState) return;
    if (data.size() > pendingLimit) {
        if (state_ == State::Closing) unconfirmedClose();
        else fail();
        return;
    }
    QByteArray frame(2, char(0)); // Hickory Yjs channel, then sync envelope.
    writeUnsigned(frame, kind);
    writeUnsigned(frame, data.size());
    frame.append(data);
    if (connection->sendBinaryMessage(frame) != frame.size()) disconnected(connection);
}

void EditorRoom::receive(const QByteArray& frame) {
    if (frame.isEmpty() || frame.front() != char(0)) return;
    auto reader = RoomReader(QByteArrayView(frame).sliced(1));
    while (reader.more()) {
        const auto envelope = reader.number();
        if (!envelope) { fail(); return; }
        if (*envelope == 1) {
            const auto awareness = reader.payload();
            if (!awareness) { fail(); return; }
            receivePresence(*awareness);
            continue;
        }
        if (*envelope != 0) break;
        const auto kind = reader.number();
        const auto data = reader.payload();
        if (!kind || !data) { fail(); return; }
        if (*kind > syncUpdate) break;
        if (pendingSize_ + data->size() + frameOverhead > pendingLimit) {
            disconnected(socket_);
            return;
        }
        pendingSize_ += data->size() + frameOverhead;
        pending_.enqueue({int(*kind), data->toByteArray()});
    }
    drain();
}

void EditorRoom::drain() {
    auto* connection = socket_.data();
    while (connection && socket_ == connection && editor_ && !admissionPending_ && !pending_.isEmpty()) {
        const auto message = pending_.head();
        if (state_ == State::Closing) {
            if (message.kind == syncStepTwo) {
                const auto* data = reinterpret_cast<const uint8_t*>(message.data.constData());
                if (hick_editor_replica_history_confirmed(editor_->replica_.get(), data, message.data.size())) finishClose();
                else unconfirmedClose();
                return;
            }
            pending_.dequeue();
            pendingSize_ -= message.data.size() + frameOverhead;
            continue;
        }
        if (message.kind == syncStepOne) {
            serverVector_ = message.data;
            pending_.dequeue();
            pendingSize_ -= message.data.size() + frameOverhead;
            if (editor_->replicaEdited_) {
                const auto diff = editor_->updateSince(message.data);
                if (!diff) { fail(); return; }
                send(syncStepTwo, *diff);
            }
            continue;
        }
        const auto result = editor_->applyReplicaUpdate(message.data);
        if (socket_ != connection) return;
        if (result == Editor::ReplicaUpdate::Busy) { drainTimer_.start(50); return; }
        if (result == Editor::ReplicaUpdate::Refused) { fail(); return; }
        pending_.dequeue();
        pendingSize_ -= message.data.size() + frameOverhead;
        if (message.kind == syncStepTwo && state_ == State::Connecting) {
            if (!admitted_ && requestAdmission_) {
                admissionPending_ = true;
                requestAdmission_(++admissionTicket_);
                return;
            }
            admit();
        }
    }
}

void EditorRoom::admit() {
    if (!editor_ || !socket_ || state_ != State::Connecting) return;
    if (!editor_->admitSavedPreview()) { fail(); return; }
    admitted_ = true;
    admissionDeadline_.stop();
    auto* connection = socket_.data();
    editor_->textControl()->setReadOnly(false);
    transition(State::Synced);
    if (socket_ == connection && state_ == State::Synced) {
        probe_.start(12000);
        presenceLease_.start(1000);
        sendPresence(false, true);
    }
}

void EditorRoom::schedulePresence() {
    if (state_ == State::Synced && !presenceUpdate_.isActive()) presenceUpdate_.start(25);
}

void EditorRoom::sendPresence(bool departing, bool force) {
    if (state_ != State::Synced || !socket_ || !editor_) return;
    QByteArray json("null");
    if (!departing) {
        const auto offset = editor_->selection().caret;
        const auto position = copyReplicaBlob(hick_editor_replica_anchor(
            editor_->replica_.get(), editor_->snapshot_.get(), offset, true)).value_or(QByteArray());
        if (!force && position == publishedCaret_) return;
        publishedCaret_ = position;
        QJsonObject state;
        if (!position.isEmpty()) {
            QJsonArray bytes;
            for (const auto byte : position) bytes.append(int(std::uint8_t(byte)));
            state.insert(QLatin1String(caretField), bytes);
        }
        json = QJsonDocument(state).toJson(QJsonDocument::Compact);
        lastPresence_ = presenceTime_.elapsed();
    }
    QByteArray payload;
    writeUnsigned(payload, 1);
    writeUnsigned(payload, editor_->actor_);
    writeUnsigned(payload, ++presenceClock_);
    writeUnsigned(payload, json.size());
    payload.append(json);
    QByteArray frame(2, char(0));
    frame[1] = char(1);
    writeUnsigned(frame, payload.size());
    frame.append(payload);
    socket_->sendBinaryMessage(frame);
    if (departing && socket_) socket_->flush();
}

void EditorRoom::receivePresence(QByteArrayView data) {
    if (!editor_ || state_ == State::Closing || data.size() > 128 * 1024) return;
    RoomReader reader(data);
    const auto count = reader.number();
    if (!count || *count > 4 * maxRoomPeers) return;
    bool redraw = false;
    for (std::uint32_t i = 0; i < *count; ++i) {
        const auto actor = reader.number();
        const auto clock = reader.number();
        const auto payload = reader.payload();
        if (!actor || !clock || !payload) break;
        if (*actor == editor_->actor_ || payload->size() > 4096) continue;
        const auto json = payload->toByteArray();
        const bool departing = json.trimmed() == "null";
        const auto state = QJsonDocument::fromJson(json);
        if (!departing && !state.isObject()) continue;
        const auto previous = peerPresence_.constFind(*actor);
        if (previous == peerPresence_.cend() && peerPresence_.size() >= maxRoomPeers) continue;
        if (previous != peerPresence_.cend() &&
            (*clock < previous->clock || (*clock == previous->clock && !departing))) continue;
        peerPresence_.insert(*actor, {*clock, presenceTime_.elapsed()});
        const auto bytes = state.object().value(QLatin1String(caretField)).toArray();
        QByteArray position;
        if (bytes.size() <= 64) {
            for (const auto& value : bytes) {
                const auto byte = value.toInt(-1);
                if (byte < 0 || byte > 255) { position.clear(); break; }
                position.append(char(byte));
            }
        }
        if (position.isEmpty()) {
            redraw |= editor_->peerCarets_.remove(*actor);
        } else if (editor_->peerCarets_.value(*actor) != position) {
            editor_->peerCarets_.insert(*actor, position);
            redraw = true;
        }
    }
    if (redraw) editor_->control_->viewport()->update();
}

void EditorRoom::refreshPresence() {
    if (state_ != State::Synced || !editor_) return;
    const auto now = presenceTime_.elapsed();
    bool redraw = false;
    for (auto peer = peerPresence_.begin(); peer != peerPresence_.end();) {
        const auto age = now - peer->lastSeen;
        if (age >= 30000) redraw |= editor_->peerCarets_.remove(peer.key());
        if (age >= 60000) peer = peerPresence_.erase(peer);
        else ++peer;
    }
    if (redraw) editor_->control_->viewport()->update();
    if (now - lastPresence_ >= 15000) sendPresence(false, true);
}

} // namespace hick_editor
#endif
</qthost:copy>

## Build and exercise the host

Build the embeddable widget as a separate target. Its public linkage provides
Qt Widgets and the Rust C ABI. A parent CMake project can include this
directory and link `hick-editor-qt`. Qt Test is required only when this
example is built as the top-level comparison project.

<qthost:copy id="editor-qt-cmake">
cmake_minimum_required(VERSION 3.22)
project(HickEditorQt LANGUAGES CXX)

find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets)
set(HICK_EDITOR_LIBRARY "" CACHE FILEPATH "Rust hick-editor shared library")
if(NOT EXISTS "${HICK_EDITOR_LIBRARY}")
    message(FATAL_ERROR "Set HICK_EDITOR_LIBRARY to the built hick-editor cdylib.")
endif()

add_library(hick-editor-qt STATIC rust_editor.cpp)
option(HICK_EDITOR_QT_COLLABORATION "Expose the optional Yrs replica API" OFF)
option(HICK_EDITOR_QT_MARKDOWN "Parse Markdown tables using the Rust editor library" OFF)
option(HICK_EDITOR_QT_KATEX "Render display equations using local KaTeX assets and Qt WebEngine" OFF)
if(HICK_EDITOR_QT_KATEX)
    find_package(Qt6 6.8 REQUIRED COMPONENTS WebEngineWidgets)
    set(HICK_EDITOR_QT_MARKDOWN ON)
    target_compile_definitions(hick-editor-qt PUBLIC HICK_EDITOR_QT_KATEX)
    target_link_libraries(hick-editor-qt PUBLIC Qt6::WebEngineWidgets)
endif()
if(HICK_EDITOR_QT_MARKDOWN)
    target_compile_definitions(hick-editor-qt PUBLIC HICK_EDITOR_QT_MARKDOWN)
endif()
option(HICK_EDITOR_QT_ROOMS "Connect a replica to a Hickory WebSocket room" OFF)
if(HICK_EDITOR_QT_ROOMS)
    find_package(Qt6 6.8 REQUIRED COMPONENTS WebSockets)
    set(HICK_EDITOR_QT_COLLABORATION ON)
    target_compile_definitions(hick-editor-qt PUBLIC HICK_EDITOR_QT_ROOMS)
    target_link_libraries(hick-editor-qt PRIVATE Qt6::WebSockets)
endif()
if(HICK_EDITOR_QT_COLLABORATION)
    target_compile_definitions(hick-editor-qt PUBLIC HICK_EDITOR_QT_COLLABORATION)
endif()
target_compile_features(hick-editor-qt PUBLIC cxx_std_17)
target_include_directories(hick-editor-qt PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../../include"
                                               "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(hick-editor-qt PUBLIC Qt6::Widgets "${HICK_EDITOR_LIBRARY}")

if(PROJECT_IS_TOP_LEVEL)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    add_executable(hick-editor-qt-verify verify.cpp)
    target_link_libraries(hick-editor-qt-verify PRIVATE hick-editor-qt Qt6::Test)
endif()
</qthost:copy>

Replay the same keys and pointer movement through the stock text control
and the Rust-backed widget. Require the text, selection, I-beam cursor and
seven viewport images to match within the same Qt platform profile. Save each
control's text and directed selection beside its screenshots as JSON, so a
reviewer can inspect the observable states without rerunning the desktop replay.
The offsets count Qt UTF-16 units in this small, unprojected document; this
trace does not establish source mapping for bounded or wrapped windows.
The Find replay also replaces a literal across a scan boundary and near the
end of the large .NET fixture. Each batch, Undo and Redo must deliver the
same sparse ranges and revision sequence an embedding workspace receives.

<qthost:copy id="editor-qt-replay">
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

</qthost:copy>

Replace a supplementary character, then insert a newline into CRLF source.
Open the repeated Blazor README, jump to its last row, and click and type
there. The authoritative source must contain the edit with only a bounded
window loaded in Qt. Scroll away and resume typing at the retained position.

<qthost:copy id="editor-qt-large-workload">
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

</qthost:copy>

## Keep native typing ahead of a local KaTeX page

For a maintainer changing preview lifecycle, `--katex-loading-only ASSETS NEW_DIR`
uses the production WebEngine renderer. Queue a native key from the first
renderer mount, and require it to run before that page finishes loading. The
edit must retire the old preview and produce the current revision's formula;
DOM superscripts and loaded local fonts distinguish typesetting from a label.
Then resize a backwards source selection, Copy its literal syntax, and Undo the
adjacent edit. Retain native screenshots and exact source beside the receipt.
This is a capability-ordering witness, not a latency percentile or a screen-reader
acceptance test. It makes no claim about network equation services.

<qthost:copy id="editor-qt-katex-loading">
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

</qthost:copy>

## Measure the embedded native control

Run `--benchmark UTF8_FILE NEW_DIRECTORY` in a fresh process per workload.
Measure file reading separately, then time mounted native layout/paint for open,
seek, a real key insertion, source-row scrolling and resize. Preserve all samples;
verify exact source bytes after Undo outside the timing interval. Linux RSS
includes the fixture's original byte array, Qt and allocator caches, so report
process baseline, mounted, final and high-water values rather than calling the
whole process footprint editor-only memory. Missing `/proc` data stays null.
These unwrapped measurements do not establish wrapping or background-analysis
responsiveness; those require their own focused runs.

The Unicode witness first bounds native shaping work and verifies source edits
at three distant offsets. It does not replace color emoji with ASCII or change
the font to hide expensive shaping. The benchmark then records operations on
the same mounted component. Run `--unicode-window-only` for the focused safety
check without collecting timings.

## Compare Qt accessibility at the native text boundary

Query the actual QAccessible interfaces on the mounted QPlainTextEdit, rather
than reconstructing accessibility from our source model. Compare UTF-16 text,
selection, caret, word boundaries, viewport-relative character geometry and hit
testing against stock, and save each native state and viewport. Accessible
replacement must participate in source Undo and retain authored CRLF bytes.
A retained editing interface must not bypass a later readonly transition.

Navigation across a large source keeps the same accessible node and exposes the
current bounded native window. Compare that value with stock containing the same
window; do not describe it as whole-source accessibility. This in-process replay
is not an AT-SPI service, event-delivery or screen-reader acceptance result.

## Own a private IBus/X11 test session

The service driver extracts no packages and changes no desktop configuration.
Supply an existing IBus package sysroot and Xvfb executable. It owns a private
display, private session bus, temporary IBus socket and isolated config/cache.
Register the stock Simple component with only its executable path relocated to
the supplied sysroot. The normal stock panel, Unicode extension and dconf
provider run with that private configuration; their readiness is a prerequisite,
not a skipped check. Wait for the socket before constructing the singleton
client, then activate the real US engine. Give Qt its address-file protocol and
put the SDK daemon on its executable search path. Strip inherited Wayland state
and disable portal use in this X11 test session. Stop only owned process groups and
retain diagnostics on failure; observation timeouts never replay a key.
The same driver accepts `--frontend gtk`. Adding `--room-host HOST` loads the
shared room replay beside the GTK fixture: two native processes share a real
workspace host while only the selected actor receives the IBus composition.
The standalone replay needs no workspace host.

<qthost:copy id="editor-qt-service-ime-processes">
"""Drive real IBus composition through a private X11 server and mounted native controls."""
import argparse
import importlib.util
import json
import os
from pathlib import Path
import signal
import shlex
import subprocess
import sys
import tempfile
import time
import traceback
import xml.etree.ElementTree as ET


def stop(process):
    if process.poll() is None:
        try:
            os.killpg(process.pid, signal.SIGTERM)
        except ProcessLookupError:
            process.wait(timeout=5)
            return
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait(timeout=5)


def until(predicate, process, message, seconds=15):
    deadline = time.monotonic() + seconds
    while True:
        value = predicate()
        if value:
            return value
        if process.poll() is not None:
            raise RuntimeError(f"{message}: process exited {process.returncode}")
        if time.monotonic() >= deadline:
            raise TimeoutError(message)
        time.sleep(0.04)


def raw_key_count(args):
    return (args.output / "xinput.log").read_text().count("RawKeyPress") if args.anthy else 0


def outer(args):
    args.output.mkdir()
    with (args.output / "xvfb.log").open("wb") as log:
        display = subprocess.Popen([str(args.xvfb), "-displayfd", "1", "-screen", "0", "1280x900x24",
            "-nolisten", "tcp", "-noreset"], stdout=subprocess.PIPE, stderr=log, text=True, start_new_session=True)
        try:
            number = display.stdout.readline().strip()
            assert number.isdecimal(), "Xvfb did not allocate a private display"
            runtime = args.output / "runtime"
            runtime.mkdir(mode=0o700)
            environment = dict(os.environ, XDG_CONFIG_HOME=str(args.output / "config"),
                XDG_CACHE_HOME=str(args.output / "cache"), XDG_DATA_HOME=str(args.output / "data"),
                XDG_RUNTIME_DIR=str(runtime), QT_NO_XDG_DESKTOP_PORTAL="1",
                GTK_USE_PORTAL="0", GIO_USE_PORTALS="0", XDG_CURRENT_DESKTOP="",
                XDG_SESSION_DESKTOP="", XDG_SESSION_TYPE="x11",
                DISPLAY=":" + number, HICKORY_IME_OWNED_DISPLAY=":" + number,
                HICKORY_IME_HOST_BUS=os.environ.get("DBUS_SESSION_BUS_ADDRESS", ""),
                GI_TYPELIB_PATH=str(args.ibus / "usr/lib/x86_64-linux-gnu/girepository-1.0"))
            environment.pop("WAYLAND_DISPLAY", None)
            result = subprocess.run(["dbus-run-session", "--", sys.executable, str(Path(__file__).resolve()),
                str(args.editor), str(args.ibus), str(args.xvfb), str(args.output), "--frontend", args.frontend,
                *(["--room-host", str(args.room_host)] if args.room_host else []),
                *(["--anthy", str(args.anthy)] if args.anthy else []),
                *(["--wide-only"] if args.wide_only else []),
                *(["--wrapped-wide"] if args.wrapped_wide else []),
                *(["--wide-profile", args.wide_profile] if args.wide_profile else []), "--inside"], env=environment)
            return result.returncode
        finally:
            stop(display)


def inside(args):
    assert os.environ.get("HICKORY_IME_OWNED_DISPLAY") == os.environ.get("DISPLAY"), "Use the private-display entry point"
    assert os.environ.get("DBUS_SESSION_BUS_ADDRESS") != os.environ.get("HICKORY_IME_HOST_BUS"), "Use a private session bus"
    import gi
    gi.require_version("IBus", "1.0")
    from gi.repository import IBus
    component = args.output / "components"
    component.mkdir()
    data = ET.parse("/usr/share/ibus/component/simple.xml")
    data.getroot().find("exec").text = shlex.quote(str(args.ibus / "usr/libexec/ibus-engine-simple"))
    data.write(component / "simple.xml", encoding="utf-8", xml_declaration=True)
    anthy_command = None
    if args.anthy:
        path = Path(__file__).with_name("verify_ime_anthy.py")
        spec = importlib.util.spec_from_file_location("hickory_ime_anthy", path)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        anthy_command = module.prepare(args)
    engine_name = "anthy" if args.anthy else "xkb:us::eng"
    with tempfile.TemporaryDirectory(prefix="hickory-ime-") as runtime, (args.output / "ibus.log").open("wb") as log:
        address = "unix:path=" + runtime + "/bus"
        os.environ.update(IBUS_ADDRESS=address, IBUS_COMPONENT_PATH=str(component),
            XDG_CONFIG_HOME=str(args.output / "config"), XDG_CACHE_HOME=str(args.output / "cache"),
            QT_QPA_PLATFORM="xcb", QT_IM_MODULE="ibus", XMODIFIERS="@im=ibus",
            GDK_BACKEND="x11", GTK_IM_MODULE="ibus", GSK_RENDERER="cairo",
            QT_NO_XDG_DESKTOP_PORTAL="1", QT_QPA_PLATFORMTHEME="", XDG_CURRENT_DESKTOP="",
            QT_LOGGING_RULES="qt.qpa.input.methods=true")
        os.environ["PATH"] = str(args.ibus / "usr/bin") + os.pathsep + os.environ["PATH"]
        os.environ.pop("IBUS_USE_PORTAL", None)
        os.environ.pop("WAYLAND_DISPLAY", None)
        daemon = subprocess.Popen([str(args.ibus / "usr/bin/ibus-daemon"),
            "--panel", shlex.quote(str(args.ibus / "usr/libexec/ibus-ui-gtk3")),
            "--emoji-extension", shlex.quote(str(args.ibus / "usr/libexec/ibus-extension-gtk3")),
            "--config", shlex.quote(str(args.ibus / "usr/libexec/ibus-dconf")), "--address", address, "--cache", "none"],
            stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        anthy_process = None
        raw_process, raw_stream = None, None
        try:
            # IBus.Bus is a singleton. Construct it only after the socket exists,
            # rather than leaving the first failed connection waiting for a GLib loop.
            until(lambda: Path(runtime, "bus").exists(), daemon, "IBus socket did not become ready")
            IBus.init()
            bus = IBus.Bus.new()
            assert bus.is_connected(), "IBus did not connect to its private address"
            assert any(engine.get_name() == engine_name for engine in bus.list_engines())
            if anthy_command:
                anthy_process = subprocess.Popen(anthy_command, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
                until(lambda: bus.name_has_owner("org.freedesktop.IBus.Anthy"), anthy_process, "The packaged Anthy factory did not register")
            assert bus.set_global_engine(engine_name), "The requested stock input engine did not activate"
            until(lambda: bus.name_has_owner("org.freedesktop.IBus.Panel"), daemon, "The stock IBus panel did not become ready")
            until(lambda: bus.name_has_owner("org.freedesktop.IBus.Config"), daemon, "The private IBus config service did not become ready")
            # Qt reads the address-file protocol, not the library's IBUS_ADDRESS
            # variable. Give it the same owned socket and verified daemon PID.
            address_file = args.output / "ibus-address"
            address_file.write_text(f"IBUS_ADDRESS={address}\nIBUS_DAEMON_PID={daemon.pid}\n")
            os.environ["IBUS_ADDRESS_FILE"] = str(address_file)
            if args.anthy:
                raw_stream = (args.output / "xinput.log").open("wb")
                raw_process = subprocess.Popen(["stdbuf", "-oL", str(args.anthy / "usr/bin/xinput"), "test-xi2", "--root"],
                    stdout=raw_stream, stderr=subprocess.STDOUT, start_new_session=True)
                until(lambda: "Virtual core XTEST keyboard" in (args.output / "xinput.log").read_text(), raw_process, "The owned raw-key observer did not initialize")
                # Probe readiness before mounting any editor; no source receives it.
                subprocess.run(["xdotool", "key", "Shift_L"], check=True)
                until(lambda: raw_key_count(args) > 0, raw_process, "The owned raw-key observer did not see its server probe")
            records = []
            profiles = ["stock-wide", "rust-wide"] if args.wide_only else ["stock", "rust", "rust-prose", "rust-code"]
            if args.wide_profile: profiles = [args.wide_profile + "-wide"]
            if args.wrapped_wide: profiles = [profile + "-wrapped" for profile in profiles]
            for profile in profiles:
                for scenario in ["cancel", "commit"]:
                    records.append(replay(args, bus, profile, scenario))
            if args.room_host:
                path = Path(__file__).resolve().parent.parent / "gtk/verify_ime_room.py"
                spec = importlib.util.spec_from_file_location("hickory_gtk_ime_room", path)
                module = importlib.util.module_from_spec(spec)
                spec.loader.exec_module(module)
                module.run(args, bus, until, stop)
            result = {"engine": bus.get_global_engine().get_name(), "display": os.environ["DISPLAY"], "frontend": args.frontend, "cases": records}
            (args.output / "ime.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n")
            print(f"Real IBus/X11 composition, cancellation, commit and history passed for {len(profiles)} {args.frontend} profiles.", flush=True)
        finally:
            if raw_process is not None: stop(raw_process)
            if raw_stream is not None: raw_stream.close()
            if anthy_process is not None: stop(anthy_process)
            stop(daemon)


</qthost:copy>

## Send keys once and observe private composition separately

Focus the actual IBus input context and require the loaded Qt IBus plugin. XTest
keys enter the service; the driver never fabricates QInputMethodEvents. Snapshot
commands poll the unchanged mounted editor without moving focus. Each cancel or
commit scenario gets a fresh control, so native cancellation/history conventions
cannot change the next scenario's starting source. Require Hickory's private
preedit, exact cancel/selection restoration and single-commit Undo; retain stock
observations separately when its native convention differs. Wrapped profiles must
really project additional display rows. Private output contains every source,
selection and incoming event alongside native captures.

The optional `--wide-only` replay takes selection endpoints from the native
fixture's receipt and treats them as UTF-16 source offsets, not Python character
indices. A Greek/emoji prefix makes those coordinate systems differ. Resize and
request a distant source pan while the actual service owns preedit, checking
that the same native control and draft text remain in place. After finishing
composition, locate the uniquely numbered native tail slice in the source and
require GTK's visible native offset to map to the requested UTF-16 column. A changed scrollbar value
alone is insufficient. Require exact source history before accepting the run. Other profiles retain their original scope and input-delivery checks.

For GTK row-cache diagnosis, add `--wrapped-wide` to `--wide-only --frontend
gtk`. This selects the wrapped stock/source profiles, requires visible wrapped
rows and, for Hickory, a nonzero mounted source head with admitted context
metadata before sending real input. Resize during service preedit without a
horizontal pan; keep the same control, draft and source selection, then require
cancel restoration or candidate commit and exact Undo. This is a cache admission
witness: a production adapter without that cache is expected to fail admission,
not to count as a skipped success. The ordinary wide-pan replay keeps its
existing source-column checks.

<qthost:copy id="editor-qt-service-ime-replay">
def source_slice(text, start, end):
    return text.encode("utf-16-le")[start * 2:end * 2].decode("utf-16-le")


def source_replace(text, start, end, inserted):
    encoded = text.encode("utf-16-le")
    return (encoded[:start * 2] + inserted.encode("utf-16-le") + encoded[end * 2:]).decode("utf-16-le")


def replay(args, bus, profile, scenario):
    directory = args.output / (profile + "-" + scenario)
    stock = profile.startswith("stock")
    before_context = bus.current_input_context()
    launched = time.monotonic()
    timeout = 90 if args.wide_only and stock else 15
    with (args.output / (directory.name + ".log")).open("wb") as log:
        client = subprocess.Popen([str(args.editor), "--ime-client", profile, str(directory)],
            stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        serial = 0
        def command(action="snapshot"):
            nonlocal serial
            serial += 1
            temporary = directory / "command.tmp"
            if args.frontend == "gtk":
                temporary.write_text(f"[command]\nserial={serial}\naction={action}\n")
                temporary.replace(directory / "command.ini")
            else:
                temporary.write_text(json.dumps({"serial": serial, "action": action}))
                temporary.replace(directory / "command.json")
            if action == "quit":
                return
            state = directory / f"state-{serial}.json"
            until(state.exists, client, f"No {profile}/{scenario} receipt {serial}", timeout)
            return json.loads(state.read_text())
        def wait(predicate, label):
            latest = None
            def read():
                nonlocal latest
                latest = command()
                return latest if predicate(latest) else None
            try:
                return until(read, client, f"{profile}/{scenario} did not reach {label}", timeout)
            except BaseException:
                (directory / "last-state.json").write_text(json.dumps(latest, ensure_ascii=False, indent=2) + "\n")
                raise
        def wide_pan_mounted(state):
            text = state["nativeText"]
            native_units = len(text.encode("utf-16-le")) // 2
            if not 256 <= native_units <= 512:
                return False
            first = state["source"].find(text)
            if first < 0 or state["source"].find(text, first + 1) >= 0:
                return False
            start = len(state["source"][:first].encode("utf-16-le")) // 2
            return start <= 90000 < start + native_units and start + state["visibleNativeUtf16"] == 90000

        def key(sequence):
            subprocess.run(["xdotool", "key", "--clearmodifiers", sequence], check=True)
        def type_hex(text):
            subprocess.run(["xdotool", "type", "--clearmodifiers", "--delay", "60", text], check=True)
        try:
            ready = directory / "ready.json"
            until(ready.exists, client, "Native IME client did not mount", 90 if args.wide_only else 15)
            ready_seconds = time.monotonic() - launched
            (directory / "launch.json").write_text(json.dumps({"readySeconds": ready_seconds}) + "\n")
            info = json.loads(ready.read_text())
            subprocess.run(["xdotool", "windowfocus", "--sync", str(info["window"])], check=True)
            initial = command("select")
            if args.wrapped_wide:
                if not stock:
                    initial = wait(lambda state: state["sourceHead"] is not None and state["sourceHead"] > 0 and state["contextScalars"] > 0, "admitted wrapped context")
                assert initial["visualRows"] > initial["logicalRows"], "Wrapped IME did not mount wrapped rows"
            (directory / "context-before.json").write_text(json.dumps({"before": before_context, "current": bus.current_input_context(), "focused": initial["focused"]}, indent=2) + "\n")
            maps = Path(f"/proc/{client.pid}/maps").read_text()
            (directory / "input-plugin.txt").write_text("\n".join(line for line in maps.splitlines() if "inputcontext" in line or "libim-ibus" in line))
            context = until(lambda: bus.current_input_context() if bus.current_input_context() != before_context else None,
                client, "The native client did not focus an IBus input context")
            assert bus.get_global_engine().get_name() == ("anthy" if args.anthy else "xkb:us::eng")
            until(bus.is_global_engine_enabled, client, "The focused IBus engine did not enable")
            plugin = "libibusplatforminputcontextplugin.so" if args.frontend == "qt" else "libim-ibus.so"
            assert plugin in maps, "The native IBus module was not loaded"
            (directory / "input-context.json").write_text(json.dumps({"path": context, "engine": bus.get_global_engine().get_name(),
                "enabled": bus.is_global_engine_enabled(), "pluginLoaded": True}, indent=2) + "\n")
            start, end = info.get("selectionStart", 4), info.get("selectionEnd", 8)
            assert initial["focused"] and [initial["anchor"], initial["caret"]] == [start, end]
            original = info["source"]
            assert source_slice(original, start, end) == "café", "The native fixture selected the wrong source word"
            normalize = lambda text: text.replace("\r\n", "\n") if stock else text
            assert initial["source"] == normalize(original)
            if profile in ["rust-prose", "rust-code"]:
                wrapped = initial["nativeText"].count("\n") > original.count("\n") if args.frontend == "qt" else initial["visualRows"] > initial["logicalRows"]
                assert wrapped, "The IME profile did not actually wrap"
            raw_before = raw_key_count(args)
            candidate = "日本" if args.anthy else "🐝"
            if args.anthy:
                type_hex("nihon")
                phonetic = wait(lambda state: state["events"] and state["events"][-1]["preedit"] in ["にほん", "にほn"], "Japanese phonetic preedit")
                if not stock:
                    assert phonetic["source"] == original and [phonetic["anchor"], phonetic["caret"]] == [start, end], "Japanese phonetic preedit escaped into source or selection"
                key("space")
                pending = wait(lambda state: state["events"] and state["events"][-1]["preedit"] == candidate, "Japanese conversion preedit")
            else:
                code = "20ac" if scenario == "cancel" else "1f41d"
                key("ctrl+shift+u")
                type_hex(code)
                pending = wait(lambda state: state["events"] and state["events"][-1]["preedit"].lower().endswith(code), "service preedit")
            assert pending["control"] == initial["control"]
            if not stock:
                assert pending["source"] == original, "Service preedit escaped into authored source"
                assert [pending["anchor"], pending["caret"]] == [start, end], "Service preedit lost the source selection"
            if args.wrapped_wide:
                resized = command("resize")
                assert resized["width"] == 640
                if not stock:
                    assert resized["source"] == original and [resized["anchor"], resized["caret"]] == [start, end]
                    assert resized["nativeText"] == pending["nativeText"], "Resize remounted composing wrapped text"
                    assert resized["control"] == initial["control"]
            if args.wide_only and not args.wrapped_wide:
                resized = command("pan-resize")
                assert resized["width"] == 640, "The live IME resize did not reach native allocation"
                if not stock:
                    assert resized["source"] == original and [resized["anchor"], resized["caret"]] == [start, end]
                    assert resized["nativeText"] == pending["nativeText"], "Panning remounted the composing native text"
                    assert resized["control"] == initial["control"] and resized["sourceColumn"] == 90000
            if scenario == "cancel":
                key("Escape")
                if args.anthy: key("Escape")
                final = wait(lambda state: state["events"] and not state["events"][-1]["preedit"], "cancelled preedit")
                if not stock:
                    assert final["source"] == original and [final["anchor"], final["caret"]] == [start, end], "Cancel lost source or selection"
                else:
                    assert final["source"] in [normalize(original), normalize(source_replace(original, start, end, ""))], "Unexpected stock cancellation source"
                if args.wide_only and not args.wrapped_wide and not stock:
                    final = wait(lambda state: state["sourceColumn"] >= 89900 and wide_pan_mounted(state), "mounted deferred pan after cancellation")
                    assert final["source"] == original and [final["anchor"], final["caret"]] == [start, end]
                undos = 0
            else:
                key("Return")
                expected = source_replace(original, start, end, candidate)
                final = wait(lambda state: state["source"] == normalize(expected), "candidate commit")
                if args.frontend == "qt":
                    assert [event["commit"] for event in final["events"] if event["commit"]] == [candidate]
                else:
                    assert candidate in final["insertions"], "The native GTK buffer did not receive the candidate"
                if args.wide_only and not args.wrapped_wide and not stock:
                    final = wait(lambda state: state["sourceColumn"] >= 89900 and wide_pan_mounted(state), "mounted deferred pan after commit")
                    assert final["source"] == expected
                key("ctrl+z")
                undone = command()
                undos = 1
                while stock and undone["source"] != normalize(original) and undos < 3:
                    key("ctrl+z"); undone = command(); undos += 1
                assert undone["source"] == normalize(original), "Service commit Undo did not restore exact source"
                if not stock:
                    assert [undone["anchor"], undone["caret"]] == [start, end], "Service Undo lost the selected source range"
                for _ in range(undos): key("ctrl+shift+z")
                final = wait(lambda state: state["source"] == normalize(expected), "candidate Redo")
            assert final["control"] == initial["control"]
            raw_keys = raw_key_count(args) - raw_before
            if args.anthy:
                assert raw_keys > 0, "No raw server key event reached the owned X11 display"
            else:
                assert any(event.get("spontaneous", event.get("serverEvent", False)) for event in final["keys"]), "No server key event arrived"
            result = {"profile": profile, "scenario": scenario, "readySeconds": ready_seconds, "source": final["source"], "anchor": final["anchor"],
                "caret": final["caret"], "undoCommands": undos, "events": final["events"], "rawKeyPresses": raw_keys,
                "widgetKeyPresses": len(final["keys"])}
            (directory / "result.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n")
            command("quit")
            assert client.wait(timeout=5) == 0
            return result
        finally:
            stop(client)


</qthost:copy>

## Reenter only the owned display and report failures

The public command creates a new output directory and reexecutes inside the
private bus. Its internal branch rejects an inherited desktop bus/display.
Keep the traceback with partial receipts and return failure instead of treating
a missing IME service or an unobserved preedit as a skipped success.

<qthost:copy id="editor-qt-service-ime-main">
def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ["editor", "ibus", "xvfb", "output"]:
        parser.add_argument(name, type=Path)
    parser.add_argument("--frontend", choices=["qt", "gtk"], default="qt")
    parser.add_argument("--room-host", type=Path, help="Also replay native composition with two processes on this workspace host")
    parser.add_argument("--anthy", type=Path, help="Use an extracted Japanese Anthy SDK instead of Simple Unicode entry")
    parser.add_argument("--wide-only", action="store_true", help="Stock/source composition on an oversized row with deferred pan and resize")
    parser.add_argument("--wrapped-wide", action="store_true", help="GTK oversized wrapped composition and resize with admitted row context")
    parser.add_argument("--wide-profile", choices=["stock", "rust"], help="Select one oversized fixture for focused diagnosis")
    parser.add_argument("--inside", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.wrapped_wide and (not args.wide_only or args.frontend != "gtk"):
        parser.error("--wrapped-wide requires --wide-only --frontend gtk")
    if args.wide_only and args.room_host:
        parser.error("--wide-only requires standalone clients")
    if args.wide_profile and not args.wide_only:
        parser.error("--wide-profile requires --wide-only")
    for name in ["editor", "ibus", "xvfb", "output"]:
        setattr(args, name, getattr(args, name).resolve())
    if args.anthy:
        args.anthy = args.anthy.resolve()
    if args.room_host:
        args.room_host = args.room_host.resolve()
    if not args.inside and args.output.exists():
        parser.error("Use a new output directory")
    try:
        if args.inside:
            inside(args)
            return 0
        return outer(args)
    except BaseException:
        if args.output.exists():
            (args.output / "failure.txt").write_text(traceback.format_exc())
        raise


if __name__ == "__main__":
    sys.exit(main())
</qthost:copy>

## Use the packaged Japanese engine in an owned namespace

Unicode entry through Simple is not kana/kanji conversion. Add an optional Anthy
SDK to the same private service driver. Extract distribution packages separately;
register their installed engine metadata and run their unmodified Python engine.
The launcher changes only installation paths and invokes Anthy's public config
overrides for its dictionary prefix and file. Compile the installed GSettings
schema in the receipt directory, select Hiragana through the normal preference
API and relocate its supplemental dictionary paths. Keep preferences in memory.
The engine's stock default is Latin mode; silently typing Latin is not a passing
Japanese conversion test.

Legacy Anthy uses a directory under the user's home. Do not change HOME or touch
the desktop profile: bubblewrap mounts a private user directory for this owned
engine alone, re-exposes project files read-only and leaves only its receipt
folder writable there. The normal engine still performs input processing,
dictionary lookup, preedit and candidate commit. Namespace creation, dictionary
initialization or engine readiness failure must fail the focused replay.

Anthy consumes ordinary keys before Qt's widget key trace sees them. Keep a
passive XI2 observer on this owned Xvfb display and require its raw-key counter
to advance in every Japanese case. Probe observer readiness before any editor
mounts. The original widget-key assertion remains for Simple; absence of widget
keys is recorded rather than mislabeled as missing server input. Retain both
phonetic and converted preedit states before committing 日本 or cancelling it.
The same engine now runs through online peer and suspend/resume cases.

<qthost:copy id="editor-qt-anthy-process">
"""Relocate packaged Anthy without changing its conversion code or desktop state."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import xml.etree.ElementTree as ET


def prepare(args):
    sdk = args.anthy
    data = sdk / "usr/share/ibus-anthy"
    library = sdk / "usr/lib/x86_64-linux-gnu"
    schemas = args.output / "anthy-schemas"
    schemas.mkdir()
    for source in (sdk / "usr/share/glib-2.0/schemas").glob("*.xml"):
        shutil.copyfile(source, schemas / source.name)
    subprocess.run(["glib-compile-schemas", str(schemas)], check=True)
    private_user = args.output / "anthy-user"
    private_user.mkdir()
    project = Path(__file__).resolve().parents[4]
    launcher = args.output / "anthy-launch.py"
    launcher.write_text("\n".join([
        "import ctypes, os, runpy, sys",
        f"sys.path.insert(0, {str(data / 'engine')!r})",
        "import _config",
        f"_config.PKGDATADIR = {str(data)!r}",
        f"_config.LIBEXECDIR = {str(sdk / 'usr/libexec')!r}",
        f"os.environ['GSETTINGS_SCHEMA_DIR'] = {str(schemas)!r}",
        "os.environ['GSETTINGS_BACKEND'] = 'memory'",
        "from gi.repository import Gio, GLib",
        "common = Gio.Settings.new('org.freedesktop.ibus.engine.anthy.common')",
        "assert common.set_int('input-mode', 0)",
        "dictionaries = Gio.Settings.new('org.freedesktop.ibus.engine.anthy.dict')",
        f"prefix = {str(data)!r}",
        "files = {name: GLib.Variant('as', [item.replace('/usr/share/ibus-anthy', prefix) for item in paths]) for name, paths in dictionaries.get_value('files').unpack().items()}",
        "assert dictionaries.set_value('files', GLib.Variant('a{sv}', files))",
        f"library = ctypes.CDLL({str(library / 'libanthy.so.1')!r}, mode=ctypes.RTLD_GLOBAL)",
        "library.anthy_conf_override.argtypes = [ctypes.c_char_p, ctypes.c_char_p]",
        "library.anthy_conf_override.restype = None",
        f"library.anthy_conf_override(b'CONFFILE', {str(sdk / 'etc/anthy/anthy-conf').encode()!r})",
        f"library.anthy_conf_override(b'prefix', {str(sdk / 'usr').encode()!r})",
        f"library.anthy_conf_override(b'ANTHYDIR', {str(sdk / 'usr/share/anthy').encode()!r})",
        f"library.anthy_conf_override(b'DIC_FILE', {str(sdk / 'usr/share/anthy/anthy.dic').encode()!r})",
        f"runpy.run_path({str(data / 'engine/main.py')!r}, run_name='__main__')", ""]))
    # Legacy Anthy uses ~/.anthy. Keep HOME unchanged and mount a private user
    # directory only inside the owned engine's mount namespace. Re-expose source
    # read-only and this receipt directory writable after that private mount.
    command = ["bwrap", "--ro-bind", "/", "/", "--bind", str(private_user), str(Path.home()),
        "--ro-bind", str(project), str(project), "--bind", str(args.output), str(args.output),
        "--proc", "/proc", "--dev", "/dev", "--unshare-pid", "--die-with-parent",
        "--chdir", "/", "/usr/bin/python3", str(launcher), "--ibus"]
    executor = args.output / "anthy-exec.py"
    executor.write_text("import subprocess, sys\n"
        + f"with open({str(args.output / 'anthy-engine.log')!r}, 'ab') as log:\n"
        + f"    sys.exit(subprocess.call({command!r}, stdout=log, stderr=subprocess.STDOUT))\n")
    component = ET.parse(sdk / "usr/share/ibus/component/anthy.xml")
    root = component.getroot()
    root.find("exec").text = shlex.join(["/usr/bin/python3", str(executor)])
    root.remove(root.find("engines"))
    root.append(ET.parse(data / "engine/default.xml").getroot())
    component.write(args.output / "components/anthy.xml", encoding="utf-8", xml_declaration=True)
    os.environ["LD_LIBRARY_PATH"] = os.pathsep.join(filter(None, [str(library), os.environ.get("LD_LIBRARY_PATH", "")]))
    os.environ["GI_TYPELIB_PATH"] = os.pathsep.join(filter(None, [str(library / "girepository-1.0"), os.environ.get("GI_TYPELIB_PATH", "")]))
    return ["/usr/bin/python3", str(executor)]

</qthost:copy>

<qthost:file path="crates/hick-editor/examples/qt/verify_ime_anthy.py"><qthost:paste select="#editor-qt-anthy-process"/></qthost:file>

<qthost:file path="crates/hick-editor/examples/qt/verify_ime.py"><qthost:paste select="#editor-qt-service-ime-processes"/><qthost:paste select="#editor-qt-service-ime-replay"/><qthost:paste select="#editor-qt-service-ime-main"/></qthost:file>

## Let an external input-method service drive the mounted control

Keep a stock or embedded control mounted while a private X11/IBus driver sends
real server key events. The fixture observes incoming QInputMethodEvents and
spontaneous key events without synthesizing a preedit or commit. A file command
poll captures source, native text, selection, control identity and screenshots
without moving focus or disturbing an active composition. Selection setup and
shutdown use that same explicit command boundary; source mutations come only
through the native input path. Save state atomically so polling cannot accept a
partial receipt. Plain, prose and code profiles retain the actual component.

The optional room fixture gives two processes distinct actors on the real
workspace host. Readiness includes explicit room resume and successful admission.
Observe its public peer caret and room state, while file commands only select,
snapshot, suspend/resume or author the other actor's native prefix/suffix actions.
All composition still arrives through the real input method and server keys.

The wide Qt profiles use the same Greek/emoji prefix and uniquely numbered tail
as GTK. Select source UTF-16 range 60004–60008, keep the source private during
real preedit, then request columns 85000 and 90000 before resizing. The latest
request must win after composition, with its source glyph at the visible edge.
Only populate the stock document for the stock profile: laying out an inactive
full native control would confound the bounded editor fixture's readiness.
Wide stock readiness/actions have a bounded 90-second allowance; record startup
latency and retain normal controls so this does not imply responsive stock UI.

<qthost:copy id="editor-qt-service-ime-client">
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

</qthost:copy>

<qthost:copy id="editor-qt-accessibility">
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

</qthost:copy>

The endpoint benchmark also has an explicit `--benchmark-wheel` mode. Endpoint
jumps cannot reveal stalls or lost deltas at native-window seams. Send 128
forward and 128 reverse wheel updates to the real viewport, painting each one.
Use vertical angle deltas for multi-line source and horizontal pixel deltas for
one oversized row. Every update away from the source boundary must move monotonically; count
clamped updates separately. Unicode surrogate snapping may reach the origin
before the last reverse tick. Every update must retain the logical selection and stay within the native text cap; returning to the origin must
restore the reading position and leave the source byte-exact. Keep event/layout/
capture timings separate from the assertions, and retain all samples. This is a
synchronous toolkit replay, not physical input or compositor frame timing.

<qthost:copy id="editor-qt-benchmark">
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

</qthost:copy>

## Recover independent Qt processes through the real room

Run the shared `gtk/verify_room.py` driver with `--frontend qt
--separate-processes --artifacts NEW_DIRECTORY`. It starts a disposable workspace
server and a fault proxy; each actor mounts its own native Qt control and event
loop. Empty files order replay phases only. Source changes and caret anchors
travel through the actual room, including the offline prefix and concurrent
online suffix. The observer must see each local Undo/Redo before the next one.

Keep the source's directed emoji selection across reconnect and test the peer
caret's actual painted pixel at its native cursor geometry. Close only after
the final delete has server confirmation, and require peer departure on the
observer. Persist each viewport and let the common driver verify exact disk
bytes and retain both process exits. This does not simulate the network in the
widget or stand in for KDE application embedding and physical IME delivery.

<qthost:copy id="editor-qt-room-process-replay">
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

</qthost:copy>

Select one focused replay or a benchmark explicitly. A benchmark refuses an
existing output directory and keeps verification outside its measured samples.

<qthost:copy id="editor-qt-verifier-main">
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
</qthost:copy>

<qthost:file path="crates/hick-editor/examples/qt/rust_editor.hpp"><qthost:paste select="#editor-qt-widget-interface"/></qthost:file>
<qthost:file path="crates/hick-editor/examples/qt/rust_editor.cpp"><qthost:paste select="#editor-qt-edit-span"/><qthost:paste select="#editor-qt-mount"/><qthost:paste select="#editor-qt-window"/><qthost:paste select="#editor-qt-scroll"/><qthost:paste select="#editor-qt-replica"/><qthost:paste select="#editor-qt-commit"/><qthost:paste select="#editor-qt-room"/></qthost:file>
<qthost:file path="crates/hick-editor/examples/qt/CMakeLists.txt"><qthost:paste select="#editor-qt-cmake"/></qthost:file>
<qthost:file path="crates/hick-editor/examples/qt/verify.cpp"><qthost:paste select="#editor-qt-replay"/><qthost:paste select="#editor-qt-large-workload"/><qthost:paste select="#editor-qt-katex-loading"/><qthost:paste select="#editor-qt-service-ime-client"/><qthost:paste select="#editor-qt-accessibility"/><qthost:paste select="#editor-qt-benchmark"/><qthost:paste select="#editor-qt-room-process-replay"/><qthost:paste select="#editor-qt-verifier-main"/></qthost:file>

From the repository root, build with a Qt 6.8 or newer SDK. Set the
`CMAKE_PREFIX_PATH` environment variable to its installation prefix when Qt
is outside CMake's search path. This macOS command uses the Rust dynamic
library suffix for that platform. On Linux the library ends in `.so`.

```sh
CARGO_TARGET_DIR=target/editor-qt cargo rustc --release --locked -p hick-editor --features ffi --lib --crate-type cdylib
cmake -S crates/hick-editor/examples/qt -B target/editor-qt/widget -DHICK_EDITOR_LIBRARY="$PWD/target/editor-qt/release/libhick_editor.dylib"
cmake --build target/editor-qt/widget
target/editor-qt/widget/hick-editor-qt-verify examples/projects/blazor-todos/README.md target/editor-qt/captures
```

Run in a desktop session with a fresh output directory for the screenshot
comparison. Repeat with `QT_QPA_PLATFORM=offscreen` and a fresh directory to
exercise document selection and the clipboard inside the fixture process.
Run `hick-editor-qt-verify --find-only examples/projects/blazor-todos/README.md`
to find across a search boundary and at the end of the expanded project.
The replay also checks read-only Find, stale replies, replacement, and Undo.

Run `hick-editor-qt-verify --large-input-only` to send an oversized committed
IME event to a distant selection. The source transaction keeps the commit out
of the native document and Undo restores the bytes and selection. A live
preedit and IME replacement offsets still use Qt's native path.
Run `hick-editor-qt-verify --composition-only` to select an emoji, update an
IME candidate, then cancel or commit it in the plain and wrapped view. Inspect
the Rust revision after each update and check exact source, selection and Undo.
Run `hick-editor-qt-verify --wrap-only examples/projects/blazor-todos/README.md`
to check the optional wrap modes. The witness drives native caret placement,
editing, copying and resize. It clicks both visual sides of the same prose
and indented code boundary and checks the position after a height-only
resize and after Undo.
It times long prose and code rows, edits and
restores their tails, and checks that a clipped code row stays literal. It
checks that a font change and a narrower viewport keep the top source word
while the selection is offscreen, both in a short prose document and in a
code window scrolled away from the start. It also opens and seeks into the
repeated .NET document. A collaboration build drives two wrapped replicas
concurrently.
Run `--code-context-only` to compare identical text inside and outside a
multiline token, check a 36,000-line background scan, and edit the opener
while keeping the reader's source caret.
Run `hick-editor-qt-verify --native-parity-only NEW_OUTPUT_DIRECTORY` on a
mounted desktop to compare the stock and Rust-backed controls for keyboard
input, mouse selection, cursor shape and viewport pixels.
Build the Rust library with `ffi,collaboration` and configure CMake with
`-DHICK_EDITOR_QT_COLLABORATION=ON` to expose the replica constructor. Run
`hick-editor-qt-verify --replicas-only` to replay a concurrent edit and a
remote update received during native composition.
Install Qt WebSockets and configure with `-DHICK_EDITOR_QT_ROOMS=ON` to
also expose the room. The `--room-only ENDPOINT OUTPUT_DIRECTORY` replay
expects a disposable room seeded with `one 😀` and `second line` using
CRLF and an awareness caret from actor 20 anchored at UTF-16 offset 4.
Stall its initial upgrade. After the fixture creates `initial-edit`,
drop frames without closing the admitted connection. Wait for
`offline-edit`, insert `Peer ` at the source start with a second actor, and
then let the widget's next connection reach the server. Create `peer-merged`,
`peer-undone` and `peer-redone` in the output directory as that actor observes
the merged edit, the undo and the redo. Publish a null awareness state for
actor 20 after Redo. The widget then deletes the final
character and immediately requests close. The witness waits for room history
confirmation before releasing the socket.
The component uses
an unwrapped profile. Run `--blocks-only` to mount a native table and equation
preview, reveal source, and commit a native table cell through the guarded
source edit and Undo path. Run
`--styles-only` to replay revision-bound native
formatting over repeated rows, edits and undo. Run `--horizontal-only` to replay
wheel, scrollbar movement and bidirectional drag selection through an
oversized line. Run `--key-undo-only` to compare ordinary typing and deletion
groups with the stock text control through Undo and Redo. Run
`--workspace-source-only` to verify the revision-checked Qt workspace boundary
and its small edit notifications. The [KDE build](../../../frontends/linux.md)
can opt in to the native pane for ordinary file tabs.

Build the Rust library with `ffi,markdown` and configure CMake with
`-DHICK_EDITOR_QT_MARKDOWN=ON` to expose `setMarkdownTablesEnabled`.
Enable it for Markdown sources. Supply a second renderer to
`setMarkdownEquationRenderer` for inline equations. With KaTeX, pass `true`
as the second argument to `katexRenderer` to render in inline mode. The
preview uses the literal span's width. Within the Qt prose wrap budget,
each indexed formula wraps as one unit. Formulas on left-to-right and
right-to-left rows can render wherever their glyphs occupy a single span.
A span that would obscure neighboring glyphs stays literal.
`--equations-only` exercises both display and inline math. The worker prepares revision-bound table
ranges after the readable text is mounted and coalesces edits while a parse
is outstanding. Use `--markdown-only` to reproduce extraction, cell editing,
undo and a distant viewport jump.
Run `--dense-markdown-only BLAZOR_README` to add 120,000 inline formulas to the
large-file replay. Check the opening table, edit and undo a cell, then scroll
past the dense section to a distant table and formula using the same editor.
Call `setMarkdownEquationRenderer` to mount standalone display math in the
same source rows. The renderer receives only the formula. Entering those
rows exposes their original text for editing. The worker discards results
when the source snapshot or renderer configuration changes during a parse.

With `-DHICK_EDITOR_QT_KATEX=ON`, use `Editor::katexRenderer` with a trusted
local KaTeX distribution containing the script, style sheet and fonts.
The formula enters the page as encoded data. The page loads its assets
locally and KaTeX runs with trusted commands disabled. Run
`--equations-only KATEX_DIRECTORY` to check that KaTeX typesets superscripts
with its local fonts and that the widget reveals the exact source when the
caret enters.

</qthost:doc>
