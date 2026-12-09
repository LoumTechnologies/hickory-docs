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
