#include <KAboutData>
#include <KMainWindow>

#include <QApplication>
#include <QCloseEvent>
#include <QCommandLineParser>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QIcon>
#include <QInputDialog>
#include <QLineEdit>
#include <QLabel>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QWebEngineDownloadRequest>
#include <QWebEngineNewWindowRequest>
#include <QUrlQuery>
#include <QWebEnginePage>
#include <QWebEnginePermission>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>
#include <QWebEngineView>

#ifdef HICKORY_QT_SOURCE_EDITOR
#include "rust_editor.hpp"
#include <QFile>
#include <QFuture>
#include <QFutureWatcher>
#include <QFrame>
#include <QFontDatabase>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QListWidget>
#include <QPalette>
#include <QScrollBar>
#include <QTextCharFormat>
#include <QHash>
#include <QCursor>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QToolTip>
#include <QPromise>
#include <QPointer>
#include <QRandomGenerator>
#include <QThreadPool>
#include <QVariant>
#include <QWebChannel>
#endif

#include <memory>
#include <utility>

namespace {
constexpr int defaultPort = 38174;

bool sameOrigin(const QUrl &url, const QUrl &workspace)
{
    const int defaultSchemePort = workspace.scheme() == QStringLiteral("https") ? 443 : 80;
    return url.scheme() == workspace.scheme() && url.host() == workspace.host()
        && url.port(defaultSchemePort) == workspace.port(defaultSchemePort) && url.userInfo().isEmpty();
}

bool workspacePage(const QUrl &url, const QUrl &workspace)
{
    return sameOrigin(url, workspace) && url.path() == QStringLiteral("/simple.html");
}

void openExternalLink(const QUrl &url)
{
    if ((url.scheme() == QStringLiteral("https") || url.scheme() == QStringLiteral("http"))
        && !url.host().isEmpty() && url.userInfo().isEmpty()) {
        QDesktopServices::openUrl(url);
    }
}

QString pickDirectory(QWidget *owner)
{
    return QFileDialog::getExistingDirectory(owner, QObject::tr("Open Directory"));
}

#ifdef HICKORY_QT_SOURCE_EDITOR
class CaretLanguagePopup final : public QFrame {
public:
    CaretLanguagePopup(QWidget *parent, std::function<void(int)> choose) : QFrame(parent)
    {
        setFocusPolicy(Qt::NoFocus);
        setAutoFillBackground(true);
        setFrameShape(QFrame::StyledPanel);
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(5, 5, 5, 5);
        layout->setSpacing(3);
        layout->setSizeConstraint(QLayout::SetNoConstraint);
        signature = new QLabel(this);
        signature->setTextFormat(Qt::RichText);
        signature->setWordWrap(true);
        signature->setAccessibleName(QStringLiteral("Call signature"));
        layout->addWidget(signature);
        offers = new QListWidget(this);
        offers->setFocusPolicy(Qt::NoFocus);
        offers->setAccessibleName(QStringLiteral("Completions"));
        offers->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        layout->addWidget(offers);
        documentation = new QLabel(this);
        documentation->setTextFormat(Qt::PlainText);
        documentation->setWordWrap(true);
        documentation->setMaximumHeight(90);
        layout->addWidget(documentation);
        connect(offers, &QListWidget::currentRowChanged, this, [this](int row) { selectDocumentation(row); });
        connect(offers, &QListWidget::itemClicked, this, [this, choose = std::move(choose)](QListWidgetItem *item) {
            choose(offers->row(item));
        });
        hide();
    }

    void present(const QJsonObject &content)
    {
        const auto navigating = content.value(QStringLiteral("navigation")).toBool();
        offers->setAccessibleName(navigating ? QStringLiteral("Source locations") : QStringLiteral("Completions"));
        signature->setAccessibleName(navigating ? QStringLiteral("Location query status") : QStringLiteral("Call signature"));
        commits = content.value(QStringLiteral("commits")).toObject();
        const auto next = content.value(QStringLiteral("rows")).toArray();
        if (next != rows) {
            const auto previous = offers->currentRow();
            rows = next;
            offers->clear();
            for (const auto &entry : rows) {
                const auto row = entry.toObject();
                const auto label = row.value(QStringLiteral("label")).toString();
                const auto detail = row.value(QStringLiteral("detail")).toString();
                offers->addItem(detail.isEmpty() ? label : label + QStringLiteral("  ") + detail);
            }
            if (!rows.isEmpty()) offers->setCurrentRow(qBound(0, previous, offers->count() - 1));
        }
        offers->setVisible(!rows.isEmpty());
        if (!rows.isEmpty()) offers->setFixedHeight(qMin(6, offers->count()) * offers->sizeHintForRow(0) + 4);
        selectDocumentation(offers->currentRow());

        const auto hint = content.value(QStringLiteral("hint")).toObject();
        const auto label = hint.value(QStringLiteral("label")).toString();
        const auto range = hint.value(QStringLiteral("active")).toArray();
        auto styled = label.toHtmlEscaped();
        if (range.size() == 2) {
            const auto from = range[0].toInt(-1), to = range[1].toInt(-1);
            if (0 <= from && from < to && to <= label.size())
                styled = label.left(from).toHtmlEscaped() + QStringLiteral("<b>") +
                    label.mid(from, to - from).toHtmlEscaped() + QStringLiteral("</b>") + label.mid(to).toHtmlEscaped();
        }
        signature->setText(styled);
        signature->setVisible(!label.isEmpty());
        hasHint = !label.isEmpty();
    }

    int currentRow() const { return offers->currentRow(); }
    bool containsRow(int row) const { return row >= 0 && row < offers->count(); }
    void move(int step) { offers->setCurrentRow((currentRow() + step + offers->count()) % offers->count()); }

    QJsonObject commitPlan(const QString &character) const
    {
        if (!containsRow(currentRow()) || commits.value(QStringLiteral("index")).toInt(-1) != currentRow()) return {};
        return commits.value(QStringLiteral("plans")).toObject().value(character).toObject();
    }

    void place(QRect caret)
    {
        const auto area = parentWidget()->rect();
        if ((rows.isEmpty() && !hasHint) || area.width() < 40 || area.height() < 40) { hide(); return; }
        const auto width = qMin(360, area.width());
        resize(width, height());
        layout()->activate();
        const auto naturalHeight = layout()->hasHeightForWidth() ? layout()->heightForWidth(width) : layout()->sizeHint().height();
        const auto height = qBound(1, naturalHeight, area.height());
        const auto left = qBound(0, caret.left(), area.width() - width);
        const auto below = caret.bottom() + 1;
        const auto preferred = below + height <= area.height() ? below : caret.top() - height;
        setGeometry(left, qBound(0, preferred, area.height() - height), width, height);
        raise();
        show();
    }

private:
    void selectDocumentation(int row)
    {
        const auto value = containsRow(row) ? rows[row].toObject().value(QStringLiteral("info")).toString() : QString();
        documentation->setText(value);
        documentation->setVisible(!value.isEmpty());
    }

    QLabel *signature;
    QListWidget *offers;
    QLabel *documentation;
    QJsonArray rows;
    QJsonObject commits;
    bool hasHint = false;
};

class SourceBridge final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool collaboration READ collaboration CONSTANT)
    struct Pane;
public:
    explicit SourceBridge(QWebEngineView *view) : QObject(view), view(view)
    {
        qApp->installEventFilter(this);
        connect(view, &QWebEngineView::loadStarted, this, [this] {
            for (const auto &id : pending.keys()) closePane(id);
            for (const auto &id : panes.keys()) closePane(id);
        });
    }

    ~SourceBridge() override
    {
        for (const auto &id : pending.keys()) closePane(id);
        for (const auto &id : panes.keys()) closePane(id);
    }

    bool collaboration() const
    {
#ifdef HICK_EDITOR_QT_ROOMS
        return qEnvironmentVariable("HICKORY_RUST_ROOM") == QStringLiteral("1");
#else
        return false;
#endif
    }

public slots:
    void setMarkdownProseFont(const QString &choice)
    {
        if (choice != QStringLiteral("serif") && choice != QStringLiteral("sans")) return;
        useSansProse = choice == QStringLiteral("sans");
        for (auto &pane : panes) if (pane.markdown) applyMarkdownProseFont(pane.editor);
    }

    void setEditorPalette(const QString &family, bool dark)
    {
        setEditorPaletteWithSemantic(family, dark, {});
    }

    void setEditorPaletteWithSemantic(const QString &family, bool dark, const QVariantList &semantic)
    {
        if (family != QStringLiteral("classic") && family != QStringLiteral("studio")) return;
        studioPalette = family == QStringLiteral("studio");
        darkPalette = dark;
        if (semantic.size() == 7) semanticPalette = semantic;
        for (auto pane = panes.begin(); pane != panes.end(); ++pane) {
            applyEditorPalette(pane->editor);
            if (pane->authorshipRevision == pane->revision)
                presentAuthorship(pane.key(), pane->revision, pane->authorshipRanges);
            if (pane->semanticRevision == pane->revision)
                presentSemanticColors(pane.key(), pane->revision, pane->semanticRanges);
        }
    }

    QFuture<bool> openPane(const QString &id, const QString &source, int caret, bool readOnly, bool markdown)
    {
        return prepare(id, source, 0, [this, id, caret, readOnly, markdown](auto prepared) {
            mountPane(id, std::move(prepared), caret, readOnly, markdown);
        });
    }

private:
    void mountPane(const QString &id, hick_editor::Editor::PreparedSource source, int caret, bool readOnly, bool markdown)
    {
        auto owned = std::make_unique<hick_editor::Editor>(std::move(source), view->parentWidget());
        auto *editor = owned.get();
        editor->textControl()->setReadOnly(readOnly);
        prepareEditor(editor, caret, markdown);
        panes.insert(id, {editor, 0, std::shared_ptr<HickEditorSnapshot>(editor->captureSource()), markdown});
        panes[id].languageEnabled = true;
        owned.release();
        watchSelection(id, editor);
        editor->onWorkspaceEdit([this, id, editor](hick_editor::Editor::WorkspaceEdit edit) {
            auto pane = panes.find(id);
            if (pane == panes.end() || pane->editor != editor) return;
            clearHover(id, *pane);
            pane->delivered = std::shared_ptr<HickEditorSnapshot>(std::move(edit.result));
            const auto base = pane->revision++;
            // Cursor signals may run ahead of the delivered draft during a
            // key burst. Recheck the view now that this source is available
            // to the workspace so the final selection is published as well.
            queueSelection(id, editor);
            if (edit.batch.empty()) {
                emit sourceEdited(id, base, double(edit.replaced.start), double(edit.replaced.end), edit.inserted);
                reportCaret(id, *pane, edit.keyboard ? QStringLiteral("typed") : QStringLiteral("caret"), edit.inserted);
                return;
            }
            QVariantList batch;
            for (const auto& part : edit.batch) batch.push_back(QVariantMap{
                {QStringLiteral("start"), double(part.range.start)}, {QStringLiteral("end"), double(part.range.end)},
                {QStringLiteral("text"), part.text}});
            emit sourceBatchEdited(id, base, batch, double(edit.caret));
            const auto commit = std::exchange(pane->batchContinuation, std::nullopt);
            if (commit && commit->first == base)
                reportCaret(id, *pane, QStringLiteral("typed"), commit->second);
            else if (edit.keyboard)
                reportCaret(id, *pane, QStringLiteral("typed"), edit.inserted);
            else
                reportCaret(id, *pane);
        });
    }

#ifdef HICK_EDITOR_QT_ROOMS
public slots:
    QFuture<bool> openRoomPane(const QString &id, const QString &document, const QString &source, int caret)
    {
        if (!collaboration() || document.isEmpty() || document.size() > 256)
            return QtFuture::makeReadyValueFuture(false);
        return prepare(id, source, 4 * 1024 * 1024, [this, id, document, caret](auto prepared) {
            mountRoom(id, document, std::move(prepared), caret);
        });
    }

private:
    void mountRoom(const QString &id, const QString &document, hick_editor::Editor::PreparedSource source, int caret)
    {
        auto endpoint = view->url();
        endpoint.setScheme(endpoint.scheme() == QStringLiteral("https") ? QStringLiteral("wss") : QStringLiteral("ws"));
        endpoint.setPath(QStringLiteral("/api/ws"));
        endpoint.setFragment({});
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("doc"), QStringLiteral("doc:") + document);
        endpoint.setQuery(query);
        auto owned = std::make_unique<hick_editor::Editor>(QRandomGenerator::global()->bounded(1u, 0xffffffffu),
            std::move(source), view->parentWidget());
        auto *editor = owned.get();
        prepareEditor(editor, caret, true);
        auto *room = new hick_editor::EditorRoom(*editor, endpoint, editor);
        auto pane = panes.insert(id, {editor, 0, {}, true});
        owned.release();
        pane->room = room;
        watchSelection(id, editor);
        editor->onReplicaSourceEdits([this, id, editor](const auto &edits) {
            auto current = panes.find(id);
            if (current == panes.end() || current->editor != editor) return;
            current->delivered = std::shared_ptr<HickEditorSnapshot>(editor->captureSource());
            QVariantList batch;
            for (const auto &edit : edits) batch.push_back(QVariantMap{
                {QStringLiteral("start"), double(edit.range.start)}, {QStringLiteral("end"), double(edit.range.end)},
                {QStringLiteral("text"), edit.text}});
            emit roomEdited(id, current->revision++, batch);
            queueSelection(id, editor);
        });
        room->onAdmissionRequested([this, id](int ticket) { emit roomAdmission(id, ticket); });
        room->onStateChanged([this, id, editor](auto state) {
            using State = hick_editor::EditorRoom::State;
            if (state == State::Synced) {
                const auto current = panes.find(id);
                if (current != panes.end() && current->editor == editor) {
                    current->delivered = std::shared_ptr<HickEditorSnapshot>(editor->captureSource());
                    queueSelection(id, editor);
                }
                emit roomState(id, QStringLiteral("synced"));
            }
            else if (state == State::Offline) emit roomState(id, QStringLiteral("offline"));
            else if (state == State::Connecting) emit roomState(id, QStringLiteral("connecting"));
            else if (state == State::Failed) emit roomState(id, QStringLiteral("failed"));
        });
        room->resume();
    }

public slots:
    void decideRoomAdmission(const QString &id, int ticket, bool allow)
    {
        const auto pane = panes.constFind(id);
        if (pane != panes.cend() && pane->room) pane->room->decideAdmission(ticket, allow);
    }
#endif

public slots:
    bool replacePane(const QString &id, int base, const QString &source, int caret)
    {
        auto pane = panes.find(id);
        if (pane == panes.end() || pane->revision != base || caret < 0 || !source.isValidUtf16()) return false;
        const auto offset = std::size_t(caret);
        if (!pane->editor->synchronizeWorkspaceSource(pane->delivered.get(), source.toUtf8(), {offset, offset})) return false;
        clearHover(id, *pane);
        pane->delivered = std::shared_ptr<HickEditorSnapshot>(pane->editor->captureSource());
        ++pane->revision;
        dismissCaret(id, *pane);
        queueSelection(id, pane->editor);
        return true;
    }

    bool applyReviewedDraft(const QString &id, int revision, double anchor, double caret, const QString &content)
    {
        auto pane = panes.find(id);
        if (pane == panes.end() || !pane->languageEnabled || pane->revision != revision || !pane->delivered ||
            !pane->editor->isVisible() || anchor < 0 || caret < 0 ||
            anchor > 9007199254740991. || caret > 9007199254740991.) return false;
        const auto data = QJsonDocument::fromJson(content.toUtf8()).object();
        if (data.contains(QStringLiteral("commandTicket"))) {
            const auto ticket = data.value(QStringLiteral("commandTicket")).toInteger(-1);
            if (ticket <= 0 || pane->pendingSourceCommandTicket != ticket) return false;
            pane->pendingSourceCommandTicket = 0;
        }
        const auto replacements = readReplacements(data.value(QStringLiteral("edits")).toArray());
        const auto afterAnchor = data.value(QStringLiteral("anchor")).toInteger(-1);
        const auto afterCaret = data.value(QStringLiteral("caret")).toInteger(-1);
        if (!replacements || afterAnchor < 0 || afterCaret < 0) return false;
        const auto accepted = pane->editor->applyReviewedWorkspaceSource(pane->delivered.get(),
            {std::size_t(anchor), std::size_t(caret)}, *replacements, {std::size_t(afterAnchor), std::size_t(afterCaret)});
        if (accepted) {
            dismissCaret(id, *pane);
            queueSelection(id, pane->editor);
        }
        return accepted;
    }

    // The minimap samples Rust source rows in the native pane's bounded
    // snapshot. Neither density nor scroll needs a source copy in the WebView.
    QVariantMap readMinimapDensity(const QString &id, int revision, int samples)
    {
        const auto pane = panes.constFind(id);
        if (pane == panes.cend() || !pane->delivered || pane->revision != revision ||
            samples < 1 || samples > 512) return {};
        const auto captured = pane->editor->captureSource();
        if (!hick_editor_snapshot_matches(captured.get(), pane->delivered.get())) return {};
        const auto lines = hick_editor_line_count(captured.get());
        const auto rows = std::min(lines, std::size_t(samples));
        QVariantList lengths;
        lengths.reserve(qsizetype(rows));
        for (std::size_t row = 0; row < rows; ++row) {
            const auto line = row * lines / rows;
            HickEditorRange span{};
            if (hick_editor_line_utf16(captured.get(), line, &span) != HICK_EDITOR_OK) return {};
            auto end = span.end;
            if (line + 1 < lines && end > span.start) {
                --end;
                std::uint16_t prior = 0;
                if (end > span.start && hick_editor_read_utf16(captured.get(), end - 1, end, &prior, 1) == HICK_EDITOR_OK &&
                    prior == u'\r') --end;
            }
            lengths.push_back(int(std::min<std::size_t>(end - span.start, 64)));
        }
        return {{QStringLiteral("lines"), double(lines)}, {QStringLiteral("lengths"), lengths}};
    }

    void scrollMinimap(const QString &id, int revision, double line, bool end)
    {
        const auto pane = panes.constFind(id);
        if (pane == panes.cend() || !pane->delivered || pane->revision != revision ||
            !pane->editor->isVisible() || !(line >= 0 && line <= 9007199254740991.)) return;
        if (pane->editor->scrollWorkspaceMinimap(pane->delivered.get(), std::size_t(line), end))
            queueSelection(id, pane->editor);
    }

    bool applyReviewedDraftGroup(const QString &content)
    {
        const auto rows = QJsonDocument::fromJson(content.toUtf8()).array();
        if (rows.isEmpty() || rows.size() > 64) return false;
        struct Target { QString id; std::function<void()> publish; };
        std::vector<Target> prepared;
        QSet<QString> seen;
        for (const auto& row : rows) {
            const auto data = row.toObject();
            const auto id = data.value(QStringLiteral("id")).toString();
            const auto pane = panes.constFind(id);
            if (seen.contains(id) || pane == panes.cend() || !pane->languageEnabled || !pane->delivered ||
                pane->revision != data.value(QStringLiteral("revision")).toInt(-1) || !pane->editor->isVisible()) return false;
            const auto anchor = data.value(QStringLiteral("anchor")).toInteger(-1);
            const auto caret = data.value(QStringLiteral("caret")).toInteger(-1);
            const auto afterAnchor = data.value(QStringLiteral("afterAnchor")).toInteger(-1);
            const auto afterCaret = data.value(QStringLiteral("afterCaret")).toInteger(-1);
            const auto edits = readReplacements(data.value(QStringLiteral("edits")).toArray());
            if (!edits || anchor < 0 || caret < 0 || afterAnchor < 0 || afterCaret < 0) return false;
            auto publish = pane->editor->prepareReviewedDraft(pane->delivered.get(),
                {std::size_t(anchor), std::size_t(caret)}, *edits, {std::size_t(afterAnchor), std::size_t(afterCaret)});
            if (!publish) return false;
            seen.insert(id);
            prepared.push_back({id, std::move(publish)});
        }

        // Every rope and before-state was checked in this UI dispatch. Delay
        // callbacks until all editors have adopted the private revisions.
        for (auto& target : prepared) target.publish();
        for (const auto& target : prepared) {
            auto pane = panes.find(target.id);
            ++pane->revision;
            pane->delivered = std::shared_ptr<HickEditorSnapshot>(pane->editor->captureSource());
            dismissCaret(target.id, *pane);
            queueSelection(target.id, pane->editor);
        }
        return true;
    }

    void placePane(const QString &id, int x, int y, int width, int height)
    {
        const auto pane = panes.constFind(id);
        if (pane == panes.cend()) return;
        const QRect bounds = QRect(x, y, width, height).intersected(view->rect());
        if (bounds.isEmpty()) { pane->editor->hide(); return; }
        pane->editor->setGeometry(QRect(view->mapTo(pane->editor->parentWidget(), bounds.topLeft()), bounds.size()));
        updateOcclusion(pane->editor, pane->occlusion);
        pane->editor->raise();
        pane->editor->show();
        placeCaretPopup(*pane);
        queueSelection(id, pane->editor);
    }

    void occludePane(const QString &id, int x, int y, int width, int height)
    {
        auto pane = panes.find(id);
        if (pane == panes.end()) return;
        pane->occlusion = QRect(x, y, width, height);
        updateOcclusion(pane->editor, pane->occlusion);
    }

    bool revealPane(const QString &id, int revision, int anchor, int caret, const QString &saved)
    {
        auto pane = panes.find(id);
        if (pane == panes.end() || !pane->languageEnabled || pane->revision != revision ||
            !pane->editor->isVisible() || anchor < 0 || caret < 0 || saved.size() > 1024) return false;
        hick_editor::Editor::Selection selection{std::size_t(anchor), std::size_t(caret)};
        std::optional<hick_editor::Editor::WorkspaceView> viewport;
        if (!saved.isEmpty()) {
            const auto packet = QJsonDocument::fromJson(saved.toUtf8());
            if (!packet.isObject()) return false;
            const auto data = packet.object();
            const auto origin = data.value(QStringLiteral("origin")).toInteger(-1);
            if (origin < 0) return false;
            selection.beforeWrap = data.value(QStringLiteral("beforeWrap")).toBool();
            viewport = hick_editor::Editor::WorkspaceView{selection, data.value(QStringLiteral("top")).toInt(-1),
                std::size_t(origin), data.value(QStringLiteral("horizontal")).toInt(-1), data.value(QStringLiteral("column")).toInt(-1)};
        }
        if (!pane->editor->revealWorkspaceSelection(pane->delivered.get(), selection, viewport)) return false;
        observeCommandSelection(*pane, pane->editor->sourceSelection());
        dismissCaret(id, *pane);
        pane->editor->textControl()->setFocus(Qt::ShortcutFocusReason);
        queueSelection(id, pane->editor);
        return true;
    }

    void presentAuthorship(const QString &id, int revision, const QVariantList &ranges)
    {
        auto pane = panes.find(id);
        if (pane == panes.end() || pane->revision != revision) return;
        auto *editor = pane->editor;
        auto snapshot = editor->captureSource();
        if (!pane->delivered || !hick_editor_snapshot_matches(snapshot.get(), pane->delivered.get())) return;
        if (ranges.isEmpty()) {
            pane->authorshipRanges.clear();
            pane->authorshipRevision = -1;
            editor->setSourceStyles({});
            return;
        }
        auto color = editor->textControl()->palette().color(QPalette::Text);
        color.setAlphaF(0.76);
        QTextCharFormat format;
        format.setForeground(color);
        std::vector<hick_editor::Editor::SourceStyle> styles;
        styles.reserve(std::size_t(ranges.size()));
        for (const auto &value : ranges) {
            const auto pair = value.toList();
            if (pair.size() != 2) return;
            bool fromValid = false, toValid = false;
            const auto from = pair[0].toLongLong(&fromValid), to = pair[1].toLongLong(&toValid);
            if (!fromValid || !toValid || from < 0 || from >= to) return;
            styles.push_back({{std::size_t(from), std::size_t(to)}, format});
        }
        if (auto prepared = hick_editor::Editor::prepareStyles(std::move(snapshot), std::move(styles))) {
            if (editor->setSourceStyles(std::move(prepared))) {
                pane->authorshipRanges = ranges;
                pane->authorshipRevision = revision;
            }
        }
    }

    // A queued web reply can outlive the current native revision during input.
    void presentInlayHints(const QString &id, int revision, const QVariantList &rows)
    {
        const auto pane = panes.constFind(id);
        if (pane == panes.cend() || !pane->languageEnabled || pane->revision != revision ||
            !pane->delivered || rows.size() > 512) return;
        std::vector<hick_editor::Editor::InlayHint> hints;
        hints.reserve(std::size_t(rows.size()));
        for (const auto& row : rows) {
            const auto data = row.toMap();
            bool valid = false;
            const auto end = data.value(QStringLiteral("end")).toLongLong(&valid);
            if (!valid || end < 0) return;
            hints.push_back({std::size_t(end), data.value(QStringLiteral("label")).toString()});
        }
        pane->editor->setInlayHints(pane->delivered.get(), std::move(hints));
    }

    void presentFileReferences(const QString &id, int revision, const QVariantList &rows)
    {
        const auto pane = panes.constFind(id);
        if (pane == panes.cend() || pane->revision != revision || !pane->delivered || rows.size() > 4096) return;
        std::vector<HickEditorRange> ranges;
        for (const auto &row : rows) {
            const auto pair = row.toList();
            if (pair.size() != 2) return;
            bool validFrom = false, validTo = false;
            const auto from = pair[0].toLongLong(&validFrom), to = pair[1].toLongLong(&validTo);
            if (!validFrom || !validTo || from < 0 || to <= from) return;
            ranges.push_back({std::size_t(from), std::size_t(to)});
        }
        pane->editor->setFileReferences(pane->delivered.get(), std::move(ranges));
    }

    void presentDiagnostics(const QString &id, int revision, const QVariantList &rows)
    {
        const auto pane = panes.constFind(id);
        if (pane == panes.cend() || !pane->languageEnabled || pane->revision != revision ||
            !pane->delivered || rows.size() > 4096) return;
        std::vector<hick_editor::Editor::Diagnostic> diagnostics;
        diagnostics.reserve(std::size_t(rows.size()));
        for (const auto& row : rows) {
            const auto data = row.toMap();
            bool fromValid = false, toValid = false;
            const auto from = data.value(QStringLiteral("from")).toLongLong(&fromValid);
            const auto to = data.value(QStringLiteral("to")).toLongLong(&toValid);
            if (!fromValid || !toValid || from < 0 || to < from) return;
            diagnostics.push_back({{std::size_t(from), std::size_t(to)}, data.value(QStringLiteral("severity")).toInt(),
                                   data.value(QStringLiteral("message")).toString()});
        }
        pane->editor->setDiagnostics(pane->delivered.get(), std::move(diagnostics));
    }

    void presentSemanticColors(const QString &id, int revision, const QVariantList &ranges)
    {
        auto pane = panes.find(id);
        if (pane == panes.end() || !pane->languageEnabled || pane->revision != revision ||
            !pane->delivered || ranges.size() > 200000) return;
        auto snapshot = pane->editor->captureSource();
        if (!hick_editor_snapshot_matches(snapshot.get(), pane->delivered.get())) return;
        std::vector<hick_editor::Editor::SourceStyle> styles;
        styles.reserve(std::size_t(ranges.size()));
        for (const auto& row : ranges) {
            const auto parts = row.toList();
            if (parts.size() != 3) return;
            bool fromValid = false, toValid = false, slotValid = false;
            const auto from = parts[0].toLongLong(&fromValid), to = parts[1].toLongLong(&toValid);
            const auto slot = parts[2].toInt(&slotValid);
            if (!fromValid || !toValid || !slotValid || from < 0 || from >= to || slot < 0 || slot >= 7) return;
            if (slot >= semanticPalette.size()) continue;
            const auto color = semanticPalette[slot].toInt();
            if (color < 0 || color > 0xffffff) continue;
            QTextCharFormat format;
            format.setForeground(QColor::fromRgb(QRgb(color)));
            styles.push_back({{std::size_t(from), std::size_t(to)}, format});
        }
        pane->semanticRevision = revision;
        pane->semanticRanges = ranges;
        const auto sequence = ++pane->semanticSequence;
        if (styles.empty()) {
            pane->editor->setSemanticStyles({});
            return;
        }
        using Reading = std::shared_ptr<const hick_editor::Editor::SourceStyles>;
        auto job = std::make_shared<QPromise<Reading>>();
        auto *watcher = new QFutureWatcher<Reading>(this);
        job->start();
        connect(watcher, &QFutureWatcher<Reading>::finished, this, [this, watcher, id, revision, sequence] {
            const auto reading = watcher->result();
            watcher->deleteLater();
            if (const auto current = panes.find(id); current != panes.end() && current->revision == revision &&
                current->semanticSequence == sequence && reading) current->editor->setSemanticStyles(reading);
        });
        watcher->setFuture(job->future());
        QThreadPool::globalInstance()->start([job, snapshot = std::move(snapshot), styles = std::move(styles)]() mutable {
            job->addResult(hick_editor::Editor::prepareStyles(std::move(snapshot), std::move(styles)));
            job->finish();
        });
    }

    void setReadOnly(const QString &id, bool readOnly)
    {
        const auto pane = panes.constFind(id);
        if (pane != panes.cend()) pane->editor->textControl()->setReadOnly(readOnly);
    }

    void setSourcePairPath(const QString &id, const QString &path)
    {
        const auto pane = panes.constFind(id);
        if (pane != panes.cend() && pane->languageEnabled) pane->editor->setSourcePairPath(path);
    }

    void openFind(const QString &id)
    {
        const auto pane = panes.constFind(id);
        if (pane != panes.cend() && pane->editor->isVisible()) pane->editor->openFind();
    }

    bool requestSourceCommand(const QString &id, const QString &command)
    {
        auto pane = panes.find(id);
        const bool selection = command == QStringLiteral("expandSelection") || command == QStringLiteral("shrinkSelection");
        if (pane == panes.end() || !pane->languageEnabled || !pane->editor->isVisible() ||
            (!selection && pane->editor->textControl()->isReadOnly())) return false;
        const auto view = pane->editor->workspaceView();
        if (!view) return false;
        pane->editor->textControl()->setFocus(Qt::ShortcutFocusReason);
        // These commands form selections from the current native text. They need no engine round trip.
        const bool rectangle = command == QStringLiteral("rectangle");
        const bool above = command == QStringLiteral("cursorAbove");
        if (rectangle || above || command == QStringLiteral("cursorBelow")) {
            const bool accepted = rectangle ? pane->editor->selectSourceRectangle() : pane->editor->addSourceCursor(above ? -1 : 1);
            if (accepted) {
                pane->pendingSourceCommandTicket = 0;
                dismissCaret(id, *pane);
                emit sourceFocused(id);
            }
            return accepted;
        }
        observeCommandSelection(*pane, view->selection);
        const bool guarded = selection || command == QStringLiteral("toggleLineComment");
        pane->pendingSourceCommandTicket = guarded ? ++pane->sourceCommandTicket : 0;
        emit sourceFocused(id);
        emit sourceCommandRequested(id, pane->revision, double(view->selection.anchor), double(view->selection.caret),
            command, pane->selectionEpoch, pane->pendingSourceCommandTicket);
        return true;
    }

    int applySelectionCommand(const QString &id, int revision, int ticket, int anchor, int caret)
    {
        auto pane = panes.find(id);
        if (pane == panes.end() || pane->revision != revision || ticket <= 0 || pane->pendingSourceCommandTicket != ticket) return -1;
        const auto view = pane->editor->workspaceView();
        pane->pendingSourceCommandTicket = 0;
        if (!view || pane->commandAnchor != view->selection.anchor || pane->commandCaret != view->selection.caret ||
            !revealPane(id, revision, anchor, caret, {})) return -1;
        return pane->selectionEpoch;
    }

    void requestCaretCompletion(const QString &id)
    {
        const auto pane = panes.find(id);
        if (pane == panes.end() || !pane->languageEnabled || !pane->editor->isVisible() || pane->editor->textControl()->isReadOnly()) return;
        pane->editor->textControl()->setFocus(Qt::ShortcutFocusReason);
        reportCaret(id, *pane, QStringLiteral("explicit"));
    }

    void requestCaretNavigation(const QString &id, const QString &query, const QString &text)
    {
        auto pane = panes.find(id);
        if (pane == panes.end() || !pane->languageEnabled || !pane->editor->isVisible() ||
            query.size() > 32 || text.size() > 4096) return;
        pane->editor->textControl()->setFocus(Qt::ShortcutFocusReason);
        reportCaret(id, *pane, QStringLiteral("navigation:") + query, text);
    }

    bool presentSourceHover(const QString &id, int revision, int ticket, const QString &text)
    {
        auto pane = panes.find(id);
        if (pane == panes.end() || !pane->hover || pane->hover->revision != revision || pane->hoverTicket != ticket ||
            text.size() > 8192 || !currentHover(*pane)) return false;
        paintHover(*pane, text);
        return true;
    }

    void presentCaretLanguage(const QString &id, int revision, int sequence, const QString &content)
    {
        auto pane = panes.find(id);
        if (pane == panes.end() || content.size() > 1024 * 1024 || !currentCaret(*pane, revision, sequence, true)) return;
        const auto reading = QJsonDocument::fromJson(content.toUtf8());
        if (!reading.isObject()) return;
        const auto packet = reading.object();
        if (pane->languageLinked && (!packet.value(QStringLiteral("rows")).isArray() ||
            (!pane->offerRequested && !packet.value(QStringLiteral("rows")).toArray().isEmpty()) ||
            packet.contains(QStringLiteral("commits")) ||
            packet.contains(QStringLiteral("navigation")))) return;
        const auto occurrences = packet.value(QStringLiteral("occurrences"));
        if (occurrences.isArray()) {
            const auto ranges = occurrences.toArray();
            if (ranges.size() > 4000) return;
            std::vector<hick_editor::Editor::Occurrence> marks;
            marks.reserve(std::size_t(ranges.size()));
            for (const auto& entry : ranges) {
                const auto range = entry.toObject();
                const auto from = range.value(QStringLiteral("from")).toInteger(-1);
                const auto to = range.value(QStringLiteral("to")).toInteger(-1);
                const auto kind = range.value(QStringLiteral("kind")).toInt(-1);
                if (from < 0 || to <= from) return;
                marks.push_back({{std::size_t(from), std::size_t(to)}, kind});
            }
            if (!pane->editor->setWorkspaceOccurrences(pane->delivered.get(), *pane->languageCaret, std::move(marks))) return;
        }
        const auto delimiters = packet.value(QStringLiteral("delimiters"));
        if (delimiters.isArray()) {
            const auto ranges = delimiters.toArray();
            if (ranges.size() > 2) return;
            std::vector<hick_editor::Editor::Occurrence> marks;
            for (const auto &entry : ranges) {
                const auto point = entry.toArray();
                if (point.size() != 3) return;
                const auto from = point[0].toInteger(-1), to = point[1].toInteger(-1);
                if (from < 0 || to <= from) return;
                marks.push_back({{std::size_t(from), std::size_t(to)}, point[2].toInt(-1)});
            }
            if (!pane->editor->setWorkspaceDelimiters(pane->delivered.get(), *pane->languageCaret, std::move(marks))) return;
        }
        if (!packet.contains(QStringLiteral("rows"))) return;
        if (!pane->popup) pane->popup = new CaretLanguagePopup(pane->editor, [this, id](int index) {
            if (auto current = panes.find(id); current != panes.end()) chooseCaretRow(id, *current, index, true);
        });
        pane->popup->present(packet);
        placeCaretPopup(*pane);
    }

    bool applyCaretCompletion(const QString &id, int revision, int sequence, const QString &payload, int selected)
    {
        auto pane = panes.find(id);
        if (pane == panes.end() || selected < 0 || payload.size() > 8 * 1024 * 1024 || !pane->choicePending || pane->navigating ||
            !currentCaret(*pane, revision, sequence, pane->offerRequested)) return false;
        pane->choicePending = false;
        const auto reading = QJsonDocument::fromJson(payload.toUtf8());
        if (reading.isArray()) return !pane->languageLinked && applyCaretEdits(id, *pane, reading.array(), selected);
        if (!reading.isObject()) return false;
        const auto edits = reading.object().value(QStringLiteral("edits"));
        const auto fields = readLinkedFields(reading.object().value(QStringLiteral("fields")));
        const auto linked = reading.object().value(QStringLiteral("linked"));
        if (pane->languageLinked != linked.isObject()) return false;
        return edits.isArray() && fields && !fields->empty() &&
            applyCaretEdits(id, *pane, edits.toArray(), selected, {}, *fields, linked.toObject());
    }

private:
    // Explicit acceptance and native punctuation admit the same field data.
    static std::optional<std::vector<hick_editor::Editor::WorkspaceLinkedField>> readLinkedFields(const QJsonValue &value)
    {
        std::vector<hick_editor::Editor::WorkspaceLinkedField> linked;
        if (value.isUndefined()) return linked;
        if (!value.isArray()) return std::nullopt;
        const auto fields = value.toArray();
        if (fields.isEmpty()) return std::nullopt;
        return hick_editor::Editor::readLinkedFields(fields);
    }

    // Keep native layout and scroll coordinates while routing the covered
    // pixels and pointer input to the floating WebView preview.
    void updateOcclusion(hick_editor::Editor *editor, QRect occlusion)
    {
        if (occlusion.isEmpty()) { editor->clearMask(); return; }
        occlusion.moveTopLeft(editor->mapFromGlobal(view->mapToGlobal(occlusion.topLeft())));
        auto visible = QRegion(editor->rect()).subtracted(QRegion(occlusion));
        if (visible.isEmpty()) visible = QRegion(-1, -1, 1, 1);
        if (editor->mask() != visible) editor->setMask(visible);
    }

    static std::optional<std::vector<hick_editor::Editor::SourceReplacement>> readReplacements(const QJsonArray &batch)
    {
        if (batch.size() > 10'000) return std::nullopt;
        std::vector<hick_editor::Editor::SourceReplacement> edits;
        edits.reserve(std::size_t(batch.size()));
        for (const auto &entry : batch) {
            const auto object = entry.toObject();
            const auto from = object.value(QStringLiteral("from")).toInteger(-1);
            const auto to = object.value(QStringLiteral("to")).toInteger(-1);
            const auto text = object.value(QStringLiteral("text"));
            if (from < 0 || to < from || double(to) > 9007199254740991. || !text.isString()) return std::nullopt;
            edits.push_back({{std::size_t(from), std::size_t(to)}, text.toString()});
        }
        return edits;
    }

    bool applyCaretEdits(const QString &id, Pane &pane, const QJsonArray &batch, int selected, const QString &typed = {},
                         const std::vector<hick_editor::Editor::WorkspaceLinkedField> &fields = {}, const QJsonObject& linked = {})
    {
        const auto edits = readReplacements(batch);
        if (selected < 0 || !edits) return false;
        const auto accepted = pane.languageLinked
            ? pane.editor->continueWorkspaceCompletion(pane.delivered.get(), {pane.languageAnchor, *pane.languageCaret},
                *edits, std::size_t(selected), fields, linked)
            : pane.editor->completeWorkspaceSource(pane.delivered.get(), *pane.languageCaret, *edits, std::size_t(selected), fields);
        if (accepted) {
            if (!typed.isEmpty() && !edits->empty()) pane.batchContinuation = std::make_pair(pane.revision, typed);
            dismissCaret(id, pane);
            if (!typed.isEmpty() && edits->empty()) reportCaret(id, pane, QStringLiteral("typed"), typed);
            else queueSelection(id, pane.editor);
        }
        return accepted;
    }

public slots:
    void closePane(const QString &id)
    {
        if (auto existing = panes.find(id); existing != panes.end()) clearHover(id, *existing);
        if (const auto request = pending.take(id)) {
            request->addResult(false);
            request->finish();
        }
        const auto pane = panes.take(id);
        if (!pane.editor) return;
#ifdef HICK_EDITOR_QT_ROOMS
        if (pane.room) {
            pane.editor->onReplicaSourceEdits({});
            pane.room->onStateChanged({});
            pane.room->close();
        }
#endif
        pane.editor->onWorkspaceEdit({});
        pane.editor->hide();
        pane.editor->deleteLater();
    }

protected:
    bool eventFilter(QObject *target, QEvent *event) override
    {
        auto *widget = qobject_cast<QWidget *>(target);
        if (!widget) return false;
        const auto type = event->type();
        if (type == QEvent::ToolTip || type == QEvent::MouseMove || type == QEvent::Leave ||
            type == QEvent::Hide || type == QEvent::Resize || type == QEvent::Move) {
            for (auto pane = panes.begin(); pane != panes.end(); ++pane) {
                auto *text = pane->editor->textControl();
                if (widget != text && widget != text->viewport() && widget != pane->editor) continue;
                if (type == QEvent::ToolTip) {
                    // A viewport without diagnostics may let its help event bubble.
                    // The parent has no second hit to request or invalidate.
                    if (widget == text->viewport() && !QApplication::mouseButtons())
                        requestHover(pane.key(), *pane, static_cast<QHelpEvent*>(event)->globalPos());
                } else if (type != QEvent::MouseMove || (pane->hover && pane->hover->pointer &&
                    *pane->hover->pointer != static_cast<QMouseEvent*>(event)->globalPosition().toPoint()))
                    clearHover(pane.key(), *pane);
                break;
            }
        }
        if (type == QEvent::MouseButtonDblClick || type == QEvent::MouseButtonPress) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() == Qt::LeftButton &&
                (type == QEvent::MouseButtonDblClick || mouse->modifiers().testFlag(Qt::ControlModifier))) {
                for (auto pane = panes.cbegin(); pane != panes.cend(); ++pane) {
                    if (widget != pane->editor->textControl()->viewport()) continue;
                    const auto hit = pane->editor->workspacePointerHover(mouse->position().toPoint());
                    if (hit && pane->editor->fileReferenceAt(hit->offset)) {
                        emit fileReferenceRequested(pane.key(), pane->revision, double(hit->offset));
                        return true;
                    }
                    break;
                }
            }
        }
        if (type == QEvent::FocusIn || type == QEvent::FocusOut || type == QEvent::InputMethod ||
            type == QEvent::MouseButtonPress) {
            for (auto pane = panes.begin(); pane != panes.end(); ++pane) {
                auto *text = pane->editor->textControl();
                if (widget != text && widget != text->viewport()) continue;
                if (type == QEvent::FocusIn || type == QEvent::MouseButtonPress) emit sourceFocused(pane.key());
                if (type != QEvent::FocusIn) {
                    pane->pendingSourceCommandTicket = 0;
                    clearHover(pane.key(), *pane);
                    dismissCaret(pane.key(), *pane);
                }
                if (type != QEvent::FocusOut) queueSelection(pane.key(), pane->editor);
                break;
            }
            return false;
        }
        if (type != QEvent::ShortcutOverride && type != QEvent::KeyPress) return false;
        auto *key = static_cast<QKeyEvent *>(event);
        const bool save = key->matches(QKeySequence::Save);
        for (auto pane = panes.cbegin(); pane != panes.cend(); ++pane) {
            auto *editor = pane->editor;
            if (!editor->isAncestorOf(widget)) continue;
            if (!save) {
                if (widget != editor->textControl()) return false;
                const auto modifiers = Qt::ControlModifier | Qt::ShiftModifier;
                if ((key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) && key->modifiers() == modifiers) {
                    const auto caret = editor->workspaceCaret();
                    if (caret && editor->fileReferenceAt(caret->offset)) {
                        if (type == QEvent::KeyPress) emit fileReferenceRequested(pane.key(), pane->revision, double(caret->offset));
                        key->accept();
                        return true;
                    }
                }
                auto current = panes.find(pane.key());
                return handleCaretKey(current.key(), *current, key, type == QEvent::KeyPress);
            }
            if (event->type() == QEvent::KeyPress) {
                const auto id = pane.key();
                if (qobject_cast<QLineEdit *>(widget)) editor->textControl()->setFocus(Qt::ShortcutFocusReason);
                QMetaObject::invokeMethod(this, [this, id, editor] {
                    const auto current = panes.constFind(id);
                    if (current != panes.cend() && current->editor == editor) emit saveRequested(id);
                }, Qt::QueuedConnection);
            }
            key->accept();
            return true;
        }
        return false;
    }

signals:
    void sourceEdited(const QString &id, int base, double start, double end, const QString &text);
    void sourceSelectionChanged(const QString &id, int base, double anchor, double caret);
    void sourceViewChanged(const QString &id, int base, const QVariantMap &view);
    void sourceFocused(const QString &id);
    void fileReferenceRequested(const QString &id, int revision, double offset);
    void historyRequested(const QString &id, int direction);
    void sourceCommandRequested(const QString &id, int revision, double anchor, double caret, const QString &command,
                                int epoch, int ticket);
    void sourceBatchEdited(const QString &id, int base, const QVariantList &edits, double caret);
    void sourceHoverChanged(const QString &id, int revision, int ticket, double offset);
    void caretLanguageChanged(const QString &id, int revision, int sequence, double caret, const QString &reason, const QString &typed);
    void caretCompletionSelected(const QString &id, int revision, int sequence, int index);
    void caretCompletionChosen(const QString &id, int revision, int sequence, int index, bool insert);
    void saveRequested(const QString &id);
#ifdef HICK_EDITOR_QT_ROOMS
    void roomEdited(const QString &id, int base, const QVariantList &edits);
    void roomAdmission(const QString &id, int ticket);
    void roomState(const QString &id, const QString &state);
#endif

private:
    // Pointer and keyboard requests share the visible-source check but keep
    // their own location and lifetime, independent of the completion popup.
    static std::optional<hick_editor::Editor::WorkspaceCaret> hoverTarget(const Pane &pane,
        const std::optional<QPoint> &pointer)
    {
        if (!pane.languageEnabled || !pane.delivered || !pane.editor->isVisible()) return std::nullopt;
        const auto source = pane.editor->captureSource();
        if (!hick_editor_snapshot_matches(source.get(), pane.delivered.get())) return std::nullopt;
        if (!pointer) return pane.editor->workspaceCaret(true);
        auto *viewport = pane.editor->textControl()->viewport();
        return pane.editor->workspacePointerHover(viewport->mapFromGlobal(*pointer));
    }

    static bool currentHover(const Pane &pane)
    {
        const auto &request = *pane.hover;
        if (pane.revision != request.revision || (request.pointer && *request.pointer != QCursor::pos())) return false;
        const auto target = hoverTarget(pane, request.pointer);
        return target && target->offset == request.target.offset && target->anchor == request.target.anchor &&
            target->rect == request.target.rect;
    }

    void clearHover(const QString &id, Pane &pane)
    {
        if (!pane.hover) return;
        if (pane.hover->painted) QToolTip::hideText();
        pane.hover.reset();
        emit sourceHoverChanged(id, pane.revision, ++pane.hoverTicket, -1);
    }

    void paintHover(Pane &pane, const QString &text)
    {
        auto &request = *pane.hover;
        const auto diagnostic = pane.editor->workspaceDiagnosticText(request.target.offset);
        const auto label = diagnostic.isEmpty() ? text : text.isEmpty() ? diagnostic : diagnostic + QStringLiteral("\n\n") + text;
        if (label.isEmpty()) {
            if (request.painted) QToolTip::hideText();
            request.painted = false;
            return;
        }
        auto *viewport = pane.editor->textControl()->viewport();
        const auto point = request.pointer.value_or(viewport->mapToGlobal(request.target.rect.bottomLeft()));
        QToolTip::showText(point, QStringLiteral("<qt>") + label.toHtmlEscaped().replace(u'\n', QStringLiteral("<br/>")) +
            QStringLiteral("</qt>"), viewport, QRect(), 6000);
        request.painted = true;
    }

    bool requestHover(const QString &id, Pane &pane, const std::optional<QPoint> &pointer = {})
    {
        const auto target = hoverTarget(pane, pointer);
        if (!target) return false;
        if (pointer && pane.hover && pane.hover->pointer == pointer && currentHover(pane)) return true;
        clearHover(id, pane);
        pane.hover = HoverProbe{pane.revision, *target, pointer};
        if (!pointer) paintHover(pane, {});
        emit sourceHoverChanged(id, pane.revision, ++pane.hoverTicket, double(target->offset));
        return true;
    }

    static std::optional<hick_editor::Editor::WorkspaceCaret> nativeCaret(const Pane &pane, bool includeLinked = false)
    {
        if (!pane.languageEnabled || !pane.delivered) return std::nullopt;
        const auto caret = pane.editor->workspaceCaret(includeLinked);
        if (!caret) return std::nullopt;
        const auto actual = pane.editor->captureSource();
        return hick_editor_snapshot_matches(actual.get(), pane.delivered.get()) ? caret : std::nullopt;
    }

    static bool currentCaret(const Pane &pane, int revision, int sequence, bool includeLinked = false)
    {
        if (pane.revision != revision || pane.languageRevision != revision || pane.languageSequence != sequence ||
            !pane.languageCaret) return false;
        const auto native = nativeCaret(pane, includeLinked);
        return native && native->offset == *pane.languageCaret && native->anchor == pane.languageAnchor &&
            native->linked == pane.languageLinked;
    }

    static void placeCaretPopup(const Pane &pane)
    {
        if (!pane.popup) return;
        const auto caret = pane.editor->workspaceCaret(true);
        if (!caret || pane.languageCaret != caret->offset || pane.languageRevision != pane.revision ||
            pane.languageLinked != caret->linked || pane.languageAnchor != caret->anchor) {
            pane.popup->hide();
            return;
        }
        auto *viewport = pane.editor->textControl()->viewport();
        pane.popup->place(QRect(viewport->mapTo(pane.editor, caret->rect.topLeft()), caret->rect.size()));
    }

    void dismissCaret(const QString &id, Pane &pane)
    {
        pane.editor->clearWorkspaceCaretMarks();
        if (pane.popup) pane.popup->hide();
        if (!pane.languageCaret) return;
        pane.languageCaret.reset();
        pane.languageLinked = false;
        pane.choicePending = pane.offerRequested = false;
        pane.navigating = false;
        emit caretLanguageChanged(id, pane.revision, ++pane.languageSequence, -1, QStringLiteral("dismiss"), {});
    }

    void reportCaret(const QString &id, Pane &pane, const QString &reason = QStringLiteral("caret"), const QString &typed = {})
    {
        if (!pane.languageEnabled) return;
        const auto caret = nativeCaret(pane, true);
        if (!caret) { dismissCaret(id, pane); return; }
        if (pane.languageRevision == pane.revision && pane.languageCaret == caret->offset &&
            pane.languageLinked == caret->linked && pane.languageAnchor == caret->anchor && reason == QStringLiteral("caret")) return;
        pane.editor->clearWorkspaceCaretMarks();
        if (pane.popup) {
            pane.popup->present({});
            pane.popup->hide();
        }
        pane.languageRevision = pane.revision;
        pane.languageCaret = caret->offset;
        pane.languageAnchor = caret->anchor;
        pane.languageLinked = caret->linked;
        pane.choicePending = false;
        const bool explicitLinked = caret->linked && reason == QStringLiteral("explicit");
        pane.offerRequested = explicitLinked || (!caret->linked && reason != QStringLiteral("caret"));
        pane.navigating = !caret->linked && reason.startsWith(QStringLiteral("navigation:"));
        emit caretLanguageChanged(id, pane.revision, ++pane.languageSequence, double(caret->offset),
            explicitLinked ? QStringLiteral("linkedExplicit") : caret->linked ? QStringLiteral("linked") : reason,
            explicitLinked ? QString::fromUtf8(pane.editor->workspaceLinkedCompletion()) : caret->linked ? QString() : typed);
    }

    void chooseCaretRow(const QString &id, Pane &pane, int index, bool insert)
    {
        if (!pane.popup || !pane.popup->containsRow(index) || pane.choicePending ||
            (!pane.navigating && pane.editor->textControl()->isReadOnly()) ||
            !currentCaret(pane, pane.revision, pane.languageSequence, pane.offerRequested)) return;
        pane.choicePending = true;
        pane.popup->present({});
        pane.popup->hide();
        emit caretCompletionChosen(id, pane.revision, pane.languageSequence, index, insert);
    }

    bool commitCaretCharacter(const QString &id, Pane &pane, const QString &character)
    {
        if (character.size() != 1 || pane.choicePending || pane.navigating || !pane.popup || !pane.popup->isVisible()) return false;
        const auto plan = pane.popup->commitPlan(character);
        if (plan.isEmpty() || !currentCaret(pane, pane.revision, pane.languageSequence)) return false;
        const auto edits = plan.value(QStringLiteral("edits"));
        const auto typed = plan.value(QStringLiteral("typed")).toString();
        const auto fields = readLinkedFields(plan.value(QStringLiteral("fields")));
        return edits.isArray() && fields && applyCaretEdits(id, pane, edits.toArray(),
            plan.value(QStringLiteral("caret")).toInt(-1), typed == character ? typed : QString(), *fields);
    }

    bool handleCaretKey(const QString &id, Pane &pane, QKeyEvent *key, bool pressed)
    {
        if (!pane.languageEnabled) return false;
        const auto modifiers = key->modifiers() & ~Qt::KeypadModifier;
        if (modifiers == Qt::ShiftModifier && key->key() == Qt::Key_F1) {
            if (!pressed || requestHover(id, pane)) { key->accept(); return true; }
            return false;
        }
        if (pressed) clearHover(id, pane);
        if (pressed && key->key() == Qt::Key_Escape) pane.pendingSourceCommandTicket = 0;
        QString sourceCommand;
        if (modifiers == Qt::ControlModifier && key->key() == Qt::Key_I) sourceCommand = QStringLiteral("expandSelection");
        else if (modifiers == Qt::ControlModifier && key->key() == Qt::Key_Slash) sourceCommand = QStringLiteral("toggleLineComment");
        else if (modifiers == Qt::AltModifier && key->key() == Qt::Key_Up) sourceCommand = QStringLiteral("moveLinesUp");
        else if (modifiers == Qt::AltModifier && key->key() == Qt::Key_Down) sourceCommand = QStringLiteral("moveLinesDown");
        else if (modifiers == (Qt::AltModifier | Qt::ShiftModifier) && key->key() == Qt::Key_Down)
            sourceCommand = QStringLiteral("duplicateLines");
        else if (modifiers == (Qt::ControlModifier | Qt::ShiftModifier) && key->key() == Qt::Key_K)
            sourceCommand = QStringLiteral("deleteLines");
        if (!sourceCommand.isEmpty()) {
            if (pressed && !requestSourceCommand(id, sourceCommand)) return false;
            key->accept();
            return true;
        }
        if (modifiers == (Qt::ControlModifier | Qt::AltModifier) &&
            (key->key() == Qt::Key_Left || key->key() == Qt::Key_Right)) {
            if (!pane.editor->workspaceView()) return false;
            if (pressed) emit historyRequested(id, key->key() == Qt::Key_Left ? -1 : 1);
        } else if (modifiers == Qt::ControlModifier && key->key() == Qt::Key_Period) {
            if (pane.editor->textControl()->isReadOnly() || !nativeCaret(pane)) return false;
            if (pressed) reportCaret(id, pane, QStringLiteral("quickFix"));
        } else if (key->key() == Qt::Key_F12 &&
            (modifiers == Qt::NoModifier || modifiers == Qt::ShiftModifier || modifiers == Qt::ControlModifier)) {
            if (!nativeCaret(pane)) return false;
            if (pressed) {
                const auto query = modifiers == Qt::ShiftModifier ? QStringLiteral("references")
                    : modifiers == Qt::ControlModifier ? QStringLiteral("outline") : QStringLiteral("definition");
                reportCaret(id, pane, QStringLiteral("navigation:") + query);
            }
        } else if (modifiers == (Qt::ControlModifier | Qt::AltModifier) && (key->key() == Qt::Key_Up || key->key() == Qt::Key_Down)) {
            const bool forward = key->key() == Qt::Key_Down;
            if (!pane.editor->workspaceOccurrence(forward)) return false;
            if (pressed && pane.editor->moveToWorkspaceOccurrence(forward)) {
                dismissCaret(id, pane);
                queueSelection(id, pane.editor);
            }
        } else if (modifiers == Qt::ControlModifier && key->key() == Qt::Key_Space) {
            if (pane.editor->textControl()->isReadOnly() || !nativeCaret(pane, true)) return false;
            if (pressed) reportCaret(id, pane, QStringLiteral("explicit"));
        } else if (pane.languageLinked && !pane.offerRequested && modifiers == Qt::NoModifier && key->key() == Qt::Key_Escape) {
            // Close the hint and pass Escape to the native linked session.
            if (pressed) dismissCaret(id, pane);
            return false;
        } else if (modifiers == Qt::NoModifier && key->key() == Qt::Key_Escape &&
                   (pane.offerRequested || (pane.popup && pane.popup->isVisible()))) {
            if (pressed) {
                dismissCaret(id, pane);
                queueSelection(id, pane.editor);
            }
        } else if (pressed && (modifiers == Qt::NoModifier || modifiers == Qt::ShiftModifier) &&
                   key->count() == 1 && commitCaretCharacter(id, pane, key->text())) {
            // The prepared batch already contains the key's input.
        } else {
            const auto value = key->key();
            const bool move = value == Qt::Key_Up || value == Qt::Key_Down;
            const bool accept = value == Qt::Key_Tab || value == Qt::Key_Return || value == Qt::Key_Enter;
            if (modifiers == Qt::NoModifier && (move || accept) && pane.popup && pane.popup->isVisible() &&
                pane.popup->containsRow(pane.popup->currentRow()) && currentCaret(pane, pane.revision, pane.languageSequence, pane.offerRequested)) {
                if (pressed && move) {
                    pane.popup->move(value == Qt::Key_Down ? 1 : -1);
                    placeCaretPopup(pane);
                    emit caretCompletionSelected(id, pane.revision, pane.languageSequence, pane.popup->currentRow());
                }
                if (pressed && accept) chooseCaretRow(id, pane, pane.popup->currentRow(), value != Qt::Key_Tab);
            } else {
                if (pressed && pane.languageLinked && (value == Qt::Key_Tab || value == Qt::Key_Backtab))
                    queueSelection(id, pane.editor);
                if (pressed && (move || value == Qt::Key_Left || value == Qt::Key_Right || value == Qt::Key_Home ||
                    value == Qt::Key_End || value == Qt::Key_PageUp || value == Qt::Key_PageDown)) {
                    dismissCaret(id, pane);
                    queueSelection(id, pane.editor);
                }
                return false;
            }
        }
        key->accept();
        return true;
    }

    QFuture<bool> prepare(const QString &id, QString source, qsizetype maxBytes,
                          std::function<void(hick_editor::Editor::PreparedSource)> mount)
    {
        if (id.isEmpty() || panes.contains(id) || pending.contains(id))
            return QtFuture::makeReadyValueFuture(false);
        auto request = std::make_shared<QPromise<bool>>();
        request->start();
        pending.insert(id, request);
        auto prepared = std::make_shared<QPromise<hick_editor::Editor::PreparedSource>>();
        prepared->start();
        prepared->future().then(this, [this, id, request, mount = std::move(mount)](hick_editor::Editor::PreparedSource source) {
            if (pending.value(id) != request) return;
            pending.remove(id);
            auto accepted = bool(source);
            if (accepted) {
                try { mount(std::move(source)); }
                catch (const std::exception &) { closePane(id); accepted = false; }
            }
            request->addResult(accepted);
            request->finish();
        });
        QThreadPool::globalInstance()->start([source = std::move(source), maxBytes, prepared] {
            hick_editor::Editor::PreparedSource document(nullptr, hick_editor_close);
            if (source.isValidUtf16()) {
                const auto utf8 = source.toUtf8();
                if (!maxBytes || utf8.size() <= maxBytes)
                    document = hick_editor::Editor::prepareSource(utf8);
            }
            prepared->addResult(std::move(document));
            prepared->finish();
        });
        return request->future();
    }

    void queueSelection(const QString &id, hick_editor::Editor *editor)
    {
        auto pane = panes.find(id);
        if (pane == panes.end() || pane->editor != editor || pane->selectionPending) return;
        pane->selectionPending = true;
        const QPointer<hick_editor::Editor> retained(editor);
        QTimer::singleShot(0, this, [this, id, retained] {
            auto pane = panes.find(id);
            if (!retained || pane == panes.end() || pane->editor != retained.data()) return;
            pane->selectionPending = false;
            const auto source = retained->captureSource();
            if (!pane->delivered || !hick_editor_snapshot_matches(source.get(), pane->delivered.get())) return;
            const auto selected = retained->sourceSelection();
            emit sourceSelectionChanged(id, pane->revision, double(selected.anchor), double(selected.caret));
            if (const auto view = retained->workspaceView()) {
                const QVariantMap reading{{QStringLiteral("anchor"), double(view->selection.anchor)},
                    {QStringLiteral("caret"), double(view->selection.caret)}, {QStringLiteral("top"), view->top},
                    {QStringLiteral("origin"), double(view->origin)}, {QStringLiteral("horizontal"), view->horizontal},
                    {QStringLiteral("column"), view->column}, {QStringLiteral("beforeWrap"), view->selection.beforeWrap},
                    {QStringLiteral("firstVisible"), double(view->firstVisible)}, {QStringLiteral("lastVisible"), double(view->lastVisible)}};
                if (pane->viewRevision != pane->revision || pane->lastView != reading) {
                    pane->viewRevision = pane->revision;
                    pane->lastView = reading;
                    emit sourceViewChanged(id, pane->revision, reading);
                }
            }
            reportCaret(id, *pane);
        });
    }

    static void observeCommandSelection(Pane &pane, hick_editor::Editor::Selection selection)
    {
        if (pane.commandAnchor == selection.anchor && pane.commandCaret == selection.caret) return;
        pane.commandAnchor = selection.anchor;
        pane.commandCaret = selection.caret;
        pane.pendingSourceCommandTicket = 0;
        ++pane.selectionEpoch;
    }

    void watchSelection(const QString &id, hick_editor::Editor *editor)
    {
        editor->textControl()->viewport()->setMouseTracking(true);
        const auto observe = [this, id, editor] {
            if (auto pane = panes.find(id); pane != panes.end()) clearHover(id, *pane);
            queueSelection(id, editor);
        };
        const auto selectionChanged = [this, id, editor, observe] {
            if (auto pane = panes.find(id); pane != panes.end()) observeCommandSelection(*pane, editor->sourceSelection());
            observe();
        };
        connect(editor->textControl(), &QPlainTextEdit::cursorPositionChanged, this, selectionChanged);
        connect(editor->textControl(), &QPlainTextEdit::selectionChanged, this, selectionChanged);
        const auto reposition = [this, id, observe] {
            if (const auto pane = panes.constFind(id); pane != panes.cend()) placeCaretPopup(*pane);
            observe();
        };
        for (auto *bar : {editor->documentScrollBar(), editor->longLineScrollBar(),
                editor->textControl()->horizontalScrollBar(), editor->textControl()->verticalScrollBar()})
            connect(bar, &QScrollBar::valueChanged, this, reposition);
        observe();
    }

    void applyEditorPalette(hick_editor::Editor *editor)
    {
        auto palette = QApplication::palette();
        palette.setColor(QPalette::Base, QColor(studioPalette
            ? (darkPalette ? 0xff202632 : 0xfff6f8fa) : (darkPalette ? 0xff1e1e1e : 0xffffffff)));
        const QColor text(studioPalette
            ? (darkPalette ? 0xffe2e8f0 : 0xff24292f) : (darkPalette ? 0xffd4d4d4 : 0xff202020));
        palette.setColor(QPalette::Text, text);
        palette.setColor(QPalette::HighlightedText, text);
        palette.setColor(QPalette::Highlight, QColor(studioPalette
            ? (darkPalette ? 0xff3d4d70 : 0xffc7dbf4) : (darkPalette ? 0xff264f78 : 0xffadd6ff)));
        editor->textControl()->setPalette(palette);
    }

    void applyMarkdownProseFont(hick_editor::Editor *editor)
    {
#ifdef HICK_EDITOR_QT_MARKDOWN
        auto code = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        code.setPixelSize(13);
        auto prose = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
        if (!useSansProse) {
            prose.setFamilies({QStringLiteral("Georgia"), QStringLiteral("serif")});
            prose.setStyleHint(QFont::Serif);
        }
        prose.setPixelSize(13);
        editor->setMarkdownProseFont(prose, code);
#else
        Q_UNUSED(editor);
#endif
    }

    void prepareEditor(hick_editor::Editor *editor, int caret, bool markdown)
    {
        editor->hide();
        auto font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        font.setPixelSize(13);
        editor->textControl()->setFont(font);
        applyEditorPalette(editor);
        const auto wrap = qEnvironmentVariable("HICKORY_RUST_WRAP");
        if (wrap == QStringLiteral("prose")) editor->setSoftWrap(hick_editor::Editor::SoftWrap::Prose);
        if (wrap == QStringLiteral("code")) editor->setSoftWrap(hick_editor::Editor::SoftWrap::Code);
        if (caret >= 0) editor->reveal(std::size_t(caret));
#ifdef HICK_EDITOR_QT_MARKDOWN
        if (markdown) {
            applyMarkdownProseFont(editor);
#ifdef HICK_EDITOR_QT_KATEX
            const QDir bin(QCoreApplication::applicationDirPath());
            const QDir assets(bin.absoluteFilePath(QStringLiteral(HICKORY_WEB_PATH)));
            const auto katex = assets.filePath(QStringLiteral("katex"));
            editor->setMarkdownEquationRenderer(hick_editor::Editor::katexRenderer(katex),
                hick_editor::Editor::katexRenderer(katex, true));
#endif
            editor->setMarkdownTablesEnabled(true);
        }
#endif
    }

    struct HoverProbe {
        int revision;
        hick_editor::Editor::WorkspaceCaret target;
        std::optional<QPoint> pointer;
        bool painted = false;
    };

    struct Pane {
        hick_editor::Editor *editor = nullptr;
        int revision = 0;
        std::shared_ptr<HickEditorSnapshot> delivered;
        bool markdown = false;
        bool selectionPending = false;
        int viewRevision = -1;
        std::size_t commandAnchor = 0;
        std::size_t commandCaret = 0;
        int selectionEpoch = 0;
        int sourceCommandTicket = 0;
        int pendingSourceCommandTicket = 0;
        int hoverTicket = 0;
        std::optional<HoverProbe> hover;
        QVariantMap lastView;
        QRect occlusion;
        int authorshipRevision = -1;
        QVariantList authorshipRanges;
        int semanticRevision = -1;
        int semanticSequence = 0;
        QVariantList semanticRanges;
        CaretLanguagePopup *popup = nullptr;
        std::optional<std::size_t> languageCaret;
        std::size_t languageAnchor = 0;
        bool languageLinked = false;
        int languageRevision = -1;
        int languageSequence = 0;
        bool languageEnabled = false;
        bool choicePending = false;
        bool offerRequested = false;
        bool navigating = false;
        std::optional<std::pair<int, QString>> batchContinuation;
#ifdef HICK_EDITOR_QT_ROOMS
        hick_editor::EditorRoom *room = nullptr;
#endif
    };
    QWebEngineView *view;
    QHash<QString, Pane> panes;
    bool studioPalette = false;
    bool useSansProse = false;
    bool darkPalette = false;
    QVariantList semanticPalette;
    QHash<QString, std::shared_ptr<QPromise<bool>>> pending;
};

void installSourceBridge(QWebEnginePage *page, QWebEngineView *view)
{
    QFile library(QStringLiteral(":/qtwebchannel/qwebchannel.js"));
    if (!library.open(QIODevice::ReadOnly)) return;
    auto *channel = new QWebChannel(page);
    channel->registerObject(QStringLiteral("source"), new SourceBridge(view));
    page->setWebChannel(channel);
    QWebEngineScript script;
    script.setInjectionPoint(QWebEngineScript::DocumentCreation);
    script.setWorldId(QWebEngineScript::MainWorld);
    script.setSourceCode(QString::fromUtf8(library.readAll()) + QStringLiteral(R"js(
window.hickoryQtSource = new Promise(resolve => {
    const connect = () => {
        if (!window.qt?.webChannelTransport) { resolve(null); return; }
        new QWebChannel(window.qt.webChannelTransport, channel => resolve(channel.objects.source));
    };
    if (window.qt?.webChannelTransport) connect();
    else document.addEventListener("DOMContentLoaded", connect, { once: true });
});
)js"));
    page->scripts().insert(script);
}
#endif

class WorkspacePage final : public QWebEnginePage {
public:
    WorkspacePage(QWebEngineProfile &profile, const QUrl &workspace, QObject *parent)
        : QWebEnginePage(&profile, parent), workspace(workspace)
    {
        QWebEngineScript pickerCapability;
        pickerCapability.setInjectionPoint(QWebEngineScript::DocumentCreation);
        pickerCapability.setWorldId(QWebEngineScript::MainWorld);
        pickerCapability.setSourceCode(QStringLiteral(
            "Object.defineProperty(window, 'hickoryDesktopFolderPicker', { value: true });"));
        scripts().insert(pickerCapability);
    }

protected:
    bool acceptNavigationRequest(const QUrl &url, NavigationType type, bool mainFrame) override
    {
        if (!mainFrame || workspacePage(url, workspace))
            return true;
        if (type == NavigationTypeLinkClicked && !sameOrigin(url, workspace))
            openExternalLink(url);
        return false;
    }

private:
    const QUrl workspace;
};

class WorkspaceWindow final : public KMainWindow {
public:
    WorkspaceWindow(QWebEngineProfile &profile, const QUrl &workspace)
        : profile(profile), workspace(workspace)
    {
        setAttribute(Qt::WA_DeleteOnClose);
        setWindowTitle(tr("Hickory Docs"));
        setWindowIcon(QIcon::fromTheme(QStringLiteral("accessories-text-editor")));
        resize(1120, 760);

        auto *surface = new QWidget(this);
        auto *layout = new QVBoxLayout(surface);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        view = new QWebEngineView(surface);
        layout->addWidget(view);
        setCentralWidget(surface);
        auto *page = new WorkspacePage(profile, workspace, view);
        view->setPage(page);
#ifdef HICKORY_QT_SOURCE_EDITOR
        installSourceBridge(page, view);
#endif
        connect(page, &QWebEnginePage::windowCloseRequested, this, [this] {
            closeApproved = true;
            QTimer::singleShot(0, this, [this] { close(); });
        });
        connect(page, &QWebEnginePage::newWindowRequested, this, [this](QWebEngineNewWindowRequest &request) {
            if (!request.isUserInitiated())
                return;
            const auto url = request.requestedUrl();
            if (workspacePage(url, this->workspace) && url.query() == QStringLiteral("open-directory") && !url.hasFragment()) {
                QTimer::singleShot(0, this, [this] {
                    const auto folder = pickDirectory(this);
                    if (!folder.isEmpty() && !QProcess::startDetached(QCoreApplication::applicationFilePath(),
                            {QStringLiteral("--port"), QStringLiteral("0"), QStringLiteral("--"), folder})) {
                        QMessageBox::warning(this, tr("Could not open directory"), tr("Try File → Open Directory again."));
                    }
                });
            } else if (workspacePage(url, this->workspace) && QUrlQuery(url).hasQueryItem(QStringLiteral("blank-window"))) {
                if (!QProcess::startDetached(QCoreApplication::applicationFilePath(), {QStringLiteral("--blank-window")})) {
                    QMessageBox::warning(this, tr("Could not open another window"), tr("Try File → New Window again."));
                }
            } else if (workspacePage(url, this->workspace)) {
                auto *window = new WorkspaceWindow(this->profile, this->workspace);
                request.openIn(window->view->page());
                window->show();
            } else if (!sameOrigin(url, this->workspace)) {
                openExternalLink(url);
            }
        });
        connect(page, &QWebEnginePage::permissionRequested, this, [this](QWebEnginePermission permission) {
            using Permission = QWebEnginePermission::PermissionType;
            const auto kind = permission.permissionType();
            const bool clipboard = kind == Permission::ClipboardReadWrite;
            const bool camera = kind == Permission::MediaVideoCapture || kind == Permission::MediaAudioVideoCapture;
            if ((clipboard || camera) && sameOrigin(permission.origin(), this->workspace)
                && QMessageBox::question(this, clipboard ? tr("Clipboard access") : tr("Camera access"),
                    clipboard ? tr("Allow this workspace to access the clipboard for this editor request?")
                              : tr("Allow this workspace to use the camera for an Agent attachment? Video may include microphone audio."),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) {
                permission.grant();
            } else {
                permission.deny();
            }
        });
        connect(page, &QWebEnginePage::loadFinished, this, [this](bool ok) {
            if (!ok && !loaded) {
                closeApproved = true;
                setCentralWidget(new QLabel(
                    tr("The workspace could not load. Reopen Hickory and check that the workspace host is running."),
                    this));
            }
            loaded = loaded || ok;
        });
        connect(page, &QWebEnginePage::renderProcessTerminated, this, [this] {
            closeApproved = true;
            setCentralWidget(new QLabel(
                tr("The editor renderer stopped. Reopen Hickory and use Editor sessions to recover a draft."),
                this));
        });
    }

    void open() { view->load(workspace); }

protected:
    void closeEvent(QCloseEvent *event) override
    {
        if (closeApproved || !loaded) {
            KMainWindow::closeEvent(event);
        } else {
            event->ignore();
            view->page()->triggerAction(QWebEnginePage::RequestClose);
        }
    }

private:
    QWebEngineProfile &profile;
    const QUrl workspace;
    QWebEngineView *view = nullptr;
    bool loaded = false;
    bool closeApproved = false;
};
int showError(const QString &message)
{
    QMessageBox dialog(QMessageBox::Critical, QObject::tr("Hickory Simple"), message);
    dialog.setTextFormat(Qt::PlainText);
    dialog.exec();
    return 1;
}

void configureProfile(QWebEngineProfile &profile)
{
    profile.setPersistentPermissionsPolicy(QWebEngineProfile::PersistentPermissionsPolicy::AskEveryTime);
    QObject::connect(&profile, &QWebEngineProfile::downloadRequested,
        &profile, [](QWebEngineDownloadRequest *download) {
            const auto chosen = QFileDialog::getSaveFileName(QApplication::activeWindow(),
                QObject::tr("Save download"), QDir::home().filePath(download->suggestedFileName()));
            if (chosen.isEmpty()) {
                download->cancel();
                return;
            }
            const QFileInfo path(chosen);
            download->setDownloadDirectory(path.absolutePath());
            download->setDownloadFileName(path.fileName());
            download->accept();
        });
}

QUrl editorUrl(int port, const QString &file, const QString &action = {})
{
    QUrl url(QStringLiteral("http://127.0.0.1:%1/simple.html").arg(port));
    if (!file.isEmpty()) {
        url.setQuery(QStringLiteral("path=") + QString::fromLatin1(QUrl::toPercentEncoding(file)));
    } else if (!action.isEmpty()) {
        url.setQuery(QStringLiteral("new=") + action);
    }
    return url;
}

bool chooseWorkspace(QString &folder, QUrl &server, QString &action, bool allowServer)
{
    QDialog welcome;
    welcome.setWindowTitle(QObject::tr("Hickory Docs"));
    auto *layout = new QVBoxLayout(&welcome);
    auto *title = new QLabel(QObject::tr("Welcome to Hickory Docs"), &welcome);
    auto font = title->font();
    font.setBold(true);
    font.setPointSizeF(font.pointSizeF() * 1.5);
    title->setFont(font);
    layout->addWidget(title);
    auto *openFolder = new QPushButton(QObject::tr("Open Directory…"), &welcome);
    openFolder->setDefault(true);
    layout->addWidget(openFolder);
    QObject::connect(openFolder, &QPushButton::clicked, &welcome, [&] {
        folder = pickDirectory(&welcome);
        if (!folder.isEmpty()) welcome.accept();
    });
    if (allowServer) {
        auto *connectServer = new QPushButton(QObject::tr("Connect to a Workspace Server…"), &welcome);
        layout->addWidget(connectServer);
        QObject::connect(connectServer, &QPushButton::clicked, &welcome, [&] {
            bool accepted = false;
            const auto address = QInputDialog::getText(&welcome, QObject::tr("Connect to a Workspace Server"),
                QObject::tr("Workspace server address"), QLineEdit::Normal, {}, &accepted);
            if (!accepted) return;
            QUrl url(address.trimmed(), QUrl::StrictMode);
            if (!url.isValid() || url.host().isEmpty() || url.authority().contains(QLatin1Char('@'))
                || (url.scheme() != QStringLiteral("http") && url.scheme() != QStringLiteral("https"))
                || (!url.path().isEmpty() && url.path() != QStringLiteral("/"))
                || url.hasQuery() || url.hasFragment() || url.port() == 0) {
                QMessageBox::warning(&welcome, QObject::tr("Invalid workspace address"),
                    QObject::tr("Enter the server’s HTTP or HTTPS address, without a path or credentials."));
                return;
            }
            url.setPath(QStringLiteral("/simple.html"));
            server = url;
            welcome.accept();
        });

        const auto addCreationAction = [&](const QString &label, const QString &command, const QString &title) {
            auto *button = new QPushButton(label, &welcome);
            layout->addWidget(button);
            QObject::connect(button, &QPushButton::clicked, &welcome, [&, command, title] {
                folder = QFileDialog::getExistingDirectory(&welcome, title);
                if (folder.isEmpty()) return;
                action = command;
                welcome.accept();
            });
        };
        addCreationAction(QObject::tr("New Tab"), QStringLiteral("file.new"), QObject::tr("Open Directory"));
        addCreationAction(QObject::tr("New Project…"), QStringLiteral("file.newProject"), QObject::tr("Choose the parent folder"));
        auto *newWindow = new QPushButton(QObject::tr("New Window"), &welcome);
        layout->addWidget(newWindow);
        QObject::connect(newWindow, &QPushButton::clicked, &welcome, [&] {
            if (!QProcess::startDetached(QCoreApplication::applicationFilePath(), {QStringLiteral("--blank-window")})) {
                QMessageBox::warning(&welcome, QObject::tr("Could not open another window"), QObject::tr("Try New Window again."));
            }
        });
    }
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &welcome);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &welcome, &QDialog::reject);
    layout->addWidget(buttons);
    return welcome.exec() == QDialog::Accepted;
}

bool resolveLocalTarget(QString &workspace, QString &file)
{
    const QFileInfo input(workspace);
    if (input.isFile() && file.isEmpty()) {
        file = input.fileName();
        workspace = input.absolutePath();
    }
    if (!QFileInfo(workspace).isDir())
        return false;
    workspace = QFileInfo(workspace).canonicalFilePath();
    if (workspace.isEmpty())
        return false;
    if (file.isEmpty())
        return true;

    const QDir root(workspace);
    const QFileInfo selected(root.filePath(file));
    const auto canonical = selected.canonicalFilePath();
    const auto relative = root.relativeFilePath(canonical);
    if (canonical.isEmpty() || !selected.isFile() || QDir::isAbsolutePath(relative)
        || relative == QStringLiteral("..") || relative.startsWith(QStringLiteral("../"))) {
        return false;
    }
    file = relative;
    return true;
}
} // namespace

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    KAboutData about(QStringLiteral("hickory-simple"), QObject::tr("Hickory Simple"),
        QStringLiteral(HICKORY_VERSION), QObject::tr("Hickory workspace editor"),
        KAboutLicense::GPL_V3);
    about.setDesktopFileName(QStringLiteral("com.hickorydocs.Simple"));
    KAboutData::setApplicationData(about);

    QCommandLineParser parser;
    parser.setApplicationDescription(QObject::tr("Open a Hickory workspace."));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("workspace"), QObject::tr("Local folder or file to open."));
    const QCommandLineOption fileOption(QStringLiteral("file"),
        QObject::tr("Open this workspace-relative file."), QStringLiteral("path"));
    const QCommandLineOption connectOption(QStringLiteral("connect"),
        QObject::tr("Use an existing Hickory host forwarded to this loopback port."), QStringLiteral("port"));
    const QCommandLineOption portOption(QStringLiteral("port"),
        QObject::tr("Choose the local host port (use 0 for a temporary port)."), QStringLiteral("port"),
        QString::number(defaultPort));
    const QCommandLineOption blankOption(QStringLiteral("blank-window"),
        QObject::tr("Choose a workspace in a new window."));
    parser.addOption(blankOption);
    parser.addOption(fileOption);
    parser.addOption(connectOption);
    parser.addOption(portOption);
    parser.process(app);
    if (parser.positionalArguments().size() > 1
        || (parser.isSet(connectOption) && (parser.isSet(portOption) || !parser.positionalArguments().isEmpty()))) {
        return showError(QObject::tr("Pass one local folder or file, or use --connect with a loopback port."));
    }

    const bool existing = parser.isSet(connectOption);
    bool validPort = false;
    const auto defaultToFreePort = parser.isSet(blankOption) && !existing && !parser.isSet(portOption);
    const int requestedPort = (defaultToFreePort ? QStringLiteral("0")
        : parser.value(existing ? connectOption : portOption)).toInt(&validPort);
    if (!validPort || requestedPort < (existing ? 1 : 0) || requestedPort > 65535) {
        return showError(existing ? QObject::tr("Use a loopback port between 1 and 65535.")
                                  : QObject::tr("Use a local host port between 0 and 65535."));
    }

    QString file = parser.value(fileOption);
    std::unique_ptr<QWebEngineProfile> profile;
    const auto open = [&profile](const QUrl &url, bool temporary) {
        profile = temporary ? std::make_unique<QWebEngineProfile>()
            : std::make_unique<QWebEngineProfile>(QStringLiteral("Workspace-%1").arg(url.port()));
        configureProfile(*profile);
        auto *window = new WorkspaceWindow(*profile, url);
        window->open();
        window->show();
    };
    if (existing) {
        open(editorUrl(requestedPort, file), false);
        return app.exec();
    }

    auto workspace = parser.positionalArguments().value(0);
    QString action;
    if (workspace.isEmpty()) {
        QUrl server;
        if (!chooseWorkspace(workspace, server, action, file.isEmpty()))
            return 0;
        if (!server.isEmpty()) {
            open(server, true);
            return app.exec();
        }
    }
    if (!resolveLocalTarget(workspace, file)) {
        return showError(QObject::tr("Cannot open the requested workspace or file. Choose an existing folder and a file inside it."));
    }

    const QDir bin(QCoreApplication::applicationDirPath());
    QProcess host;
    QTimer deadline;
    deadline.setSingleShot(true);
    bool ready = false;
    QByteArray stdoutBuffer;
    QByteArray diagnostics;
    QObject::connect(&host, &QProcess::readyReadStandardOutput, &app, [&] {
        stdoutBuffer += host.readAllStandardOutput();
        if (ready) {
            stdoutBuffer.clear();
            return;
        }
        while (stdoutBuffer.contains('\n')) {
            const auto end = stdoutBuffer.indexOf('\n');
            const auto line = stdoutBuffer.left(end).trimmed();
            stdoutBuffer.remove(0, end + 1);
            const QByteArray prefix("HICKORY_SIMPLE_PORT ");
            if (!line.startsWith(prefix))
                continue;
            bool valid = false;
            const int port = line.mid(prefix.size()).toInt(&valid);
            if (valid && port >= 1 && port <= 65535 && (requestedPort == 0 || port == requestedPort)) {
                ready = true;
                deadline.stop();
                open(editorUrl(port, file, action), requestedPort == 0);
                stdoutBuffer.clear();
                break;
            }
        }
        if (stdoutBuffer.size() > 4096)
            stdoutBuffer.clear();
    });
    QObject::connect(&host, &QProcess::readyReadStandardError, &app, [&] {
        diagnostics = (diagnostics + host.readAllStandardError()).right(4096);
    });
    QObject::connect(&host, &QProcess::errorOccurred, &app, [&](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        deadline.stop();
        showError(QObject::tr("Cannot start the Hickory workspace host. Reinstall Hickory Simple and try again.\n\n%1")
            .arg(host.errorString()));
        app.exit(1);
    });
    QObject::connect(&host, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), &app,
        [&](int, QProcess::ExitStatus) {
            deadline.stop();
            showError(QObject::tr("The Hickory workspace host stopped. Reopen Hickory after checking the reported error.\n\n%1")
                .arg(QString::fromUtf8(diagnostics)));
            if (!ready)
                app.exit(1);
        });
    QObject::connect(&deadline, &QTimer::timeout, &app, [&] {
        showError(QObject::tr("The workspace host did not become ready. Check the workspace and reopen Hickory."));
        app.exit(1);
    });
    host.setProgram(bin.absoluteFilePath(QStringLiteral(HICKORY_HOST_PATH)));
    host.setArguments({QStringLiteral("--linux-host"), workspace,
        bin.absoluteFilePath(QStringLiteral(HICKORY_WEB_PATH)), QString::number(requestedPort)});
    host.start();
    deadline.start(25000);
    const int status = app.exec();
    host.disconnect(&app);
    host.closeWriteChannel();
    if (host.state() != QProcess::NotRunning && !host.waitForFinished(7000)) {
        host.kill();
        host.waitForFinished(1000);
    }
    return status;
}
#ifdef HICKORY_QT_SOURCE_EDITOR
#include "main.moc"
#endif
