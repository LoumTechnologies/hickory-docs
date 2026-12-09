<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Run the shared simple workspace in KDE

For maintainers adding Linux desktop behavior while keeping the editor's ordinary
entry points and source guards. KDE owns the top-level window and Wayland/X11
integration. Qt WebEngine runs the same compiled Simple Browser workspace,
including its editor, terminal emulator, agent pane and guarded actions.

## Build a self-contained application layout

Keep the browser build and the workspace host alongside the executable. Paths are
relative to the installed executable, so a staged prefix and a system install use
the same lookup. The installed application needs the Qt and KDE runtime libraries.

Set `HICKORY_RUST_EDITOR=1` when building the Linux frontend to embed the
native Qt source pane. A window-scoped WebChannel carries drafts and tagged
UTF-16 edits between the pane and the browser workspace. Qt keeps the text
control and its bounded viewport. The workspace retains the guarded save
path, including saves initiated by the native keyboard shortcut.
Build the editor library with Markdown support. Package the local KaTeX code
and fonts beside the workspace assets so inline and display equations can
render without a network request.

<ui:copy id="linux-simple-build">
cmake_minimum_required(VERSION 3.22)
project(HickorySimpleLinux VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets WebEngineWidgets)
find_package(KF6CoreAddons REQUIRED)
find_package(KF6XmlGui REQUIRED)

set(HICKORY_SIMPLE_HOST "" CACHE FILEPATH "Built Hickory simple workspace host")
set(HICKORY_SIMPLE_WEB "" CACHE PATH "Compiled Simple Browser assets")
set(HICKORY_SIMPLE_KATEX "" CACHE PATH "Local KaTeX distribution for the native editor")
if(NOT EXISTS "${HICKORY_SIMPLE_HOST}" OR NOT EXISTS "${HICKORY_SIMPLE_WEB}/simple.html")
    message(FATAL_ERROR "Workspace host or editor assets missing. Run just simple-build linux.")
endif()

file(RELATIVE_PATH host_path "${CMAKE_INSTALL_FULL_BINDIR}"
    "${CMAKE_INSTALL_FULL_LIBEXECDIR}/hickory-simple-host")
file(RELATIVE_PATH web_path "${CMAKE_INSTALL_FULL_BINDIR}"
    "${CMAKE_INSTALL_FULL_DATADIR}/hickory-simple")

add_executable(hickory-simple main.cpp)
target_compile_features(hickory-simple PRIVATE cxx_std_17)
target_compile_definitions(hickory-simple PRIVATE
    HICKORY_HOST_PATH="${host_path}"
    HICKORY_WEB_PATH="${web_path}"
    HICKORY_VERSION="${PROJECT_VERSION}")
target_link_libraries(hickory-simple PRIVATE
    Qt6::Widgets Qt6::WebEngineWidgets KF6::CoreAddons KF6::XmlGui)
if(HICK_EDITOR_LIBRARY)
    find_package(Qt6 6.8 REQUIRED COMPONENTS WebChannel)
    set(HICK_EDITOR_QT_MARKDOWN ON)
    set(HICK_EDITOR_QT_ROOMS ON)
    if(HICKORY_SIMPLE_KATEX)
        set(HICK_EDITOR_QT_KATEX ON)
        install(FILES "${HICKORY_SIMPLE_KATEX}/katex.min.js" "${HICKORY_SIMPLE_KATEX}/katex.min.css"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/hickory-simple/katex")
        install(DIRECTORY "${HICKORY_SIMPLE_KATEX}/fonts"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/hickory-simple/katex")
    endif()
    add_subdirectory("../../crates/hick-editor/examples/qt" "${CMAKE_CURRENT_BINARY_DIR}/rust-editor")
    set_target_properties(hickory-simple PROPERTIES AUTOMOC ON)
    target_compile_definitions(hickory-simple PRIVATE HICKORY_QT_SOURCE_EDITOR)
    target_link_libraries(hickory-simple PRIVATE hick-editor-qt Qt6::WebChannel)
    file(RELATIVE_PATH rust_path "${CMAKE_INSTALL_FULL_BINDIR}" "${CMAKE_INSTALL_FULL_LIBDIR}")
    set_target_properties(hickory-simple PROPERTIES INSTALL_RPATH "$ORIGIN/${rust_path}")
    install(FILES "${HICK_EDITOR_LIBRARY}" DESTINATION "${CMAKE_INSTALL_LIBDIR}")
endif()
install(TARGETS hickory-simple RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(PROGRAMS "${HICKORY_SIMPLE_HOST}" DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}"
    RENAME hickory-simple-host)
install(DIRECTORY "${HICKORY_SIMPLE_WEB}/" DESTINATION "${CMAKE_INSTALL_DATADIR}/hickory-simple")
install(FILES com.hickorydocs.Simple.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
</ui:copy>

Plasma can launch with a selected local file. The shell uses its containing
folder as the initial workspace and passes the file as an encoded path query.

<ui:copy id="linux-simple-desktop-entry">
[Desktop Entry]
Type=Application
Name=Hickory Simple
Comment=Edit a Hickory workspace
Exec=hickory-simple %f
Icon=accessories-text-editor
Terminal=false
Categories=Development;TextEditor;IDE;
MimeType=text/plain;text/markdown;
StartupNotify=true
</ui:copy>

## Constrain the browser surface to its workspace

A top-level view stays on the chosen workspace page and origin. Follow explicit
external HTTP links through the system browser. The new-window address launches
the native workspace chooser in a separate process, so the chooser can outlive
the original workspace. A close request passes through the editor's before-unload guard. Keep the native window free of toolbars so the
shared editor can use its usual file tree, menus and anchored controls.
Set the native caption when constructing the window so it is visible during loading.

The shared editor advertises the directory command through a user-initiated popup
to a single same-origin action. Keep the picker with Qt and pass the chosen
folder directly to a new local process, preserving the originating workspace.

The editor starts with its ordinary view. To preview optimized wrapping, launch
with `HICKORY_RUST_WRAP=prose` for paragraph layout or `HICKORY_RUST_WRAP=code`
for syntax-aware continuation rows. Apply the setting before capturing the
pane's first source revision. The bridge still exchanges authored text and
source offsets, so wrapping adds no line endings to a saved file.
Prepare the Rust source handle on a worker while the browser displays
opening text. Qt WebChannel replies when the future finishes. Closing a
pane or navigating rejects its pending open. The worker's result keeps
ownership until the current request mounts it on the Qt UI thread.
When the workspace identifies a Markdown or literate document, enable native
table and equation previews on that pane. The editor installs those previews
after opening the text and discards results for an obsolete source revision.
The native Save shortcut also applies inside a table. Move focus back to the
source control when a cell editor is active so its delegate commits the cell
before the bridge queues the guarded save.

Launch with `HICKORY_RUST_ROOM=1` to join a live room for clean, writable
documents up to 4 MiB. The workspace checks the saved source and its guard
before admitting writes. Keep the room mounted when switching tabs, mirror
its ordered edits into the draft, and use the engine's saved source to
confirm persistence. Plain files and larger documents use standalone editing.

Native cursor movement is an observation, not an edit. Coalesce cursor and
selection signals until Qt completes its native handler, then query the editor's
logical source selection (including private composition/repair state). Keep the
callback bound to the bridge, retain only a weak editor pointer and reject
closed/replaced panes or a snapshot different from the one delivered to the
workspace. Publish the current pane revision with both UTF-16 endpoints. This
updates status and command context without granting write permission.

Native source panes must be siblings of WebEngine under the window's zero-margin
container. WebEngine publishes its DOM accessibility tree and omits arbitrary
QWidget children, so parenting native editors to it hides their text and table
controls from AT-SPI. Keep the same clipped pane rectangle, translated into the
sibling parent's coordinates. The bridge retires pending opens and native
callbacks before its WebEngine owner is destroyed; the container then owns the
remaining widget cleanup. The focused rich replay reads the external AT-SPI
tree and drives the actual native table rather than substituting a web preview.

The Qt source bridge receives paint ranges for its current delivered revision. Its highlighter applies the editor palette, so authorship can be redrawn after a palette change without rewriting text.

The completion popup is a child of the native editor. Its placement follows
the caret without participating in editor layout or taking focus. Send a
keyboard edit to the workspace after the corresponding source revision arrives.
Moving the caret, closing the popup or losing focus retires that reading even
if the source revision stays the same. Resolve the chosen row in the workspace,
then check the source and caret again before making the native history entry.
Use the current row's prepared batch for a provider commit character. A
normal key event remains available when the batch is stale or still being
prepared. Report the character to the language service after publishing
the new draft, so the next completion uses the accepted text.

<ui:copy id="linux-simple-workspace-window">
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
</ui:copy>

## Start the workspace host and retain the desktop profile

The host reports its port after it has attached the engine. A fixed loopback
origin lets the editor find its settings and recovery records at the next launch.
Use separate profiles for simultaneous hosts on separate ports.
The child owns the connection and leaves it on stdin closure. KDE closes the
last window before the child exits, so a cancelled editor close keeps the session.
Clipboard reads receive a native prompt at the time of the shared editor's
request. Downloads use a save dialog and the renderer gets no filesystem bridge.

A blank launch offers a folder picker and an existing server. A folder still
starts the bundled workspace host. A server must serve Simple Browser on its
own origin. Load it in a separate, temporary browser profile and preserve
the editor's navigation and permission boundaries.

Welcome can choose a folder and carry its creation action into the embedded
editor. The same window loads the host with the requested New Tab or New
Project action. An explicit New Window starts another blank launch.

<ui:copy id="linux-simple-startup">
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
</ui:copy>

<ui:file path="apps/linux-simple/CMakeLists.txt"><ui:paste select="#linux-simple-build"/></ui:file>
<ui:file path="apps/linux-simple/com.hickorydocs.Simple.desktop"><ui:paste select="#linux-simple-desktop-entry"/></ui:file>
<ui:file path="apps/linux-simple/main.cpp"><ui:paste select="#linux-simple-workspace-window"/><ui:paste select="#linux-simple-startup"/></ui:file>

## Attach the same engine and serve the compiled workspace

The desktop host serves static files and the existing API from one address,
including event and terminal WebSockets. Exact Host and Origin checks protect
the privileged workspace surface from cross-origin requests and host-name
rebinding. The native app sends no path from the editor directly to the OS.

A packaged browser-based desktop supplies its compiled editor assets. The
native macOS development preview needs only the engine API, so it can omit
assets and launch an independent host for a picked folder. Both modes use the
same loopback request checks and close the host when its owning pipe closes.

<ui:copy id="linux-simple-host">
use super::interrupted;
use anyhow::{Context, Result, ensure};
use axum::{
    extract::Request,
    http::{HeaderMap, StatusCode, header},
    middleware::{self, Next},
    response::{IntoResponse, Response},
};
use hickory_cli::{ExecutorChoice, engine};
use std::{io::Write, path::Path};
use tokio::net::TcpListener;
use tower_http::services::ServeDir;

fn admits(headers: &HeaderMap, authority: &str, origin: &str) -> bool {
    headers
        .get(header::HOST)
        .is_some_and(|host| host == authority)
        && headers
            .get(header::ORIGIN)
            .is_none_or(|found| found == origin)
        && headers
            .get("sec-fetch-site")
            .is_none_or(|site| site == "same-origin" || site == "none")
}

async fn local_request(request: Request, next: Next, authority: &str, origin: &str) -> Response {
    if !admits(request.headers(), authority, origin) {
        return StatusCode::FORBIDDEN.into_response();
    }
    next.run(request).await
}

pub(super) async fn run(args: &[String]) -> Result<()> {
    let (workspace, assets, port) = match args {
        [workspace, assets, port] => (workspace, Some(assets), port),
        [workspace, port] => (workspace, None, port),
        _ => anyhow::bail!(
            "Usage: hickory-simple-host --workspace-host WORKSPACE [COMPILED_ASSETS] LOOPBACK_PORT"
        ),
    };
    let root = Path::new(workspace)
        .canonicalize()
        .with_context(|| format!("Open workspace {workspace}. Choose an existing folder."))?;
    ensure!(
        root.is_dir(),
        "Choose a workspace folder: {}",
        root.display()
    );
    let assets = assets
        .map(|path| -> Result<_> {
            let assets = Path::new(path)
                .canonicalize()
                .context("Editor assets are missing. Rebuild or reinstall Hickory Simple.")?;
            ensure!(
                assets.join("simple.html").is_file(),
                "Editor assets are incomplete in {}. Rebuild or reinstall Hickory Simple.",
                assets.display()
            );
            Ok(assets)
        })
        .transpose()?;
    let port: u16 = port
        .parse()
        .context("Use a loopback port between 0 and 65535.")?;
    let listener = TcpListener::bind(("127.0.0.1", port))
        .await
        .with_context(|| {
            format!(
                "Cannot bind 127.0.0.1:{port}. Close the other Hickory window or choose --port."
            )
        })?;
    let address = listener.local_addr()?;
    let authority = address.to_string();
    let origin = format!("http://{authority}");

    let mut attach = engine::Attach::new(root, ExecutorChoice::Local);
    attach.callback = Some(origin.clone());
    attach.callback_token = engine::window_token();
    attach.key_store_path = hickory_agent::KeyStore::desktop_path();
    // The development launcher can hand off its worker. A packaged host can
    // supply its own even when another executable started the engine.
    attach.python_runtime_path = std::env::var_os("HICKORY_AGENT_PYTHON").map(Into::into)
        .or_else(hickory_cli::serve::bundled_runtime);
    let token = attach.callback_token.clone();
    let (closed, owner) = tokio::sync::oneshot::channel();
    // A dedicated thread can wait for pipe EOF without blocking Tokio shutdown
    // on an open terminal after a signal or server failure.
    std::thread::spawn(move || {
        let _ = std::io::copy(&mut std::io::stdin().lock(), &mut std::io::sink());
        let _ = closed.send(());
    });
    tokio::pin!(owner);
    let connection = tokio::select! {
        result = engine::connect(attach) => result?,
        _ = &mut owner => return Ok(()),
        result = interrupted() => return result,
    };
    let guard = connection.guard();
    let router = engine::client_router(connection, None, token, None);
    let router = match assets {
        Some(assets) => router.fallback_service(ServeDir::new(assets)),
        None => router,
    };
    let router = router.layer(middleware::from_fn(move |request, next| {
        let authority = authority.clone();
        let origin = origin.clone();
        async move { local_request(request, next, &authority, &origin).await }
    }));
    let result = async {
        println!("HICKORY_SIMPLE_PORT {}", address.port());
        std::io::stdout().flush()?;
        tokio::select! {
            result = axum::serve(listener, router) => Ok(result?),
            _ = &mut owner => Ok(()),
            result = interrupted() => result,
        }
    }
    .await;
    let detached = guard.detach().await;
    result.and(detached)
}
</ui:copy>

The origin witness includes a same-site request from a different port. A foreign
site also cannot reach the workspace by resolving its own host name to loopback.

<ui:copy id="linux-simple-host-test">
#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn linux_host_admits_only_its_own_origin() {
        let authority = "127.0.0.1:38174";
        let origin = "http://127.0.0.1:38174";
        let mut headers = HeaderMap::new();
        assert!(!admits(&headers, authority, origin));
        headers.insert(header::HOST, authority.parse().unwrap());
        assert!(admits(&headers, authority, origin));
        headers.insert(header::ORIGIN, origin.parse().unwrap());
        headers.insert("sec-fetch-site", "same-origin".parse().unwrap());
        assert!(admits(&headers, authority, origin));
        headers.insert(header::ORIGIN, "https://another.example".parse().unwrap());
        assert!(!admits(&headers, authority, origin));
        headers.remove(header::ORIGIN);
        headers.insert("sec-fetch-site", "same-site".parse().unwrap());
        assert!(!admits(&headers, authority, origin));
        headers.remove("sec-fetch-site");
        headers.insert(header::HOST, "other.example:38174".parse().unwrap());
        assert!(!admits(&headers, authority, origin));
    }
}
</ui:copy>

<ui:file path="crates/hickory-cli/examples/simple_dev/linux_host.rs"><ui:paste select="#linux-simple-host"/><ui:paste select="#linux-simple-host-test"/></ui:file>

## Open, save and run a terminal command in the mounted editor

The focused Linux test launches the built application with a private Qt profile,
workspace and engine directory. It opens a file whose name exercises URL
encoding, saves through the on-screen File menu, checks generated output stays
read-only, and exercises a real PTY round trip. A
loopback-only DevTools port is enabled for
this test process so Playwright can drive the mounted editor. Host-only mode
uses the same compiled assets and engine with Chromium on another host OS.
Native-editor mode uses DevTools to locate the mounted source pane, then sends
X11 mouse and keyboard input to the installed Qt window. Open the Blazor demo
text at large-file scale, jump to the true document end, and require the guarded
Save shortcut to publish just the intended edit while preserving line endings.

Set `HICKORY_LINUX_TEST_BINARY` to an isolated staged application instead of
reusing the ordinary build prefix. `HICKORY_LINUX_TEST_ARTIFACTS` names a fresh
directory to retain the synthetic workspace, application logs, observed bounds
and exact-save receipt. Native captures use the X11 window pixels, including the
child Qt editor; a WebEngine page screenshot alone cannot show that child.
Default runs retain their existing temporary-directory cleanup. Before typing,
require the footer to observe the source-level Ctrl+End position. After saving,
Undo must first remain a draft, then save back to the exact original bytes;
Redo and Save must restore the exact edited bytes.
Copy a Unicode/CRLF document through the real native clipboard into a second
file, then Cut, Save and Undo. Generated source must reject Paste, Cut and typing;
copy it back through the writable pane to check the live native text as well as
its unchanged disk bytes. Paste retains the destination line-ending convention:
after the Unicode transfer makes the destination CRLF, copying LF generated
text into it must produce CRLF without changing the generated original.

Use `--native-room-only` with both Rust editor and room opt-ins to launch a
separate Qt native component process against the KDE workspace host. The host
intentionally refuses a second whole workspace window. Observe the workspace
room stream, independent peer snapshots and saved source while native input
edits both windows, performs local Undo, hides the workspace tab during a peer
edit and then restores local Redo. Set `HICKORY_LINUX_TEST_QT_PEER` to a
room-enabled Qt verifier build. Suspend that peer room, require an offline draft
to stay off disk while the workspace edits, then resume and compare both drafts
and persisted bytes. Local Undo/Redo after convergence must preserve the peer
edit. Native window captures include the actual Qt child. A failed or retained-draft room
is a failure of this flow, even if the shared engine saved the peer edit.

The same rendered witness checks the shadow-root boundary in both system color
schemes. Table furniture must inherit the surrounding scheme and retain readable
contrast; changing the scheme must keep the mounted widget and source intact.
The graph and equation exercise the other shared renderers beside that table.

Run `--native-rich-only` with the native editor opt-in for the Markdown workspace
flow. Read external AT-SPI text and table-cell geometry, then double-click and
edit that real cell with X11 input. Check exact disk bytes after explicit Save
and Undo, and repeat adjacent source typing beside the inline formula. Observe
the separate native equation page's actual KaTeX DOM and loaded fonts over the
existing debug connection. Captures retain the real window, accessibility tree
and current source. A short private XDG runtime path avoids the Unix socket path
limit in the accessibility bridge; use a dedicated DBus session for this flow.
This is interface exposure and editing evidence, not screen-reader usability.

Run `--native-lines-only` with the native editor opt-in to move, duplicate
and delete authored lines in the mounted widget. Use the same CRLF fixture
for the Edit menu and keyboard. Hold one bridge request while moving the
caret to verify that the old selection cannot authorize an edit.
The `--native-selection-only` replay uses the live grammar service for
plain Python, a fence and a nested file. It holds the engine's response
while the native selection leaves and returns to the original span.
Use `--native-comments-only` to check actual Ctrl+/ input in the source
widget. The fixture exercises CRLF, language boundaries, history, and a
comment proposal whose selection became obsolete before it could apply.

Use `--profile-only` to run a focused Qt WebEngine workflow against the
packaged workspace host. Collect a confined Python profile from an authored
file block, follow its hotspot, and then repeat the jump after an unsaved edit.
The editor remains mounted, and the stale jump preserves its caret and draft.
The fixture requires a supported cell sandbox and CPython on the host.
Use `--profile-dotnet-only` with the .NET 10 SDK and dotnet-trace to start a
Release capture from a project Files row and inspect the sampled method
through the same Qt workspace.

The native grouped-editing witness uses the same source fixture and expected
batches in KDE and WinForms. The bridge selects the original range and reports
what the native editor delivered. The visible Edit menu creates the group and
native keyboard input edits it. Each command keeps the pane geometry in place.
Undo and Redo report exact replacement batches, and only the explicit File
menu Save changes the fixture on disk.

<ui:copy id="desktop-grouped-editing-smoke">
import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import { expect } from "../apps/web/node_modules/@playwright/test/index.mjs";

export const groupedFile = "grouped.txt";
export const groupedSource = "pq🙂xy\r\ns\r\nuvwx\n";

export async function verifyDesktopGroupedEditing({ page, source, bridgeName, focus, key }) {
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  const open = page.locator("[aria-label=Files]").getByTitle(groupedFile, { exact: true });
  await expect(open).toBeVisible({ timeout: 25000 });
  await page.evaluate(async name => {
    const bridge = await window[name];
    const trace = window.desktopGroupedEditing = { views: [], batches: [], singles: [] };
    bridge.sourceViewChanged.connect((id, revision, view) => trace.views.push({ id, revision, ...view }));
    bridge.sourceBatchEdited.connect((id, revision, edits) => trace.batches.push({ id, revision, edits }));
    bridge.sourceEdited.connect((id, revision) => trace.singles.push({ id, revision }));
  }, bridgeName);
  await open.click();
  await expect(page.getByRole("tab", { name: /grouped\.txt/ })).toHaveAttribute("aria-selected", "true");
  await expect(pane).toBeVisible({ timeout: 25000 });
  const bounds = await pane.boundingBox();
  assert.ok(bounds);
  await focus(bounds);
  const trace = () => page.evaluate(() => window.desktopGroupedEditing);
  let id;
  await expect.poll(async () => {
    id = (await trace()).views.at(-1)?.id;
    return !!id;
  }, { message: "The native fixture publishes its viewport", timeout: 15000 }).toBe(true);
  let revision = 0;

  async function menu(group, action) {
    await page.locator("nav").getByText(group, { exact: true }).click();
    await page.getByRole("button", { name: action, exact: true }).click();
  }

  async function selection(anchor, caret, ordered = false) {
    await expect.poll(async () => {
      const view = (await trace()).views.findLast(view => view.id === id);
      if (!view || view.revision !== revision) return null;
      return ordered ? [Math.min(view.anchor, view.caret), Math.max(view.anchor, view.caret)] : [view.anchor, view.caret];
    }, { message: "The native source selection is exact" }).toEqual([anchor, caret]);
  }

  async function reveal(anchor, caret = anchor) {
    assert.equal(await page.evaluate(({ bridgeName, id, revision, anchor, caret }) =>
      new Promise(async resolve => (await window[bridgeName]).revealPane(id, revision, anchor, caret, "", resolve)),
    { bridgeName, id, revision, anchor, caret }), true);
    await selection(anchor, caret);
  }

  async function batch(expected) {
    await expect.poll(async () =>
      (await trace()).batches.find(batch => batch.id === id && batch.revision === revision)?.edits ?? null,
    { message: "One guarded native batch contains the exact source edits" }).toEqual(expected);
    revision++;
  }

  const edit = (start, end, text) => ({ start, end, text });
  const short = groupedSource.indexOf("s\r\n");
  const last = groupedSource.indexOf("uvwx");
  const rectangle = [edit(2, 4, "z"), edit(short + 1, short + 1, "z"), edit(last + 3, last + 4, "z")];
  const restoreRectangle = [edit(2, 3, "🙂"), edit(short, short + 1, ""), edit(last + 3, last + 4, "x")];

  await reveal(4, last + 3);
  await menu("Edit", "Column selection");
  await selection(last + 3, last + 4, true);
  await key("z");
  await batch(rectangle);
  await key("undo");
  await batch(restoreRectangle);
  await selection(last + 3, last + 4, true);
  await key("redo");
  await batch(rectangle);
  await selection(last + 4, last + 4);
  await key("undo");
  await batch(restoreRectangle);

  await key("escape");
  await reveal(4);
  await menu("Edit", "Add cursor below");
  await selection(short + 1, short + 1);
  await menu("Edit", "Add cursor below");
  await selection(last + 4, last + 4);
  await key("q");
  await batch([edit(4, 4, "q"), edit(short + 1, short + 1, "q"), edit(last + 4, last + 4, "q")]);
  await key("undo");
  await batch([edit(4, 5, ""), edit(short + 2, short + 3, ""), edit(last + 6, last + 7, "")]);

  await key("escape");
  await reveal(last + 3);
  await menu("Edit", "Add cursor above");
  await selection(short + 1, short + 1);
  await menu("Edit", "Add cursor above");
  await selection(2, 2);
  await key("r");
  await batch([edit(2, 2, "r"), edit(short + 1, short + 1, "r"), edit(last + 3, last + 3, "r")]);
  await selection(3, 3);

  const reading = await trace();
  assert.equal(reading.batches.filter(batch => batch.id === id).length, revision);
  assert.deepEqual(reading.singles.filter(edit => edit.id === id), []);
  assert.deepEqual(await pane.boundingBox(), bounds);
  assert.deepEqual(await readFile(source), Buffer.from(groupedSource));
  await menu("File", "Save");
  await expect.poll(() => readFile(source, "utf8"), { message: "The guarded save preserves mixed source endings" })
    .toBe("pqr🙂xy\r\nsr\r\nuvwrx\n");
  return { ranges: rectangle, undo: restoreRectangle, batches: revision, primary: [3, 3], bounds };
}
</ui:copy>
<ui:file path="scripts/simple-native-grouped-editing.mjs"><ui:paste select="#desktop-grouped-editing-smoke"/></ui:file>

Run `--native-fence-completion-only` with
`HICKORY_SIMPLE_TEST_PYTHON_PROVIDER` set to the basedpyright entry point
to exercise both ordinary and runnable Python fences. Use X11 keys for
typing, popup acceptance and history. Compare the native caret and draft
at each step and the saved files at the end. The adjacent code block stays
in the same Markdown file.

Run `--native-organize-imports-only` to exercise the same TypeScript
import action used by the browser and AppKit witness. An unsaved comment
and a scrolled selection let the replay compare source and viewport across
the preview and workspace history. The replay types into the mounted editor
while a second review is open to check that Apply refuses the obsolete draft.

<ui:copy id="linux-simple-smoke">
import assert from "node:assert/strict";
import { execFile, spawn } from "node:child_process";
import { once } from "node:events";
import { access, mkdir, mkdtemp, readdir, readFile, rename, rm, stat, symlink, writeFile } from "node:fs/promises";
import { createWriteStream } from "node:fs";
import { createServer } from "node:net";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { createInterface } from "node:readline";
import { setTimeout as delay } from "node:timers/promises";
import { promisify } from "node:util";
import { chromium, expect } from "../apps/web/node_modules/@playwright/test/index.mjs";

import { groupedFile, groupedSource, verifyDesktopGroupedEditing } from "./simple-native-grouped-editing.mjs";

const hostOnly = process.argv.includes("--host-only");
const nativeEditor = !hostOnly && process.env.HICKORY_RUST_EDITOR === "1";
const nativeRoom = process.argv.includes("--native-room-only");
const nativeRich = process.argv.includes("--native-rich-only");
const nativeLines = process.argv.includes("--native-lines-only");
const nativeSelection = process.argv.includes("--native-selection-only");
const nativeComments = process.argv.includes("--native-comments-only");
const nativeGrouped = process.argv.includes("--native-grouped-editing-only");
const nativeFences = process.argv.includes("--native-fence-completion-only");
const nativeImports = process.argv.includes("--native-organize-imports-only");
if (nativeImports) assert.ok(nativeEditor && !nativeRoom, "Import replay requires the standalone Rust editor.");
if (nativeFences) assert.ok(nativeEditor && !nativeRoom, "Native fence checks require the standalone Rust editor.");
if (nativeGrouped) assert.ok(nativeEditor && !nativeRoom, "Native grouped editing requires the standalone Rust editor.");
const dotnetProfile = process.argv.includes("--profile-dotnet-only");
const profileOnly = dotnetProfile || process.argv.includes("--profile-only");
if (profileOnly) assert.ok(!hostOnly && !nativeEditor && !nativeRoom, "Use the packaged Qt workspace with its browser editor.");
if (nativeRich) assert.ok(nativeEditor && !nativeRoom, "Native rich checks require the standalone Rust editor.");
if (nativeLines) assert.ok(nativeEditor && !nativeRoom, "Native line checks require the standalone Rust editor.");
if (nativeSelection) assert.ok(nativeEditor && !nativeRoom, "Native selection checks require the standalone Rust editor.");
if (nativeComments) assert.ok(nativeEditor && !nativeRoom, "Native comment checks require the standalone Rust editor.");
if (nativeRoom) assert.ok(nativeEditor && process.env.HICKORY_RUST_ROOM === "1", "Native room checks require both Rust editor and room opt-ins.");
const run = promisify(execFile);
const binary = resolve(process.env.HICKORY_LINUX_TEST_BINARY ?? (hostOnly
  ? "target/debug/examples/simple_dev"
  : "target/simple-linux/app/bin/hickory-simple"));
await access(binary);
const artifacts = process.env.HICKORY_LINUX_TEST_ARTIFACTS
  ? resolve(process.env.HICKORY_LINUX_TEST_ARTIFACTS) : null;
if (artifacts) await mkdir(artifacts); // Refuse to overwrite an earlier receipt.
const temporary = artifacts ? join(artifacts, "run") : await mkdtemp(join(tmpdir(), "hickory-linux-"));
if (artifacts) await mkdir(temporary);
const project = join(temporary, "workspace");
await mkdir(project);
const importCase = nativeImports ? JSON.parse((await run("python3", ["-c",
  "import json, runpy; print(json.dumps(runpy.run_path('scripts/test-provider-refactor-host.py')['IMPORT_ORGANIZATION']))",
])).stdout) : null;
const file = nativeGrouped ? groupedFile : nativeImports ? importCase.path : profileOnly ? "Workload.md" : nativeRich ? "rich.md" : nativeLines ? "lines.py" : nativeSelection || nativeComments ? "plain.py" : nativeRoom ? "room.md" : "note + #é.txt";
const source = join(project, file);
const richSource = "Lead $x^2$ stays beside source.\r\n\r\n| City | Count |\r\n| --- | --- |\r\n| Oslo | 3 |\r\n\r\nTail café 🐝\r\n";
const callSource = "note = '🧪'; total = combine(alpha, beta)\r\n";
const literateSelectionSource = '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\r\n# Sample\r\n\r\n' +
  '```python\r\n' + callSource + '```\r\n\r\n<h:file path="sample.py">\r\n    ' + callSource + '</h:file>\r\n</h:doc>\r\n';
const commentSource = "top = 1\r\n    alpha = '🧪'\r\n    beta = 2\r\nbottom = 3";
const commentRegions = '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\r\n# Note 🧪\r\n\r\n' +
  '```python\r\n    alpha = 1\r\n    beta = 2\r\n```\r\n\r\n<h:file path="main.cpp">\r\n' +
  '    int main() {\r\n        return 0;\r\n    }\r\n</h:file>\r\n</h:doc>\r\n';
const profileSource = [
  "# Workload", '<hick:file path="app.py">', "def hot():", "    return 1",
  "for _ in range(3):", "    hot()", "</hick:file>", "",
].join("\n");
const managedSource = [
  "using System;",
  "class App {",
  "    [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.NoInlining)]",
  "    static double Hot(int n) { double total = 0; for (int i = 0; i < n; i++) total += Math.Sqrt(i); return total; }",
  "    static void Main(string[] args) {",
  '        if (args.Length != 1 || args[0] != "heavy {run}") Environment.Exit(42);',
  "        var time = System.Diagnostics.Stopwatch.StartNew();",
  "        double total = 0; while (time.ElapsedMilliseconds < 700) total += Hot(10000);",
  "        Console.WriteLine(total);",
  "    }",
  "}", "",
].join("\n");
const managedDocument = '# Workload\n<hick:file path="Program.cs">\n' + managedSource + "</hick:file>\n";
if (dotnetProfile) {
  await writeFile(join(project, "Program.cs"), managedSource);
  await writeFile(join(project, "App.csproj"),
    '<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Exe</OutputType>' +
    '<TargetFramework>net10.0</TargetFramework></PropertyGroup></Project>');
}
const fixture = nativeGrouped ? Buffer.from(groupedSource)
  : nativeImports ? Buffer.from(importCase.source + "// viewport padding\n".repeat(100))
  : profileOnly ? Buffer.from(dotnetProfile ? managedDocument : profileSource) : nativeRich ? Buffer.from(richSource)
  : nativeLines ? Buffer.from("top = 1\r\nfirst = '🙂'\r\nsecond = 3\r\nbottom = 4")
  : nativeSelection ? Buffer.from(callSource)
  : nativeComments ? Buffer.from(commentSource)
  : nativeFences ? Buffer.from("Start here.\n")
  : nativeRoom ? Buffer.from('<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n# Room\n\ncafé 😀\n</h:doc>\n') : nativeEditor
  ? Buffer.from("first line\r\n" + (await readFile("examples/projects/blazor-todos/README.md", "utf8") + "\r\n").repeat(128))
  : Buffer.from("first line\n");
await writeFile(source, fixture);
let importCompiler;
if (nativeImports) {
  const tools = resolve(process.env.HICKORY_REFACTOR_TOOLS ?? "target/refactor-provider/node_modules");
  for (const [name, version] of [["typescript-language-server", "6.1.0"], ["typescript", "6.0.3"]]) {
    assert.equal(JSON.parse(await readFile(join(tools, name, "package.json"), "utf8")).version, version);
  }
  importCompiler = join(tools, "typescript/lib/tsc.js");
  await writeFile(join(project, "library.ts"), "export const unused = 99;\nexport const useful = 41;\nexport const zebra = 42;\n");
  await writeFile(join(project, "tsconfig.json"), '{"compilerOptions":{"strict":true,"target":"ES2022"}}');
  await mkdir(join(project, "node_modules"));
  await symlink(join(tools, "typescript"), join(project, "node_modules/typescript"), "dir");
  await writeFile(join(project, ".hick-lsp.json"), JSON.stringify({
    servers: { typescript: { command: [process.execPath, join(tools, "typescript-language-server/lib/cli.mjs"), "--stdio"] } },
  }));
}
const fencedFiles = [];
if (nativeFences) {
  const provider = process.env.HICKORY_SIMPLE_TEST_PYTHON_PROVIDER;
  assert.ok(provider, "Set HICKORY_SIMPLE_TEST_PYTHON_PROVIDER to the basedpyright entry point.");
  await access(provider);
  await writeFile(join(project, ".hick-lsp.json"), JSON.stringify({
    servers: { python: { command: [process.execPath, resolve(provider), "--stdio"] } },
  }));
  for (const kind of ["ordinary", "runnable"]) {
    const header = kind === "runnable" ? 'python exec="true" id="book"' : "python";
    const path = kind + ".md";
    const text = [
      "# Notebook 🐝", "", "```" + header, "class Book:",
      "    priceCents: int = 799", "    def checkout(self, amount: int, currency: str) -> str:",
      "        return currency", "book = Book()", "book.priceCents", "```", "",
      "```python", "neighbor = 1", "```", "",
    ].join("\r\n");
    fencedFiles.push({ path, text, kind });
    await writeFile(join(project, path), text);
  }
}
const groupedPath = join(project, groupedFile);
if (nativeEditor && !nativeGrouped) await writeFile(groupedPath, groupedSource);
if (nativeSelection) await writeFile(join(project, "literate.md"), literateSelectionSource);
if (nativeComments) await writeFile(join(project, "regions.md"), commentRegions);
await writeFile(join(project, "sibling.txt"), "same workspace\n");
const clipboardSource = "café 😀\r\nline β\r\n";
if (nativeEditor) await writeFile(join(project, "clipboard.txt"), clipboardSource);
await writeFile(join(project, "author.md"), [
  '<hick:doc xmlns:hick="http://www.hickorydocs.com/1.0">',
  '<hick:file path="generated.txt">Generated source',
  "</hick:file>",
  "</hick:doc>",
  "",
].join("\n"));
await writeFile(join(project, "generated.txt"), "Generated source\n");
const visualSource = [
  '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">',
  '# Platform colors', '', '| Product | Quantity |', '| --- | --- |', '| Notebook | 2 |', '',
  '<h:math>x^2 + y^2</h:math>', '',
  '<h:diagram renderer="graph">',
  '{"topology":{"nodes":[{"id":"note"}],"edges":[]},"layout":{"note":{"x":20,"y":20,"w":130,"h":50}}}',
  '</h:diagram>', '</h:doc>', '',
].join("\n");
await writeFile(join(project, "colors.md"), visualSource);

async function sparePort() {
  const server = createServer();
  server.listen(0, "127.0.0.1");
  await once(server, "listening");
  const port = server.address().port;
  await new Promise((resolve, reject) => server.close(error => error ? reject(error) : resolve()));
  return port;
}

async function until(read, description) {
  const deadline = Date.now() + 25000;
  do {
    const value = await read();
    if (value) return value;
    await delay(100);
  } while (Date.now() < deadline);
  throw new Error(`Timed out waiting for ${description}`);
}

const debug = hostOnly ? null : `http://127.0.0.1:${await sparePort()}`;
const settings = {
  ...process.env,
  HICKORY_STATE_DIR: join(temporary, ".engine"),
  XDG_DATA_HOME: join(temporary, ".data"),
  XDG_CACHE_HOME: join(temporary, ".cache"),
  XDG_CONFIG_HOME: join(temporary, ".config"),
  SHELL: "/bin/sh",
};
if (debug) settings.QTWEBENGINE_REMOTE_DEBUGGING = new URL(debug).host;
if (nativeRich) settings.QT_LINUX_ACCESSIBILITY_ALWAYS_ON = "1";
const args = hostOnly
  ? ["--linux-host", project, resolve("target/simple-linux/web"), "0"]
  : ["--port", "0", source];
const app = spawn(binary, args, { env: settings, stdio: ["pipe", "pipe", artifacts ? "pipe" : "inherit"] });
const appLog = artifacts ? createWriteStream(join(artifacts, "application.log")) : null;
if (appLog) {
  app.stdout.pipe(appLog, { end: false });
  app.stderr.pipe(appLog, { end: false });
}
const stopped = once(app, "exit");
let port;
const output = createInterface({ input: app.stdout });
output.on("line", line => {
  const match = /^HICKORY_SIMPLE_PORT (\d+)$/.exec(line);
  if (match) port = Number(match[1]);
});
let browser;

async function menu(page, group, action) {
  await page.locator("nav").getByText(group, { exact: true }).click();
  await page.getByRole("button", { name: action, exact: true }).click();
}

// Read accepted native transactions and native view signals independently of
// the WebView's success notice. Padding makes a scroll reset observable.
async function verifyNativeOrganizeImports(page) {
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  await expect(pane).toBeVisible();
  await page.evaluate(async () => {
    const bridge = await window.hickoryQtSource;
    const trace = window.nativeImports = { views: [], typing: [], batches: [], reviews: [] };
    bridge.sourceViewChanged.connect((id, revision, view) => trace.views.push({ id, revision, ...view }));
    bridge.sourceEdited.connect((id, revision, from, to, insert) => trace.typing.push({ id, revision, from, to, insert }));
    bridge.sourceBatchEdited.connect((id, revision, edits) => trace.batches.push({ id, revision, edits }));
    const apply = bridge.applyReviewedDraft.bind(bridge);
    bridge.applyReviewedDraft = (id, revision, anchor, caret, payload, done) =>
      apply(id, revision, anchor, caret, payload, accepted => {
        trace.reviews.push({ id, revision, anchor, caret, accepted });
        done(accepted);
      });
  });
  const bounds = await pane.boundingBox(), original = await pane.elementHandle();
  const xdo = (...args) => run("xdotool", args, { timeout: 5000 });
  const handle = (await xdo("search", "--onlyvisible", "--all", "--pid", String(app.pid),
    "--name", "^Hickory Docs")).stdout.trim().split("\n")[0];
  await xdo("windowfocus", "--sync", handle, "mousemove", "--window", handle,
    String(Math.round(bounds.x + 40)), String(Math.round(bounds.y + 14)), "click", "1");
  const trace = () => page.evaluate(() => window.nativeImports);
  const { id } = await until(async () => (await trace()).views.at(-1), "native TypeScript view");
  const viewAt = (revision, anchor, caret) => until(async () => {
    const view = (await trace()).views.at(-1);
    return view?.id === id && view.revision === revision && view.anchor === anchor && view.caret === caret && view;
  }, `native import selection at revision ${revision}: ${anchor}, ${caret}`);
  async function reveal(revision, anchor, caret) {
    assert.ok(await page.evaluate(async args => new Promise(async done =>
      (await window.hickoryQtSource).revealPane(...args, done)), [id, revision, anchor, caret, ""]));
    return viewAt(revision, anchor, caret);
  }
  const saved = fixture.toString(), suffix = "// retained dirty";
  const draft = saved + suffix;
  const changed = draft.replace("import { zebra, unused, useful }", importCase.expected);
  const anchor = saved.indexOf(importCase.selection), caret = anchor + importCase.selection.length;
  function applyEdits(text, edits) {
    return edits.slice().reverse().reduce((result, { from, to, insert }) =>
      result.slice(0, from) + insert + result.slice(to), text);
  }
  async function typeAtEnd(revision, text, addition) {
    await reveal(revision, text.length, text.length);
    await xdo("type", "--clearmodifiers", addition);
    const after = revision + addition.length;
    await viewAt(after, text.length + addition.length, text.length + addition.length);
    const edits = (await trace()).typing.filter(edit => edit.id === id && edit.revision >= revision);
    assert.equal(edits.length, addition.length);
    assert.equal(edits.reduce((result, edit) => applyEdits(result, [edit]), text), text + addition);
    return after;
  }
  const revision = await typeAtEnd(0, saved, suffix);
  await reveal(revision, anchor, caret);
  await page.evaluate(async ({ id, revision }) =>
    (await window.hickoryQtSource).scrollMinimap(id, revision, 1, false), { id, revision });
  const initial = await until(async () => {
    const view = (await trace()).views.at(-1);
    return view?.id === id && view.revision === revision && view.top === 1 && view;
  }, "nonzero native viewport");
  assert.deepEqual([initial.anchor, initial.caret], [anchor, caret]);
  const panel = page.getByRole("dialog", { name: "Workspace change preview", exact: true });
  const button = name => panel.getByRole("button", { name, exact: true });
  const close = () => button("Close change preview").click();
  async function prepare() {
    await menu(page, "Edit", importCase.menu);
    await until(async () => {
      await button(importCase.prepare).click();
      const notice = await until(async () => {
        if (await button(importCase.title).isVisible()) return "ready";
        const status = await panel.getByRole("status").textContent();
        return !status?.startsWith("Preparing") && status;
      }, "a TypeScript provider response");
      if (notice.includes("with a connected language provider")) return false;
      assert.equal(notice, "ready");
      return true;
    }, "a connected TypeScript provider");
    await button(importCase.title).click();
    await expect(button("Apply to source drafts")).toBeVisible();
    await expect(panel.getByLabel("Preview source file").locator("option:checked")).toHaveText(file);
    const preview = [draft, changed].map(text => text.split("\n").slice(0, 100).join("\n"));
    assert.deepEqual(await panel.locator("pre").allTextContents(), preview);
  }
  async function retained(at, expectedView = initial) {
    const view = await viewAt(at, expectedView.anchor, expectedView.caret);
    for (const key of ["top", "origin", "horizontal", "column", "firstVisible", "lastVisible"]) {
      assert.equal(view[key], expectedView[key], `retained native ${key} at revision ${at}`);
    }
    assert.ok(await pane.evaluate((element, original) => element === original, original));
    assert.deepEqual(await pane.boundingBox(), bounds);
    assert.deepEqual(await readFile(source), fixture);
    return view;
  }
  await prepare();
  await retained(revision);
  assert.equal((await trace()).reviews.length, 0);
  await button("Apply to source drafts").click();
  await expect(panel).toContainText("Applied 1 source drafts");
  await close();
  await retained(revision + 1);

  // Each native edit batch must transform exactly the preceding draft. Undo and
  // Redo use the workspace menu, including the same native revision checks.
  for (const [index, command] of ["Undo", "Redo", "Undo"].entries()) {
    await menu(page, "Edit", `${command} workspace change`);
    await expect(panel).toContainText(`Workspace ${command.toLowerCase()} applied to 1 drafts`);
    await close();
    await retained(revision + index + 2);
  }
  const { reviews, batches } = await trace();
  assert.equal(reviews.length, 4);
  assert.equal(batches.length, reviews.length);
  let current = draft;
  for (const [index, review] of reviews.entries()) {
    assert.ok(review.accepted);
    assert.deepEqual([review.id, review.revision, review.anchor, review.caret], [id, revision + index, anchor, caret]);
    const batch = batches[index];
    assert.deepEqual([batch.id, batch.revision], [id, review.revision]);
    current = applyEdits(current, batch.edits.map(({ start, end, text }) => ({ from: start, to: end, insert: text })));
    assert.equal(current, index % 2 === 0 ? changed : draft);
  }

  await prepare();
  const latest = await typeAtEnd(revision + reviews.length, draft, "!");
  const newer = await viewAt(latest, draft.length + 1, draft.length + 1);
  await button("Apply to source drafts").click();
  await expect(panel).toContainText("changed. Prepare the proposal again");
  await close();
  await retained(latest, newer);
  assert.equal((await trace()).reviews.length, reviews.length);
  assert.equal((await trace()).batches.length, batches.length);

  const compiled = join(project, "reviewed.ts");
  await writeFile(compiled, changed);
  await run(process.execPath, [importCompiler, "--noEmit", "--strict", "--target", "ES2022",
    "--module", "ESNext", "--moduleResolution", "bundler", "--ignoreConfig", compiled], { timeout: 30000 });
  const receipt = { saved, draft, changed, refused: draft + "!", selection: [anchor, caret],
    viewport: initial, revisions: reviews.map(review => review.revision), latest };
  if (artifacts) await writeFile(join(artifacts, "organize-imports.json"), JSON.stringify(receipt, null, 2));
  console.log("KDE native Organize imports passed review, Apply, workspace Undo/Redo, stale refusal, and strict TypeScript compilation.",
    JSON.stringify({ selection: receipt.selection, viewport: initial, latest }));
}

async function verifyKdeGroupedEditing(page) {
  const xdotool = args => run("xdotool", args, { timeout: 3000 });
  const handle = (await xdotool(["search", "--onlyvisible", "--all", "--pid", String(app.pid),
    "--name", "^Hickory Docs"])).stdout.trim().split("\n")[0];
  const keys = { undo: "ctrl+z", redo: "ctrl+shift+z", escape: "Escape" };
  const result = await verifyDesktopGroupedEditing({
    page, source: groupedPath, bridgeName: "hickoryQtSource",
    focus: bounds => xdotool(["windowfocus", "--sync", handle, "mousemove", "--window", handle,
      String(Math.round(bounds.x + 20)), String(Math.round(bounds.y + 10)), "click", "1"]),
    key: action => xdotool(["key", "--clearmodifiers", keys[action] ?? action]),
  });
  if (artifacts) await writeFile(join(artifacts, "grouped-editing.json"), JSON.stringify(result, null, 2));
  console.log("KDE grouped-editing receipt", JSON.stringify(result));
}

async function verifyNativeLines(page, xdotool = args => run("xdotool", args, { timeout: 3000 }), pid = app.pid) {
  await page.evaluate(async () => {
    const bridge = await window.hickoryQtSource;
    const trace = window.nativeLines = { views: [], edits: [], replies: [] };
    bridge.sourceViewChanged.connect((id, rev, view) => trace.views.push({ id, rev, ...view }));
    bridge.sourceEdited.connect((id, rev, start, end, text) => trace.edits.push({ id, rev, edits: [{ start, end, text }] }));
    bridge.sourceBatchEdited.connect((id, rev, edits) => trace.edits.push({ id, rev, edits }));
    const apply = bridge.applyReviewedDraft.bind(bridge);
    bridge.applyReviewedDraft = (id, rev, anchor, caret, payload, done) => {
      const send = () => apply(id, rev, anchor, caret, payload, accepted => {
        trace.replies.push({ rev, anchor, caret, accepted });
        done(accepted);
      });
      if (trace.hold) window.releaseNativeLine = send;
      else send();
    };
  });
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  await expect(pane).toBeVisible();
  const bounds = await pane.boundingBox();
  assert.ok(bounds);
  const window = (await xdotool(["search", "--onlyvisible", "--all", "--pid", String(pid), "--name", "^Hickory Docs"])).stdout.trim().split("\n")[0];
  await xdotool(["windowfocus", "--sync", window]);
  await page.getByRole("tab", { name: "Files", exact: true }).focus();
  await xdotool(["mousemove", "--window", window, String(Math.round(bounds.x + 22)),
    String(Math.round(bounds.y + 10)), "click", "1"]);
  const trace = () => page.evaluate(() => window.nativeLines);
  const keys = key => xdotool(["key", "--clearmodifiers", key]);
  const { id } = await until(async () => (await trace()).views.at(-1), "the native line fixture selection");
  const select = (rev, anchor, caret) => until(async () => (await trace()).views.find(view =>
    view.id === id && view.rev === rev && view.anchor === anchor && view.caret === caret), `selection at revision ${rev}`);
  const original = fixture.toString(), [top, first, second, bottom] = original.split("\r\n");
  const compose = (...lines) => lines.join("\r\n");
  const secondAt = original.indexOf(second), movedAt = top.length + 2, duplicateAt = secondAt + second.length + 2;
  assert.ok(await page.evaluate(async ({ id, anchor, caret }) => new Promise(async resolve =>
    (await window.hickoryQtSource).revealPane(id, 0, anchor, caret, "", resolve)),
    { id, anchor: secondAt + 6, caret: secondAt + 1 }));
  await select(0, secondAt + 6, secondAt + 1);
  const changes = [];
  let text = original;
  async function changed(rev, expected, anchor, caret) {
    const { edits } = await until(async () => (await trace()).edits.find(batch => batch.id === id && batch.rev === rev), `edit at revision ${rev}`);
    for (const edit of edits.slice().reverse()) text = text.slice(0, edit.start) + edit.text + text.slice(edit.end);
    assert.equal(text, expected);
    await select(rev + 1, anchor, caret);
    changes.push({ revision: rev + 1, text, anchor, caret });
  }
  await keys("alt+Up");
  await changed(0, compose(top, second, first, bottom), movedAt + 6, movedAt + 1);
  await keys("alt+Down");
  await changed(1, original, secondAt + 6, secondAt + 1);
  const duplicated = compose(top, first, second, second, bottom);
  await menu(page, "Edit", "Duplicate lines");
  await changed(2, duplicated, duplicateAt + 6, duplicateAt + 1);
  await keys("ctrl+shift+k");
  await changed(3, original, duplicateAt, duplicateAt);
  await keys("ctrl+z");
  await changed(4, duplicated, duplicateAt + 6, duplicateAt + 1);
  await keys("ctrl+shift+z");
  await changed(5, original, duplicateAt, duplicateAt);

  await page.evaluate(() => { window.nativeLines.hold = true; });
  await keys("alt+Up");
  await until(() => page.evaluate(() => !!window.releaseNativeLine), "a held line move");
  await keys("ctrl+Home");
  await select(6, 0, 0);
  await page.evaluate(() => window.releaseNativeLine());
  const reply = await until(async () => (await trace()).replies.find(result => result.rev === 6), "obsolete line move refusal");
  assert.equal(reply.accepted, false);
  assert.equal((await trace()).edits.length, 6);
  assert.deepEqual(await pane.boundingBox(), bounds);
  assert.deepEqual(await readFile(source), fixture);
  if (artifacts) await writeFile(join(artifacts, "line-commands.json"), JSON.stringify({ changes, reply, bounds }, null, 2));
  console.log("Native KDE line moves, Edit menu, exact history and stale selection refusal passed.");
}

async function verifyNativeFenceCompletion(page) {
  await page.evaluate(async () => {
    const bridge = await window.hickoryQtSource;
    const trace = window.nativeFences = { opens: [], views: [], edits: [], packets: [] };
    const open = bridge.openPane.bind(bridge);
    bridge.openPane = (id, text, ...args) => {
      trace.opens.push({ id, text });
      return open(id, text, ...args);
    };
    const present = bridge.presentCaretLanguage.bind(bridge);
    bridge.presentCaretLanguage = (id, revision, sequence, payload) => {
      trace.packets.push({ id, revision, ...JSON.parse(payload) });
      return present(id, revision, sequence, payload);
    };
    bridge.sourceViewChanged.connect((id, revision, view) => trace.views.push({ id, revision, ...view }));
    bridge.sourceFocused.connect(id => { trace.focus = id; });
    bridge.sourceEdited.connect((id, revision, start, end, text) => trace.edits.push({ id, edits: [{ start, end, text }] }));
    bridge.sourceBatchEdited.connect((id, revision, edits) => trace.edits.push({ id, edits }));
  });
  const trace = () => page.evaluate(() => window.nativeFences);
  const xdotool = args => run("xdotool", args, { timeout: 3000 });
  const handle = (await xdotool(["search", "--onlyvisible", "--all", "--pid", String(app.pid),
    "--name", "^Hickory Docs"])).stdout.trim().split("\n")[0];
  await xdotool(["windowfocus", "--sync", handle]);
  const key = (...keys) => xdotool(["key", "--clearmodifiers", ...keys]);
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  const tree = page.locator('[aria-label="Files"]');
  const receipts = [];
  const label = "priceCents", typedPrefix = "pC";
  for (const { path, kind, text } of fencedFiles) {
    await tree.getByTitle(path, { exact: true }).click();
    await expect(pane).toBeVisible();
    const bounds = await pane.boundingBox();
    const opened = await until(async () => {
      const reading = await trace();
      const id = reading.opens.findLast(row => row.text === text)?.id;
      return reading.views.findLast(row => row.id === id);
    }, path + " mounted native viewport");
    const { id, revision } = opened;
    const anchor = text.lastIndexOf(label), end = anchor + label.length;
    const beforeDot = text.slice(0, anchor - 1), suffix = text.slice(end);
    assert.ok(await page.evaluate(async ({ id, revision, from, end }) => new Promise(async resolve =>
      (await window.hickoryQtSource).revealPane(id, revision, from, end, "", resolve)),
    { id, revision, from: anchor - 1, end }));
    const state = async () => {
      const reading = await trace();
      const view = reading.views.findLast(row => row.id === id);
      let draft = text;
      for (const batch of reading.edits.filter(row => row.id === id)) {
        for (const edit of [...batch.edits].reverse()) {
          draft = draft.slice(0, edit.start) + edit.text + draft.slice(edit.end);
        }
      }
      return { draft, selection: [view.anchor, view.caret], focus: reading.focus };
    };
    const check = (draft, from, to = from) => expect.poll(state).toEqual({ draft, selection: [from, to], focus: id });
    const packet = async predicate => {
      const reading = await trace();
      const view = reading.views.findLast(row => row.id === id);
      return reading.packets.findLast(row => row.id === id && row.revision === view.revision && predicate(row));
    };
    await check(text, anchor - 1, end);
    await key("BackSpace");
    await check(beforeDot + suffix, anchor - 1);
    await key("period");
    await check(beforeDot + "." + suffix, anchor);
    await until(() => packet(row => row.rows?.some(item => item.label === label)), path + " period offer");
    await key("p", "shift+c");
    const typed = beforeDot + "." + typedPrefix + suffix;
    const prefixCaret = anchor + typedPrefix.length;
    await check(typed, prefixCaret);
    const offer = await until(() => packet(row => row.rows?.some(item => item.label === label)), path + " prefix offer");
    const index = offer.rows.findIndex(item => item.label === label);
    if (index) await key(...Array(index).fill("Down"));
    await key("Tab");
    await check(text, end);
    await key("ctrl+z");
    await check(typed, prefixCaret);
    await key("ctrl+shift+z");
    await check(text, end);
    await key(...Array(label.length).fill("BackSpace"), "c", "h", "e", "c", "k", "o", "u", "t", "parenleft");
    const opening = beforeDot + ".checkout(";
    const closer = await until(async () => {
      const { draft } = await state();
      if (draft === opening + suffix) return { text: "" };
      if (draft === opening + ")" + suffix) return { text: ")" };
    }, path + " call opener");
    const signatures = [];
    async function argument(typed, active) {
      const caret = opening.length + typed.length;
      await check(opening + typed + closer.text + suffix, caret);
      await until(() => packet(row => row.hint?.active && row.hint.label.slice(...row.hint.active) === active),
        path + " active argument " + active);
      signatures.push({ caret, active });
    }
    await argument("", "amount: int");
    await key("1", "comma", "space");
    await argument("1, ", "currency: str");
    await key(...(closer.text ? ["Delete"] : []), ...Array("checkout(1, ".length).fill("BackSpace"),
      "p", "r", "i", "c", "e", "shift+c", "e", "n", "t", "s");
    await check(text, end);
    assert.deepEqual(await pane.boundingBox(), bounds);
    const last = (await trace()).views.findLast(row => row.id === id);
    assert.equal(last.firstVisible, opened.firstVisible);
    assert.equal(last.horizontal, opened.horizontal);
    assert.ok((await readFile(join(project, path))).equals(Buffer.from(text)));
    receipts.push({ kind, path, accepted: end, undone: prefixCaret, signatures, bounds });
  }
  assert.ok(!(await readdir(project)).some(path => path.endsWith(".py")));
  if (artifacts) await writeFile(join(artifacts, "fence-completion.json"), JSON.stringify(receipts, null, 2));
  console.log("KDE native fence completion receipt", JSON.stringify(receipts));
}

async function verifyNativeSelection(page, xdotool = args => run("xdotool", args, { timeout: 3000 }), pid = app.pid) {
  await page.evaluate(async () => {
    const bridge = await window.hickoryQtSource;
    const trace = window.syntaxSelections = { views: [], replies: [], edits: 0, reads: [], hold: false };
    const fetch = window.fetch;
    window.restoreSelectionFetch = () => { window.fetch = fetch; };
    window.fetch = async (url, init) => {
      const response = await fetch(url, init);
      if (typeof url === "string" && new URL(url, location.href).pathname === "/api/structure/selection") {
        trace.reads.push({ input: JSON.parse(init.body), result: await response.clone().json() });
        if (trace.hold) await new Promise(resolve => { window.releaseSyntaxSelection = resolve; });
      }
      return response;
    };
    bridge.sourceViewChanged.connect((id, revision, view) => trace.views.push({ id, revision, ...view }));
    bridge.sourceEdited.connect(() => trace.edits++);
    bridge.sourceBatchEdited.connect(() => trace.edits++);
    const apply = bridge.applySelectionCommand.bind(bridge);
    bridge.applySelectionCommand = (id, revision, ticket, anchor, caret, done) =>
      apply(id, revision, ticket, anchor, caret, epoch => {
        trace.replies.push({ id, revision, anchor, caret, epoch });
        done(epoch);
      });
  });
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  const window = (await xdotool(["search", "--onlyvisible", "--all", "--pid", String(pid), "--name", "^Hickory Docs"])).stdout.trim().split("\n")[0];
  await xdotool(["windowfocus", "--sync", window]);
  const key = value => xdotool(["key", "--clearmodifiers", value]);
  const trace = () => page.evaluate(() => window.syntaxSelections);
  const positions = [];
  let id, bounds;
  async function open(path) {
    const previous = id;
    await page.locator("[aria-label=Files]").getByTitle(path, { exact: true }).click();
    await expect(pane).toBeVisible();
    bounds = await pane.boundingBox();
    assert.ok(bounds);
    await xdotool(["mousemove", "--window", window, String(Math.round(bounds.x + 30)), String(Math.round(bounds.y + 12)), "click", "1"]);
    id = (await until(async () => (await trace()).views.findLast(view => view.id !== previous), `the native ${path} pane`)).id;
  }
  async function reveal(anchor, caret) {
    assert.ok(await page.evaluate(async ({ id, anchor, caret }) => new Promise(async resolve =>
      (await window.hickoryQtSource).revealPane(id, 0, anchor, caret, "", resolve)), { id, anchor, caret }));
    await until(async () => {
      const current = (await trace()).views.at(-1);
      return current?.id === id && current.anchor === anchor && current.caret === caret;
    }, "the exact requested selection");
  }
  async function checkSelection(anchor, caret, count) {
    await until(async () => {
      const { views, replies } = await trace();
      return replies.length === count && replies.at(-1).epoch >= 0 && views.at(-1)?.id === id &&
        views.at(-1).anchor === anchor && views.at(-1).caret === caret;
    }, `native selection ${anchor}, ${caret}`);
    assert.deepEqual(await pane.boundingBox(), bounds);
  }
  try {
    for (const [path, text] of [["plain.py", callSource], ["literate.md", literateSelectionSource]]) {
      await open(path);
      for (const match of text.matchAll(/alpha/g)) {
        const start = match.index, end = start + match[0].length;
        const count = (await trace()).replies.length;
        await reveal(end, start);
        await key("ctrl+i");
        await checkSelection(end + 7, start - 1, count + 1);
        assert.deepEqual((await trace()).reads.at(-1), { input: { path, source: text, from: start, to: end }, result: { range: { from: start - 1, to: end + 7 } } });
        await menu(page, "Edit", "Shrink selection");
        await checkSelection(end, start, count + 2);
        positions.push({ path, original: [end, start], expanded: [end + 7, start - 1] });
      }
      assert.equal(await readFile(join(project, path), "utf8"), text);
    }
    const { original: [anchor, caret] } = positions.at(-1);
    const count = (await trace()).replies.length;
    await page.evaluate(() => { window.syntaxSelections.hold = true; });
    await key("ctrl+i");
    await until(() => page.evaluate(() => !!window.releaseSyntaxSelection), "the held real syntax reply");
    await key("ctrl+Home");
    await until(async () => {
      const current = (await trace()).views.at(-1);
      return current?.id === id && current.anchor === 0 && current.caret === 0;
    }, "the native caret at document start");
    await reveal(anchor, caret);
    await page.evaluate(() => window.releaseSyntaxSelection());
    const refused = await until(async () => (await trace()).replies[count], "the retired selection ticket");
    assert.equal(refused.epoch, -1);
    const final = await trace(), current = final.views.at(-1);
    assert.deepEqual([current.id, current.revision, current.anchor, current.caret], [id, 0, anchor, caret]);
    assert.equal(final.edits, 0);
    assert.deepEqual(await pane.boundingBox(), bounds);
    if (artifacts) await writeFile(join(artifacts, "selection-commands.json"), JSON.stringify({ positions, refused, bounds }, null, 2));
    console.log("Native KDE syntax expansion, shrink and return-to-selection refusal passed.");
  } finally {
    await page.evaluate(() => { window.releaseSyntaxSelection?.(); window.restoreSelectionFetch(); });
  }
}

async function verifyNativeComments(page, xdotool = args => run("xdotool", args, { timeout: 3000 }), pid = app.pid) {
  await page.evaluate(async () => {
    const bridge = await window.hickoryQtSource;
    const trace = window.nativeComments = { views: [], requests: [], proposals: [], changes: [], replies: [], hold: false };
    bridge.sourceViewChanged.connect((id, revision, view) => trace.views.push({ id, revision, ...view }));
    bridge.sourceCommandRequested.connect((id, revision, anchor, caret, command) => trace.requests.push({ id, revision, anchor, caret, command }));
    bridge.sourceBatchEdited.connect((id, revision, edits) => trace.changes.push({ id, revision, edits }));
    bridge.sourceEdited.connect((id, revision, start, end, text) => trace.changes.push({ id, revision, edits: [{ start, end, text }] }));
    const apply = bridge.applyReviewedDraft.bind(bridge);
    bridge.applyReviewedDraft = (id, revision, anchor, caret, payload, done) => {
      trace.proposals.push({ id, revision });
      const send = () => apply(id, revision, anchor, caret, payload, accepted => {
        trace.replies.push({ id, revision, accepted });
        done(accepted);
      });
      if (trace.hold) window.releaseNativeComment = send;
      else send();
    };
  });
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  const window = (await xdotool(["search", "--onlyvisible", "--all", "--pid", String(pid), "--name", "^Hickory Docs"])).stdout.trim().split("\n")[0];
  await xdotool(["windowfocus", "--sync", window]);
  const key = value => xdotool(["key", "--clearmodifiers", value]);
  const trace = () => page.evaluate(() => window.nativeComments);
  let id, text, bounds;
  const changes = [];
  async function open(path, original) {
    const previous = id;
    await page.locator("[aria-label=Files]").getByTitle(path, { exact: true }).click();
    await expect(pane).toBeVisible();
    bounds = await pane.boundingBox();
    assert.ok(bounds);
    await xdotool(["mousemove", "--window", window, String(Math.round(bounds.x + 38)), String(Math.round(bounds.y + 11)), "click", "1"]);
    id = (await until(async () => (await trace()).views.findLast(view => view.id !== previous), `native ${path}`)).id;
    text = original;
  }
  const selection = (revision, anchor, caret) => until(async () => {
    const view = (await trace()).views.at(-1);
    return view?.id === id && view.revision === revision && view.anchor === anchor && view.caret === caret && view;
  }, `comment selection at ${revision}: ${anchor}, ${caret}`);
  async function reveal(revision, anchor, caret) {
    assert.ok(await page.evaluate(async ({ id, revision, anchor, caret }) => new Promise(async resolve =>
      (await window.hickoryQtSource).revealPane(id, revision, anchor, caret, "", resolve)), { id, revision, anchor, caret }));
    await selection(revision, anchor, caret);
  }
  async function changed(revision, expected, anchor, caret) {
    const batch = await until(async () => (await trace()).changes.find(change => change.id === id && change.revision === revision),
      `comment batch at revision ${revision}`);
    for (const edit of batch.edits.slice().reverse()) text = text.slice(0, edit.start) + edit.text + text.slice(edit.end);
    assert.equal(text, expected);
    const view = await selection(revision + 1, anchor, caret);
    changes.push({ text, anchor: view.anchor, caret: view.caret, count: batch.edits.length });
    assert.deepEqual(await pane.boundingBox(), bounds);
  }
  await open("plain.py", commentSource);
  const alpha = text.indexOf("alpha") + 1, beta = text.indexOf("beta") + 3;
  const commented = text.replace("alpha", "# alpha").replace("beta", "# beta");
  await reveal(0, beta, alpha);
  await key("ctrl+slash");
  await changed(0, commented, beta + 4, alpha + 2);
  await key("ctrl+slash");
  await changed(1, commentSource, beta, alpha);
  await key("ctrl+z");
  await changed(2, commented, beta + 4, alpha + 2);
  await key("ctrl+shift+z");
  await changed(3, commentSource, beta, alpha);

  await open("regions.md", commentRegions);
  const left = text.indexOf("alpha") + 1, right = text.indexOf("beta") + 3;
  const keyword = text.indexOf("return") + 1;
  await reveal(0, right, left);
  await key("ctrl+slash");
  await changed(0, commentRegions.replace("alpha", "# alpha").replace("beta", "# beta"), right + 4, left + 2);
  await key("ctrl+slash");
  await changed(1, commentRegions, right, left);
  await reveal(2, keyword, left);
  await key("ctrl+slash");
  await until(async () => (await trace()).requests.find(request => request.id === id && request.revision === 2 &&
    request.anchor === keyword && request.caret === left && request.command === "toggleLineComment"), "a comment request spanning both languages");
  assert.equal((await trace()).proposals.filter(proposal => proposal.id === id && proposal.revision === 2).length, 0);

  await reveal(2, keyword + 3, keyword);
  await key("ctrl+slash");
  await changed(2, commentRegions.replace("return", "// return"), keyword + 6, keyword + 3);
  await page.evaluate(() => { window.nativeComments.hold = true; });
  await key("ctrl+slash");
  await until(() => page.evaluate(() => !!window.releaseNativeComment), "the held comment batch");
  await key("ctrl+Home");
  await selection(3, 0, 0);
  await reveal(3, keyword + 6, keyword + 3);
  await page.evaluate(() => window.releaseNativeComment());
  const refused = await until(async () => (await trace()).replies.find(reply => reply.id === id && reply.revision === 3), "obsolete native comment refusal");
  assert.equal(refused.accepted, false);
  assert.equal((await trace()).changes.length, changes.length);
  assert.equal(await readFile(join(project, "plain.py"), "utf8"), commentSource);
  assert.equal(await readFile(join(project, "regions.md"), "utf8"), commentRegions);
  if (artifacts) await writeFile(join(artifacts, "comment-commands.json"), JSON.stringify({ changes, refused, bounds }, null, 2));
  console.log("Native KDE comments, CRLF history, region boundaries and obsolete selection refusal passed.");
}

async function verifyNativeEditor(page) {
  const admission = await page.evaluate(async () => {
    const bridge = await window.hickoryQtSource;
    const id = crypto.randomUUID();
    const first = new Promise(resolve => {
      bridge.openPane(id, "source café 😀\r\n".repeat(1_200_000), 0, true, false, resolve);
      bridge.closePane(id);
    });
    try {
      const replacement = new Promise(resolve => bridge.openPane(id, "replacement 😀", 0, true, false, resolve));
      return [await first, await replacement];
    } finally { bridge.closePane(id); }
  });
  assert.deepEqual(admission, [false, true], "A canceled native open blocked reusing the pane.");
  const xdotool = args => run("xdotool", args, { timeout: 3000 });
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  await expect(pane).toBeVisible({ timeout: 25000 });
  await expect(page.locator('[aria-label="Files"] [title="sibling.txt"]')).toBeVisible();
  const bounds = await pane.boundingBox();
  assert.ok(bounds, "The native pane needs a visible editor rectangle.");
  const window = await until(async () => {
    const result = await xdotool(["search", "--onlyvisible", "--all", "--pid", String(app.pid), "--name", "^Hickory Docs"]).catch(() => null);
    return result?.stdout.trim().split("\n")[0];
  }, "the native KDE window");
  const capture = async name => {
    if (!artifacts) return;
    const geometry = (await xdotool(["getwindowgeometry", "--shell", window])).stdout;
    const values = Object.fromEntries(geometry.trim().split("\n").map(line => line.split("=")));
    await run("python3", ["-c", "from PIL import ImageGrab; import sys,os; x,y,w,h=map(int,sys.argv[2:]); ImageGrab.grab(bbox=(x,y,x+w,y+h),xdisplay=os.environ['DISPLAY']).save(sys.argv[1])",
      join(artifacts, name + ".png"), values.X, values.Y, values.WIDTH, values.HEIGHT]);
  };
  await capture("native-open");
  await xdotool(["windowfocus", "--sync", window, "mousemove", "--window", window,
    String(Math.round(bounds.x + 20)), String(Math.round(bounds.y + 10)), "click", "1",
    "key", "--clearmodifiers", "ctrl+End"]);
  const endLine = 1 + fixture.reduce((count, byte) => count + (byte === 10 ? 1 : 0), 0);
  await expect(page.getByLabel("Document status", { exact: true }).getByLabel("Editor position", { exact: true })).toHaveText(`Ln ${endLine}, Col 1`);
  await capture("native-end");
  await xdotool(["key", "--clearmodifiers", "x"]);
  assert.ok((await readFile(source)).equals(fixture), "Typing must only change the editor draft.");
  await xdotool(["key", "--clearmodifiers", "ctrl+s"]);
  const expected = Buffer.concat([fixture, Buffer.from("x")]);
  await until(async () => (await stat(source)).size === expected.length, "the native guarded save");
  assert.ok((await readFile(source)).equals(expected), "Save must preserve every byte outside the native edit.");
  await expect(page.locator('[aria-label="Document status"] [title="Saved"]')).toBeVisible({ timeout: 25000 });
  await capture("native-saved");
  await xdotool(["key", "--clearmodifiers", "ctrl+z"]);
  await expect(page.getByLabel("Document status", { exact: true }).getByLabel("Editor position", { exact: true })).toHaveText(`Ln ${endLine}, Col 1`);
  assert.ok((await readFile(source)).equals(expected), "Undo must remain a draft until saved.");
  await xdotool(["key", "--clearmodifiers", "ctrl+s"]);
  await until(async () => (await stat(source)).size === fixture.length, "the saved native Undo");
  await expect(page.locator('[aria-label="Document status"] [title="Saved"]')).toBeVisible({ timeout: 25000 });
  assert.ok((await readFile(source)).equals(fixture), "Saved Undo must restore every original byte.");
  await xdotool(["key", "--clearmodifiers", "ctrl+shift+z"]);
  await expect(page.getByLabel("Document status", { exact: true }).getByLabel("Editor position", { exact: true })).toHaveText(`Ln ${endLine}, Col 2`);
  await xdotool(["key", "--clearmodifiers", "ctrl+s"]);
  await expect(page.locator('[aria-label="Document status"] [title="Saved"]')).toBeVisible({ timeout: 25000 });
  await until(async () => (await stat(source)).size === expected.length, "the saved native Redo");
  assert.ok((await readFile(source)).equals(expected), "Redo and Save must restore the exact native edit.");
  const openNative = async name => {
    await page.locator('[aria-label="Files"]').locator(`[title=${JSON.stringify(name)}]`).click();
    await expect(page.getByRole("tab", { name: new RegExp(name.replace(/[.*+?^${}()|[\]\\]/g, "\\$&")) })).toHaveAttribute("aria-selected", "true");
    await expect(pane).toBeVisible({ timeout: 25000 });
    const rectangle = await pane.boundingBox();
    assert.ok(rectangle, "The selected tab needs a mounted native pane.");
    await xdotool(["windowfocus", "--sync", window, "mousemove", "--window", window,
      String(Math.round(rectangle.x + 20)), String(Math.round(rectangle.y + 10)), "click", "1"]);
  };
  const keys = (...sequence) => xdotool(["key", "--clearmodifiers", ...sequence]);
  const saved = async (name, text) => {
    await keys("ctrl+s");
    await until(async () => await readFile(join(project, name), "utf8") === text, `exact saved ${name}`);
    await expect(page.locator('[aria-label="Document status"] [title="Saved"]')).toBeVisible({ timeout: 25000 });
  };
  await openNative("clipboard.txt");
  await keys("ctrl+a", "ctrl+c");
  await openNative("sibling.txt");
  await keys("ctrl+a", "ctrl+v");
  await saved("sibling.txt", clipboardSource);
  await capture("native-pasted");
  await keys("ctrl+a", "ctrl+x");
  assert.equal(await readFile(join(project, "sibling.txt"), "utf8"), clipboardSource, "Cut must remain an unsaved draft.");
  await saved("sibling.txt", "");
  await keys("ctrl+z");
  await saved("sibling.txt", clipboardSource);
  await keys("ctrl+a", "ctrl+c");
  await openNative("generated.txt");
  await expect(page.locator('[aria-label="Document status"] [title="Read-only"]')).toBeVisible();
  await keys("ctrl+a", "ctrl+v", "ctrl+x", "x", "ctrl+s");
  // Copy the guarded pane back through a writable pane: disk alone would miss
  // a forbidden transient native edit that the save guard subsequently refused.
  await keys("ctrl+a", "ctrl+c");
  await capture("native-generated-guard");
  await openNative("sibling.txt");
  await keys("ctrl+a", "ctrl+v");
  await saved("sibling.txt", "Generated source\r\n");
  assert.equal(await readFile(join(project, "generated.txt"), "utf8"), "Generated source\n");
  assert.equal(await readFile(join(project, "clipboard.txt"), "utf8"), clipboardSource);
  assert.ok((await readFile(source)).equals(expected), "Switching native panes changed the large saved file.");
  if (artifacts) await writeFile(join(artifacts, "result.json"), JSON.stringify({
    binary, pid: app.pid, window, file, fixtureBytes: fixture.length, savedBytes: expected.length,
    nativeBounds: bounds, canceledOpen: admission, exactSave: true, nativeUndoRedo: true,
    unicodeClipboard: true, cutUndo: true, generatedReadonlyClipboard: true,
  }, null, 2) + "\n");
  console.log(`KDE native source smoke saved an exact edit in ${fixture.length} bytes.`);
}

async function verifyNativeRich(page) {
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  await expect(pane).toBeVisible({ timeout: 25000 });
  const readTree = async () => JSON.parse((await run("/usr/bin/python3", ["-c", `
import gi,json,sys

gi.require_version('Atspi','2.0')
from gi.repository import Atspi
out=[]
def visit(node,depth=0):
 if depth>20 or len(out)>1200:return
 try:
  role=node.get_role_name();name=node.get_name()
  item=dict(role=role,name=name)
  component=node.get_component_iface()
  if component:
   r=component.get_extents(Atspi.CoordType.SCREEN)
   item.update(x=r.x,y=r.y,width=r.width,height=r.height)
  try:
   text=node.get_text_iface()
   if text:item['text']=Atspi.Text.get_text(text,0,min(512,Atspi.Text.get_character_count(text)))
  except Exception as error:item['textError']=str(error)
  out.append(item)
 except Exception:pass
 try:
  for i in range(node.get_child_count()):visit(node.get_child_at_index(i),depth+1)
 except Exception:pass
root=Atspi.get_desktop(0)
for i in range(root.get_child_count()):
 child=root.get_child_at_index(i)
 if child.get_process_id()==int(sys.argv[1]):visit(child)
print(json.dumps(out))
`, String(app.pid)], { timeout: 15000 })).stdout);
  const tree = await until(async () => {
    const nodes = await readTree();
    return nodes.some(node => node.role === "table cell" && node.name === "3") ? nodes : null;
  }, "the native accessible table");
  if (artifacts) await writeFile(join(artifacts, "native-tree.json"), JSON.stringify(tree, null, 2));
  assert.ok(tree.some(node => node.role === "text" && node.text?.startsWith("Lead $x^2$")),
    "AT-SPI did not expose the actual native source text.");
  const xdotool = args => run("xdotool", args, { timeout: 3000 });
  const window = await until(async () => (await xdotool(["search", "--onlyvisible", "--all", "--pid", String(app.pid),
    "--name", "^Hickory Docs"]).catch(() => null))?.stdout.trim().split("\n")[0], "the rich KDE window");
  const capture = async name => {
    if (!artifacts) return;
    const geometry = (await xdotool(["getwindowgeometry", "--shell", window])).stdout;
    const values = Object.fromEntries(geometry.trim().split("\n").map(line => line.split("=")));
    await run("python3", ["-c", "from PIL import ImageGrab; import sys,os; x,y,w,h=map(int,sys.argv[2:]); ImageGrab.grab(bbox=(x,y,x+w,y+h),xdisplay=os.environ['DISPLAY']).save(sys.argv[1])",
      join(artifacts, name + ".png"), values.X, values.Y, values.WIDTH, values.HEIGHT]);
  };
  const equation = await until(async () => {
    for (const child of browser.contexts().flatMap(context => context.pages()).filter(child => child !== page)) {
      const result = await child.evaluate(() => ({ url: location.href,
        formula: document.querySelector('.katex-mathml annotation')?.textContent,
        superscript: !!document.querySelector('.katex-html .msupsub'),
        fonts: Array.from(document.fonts).some(font => font.family.includes('KaTeX_') && font.status === 'loaded'),
      })).catch(() => null);
      if (result?.formula === "x^2" && result.superscript && result.fonts) return result;
    }
    return null;
  }, "local KaTeX in the embedded native equation page");
  await capture("native-rich-opening");
  const cell = tree.find(node => node.role === "table cell" && node.name === "3");
  const table = tree.find(node => node.role === "table");
  assert.ok(table && cell.y >= table.y && cell.y + cell.height <= table.y + table.height,
    "The accessible native table cell extended below its allocated source block.");
  await xdotool(["windowfocus", "--sync", window, "mousemove", String(Math.round(cell.x + cell.width / 2)),
    String(Math.round(cell.y + cell.height / 2)), "click", "--repeat", "2", "--delay", "100", "1"]);
  await xdotool(["key", "--clearmodifiers", "ctrl+a"]);
  await xdotool(["type", "--clearmodifiers", "27"]);
  await xdotool(["key", "--clearmodifiers", "Return"]);
  const editedTree = await until(async () => {
    const nodes = await readTree();
    return nodes.some(node => node.role === "table cell" && node.name === "27") ? nodes : null;
  }, "the edited native cell");
  assert.ok((await readFile(source)).equals(fixture), "Table editing saved without an explicit request.");
  const rectangle = await pane.boundingBox();
  await xdotool(["mousemove", "--window", window, String(Math.round(rectangle.x + 20)),
    String(Math.round(rectangle.y + 10)), "click", "1"]);
  const keys = (...sequence) => xdotool(["key", "--clearmodifiers", ...sequence]);
  const save = async expected => {
    await keys("ctrl+s");
    await until(async () => (await readFile(source, "utf8")) === expected, "exact saved rich source");
    await expect(page.locator('[aria-label="Document status"] [title="Saved"]')).toBeVisible();
  };
  await save(richSource.replace("| Oslo | 3 |", "| Oslo | 27 |"));
  await capture("native-rich-edited");
  await keys("ctrl+z");
  await save(richSource);
  await keys("ctrl+Home", "x");
  await save("x" + richSource);
  await keys("ctrl+z");
  await save(richSource);
  await capture("native-rich-restored");
  if (artifacts) {
    await writeFile(join(artifacts, "native-edited-tree.json"), JSON.stringify(editedTree, null, 2));
    await writeFile(join(artifacts, "result.json"), JSON.stringify({ binary, pid: app.pid, equation,
      accessibleSource: true, nativeCellEdited: true, exactSaveUndo: true, adjacentTypingUndo: true }, null, 2));
  }
  console.log("KDE exposed native text/table through AT-SPI and saved/undid native rich edits with local KaTeX.");
}

async function verifyNativeRoom(page) {
  const roomSource = fixture.toString("utf8");
  const xdotool = args => run("xdotool", args, { timeout: 3000 });
  const status = page.locator('[aria-label="Document status"]');
  await expect(page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") })).toBeVisible({ timeout: 25000 });
  await expect(status.locator('[title="Live room · saved"]')).toBeVisible({ timeout: 25000 });
  await page.evaluate(async initial => {
    const bridge = await window.hickoryQtSource;
    window.nativeRoomTrace = { source: initial, edits: [], states: [], selections: [] };
    bridge.roomEdited.connect((id, revision, edits) => {
      const trace = window.nativeRoomTrace;
      for (const edit of edits) trace.source = trace.source.slice(0, edit.start) + edit.text + trace.source.slice(edit.end);
      trace.edits.push({ id, revision, edits });
    });
    bridge.roomState.connect((id, state) => window.nativeRoomTrace.states.push({ id, state }));
    bridge.sourceSelectionChanged.connect((id, revision, anchor, caret) => window.nativeRoomTrace.selections.push({ id, revision, anchor, caret }));
  }, roomSource);
  const window = await until(async () => (await xdotool(["search", "--onlyvisible", "--all", "--pid", String(app.pid), "--name", "^Hickory Docs"]).catch(() => null))?.stdout.trim().split("\n")[0], "the KDE room window");
  const focus = async (window, x, y) => xdotool(["windowraise", String(window), "windowfocus", "--sync", String(window), "mousemove", "--window", String(window), String(x), String(y), "click", "1"]);
  const focusApp = async () => {
    const rectangle = await page.locator(".simple-rust-source-host").boundingBox();
    assert.ok(rectangle);
    await focus(window, Math.round(rectangle.x + 20), Math.round(rectangle.y + 10));
  };
  const keys = (...sequence) => xdotool(["key", "--clearmodifiers", ...sequence]);
  const captureRoom = async name => {
    if (!artifacts) return;
    await xdotool(["windowraise", window]);
    const geometry = (await xdotool(["getwindowgeometry", "--shell", window])).stdout;
    const values = Object.fromEntries(geometry.trim().split("\n").map(line => line.split("=")));
    await run("python3", ["-c", "from PIL import ImageGrab; import sys,os; x,y,w,h=map(int,sys.argv[2:]); ImageGrab.grab(bbox=(x,y,x+w,y+h),xdisplay=os.environ['DISPLAY']).save(sys.argv[1])",
      join(artifacts, name + ".png"), values.X, values.Y, values.WIDTH, values.HEIGHT]);
  };
  const listing = await (await fetch(new URL("/api/files", page.url()))).json();
  const document = listing.tree.find(item => item.path === file)?.doc_id;
  assert.ok(document, "The mounted file needs a real room identity.");
  const endpoint = new URL("/api/ws", page.url()); endpoint.protocol = "ws:"; endpoint.searchParams.set("doc", "doc:" + document);
  const peerDirectory = join(temporary, "peer");
  const peerBinary = resolve(process.env.HICKORY_LINUX_TEST_QT_PEER ?? "target/editor-linux/qt-rooms/hick-editor-qt-verify");
  await access(peerBinary);
  const peer = spawn(peerBinary, ["--ime-room-client", "rust", peerDirectory, endpoint.href, "42042"], { env: settings, stdio: ["pipe", "pipe", "pipe"] });
  const peerStopped = once(peer, "exit");
  const peerLog = createWriteStream(join(temporary, "peer.log"));
  peer.stdout.pipe(peerLog, { end: false }); peer.stderr.pipe(peerLog, { end: false });
  let serial = 0;
  const readJson = path => readFile(path, "utf8").then(JSON.parse).catch(() => undefined);
  const command = async action => {
    const next = ++serial;
    await writeFile(join(peerDirectory, "command.tmp"), JSON.stringify({ serial: next, action }));
    await rename(join(peerDirectory, "command.tmp"), join(peerDirectory, "command.json"));
    return until(() => readJson(join(peerDirectory, `state-${next}.json`)), `native peer ${action}`);
  };
  const converged = async expected => {
    await until(async () => (await readFile(source, "utf8")) === expected && await page.evaluate(() => window.nativeRoomTrace.source) === expected && (await command("snapshot")).source === expected, "native room drafts and saved source");
    await expect(status.locator('[title="Live room · saved"]')).toBeVisible({ timeout: 25000 });
  };
  try {
    const ready = await until(() => readJson(join(peerDirectory, "ready.json")), "the independent Qt room client");
    const focusPeer = () => focus(ready.window, 20, 10);
    await converged(roomSource);
    await focusApp(); await keys("ctrl+Home", "A");
    await converged("A" + roomSource);
    await focusPeer(); await keys("ctrl+End", "B");
    await converged("A" + roomSource + "B");
    await focusApp(); await keys("ctrl+z");
    await converged(roomSource + "B");
    await page.locator('[aria-label="Files"] [title="sibling.txt"]').click();
    await expect(page.getByRole("tab", { name: /sibling\.txt/ })).toHaveAttribute("aria-selected", "true");
    await focusPeer(); await keys("ctrl+End", "C");
    await until(async () => await readFile(source, "utf8") === roomSource + "BC", "the hidden-tab peer edit");
    await page.locator('[aria-label="Files"] [title="room.md"]').click();
    await converged(roomSource + "BC");
    await focusApp(); await keys("ctrl+shift+z");
    await converged("A" + roomSource + "BC");
    await captureRoom("room-connected");
    const disconnected = await command("offline");
    assert.equal(disconnected.roomState, 2, "The independent peer must actually be offline.");
    await focusPeer(); await keys("ctrl+End", "D");
    const offlineDraft = await command("snapshot");
    assert.equal(offlineDraft.source, "A" + roomSource + "BCD");
    assert.equal(await readFile(source, "utf8"), "A" + roomSource + "BC", "An offline peer edit reached disk before reconnect.");
    await focusApp(); await keys("ctrl+Home", "E");
    await until(async () => await readFile(source, "utf8") === "EA" + roomSource + "BC", "the connected edit while its peer is offline");
    assert.equal((await command("snapshot")).source, offlineDraft.source, "The offline peer received a connected edit.");
    await command("online");
    await converged("EA" + roomSource + "BCD");
    await focusApp(); await keys("ctrl+z");
    await converged("A" + roomSource + "BCD");
    await keys("ctrl+shift+z");
    await converged("EA" + roomSource + "BCD");
    await captureRoom("room-reconnected");
    const trace = await page.evaluate(() => window.nativeRoomTrace);
    const peerState = await command("snapshot");
    assert.equal(new Set(trace.edits.map(edit => edit.id)).size, 1, "Tab switching replaced the native room pane.");
    assert.deepEqual(trace.edits.map(edit => edit.revision), trace.edits.map((_, index) => index), "Room revisions were lost, reordered or restarted.");
    assert.equal(peerState.roomState, 1, "The independent peer did not confirm Synced after reconnect.");
    assert.ok(peerState.keys.length > 0 && peerState.keys.every(key => key.spontaneous), "Peer edits did not receive native window-system keys.");
    if (artifacts) await writeFile(join(artifacts, "room-result.json"), JSON.stringify({ binary, peerBinary, pids: [app.pid, peer.pid], trace, peer: peerState, offlineDraft, localUndo: true, hiddenTab: true, reconnect: true }, null, 2) + "\n");
    console.log("KDE native room converged through peer edits, local Undo, hidden tabs and offline reconnect.");
  } finally {
    try {
      if (artifacts) await writeFile(join(artifacts, "room-trace.json"), JSON.stringify(await page.evaluate(() => window.nativeRoomTrace), null, 2) + "\n");
    } finally {
      peer.stdin.end(); peer.kill("SIGTERM");
      if (!await Promise.race([peerStopped.then(() => true), delay(9000, false, { ref: false })])) { peer.kill("SIGKILL"); await peerStopped; }
      peerLog.end(); await once(peerLog, "finish");
    }
  }
}

async function verifyQtProfiler(page) {
  const editor = page.locator('.cm-content[aria-label="Workload.md"]');
  const position = page.getByLabel("Document status", { exact: true }).getByLabel("Editor position", { exact: true });
  await expect(editor).toBeVisible();
  await editor.evaluate(node => { node.dataset.qtProfilerWitness = "retained"; });
  const bounds = await editor.boundingBox();

  await menu(page, "View", "Performance profiles");
  const panel = page.getByRole("dialog", { name: "Performance profiles", exact: true });
  await panel.getByLabel("Project or saved file", { exact: true }).fill(file);
  await panel.locator("summary").filter({ hasText: "Saved Python and native apps or test workloads" }).click();
  await panel.getByRole("button", { name: "Profile saved Python confined", exact: true }).click();
  await expect(panel.getByRole("heading", { name: "cpython-cprofile-v1 · completed · current source", exact: true }))
    .toBeVisible({ timeout: 30000 });
  const hotspot = panel.getByRole("button", { name: "hot · Workload.md:3", exact: true });
  const filter = panel.getByLabel("Filter functions or source", { exact: true });
  await filter.fill("hot");
  const row = panel.getByRole("row").filter({ has: page.getByRole("button", { name: "hot · Workload.md:3", exact: true }) });
  await expect(row.getByRole("cell", { name: "3 / 3", exact: true })).toBeVisible();
  await hotspot.click();
  await expect(panel).toHaveCount(0);
  await expect(position).toHaveText("Ln 3, Col 1");
  await expect(editor).toHaveAttribute("data-qt-profiler-witness", "retained");
  assert.equal((await editor.boundingBox()).width, bounds.width);

  await editor.press("Control+End");
  await page.keyboard.insertText("# draft changed after capture");
  await expect(editor).toContainText("# draft changed after capture");
  await editor.press("Control+Home");
  await expect(position).toHaveText("Ln 1, Col 1");
  await menu(page, "Edit", "Search Everywhere");
  const search = page.getByRole("dialog", { name: "Search Everywhere", exact: true });
  await search.getByRole("combobox", { name: "Search scope", exact: true }).selectOption("action");
  await search.getByRole("combobox", { name: "Search files, types, members and actions", exact: true })
    .fill("Performance profiles");
  await search.getByRole("option").filter({ hasText: "Performance profiles" }).click();
  await panel.getByRole("navigation", { name: "Profile run history" })
    .getByRole("button", { name: /confined-python · completed/ }).click();
  await filter.fill("hot");
  await hotspot.click();
  await expect(panel).toHaveCount(0);
  await page.locator("summary").filter({ hasText: /^View$/ }).click();
  await expect(page.getByRole("status", { name: "Workspace status", exact: true }))
    .toContainText("Source changed. Refresh the query before navigating.");
  await expect(position).toHaveText("Ln 1, Col 1");
  await expect(editor).toContainText("# draft changed after capture");
  await expect(editor).toHaveAttribute("data-qt-profiler-witness", "retained");
  assert.equal(await readFile(source, "utf8"), profileSource);
  await assert.rejects(access(join(project, "app.py")), { code: "ENOENT" });
  console.log("PASS: packaged Qt workspace profiles authored Python and protects edited source");
}

async function verifyQtDotnetProfiler(page) {
  const editor = page.locator('.cm-content[aria-label="Workload.md"]');
  await expect(editor).toBeVisible();
  const identity = await editor.evaluate(node => {
    node.dataset.qtProfilerWitness = crypto.randomUUID();
    return node.dataset.qtProfilerWitness;
  });
  await page.getByRole("button", { name: "Profile App.csproj", exact: true }).click();
  const panel = page.getByRole("dialog", { name: "Performance profiles", exact: true });
  await panel.locator("summary").filter({ hasText: "Saved Python and native apps or test workloads" }).click();
  await expect(panel.getByLabel("Native collector profile", { exact: true })).toHaveValue(".NET sampling: App.csproj");
  await panel.getByRole("combobox", { name: /Profiling build configuration/ }).selectOption("Release");
  await panel.getByLabel("Application arguments (one per line)", { exact: true }).fill("heavy {run}");
  await panel.getByRole("button", { name: "Run profiler profile", exact: true }).click();
  await expect(panel.getByRole("heading", { name: "dotnet-trace · completed · current source", exact: true }))
    .toBeVisible({ timeout: 60_000 });
  await panel.getByLabel("Filter functions or source", { exact: true }).fill("App.Hot");
  const scopes = panel.getByRole("combobox", { name: /Measured thread \/ profile scope/ });
  const frame = panel.getByRole("button", { name: /App\.Hot/ });
  for (let index = 0; index < await scopes.locator("option").count(); index++) {
    await scopes.selectOption(String(index));
    if (await frame.count()) break;
  }
  await expect(frame.first()).toBeDisabled();
  const evidence = panel.locator("details").filter({
    has: page.getByText("Environment, source identity and original evidence", { exact: true }),
  });
  await evidence.locator("summary").click();
  const data = JSON.parse(await evidence.locator("pre").first().innerText());
  const argv = data.environment.launch.argv;
  assert.equal(argv.at(-1), "heavy {run}");
  assert.match(argv.at(-2), /\/bin\/Release\/net10\.0\/App\.dll$/);
  await panel.getByRole("button", { name: "Close", exact: true }).click();
  await expect(editor).toHaveAttribute("data-qt-profiler-witness", identity);
  assert.equal(await readFile(source, "utf8"), managedDocument);
  assert.equal(await readFile(join(project, "Program.cs"), "utf8"), managedSource);
  console.log("PASS: packaged Qt workspace captures a C# Release workload with literal arguments");
}

async function verifyBrowserEditor(page) {
  const editor = page.locator(".cm-content").and(page.locator(`[aria-label=${JSON.stringify(file)}]`));
  const tree = page.locator('[aria-label="Files"]');
  await expect(editor).toHaveText("first line");
  await expect(editor).toHaveAttribute("contenteditable", "true");
  await expect(tree.locator('[title="sibling.txt"]')).toBeVisible();

  const endpoint = new URL("/api/files", page.url());
  const refused = await fetch(endpoint, { headers: { Origin: "https://other.example" } });
  assert.equal(refused.status, 403);

  await editor.press("End");
  await page.keyboard.insertText(" from the Linux workspace");
  assert.equal(await readFile(source, "utf8"), "first line\n");
  await menu(page, "File", "Save");
  await until(async () => await readFile(source, "utf8") === "first line from the Linux workspace\n",
    "the guarded save");

  await tree.locator('[title="generated.txt"]').click();
  const generated = page.locator('.cm-content[aria-label="generated.txt"]');
  await expect(generated).toHaveText("Generated source");
  await expect(generated).toHaveAttribute("contenteditable", "false");
  await generated.press("End");
  await page.keyboard.insertText(" attempted change");
  await expect(generated).toHaveText("Generated source");
  assert.equal(await readFile(join(project, "generated.txt"), "utf8"), "Generated source\n");

  await menu(page, "View", "Terminal");
  const terminal = page.locator(".terminal-screen .xterm-helper-textarea");
  await terminal.focus();
  await page.keyboard.insertText("printf 'hickory-linux-terminal\\n'");
  await terminal.press("Enter");
  await until(async () => (await page.locator(".terminal-screen .xterm-rows").innerText())
    .split("\n").some(line => line.trim() === "hickory-linux-terminal"), "terminal output");
  await tree.locator('[title="colors.md"]').click();
  const table = page.locator(".table-panel__grid");
  await expect(table).toBeVisible();
  await expect(page.locator('[data-testid="graph-node-note"]')).toBeVisible();
  await expect(page.locator(".katex")).toBeVisible();
  await table.evaluate(element => { element.dataset.retainedThemeWitness = "yes"; });
  await page.locator('.cm-content[aria-label="colors.md"]').focus();
  for (const colorScheme of ["light", "dark", "light"]) {
    await page.emulateMedia({ colorScheme });
    const colors = await table.evaluate(element => {
      const host = element.getRootNode().host;
      const probe = document.createElement("span");
      probe.style.cssText = "color:CanvasText;background:Canvas";
      document.body.append(probe);
      const outer = getComputedStyle(probe), inner = getComputedStyle(host);
      const cell = getComputedStyle(element.querySelector("th"));
      const result = { outer: outer.color, inner: inner.color, scheme: inner.colorScheme,
        outerScheme: getComputedStyle(document.documentElement).colorScheme,
        foreground: cell.color, background: cell.backgroundColor };
      probe.remove(); return result;
    });
    assert.equal(colors.inner, colors.outer);
    assert.equal(colors.scheme, colors.outerScheme);
    const gutter = await page.locator('.editor-cm-host .cm-gutters').first().evaluate(element => getComputedStyle(element).backgroundColor);
    const caret = await page.locator('.editor-cm-host .cm-cursor').first().evaluate(element => getComputedStyle(element).borderLeftColor);
    assert.equal(caret, colors.outer);
    const gutterChannel = Number(gutter.match(/[\d.]+/)[0]) * (gutter.startsWith("color(srgb") ? 255 : 1);
    assert.ok(colorScheme === "dark" ? gutterChannel < 80 : gutterChannel > 180, gutter);
    const luminance = color => {
      const channels = color.match(/[\d.]+/g).slice(0, 3).map(Number).map(value => {
        const channel = color.startsWith("color(srgb") ? value : value / 255;
        return channel <= .04045 ? channel / 12.92 : ((channel + .055) / 1.055) ** 2.4;
      });
      return channels[0] * .2126 + channels[1] * .7152 + channels[2] * .0722;
    };
    const a = luminance(colors.foreground), b = luminance(colors.background);
    assert.ok((Math.max(a, b) + .05) / (Math.min(a, b) + .05) >= 4.5, JSON.stringify(colors));
    await expect(table).toHaveAttribute("data-retained-theme-witness", "yes");
  }
  assert.equal(await readFile(join(project, "colors.md"), "utf8"), visualSource);
  console.log(hostOnly ? "Shared Linux host smoke passed." : "KDE workspace smoke passed.");
}

try {
  let page;
  if (hostOnly) {
    await until(() => port, "the workspace host");
    browser = await chromium.launch({ headless: true });
    page = await browser.newPage({ viewport: { width: 1100, height: 750 } });
    const url = new URL(`http://127.0.0.1:${port}/simple.html`);
    url.searchParams.set("path", file);
    await page.goto(url.href);
  } else {
    await until(() => fetch(`${debug}/json/version`, { signal: AbortSignal.timeout(1000) })
      .then(response => response.ok).catch(() => false), "Qt WebEngine");
    browser = await chromium.connectOverCDP(debug, { noDefaults: true });
    page = await until(() => browser.contexts().flatMap(context => context.pages())
      .find(candidate => new URL(candidate.url()).pathname === "/simple.html"), "the workspace window");
  }
  if (dotnetProfile) await verifyQtDotnetProfiler(page);
  else if (profileOnly) await verifyQtProfiler(page);
  else if (nativeRich) await verifyNativeRich(page);
  else if (nativeLines) await verifyNativeLines(page);
  else if (nativeSelection) await verifyNativeSelection(page);
  else if (nativeComments) await verifyNativeComments(page);
  else if (nativeRoom) await verifyNativeRoom(page);
  else if (nativeGrouped) await verifyKdeGroupedEditing(page);
  else if (nativeFences) await verifyNativeFenceCompletion(page);
  else if (nativeImports) await verifyNativeOrganizeImports(page);
  else if (nativeEditor) {
    await verifyNativeEditor(page);
    await verifyKdeGroupedEditing(page);
  } else await verifyBrowserEditor(page);
} finally {
  try {
    if (browser) await browser.close();
  } finally {
    app.stdin.end();
    if (!hostOnly) app.kill("SIGTERM");
    const exited = await Promise.race([stopped.then(() => true), delay(9000, false, { ref: false })]);
    if (!exited) {
      app.kill("SIGKILL");
      await stopped;
    }
    if (appLog) { appLog.end(); await once(appLog, "finish"); }
    if (!artifacts) await rm(temporary, { recursive: true, force: true });
  }
}
</ui:copy>

<ui:file path="scripts/test-simple-linux.mjs"><ui:paste select="#linux-simple-smoke"/></ui:file>

## Executed checks

The origin admission test and shared host smoke passed against the compiled
editor. The smoke opened the requested file, saved through the File menu,
preserved generated output, and ran a command in the real terminal.

Debian 13 arm64 linked the C++ window with Qt WebEngine 6.8.2 and KDE
Frameworks 6.13. Under Xvfb, the window opened a filename containing spaces,
a plus sign, a hash and Unicode, saved an edit, returned real PTY output, and
opened a second KDE window. These checks used a forwarded macOS engine.
A launcher fixture also exercised the native child-process readiness path.
The end-to-end Linux engine build, CMake install, Wayland, and native input
method acceptance remain open.

</ui:doc>
