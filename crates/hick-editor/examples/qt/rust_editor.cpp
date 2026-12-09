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
