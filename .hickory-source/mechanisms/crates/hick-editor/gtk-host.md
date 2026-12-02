<gtkhost:doc xmlns:gtkhost="http://www.hickorydocs.com/1.0">
# Mount the Rust buffer in GTK 4

For GTK application authors. Pack the returned widget into a window or
container and let GTK own its lifetime. The widget uses a native GtkTextView
for a bounded source window and a separate scrollbar for source rows.
GtkTextView supplies the input and selection behavior within that window.

## Map the visible window to source offsets

GTK iterators count Unicode scalars. Store a source UTF-16 boundary for
each iterator position. A CRLF pair occupies one visible position and a
supplementary character occupies one GTK position and two source units.
Use visible placeholders for a lone carriage return or embedded NUL.
The source remains accessible through the Rust snapshot with the bytes the
caller supplied. When a caret lands far inside one logical line, mount
some preceding text so revealing its end still supplies editing context.

<gtkhost:copy id="editor-gtk-interface">
#pragma once

#include "hick_editor.h"

#include <gtk/gtk.h>

#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace hick_editor::gtk4 {

// The floating widget owns its Rust buffer. Call on the GTK thread.
GtkWidget *create_editor(std::string_view utf8);
// Starts empty. Use one unique actor ID per replica and apply the room seed once.
GtkWidget *create_collaborative_editor(uint32_t actor);
enum class ReplicaUpdate { Refused, Unchanged, Applied, Busy };
using LocalReplicaUpdate = std::function<void(std::vector<uint8_t>)>;
bool editor_on_local_update(GtkWidget *editor, LocalReplicaUpdate callback);
bool editor_on_local_caret(GtkWidget *editor, LocalReplicaUpdate callback);
struct RelativeSelection {
    std::vector<uint8_t> anchor, caret;
    bool operator==(const RelativeSelection &) const = default;
};
using LocalSelectionUpdate = std::function<void(RelativeSelection)>;
bool editor_on_local_selection(GtkWidget *editor, LocalSelectionUpdate callback);
struct SourceSelection { size_t anchor, caret; };
bool editor_set_peer_selection(GtkWidget *editor, uint32_t actor, const RelativeSelection &selection, GdkRGBA color);
std::optional<SourceSelection> editor_peer_selection(GtkWidget *editor, uint32_t actor);
// An empty anchor removes the actor's caret.
bool editor_set_peer_caret(GtkWidget *editor, uint32_t actor, std::span<const uint8_t> anchor, GdkRGBA color);
std::optional<size_t> editor_peer_caret(GtkWidget *editor, uint32_t actor);
std::optional<std::vector<uint8_t>> editor_state_vector(GtkWidget *editor);
std::optional<uint32_t> editor_replica_actor(GtkWidget *editor);
bool editor_replica_idle(GtkWidget *editor);
bool editor_history_confirmed(GtkWidget *editor, std::span<const uint8_t> update);
std::optional<std::vector<uint8_t>> editor_update_since(GtkWidget *editor, std::span<const uint8_t> vector);
ReplicaUpdate editor_apply_update(GtkWidget *editor, std::span<const uint8_t> update);
GtkTextView *editor_text_view(GtkWidget *editor);
GtkAdjustment *editor_source_rows(GtkWidget *editor);
// UTF-16 columns for the visible oversized unwrapped row; range is zero otherwise.
GtkAdjustment *editor_source_columns(GtkWidget *editor);
// Read current source coordinates on the GTK thread outside native edit dispatch.
// Offscreen selection endpoints remain source positions; invalid/busy queries return nullopt.
std::optional<SourceSelection> editor_source_selection(GtkWidget *editor);
std::optional<size_t> editor_source_offset(GtkWidget *editor, int native_scalar_offset);
bool editor_reveal(GtkWidget *editor, size_t utf16);
void editor_open_find(GtkWidget *editor);
// GTK shapes and wraps the mounted source window in this mode.
void editor_set_native_wrap(GtkWidget *editor, GtkWrapMode mode);
// Keep lexical runs together while GTK chooses visual rows.
void editor_set_code_wrap(GtkWidget *editor, bool enabled);
// Balance complete mounted prose lines using native glyph advances; source stays literal.
void editor_set_prose_wrap(GtkWidget *editor, bool enabled);
// Capture on the GTK thread outside an active native edit; nullptr while busy.
// This independently retained source can be read on workers.
using SharedSource = std::shared_ptr<const HickEditorSnapshot>;
SharedSource editor_capture_source(GtkWidget *editor);
// Whole-source scalar coordinates with CRLF collapsed; independent of mounted text.
// GTK thread only: starts/coalesces background preparation and returns nullptr
// while unavailable or editing. Never scans source or waits for the index lock.
// Retained results remain readable; check projection_matches before using on a view.
using DocumentCoordinates = std::unique_ptr<HickEditorProjection, decltype(&hick_editor_projection_close)>;
DocumentCoordinates editor_capture_document_coordinates(GtkWidget *editor);
// GTK-thread notification after a current worker result is admitted. Registration
// never invokes synchronously; capture also handles an already-warm index.
// An empty callback unsubscribes. A callback may close the editor.
using DocumentCoordinatesReady = std::function<void()>;
void editor_on_document_coordinates(GtkWidget *editor, DocumentCoordinatesReady ready);
class ProseEndings;
// Worker-safe: sorted UTF-16 starts of model-classified soft LF, CRLF or CR endings.
// Invalid, duplicate or partial-CRLF positions return nullptr without changing a view.
std::shared_ptr<const ProseEndings> prepare_prose_endings(SharedSource source, std::vector<size_t> starts);
// GTK-thread admission is constant-time. False for stale source or an active native edit/IME.
// nullptr is refused; a valid empty classification clears folding.
// The document model owns classification and ordering of same-revision requests.
// True queues projection on the GTK loop; it does not mean native text changed yet.
// Existing readable text and its source mapping remain mounted until projection applies.
bool editor_set_prose_endings(GtkWidget *editor, std::shared_ptr<const ProseEndings> endings);
// False when this build has no Markdown support.
bool editor_enable_table_preview(GtkWidget *editor, bool enabled);
// Open the native preview beside the caret when its table index is ready.
bool editor_show_table_preview(GtkWidget *editor);
// Return an unparented widget or nullptr. Copy the TeX if the widget needs it later.
using EquationRenderer = std::function<GtkWidget *(std::string_view tex, bool inline_math)>;
bool editor_set_equation_renderer(GtkWidget *editor, EquationRenderer renderer);
bool editor_show_equation_preview(GtkWidget *editor);
// The helper and its local MathJax dependency are application resources.
EquationRenderer mathjax_renderer(std::string node, std::string helper);
// Borrowed until the next edit or widget destruction. Draft replica edits are private.
const HickEditorSnapshot *editor_snapshot(GtkWidget *editor);

}
</gtkhost:copy>

<gtkhost:copy id="editor-gtk-window">
#include "rust_editor.hpp"
#include <pango/pangocairo.h>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <map>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace hick_editor::gtk4 {
class ProseEndings {
public:
    SharedSource source;
    std::vector<size_t> starts;
    struct Paragraph { size_t start, end, first_line, last_line; };
    std::vector<Paragraph> paragraphs;
    ProseEndings(SharedSource source, std::vector<size_t> starts, std::vector<Paragraph> paragraphs)
        : source(std::move(source)), starts(std::move(starts)), paragraphs(std::move(paragraphs)) {}
    const Paragraph *at(size_t offset) const {
        const auto after = std::upper_bound(paragraphs.begin(), paragraphs.end(), offset,
            [](size_t at, const Paragraph &paragraph) { return at < paragraph.start; });
        if (after == paragraphs.begin()) return nullptr;
        const auto &paragraph = *std::prev(after);
        return offset < paragraph.end ? &paragraph : nullptr;
    }
};
namespace {

constexpr size_t window_rows = 192;
constexpr size_t overscan_rows = 24;
constexpr size_t window_units = 32768;
constexpr size_t initial_units = 24576;
constexpr char owner_key[] = "hick-editor-gtk";

const uint8_t *bytes(std::string_view value) {
    return reinterpret_cast<const uint8_t *>(value.data());
}

size_t utf16_units(std::string_view text) {
    size_t count = 0;
    for (size_t index = 0; index < text.size();) {
        const auto *at = text.data() + index;
        count += g_utf8_get_char(at) > 0xffff ? 2 : 1;
        index += g_utf8_next_char(at) - at;
    }
    return count;
}

std::optional<std::string> read(const HickEditorSnapshot *snapshot, size_t start, size_t end) {
    HickEditorRange range;
    if (hick_editor_utf8_range(snapshot, start, end, &range) != HICK_EDITOR_OK)
        return std::nullopt;
    std::string result(range.end - range.start, '\0');
    if (hick_editor_read_utf8(snapshot, range.start, range.end,
                              reinterpret_cast<uint8_t *>(result.data()), result.size()) != HICK_EDITOR_OK)
        return std::nullopt;
    return result;
}

struct Projection {
    std::string text;
    std::vector<size_t> boundaries;
    bool folded = false;

    explicit Projection(size_t start) : boundaries{start} {}

    void append(std::string_view source, std::span<const size_t> soft = {}) {
        for (size_t index = 0; index < source.size();) {
            const char *begin = source.data() + index;
            const auto scalar = g_utf8_get_char(begin);
            auto length = static_cast<size_t>(g_utf8_next_char(begin) - begin);
            size_t units = scalar > 0xffff ? 2 : 1;
            const bool join = (scalar == '\r' || scalar == '\n')
                && std::binary_search(soft.begin(), soft.end(), boundaries.back());
            if (join) {
                if (scalar == '\r' && index + 1 < source.size() && source[index + 1] == '\n') length = units = 2;
                text += ' ';
                folded = true;
            } else if (scalar == '\r' && index + 1 < source.size() && source[index + 1] == '\n') {
                length = units = 2;
                text += '\n';
            } else if (scalar == '\r') {
                text += "␍";
            } else if (scalar == 0) {
                text += "␀";
            } else {
                text.append(source.substr(index, length));
            }
            boundaries.push_back(boundaries.back() + units);
            index += length;
        }
    }
};

</gtkhost:copy>

## Retain native marks when a source window changes

A remote edit can change text beside a selected emoji. Replacing the entire
GtkTextBuffer first deletes that selection and releases primary-selection
ownership, even if the new view immediately selects the same source again.
Keep the unchanged prefix and suffix in place and replace only the changed
middle. GTK's marks then follow edits outside the selection naturally. The
window is bounded, so this comparison never scans the complete source rope.
Cut both edges at UTF-8 scalar boundaries before converting them to GTK offsets.

A reconnect can deliver edits to both ends in one packet. One common-prefix/
suffix replacement would delete the unchanged selected middle, release PRIMARY,
and later collapse the restored selection. When both logical selection endpoints
map into the new projection and the selected bytes are unchanged, preserve that
native island. Patch its right and left surroundings separately, trimming each
at scalar boundaries. Right-first order leaves the old left offsets valid.
The final mapped selection remains authoritative; this fast path changes only
how exact projected bytes enter GTK, not the source or Yrs transaction.

A disjoint viewport may have no selected byte island in common. When the new
clipped selection is non-empty, insert the next bounded window before the old
text, select its projected range, then delete the old tail. A native selection
stays non-empty throughout, so GTK retains the same PRIMARY provider rather than
releasing it and asynchronously collapsing a later restored range. Installing
still suppresses authored edits; the temporary text is at most two bounded
windows. A wholly off-screen source range may project to an empty highlight and
continues to use the ordinary replacement path. External ownership changes keep
GTK's normal selection behavior.

<gtkhost:copy id="editor-gtk-native-text">
void patch_native_text(GtkTextBuffer *buffer, std::string_view prior, std::string_view next, int base) {
    if (prior == next) return;
    size_t prefix = 0;
    while (prefix < std::min(prior.size(), next.size()) && prior[prefix] == next[prefix]) ++prefix;
    const auto continuation = [](char byte) { return (static_cast<unsigned char>(byte) & 0xc0) == 0x80; };
    while (prefix && ((prefix < prior.size() && continuation(prior[prefix])) ||
                      (prefix < next.size() && continuation(next[prefix])))) --prefix;
    size_t suffix = 0;
    while (suffix < std::min(prior.size(), next.size()) - prefix &&
           prior[prior.size() - suffix - 1] == next[next.size() - suffix - 1]) ++suffix;
    while (suffix && continuation(prior[prior.size() - suffix])) --suffix;
    GtkTextIter first, last;
    gtk_text_buffer_get_iter_at_offset(buffer, &first, base + g_utf8_strlen(prior.data(), prefix));
    gtk_text_buffer_get_iter_at_offset(buffer, &last, base + g_utf8_strlen(prior.data(), prior.size() - suffix));
    if (!gtk_text_iter_equal(&first, &last)) gtk_text_buffer_delete(buffer, &first, &last);
    const auto inserted = next.substr(prefix, next.size() - prefix - suffix);
    if (!inserted.empty()) gtk_text_buffer_insert(buffer, &first, inserted.data(), static_cast<int>(inserted.size()));
}

void install_native_text(GtkTextBuffer *buffer, std::string_view next,
                         std::optional<std::pair<int, int>> preserved = std::nullopt) {
    GtkTextIter first, last;
    gtk_text_buffer_get_bounds(buffer, &first, &last);
    const std::unique_ptr<char, decltype(&g_free)> owned(
        gtk_text_buffer_get_text(buffer, &first, &last, TRUE), g_free);
    const std::string_view prior(owned.get());
    if (prior == next) return;
    if (preserved && gtk_text_buffer_get_selection_bounds(buffer, &first, &last)) {
        const auto old_first = gtk_text_iter_get_offset(&first), old_last = gtk_text_iter_get_offset(&last);
        const auto start = g_utf8_offset_to_pointer(prior.data(), old_first) - prior.data();
        const auto end = g_utf8_offset_to_pointer(prior.data(), old_last) - prior.data();
        const auto next_start = g_utf8_offset_to_pointer(next.data(), preserved->first) - next.data();
        const auto next_end = g_utf8_offset_to_pointer(next.data(), preserved->second) - next.data();
        if (end > start && prior.substr(start, end - start) == next.substr(next_start, next_end - next_start)) {
            // Patch right first so the old left offsets still refer to the same
            // selected island. Never delete it merely because both ends changed.
            patch_native_text(buffer, prior.substr(end), next.substr(next_end), old_last);
            patch_native_text(buffer, prior.substr(0, start), next.substr(0, next_start), 0);
            return;
        }
        // Transfer the native selection before removing a disjoint old window.
        // Keeping it non-empty retains GTK's PRIMARY provider through this rebase.
        gtk_text_buffer_get_start_iter(buffer, &first);
        gtk_text_buffer_insert(buffer, &first, next.data(), static_cast<int>(next.size()));
        gtk_text_buffer_get_iter_at_offset(buffer, &first, preserved->first);
        gtk_text_buffer_get_iter_at_offset(buffer, &last, preserved->second);
        gtk_text_buffer_select_range(buffer, &last, &first);
        gtk_text_buffer_get_iter_at_offset(buffer, &first, g_utf8_strlen(next.data(), next.size()));
        gtk_text_buffer_get_end_iter(buffer, &last);
        gtk_text_buffer_delete(buffer, &first, &last);
        return;
    }
    patch_native_text(buffer, prior, next, 0);
}

</gtkhost:copy>

The editor retains the authoritative snapshot and projects source endpoints into
that native window. While installing text, ignore native change notifications
so a display update cannot become another authored edit. If GTK's marks already
match the projected selection, leave them untouched and retain their ownership.

When a classified paragraph fits the native budget, expand the requested window
to include it without discarding the earlier context already chosen for scrolling.
Use the earlier of the context's first row and the paragraph's first row. In the
focused fixture, visible source row 189 needs the earlier context around row 165.
Replacing
that context with the current paragraph would make backward dragging reload the
same paragraph each time it reaches the mounted head; the source caret could
never cross into earlier text. Keep the byte budget authoritative while retaining
both the requested paragraph and available earlier context.

Whole-document refresh must preserve the native selection through the final
mark assignment as well as through text replacement. Set the final clipped
insert/bound marks directly to buffer start/end before restoring Select All.
An intermediate collapsed caret releases PRIMARY; its asynchronous release can
then clear the newly restored selection and publish a false peer caret. The
live composition-room check below waits through subsequent event-loop turns
and compares source selection with the remote actor's presence.

At source EOF, align the caret's bottom with the viewport bottom explicitly.
Top alignment instead clamps to the native content limit, which can lie one
pixel below the caret when fallback-font line metrics exceed that caret's
height. Stock GTK's explicit tail reveal then differs by one pixel throughout
the viewport. Keep top alignment for other requested positions; an existing
reading checkpoint still restores its own viewport afterward. The focused
`--eof-alignment-only` replay below compares actual native glyph rectangles and
source mapping independently of whole-document accessible-text support.

<gtkhost:copy id="editor-gtk-editor">
using Selection = SourceSelection;

using Snapshot = std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)>;
using CodeIndex = std::unique_ptr<HickEditorCodeWrapIndex, decltype(&hick_editor_code_wrap_index_close)>;

struct CodeWrapRequest {
    Snapshot source;
    GWeakRef view;
    CodeWrapRequest(GtkTextView *widget, Snapshot revision) : source(std::move(revision)) {
        g_weak_ref_init(&view, G_OBJECT(widget));
    }
    ~CodeWrapRequest() { g_weak_ref_clear(&view); }
};

enum class FindMode { Next, Previous, ReplaceAll };

struct FindRequest {
    Snapshot source;
    GWeakRef view;
    size_t selection_version;
    Selection selection;
    std::string query, replacement;
    bool match_case;
    FindMode mode;

    FindRequest(GtkTextView *widget, Snapshot revision, size_t version, Selection selected,
                std::string query, std::string replacement, bool match_case, FindMode mode)
        : source(std::move(revision)), selection_version(version), selection(selected),
          query(std::move(query)), replacement(std::move(replacement)), match_case(match_case), mode(mode) {
        g_weak_ref_init(&view, G_OBJECT(widget));
    }
    ~FindRequest() { g_weak_ref_clear(&view); }
};

constexpr size_t find_limit = 10'000;

struct FindResult {
    std::vector<HickEditorRange> matches;
    bool excess = false;
};

struct Viewport {
    int inset;
    double horizontal;
    bool display_row = false;
    std::optional<size_t> source_column;
    bool reveal_caret = false;
};

struct Checkpoint {
    Snapshot source;
    Selection selection;
    std::optional<size_t> whole_selection_row;
    std::optional<std::pair<size_t, Viewport>> reading;
};

struct Action {
    Checkpoint before;
    Checkpoint after;
};


#if GTK_CHECK_VERSION(4, 22, 0)
struct AccessibleSemanticIndex;
struct AccessibleRowIndex;
#endif
class Editor {
public:
    explicit Editor(std::string_view text)
        : source(hick_editor_open(bytes(text), text.size()), hick_editor_close),
          snapshot(source ? hick_editor_snapshot(source.get()) : nullptr, hick_editor_release) {}

    ~Editor() {
#if GTK_CHECK_VERSION(4, 22, 0)
        cancel_accessible_logical("owner-closed");
#endif
        if (primary_clipboard && view && gtk_widget_get_realized(GTK_WIDGET(view)))
            gtk_text_buffer_add_selection_clipboard(buffer, primary_clipboard);
        release_primary();
        release_ime();
        if (find_job)
            g_cancellable_cancel(find_job.get());
        release_presence();
        release_updates();
        release_rich();
        if (scroll_idle)
            g_source_remove(scroll_idle);
        if (vertical) {
            g_signal_handlers_disconnect_by_data(vertical, this);
            g_object_unref(vertical);
        }
        if (buffer) {
            g_signal_handlers_disconnect_by_data(buffer, this);
            g_object_unref(buffer);
        }
        if (rows) {
            g_signal_handlers_disconnect_by_data(rows, this);
            g_object_unref(rows);
        }
        if (native_horizontal) {
            g_signal_handlers_disconnect_by_data(native_horizontal, this);
            g_object_unref(native_horizontal);
        }
        if (columns) {
            g_signal_handlers_disconnect_by_data(columns, this);
            g_object_unref(columns);
        }
        if (view) {
            g_signal_handlers_disconnect_by_data(view, this);
            g_object_set_data(G_OBJECT(view), owner_key, nullptr);
            g_object_unref(view);
        }
    }

    bool show(size_t target_row, std::optional<size_t> caret = std::nullopt,
              std::optional<size_t> anchor = std::nullopt, bool select_document = false,
              std::optional<Viewport> viewport = std::nullopt,
              std::optional<Selection> retained = std::nullopt,
              std::optional<size_t> slice_start = std::nullopt) {
        cancel_prose_scroll();
        const auto count = hick_editor_line_count(snapshot.get());
        if (target_row >= count)
            return false;
        auto first = target_row > overscan_rows ? target_row - overscan_rows : 0;
        auto last = first + std::min(window_rows, count - first) - 1;
        HickEditorRange requested{};
        if (hick_editor_line_utf16(snapshot.get(), target_row, &requested) != HICK_EDITOR_OK) return false;
        const bool wide = gtk_text_view_get_wrap_mode(view) == GTK_WRAP_NONE && requested.end - requested.start > initial_units;
        if (wide) { first = target_row; last = first + std::min(window_rows, count - first) - 1; }
        const auto budget = wide ? horizontal_budget() : initial_units;
        if (prose_wrap && prose_current()) {
            if (const auto *paragraph = prose_endings->at(requested.start);
                paragraph && paragraph->end - paragraph->start <= initial_units) {
                first = std::min(first, paragraph->first_line);
                last = std::max(last, paragraph->last_line);
            }
        }
        HickEditorRange low, high;
        if (hick_editor_line_utf16(snapshot.get(), first, &low) != HICK_EDITOR_OK ||
            hick_editor_line_utf16(snapshot.get(), last, &high) != HICK_EDITOR_OK)
            return false;
        size_t start = slice_start.value_or(low.start);
        if (!slice_start && caret && *caret - std::min(*caret, start) >= budget)
            start = *caret - budget / 2;
        if (start < low.start || start > high.end)
            return false;
        if (start != low.start) {
            HickEditorRange scalar;
            if (hick_editor_utf8_range(snapshot.get(), start, start, &scalar) != HICK_EDITOR_OK ||
                (read(snapshot.get(), start, start + 1) == "\n" &&
                 read(snapshot.get(), start - 1, start) == "\r"))
                ++start;
        }
        auto end = start + std::min(budget, high.end - start);
        auto slice = read(snapshot.get(), start, end);
        if (!slice && end > start)
            slice = read(snapshot.get(), start, --end);
        if (!slice)
            return false;
        if (!slice->empty() && slice->back() == '\r' &&
            read(snapshot.get(), end, end + 1) == "\n")
            slice->pop_back();

        Projection next(start);
        next.append(*slice, prose_wrap && prose_current() ? std::span<const size_t>(prose_endings->starts) : std::span<const size_t>{});
        HickEditorRange target;
        if (hick_editor_line_utf16(snapshot.get(), target_row, &target) != HICK_EDITOR_OK)
            return false;
        if (!caret && target.start > next.boundaries.back())
            return show(target_row, target.start, std::nullopt, select_document, viewport, retained);
        const auto position = caret.value_or(target.start);
        const auto point = std::lower_bound(next.boundaries.begin(), next.boundaries.end(), position);
        if (caret && (point == next.boundaries.end() || *point != position))
            return false;
        const auto display = point == next.boundaries.end() ? next.boundaries.size() - 1
                                                           : point - next.boundaries.begin();
        const auto keep = viewport && !select_document ? std::optional{retained.value_or(selection())}
                                                       : std::nullopt;
        close_rich_preview();
        installing = true;
        positioning = true;
        queued_viewport = viewport;
        ++selection_version;
        const bool changed_paragraphs = projected_soft != next.folded;
        boundaries = std::move(next.boundaries);
        projected_soft = next.folded;
        projection_dirty = false;
        std::optional<std::pair<int, int>> preserved;
        const auto selected = keep.value_or(Selection{anchor.value_or(position), position});
        if (select_document && boundaries.size() > 1) {
            preserved = std::pair{0, static_cast<int>(boundaries.size() - 1)};
        } else if (selected.anchor != selected.caret) {
            const auto a = std::lower_bound(boundaries.begin(), boundaries.end(), selected.anchor);
            const auto c = std::lower_bound(boundaries.begin(), boundaries.end(), selected.caret);
            const auto clipped_a = std::min(a, boundaries.end() - 1) - boundaries.begin();
            const auto clipped_c = std::min(c, boundaries.end() - 1) - boundaries.begin();
            if (clipped_a != clipped_c)
                preserved = std::minmax(static_cast<int>(clipped_a), static_cast<int>(clipped_c));
        }
        install_native_text(buffer, next.text, preserved);
        wrap_dirty = code_wrap || prose_wrap;
        GtkTextIter iter;
        gtk_text_buffer_get_iter_at_offset(buffer, &iter, static_cast<int>(display));
        gtk_text_buffer_move_mark(buffer, reveal_mark, &iter);
        auto bound = iter;
        auto insert = iter;
        parked.reset();
        const auto project = [&](size_t offset, GtkTextIter &mark) {
            const auto found = std::lower_bound(boundaries.begin(), boundaries.end(), offset);
            gtk_text_buffer_get_iter_at_offset(buffer, &mark,
                static_cast<int>(std::min(found, boundaries.end() - 1) - boundaries.begin()));
            return found != boundaries.end() && *found == offset;
        };
        if (select_document) {
            // Keep the final clipped selection nonempty throughout reinstallation.
            // Collapsing it before select_all releases PRIMARY asynchronously;
            // that old release can later clear the newly restored selection.
            gtk_text_buffer_get_bounds(buffer, &insert, &bound);
        } else if (keep) {
            const bool anchor_mounted = project(keep->anchor, bound);
            const bool caret_mounted = project(keep->caret, insert);
            if (!anchor_mounted || !caret_mounted)
                parked = keep;
        } else if (anchor) {
            if (!project(*anchor, bound))
                parked = Selection{*anchor, position};
        }
        GtkTextIter current_insert, current_bound;
        gtk_text_buffer_get_iter_at_mark(buffer, &current_insert, gtk_text_buffer_get_insert(buffer));
        gtk_text_buffer_get_iter_at_mark(buffer, &current_bound, gtk_text_buffer_get_selection_bound(buffer));
        if (!gtk_text_iter_equal(&insert, &current_insert) || !gtk_text_iter_equal(&bound, &current_bound))
            gtk_text_buffer_select_range(buffer, &insert, &bound);
        whole_selection = false;
        if (select_document)
            select_all();
        if (viewport && changed_paragraphs) {
            prose_scroll_source = retain_source();
            prose_scroll_pending = true;
        }
        gtk_text_view_scroll_to_mark(view, reveal_mark, 0, TRUE, 0, position == hick_editor_utf16_length(snapshot.get()) ? 1 : 0);
        gtk_adjustment_configure(rows, target_row, 0, count, 1, 24, 1);
        const auto column = configure_horizontal(target_row, viewport ? std::nullopt : std::optional(position));
        if (column && !viewport) queued_viewport = Viewport{0, 0, false, *column};
        if (!viewport) {
            horizontal_reference.reset();
            if (column && *column == requested.start) {
                remember_horizontal_head();
            }
        }
        // Complete and retire this pointer viewport before later native motion.
        finish_pointer_viewport();
        installing = false;
        schedule_scroll();
        refresh_peer_highlights();
        schedule_primary();
        schedule_presence();
        update_find_actions();
        accessibility_changed();
        return true;
    }

    std::unique_ptr<HickEditorBuffer, decltype(&hick_editor_close)> source;
    Snapshot snapshot;
    GtkWidget *root = nullptr;
    GtkTextView *view = nullptr;
    GtkTextBuffer *buffer = nullptr;
    GtkTextMark *reveal_mark = nullptr;
    GtkAdjustment *rows = nullptr;
    GtkAdjustment *vertical = nullptr;
    GtkAdjustment *columns = nullptr, *native_horizontal = nullptr;
    GtkWidget *horizontal_bar = nullptr, *scroller = nullptr;
    std::optional<size_t> horizontal_row, deferred_column;
    Snapshot horizontal_reference{nullptr, hick_editor_release};
    double horizontal_travel = 0, previous_horizontal = 0;
    size_t horizontal_page() const;
    size_t horizontal_budget() const { return std::min(initial_units, std::max(size_t(512), horizontal_page() * 4)); }
    std::optional<size_t> configure_horizontal(size_t row, std::optional<size_t> caret = std::nullopt);
    void pan_horizontal(size_t column, double inset = 0);
    void mirror_horizontal();
    void remember_horizontal_head();
    std::vector<size_t> boundaries;
    bool installing = false;
    bool whole_selection = false, primary_selecting = false;
    GdkClipboard *primary_clipboard = nullptr;
    GdkContentProvider *primary_content = nullptr;
    guint primary_idle = 0;
    bool primary_changing = false;
    void schedule_primary();
    void publish_primary();
    void release_primary();
    std::optional<Selection> parked;
    size_t selection_version = 0;
    guint scroll_idle = 0;
    bool positioning = false;
    int allocated_width = 0;
    double previous_scroll = 0;
    std::optional<Viewport> queued_viewport;
    std::optional<std::pair<size_t, Viewport>> pointer_reading;
    Snapshot pointer_reading_source{nullptr, hick_editor_release};
    bool pointer_extent_pending = false;
    std::optional<size_t> deferred_source_row;
    struct WrapMode { GtkWrapMode native; bool code, prose; };
    std::optional<WrapMode> deferred_wrap;
    bool code_wrap = false, prose_wrap = false, wrap_dirty = false, code_wrap_pending = false;
    Snapshot code_source{nullptr, hick_editor_release};
    CodeIndex code_index{nullptr, hick_editor_code_wrap_index_close};
    GtkTextTag *code_tags[2]{nullptr, nullptr};
    GtkTextTag *prose_tag = nullptr;
    std::shared_ptr<const ProseEndings> prose_endings;
    bool projected_soft = false, projection_dirty = false;
    Snapshot prose_scroll_source{nullptr, hick_editor_release};
    bool prose_scroll_pending = false;
    std::pair<size_t, Viewport> reading_position() const;
    void cancel_prose_scroll();
    bool prose_current() const;
    bool set_prose_endings(std::shared_ptr<const ProseEndings> endings);
    bool reproject_prose();
    void retire_prose();

    void mount(GtkWidget *root);
    void open_find();
    void close_find();
    void stop_find();
    void run_find(FindMode mode);
    void finish_find(FindRequest &request, FindResult result);
    void replace_current_match();
    bool replace_matches(const HickEditorSnapshot *base, std::span<const HickEditorRange> matches, std::string_view text);
    bool search_ready() const;
    bool can_replace_match() const;
    void update_find_actions();
    void mount_find(GtkOverlay *overlay);
    GtkWidget *find_panel = nullptr;
    GtkEntry *find_query = nullptr, *find_replacement = nullptr;
    GtkCheckButton *find_case = nullptr;
    GtkLabel *find_status = nullptr;
    GtkWidget *find_replace = nullptr, *find_replace_all = nullptr;
    std::unique_ptr<GCancellable, decltype(&g_object_unref)> find_job{nullptr, g_object_unref};
    Snapshot find_source{nullptr, hick_editor_release};
    std::optional<HickEditorRange> find_match;
    void set_native_wrap(GtkWrapMode mode, bool code = false, bool prose = false);
    void prepare_code_wrap();
    void refresh_wrap();
    void refresh_prose_wrap();
    bool remember_reading_position();
    bool enable_tables(bool enabled);
    bool show_table_preview(std::optional<HickEditorRange> upgrade = std::nullopt);
    bool set_equation_renderer(EquationRenderer renderer);
    bool show_equation_preview();
    void close_rich_preview();
    void release_rich();
    void rich_changed();
#ifdef HICK_EDITOR_GTK_MARKDOWN
    void schedule_rich(guint delay = 90);
    void index_rich(bool opening);
    std::optional<GdkRectangle> preview_anchor() const;
    void open_preview(GtkWidget *content, const GdkRectangle &anchor, bool equation);
    bool tables_enabled = false;
    EquationRenderer equation_renderer;
    size_t equation_renderer_version = 0;
    bool rich_opening_worker = false;
    bool rich_exact_worker = false;
    bool rich_needs_opening = true;
    guint rich_timer = 0;
    GtkWidget *rich_popover = nullptr;
    bool preview_is_equation = false;
    bool rich_index_includes_math = false;
    bool rich_index_opening = false;
    std::optional<HickEditorRange> opening_table_rows;
    std::unique_ptr<HickEditorTableIndex, decltype(&hick_editor_table_index_close)>
        rich_index{nullptr, hick_editor_table_index_close};
#endif
    Viewport viewport(int inset = 0) const;
    void clear_pointer_reading();
    void remember_pointer_reading();
    void restore_pointer_extent();
    void before_pointer_input();
    void validate_pointer_layout();
    bool finish_pointer_viewport();
    void apply_viewport(const Viewport &position);
    void schedule_scroll();
    void synchronize_scroll();
    bool scroll_wrapped_slice(bool down, const GdkRectangle &visible);
    void scroll_to_source_row(size_t row);
    Selection selection() const;
    void select_all();
    void clipboard(bool cut);
    void paste();
    bool insert_oversized(std::string_view text);
    std::optional<std::string> native_input(size_t start, std::string_view text) const;
    void replace_selection(std::string_view text);
    bool replace_range(const HickEditorSnapshot *base, size_t first, size_t last, std::string_view text,
                       std::optional<size_t> anchor_after = std::nullopt);
    bool replace_source(const HickEditorSnapshot *base, size_t first, size_t last, std::string_view text);
    bool stage_native_edit(size_t first, size_t last, std::string_view text, size_t inserted_units);
    struct Draft { size_t first, old_end, new_end; };
    std::optional<Draft> plain_draft;
    bool finish_plain_action(const Checkpoint &before, bool failed);
    Snapshot retain_source() const;
    const HickEditorSnapshot *published_snapshot() const;
    DocumentCoordinates document_coordinates{nullptr, hick_editor_projection_close};
    bool document_coordinates_pending = false;
    DocumentCoordinatesReady document_coordinates_ready;
    void prepare_document_coordinates();
    void accessibility_changed();
#if GTK_CHECK_VERSION(4, 22, 0)
    bool accessible_active = false, accessible_diff_pending = false;
    std::shared_ptr<const AccessibleSemanticIndex> accessible_semantics;
    std::shared_ptr<const AccessibleRowIndex> accessible_rows;
    bool accessible_rows_pending = false, accessible_logical_pending = false;
    std::shared_ptr<std::atomic_bool> accessible_logical_cancel;
    std::shared_ptr<const AccessibleSemanticIndex> accessible_logical_index;
    void cancel_accessible_logical(const char *reason);
    void prepare_accessible_logical();
    GBytes *accessible_semantic_contents(HickEditorRange line, size_t offset,
        GtkAccessibleTextGranularity granularity, unsigned *first, unsigned *last);
    Snapshot accessible_announced_source{nullptr, hick_editor_release};
    struct AccessiblePayload { unsigned first, last; std::string text; };
    std::optional<AccessiblePayload> accessible_payload;
    Selection accessible_last{};
    HickEditorProjection *accessible_projection() {
        if (!accessible_active) {
            accessible_active = true;
            gtk_accessible_update_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, TRUE, -1);
        }
        accessibility_changed();
        return !document_coordinates_pending && document_coordinates
            && hick_editor_projection_matches(document_coordinates.get(), published_snapshot()) ? document_coordinates.get() : nullptr;
    }
    std::optional<size_t> accessible_source(size_t offset) {
        auto *index = accessible_projection();
        if (!offset) return 0;
        size_t source;
        return hick_editor_projection_to_utf16(index, offset, &source) == HICK_EDITOR_OK
            ? std::optional<size_t>{source} : std::nullopt;
    }
    std::optional<size_t> accessible_position(size_t source) {
        auto *index = accessible_projection();
        if (!source) return 0;
        size_t offset;
        return hick_editor_projection_from_utf16(index, source, &offset) == HICK_EDITOR_OK
            ? std::optional<size_t>{offset} : std::nullopt;
    }
    Selection accessible_selection() {
        if (!installing && !pending && !grouping && !ime_checkpoint) accessible_last = selection();
        return ime_checkpoint ? ime_checkpoint->selection : accessible_last;
    }
#endif
    bool is_collaborative() const;
    bool open_replica(uint32_t actor);
    std::optional<uint32_t> actor_id() const;
    bool replica_idle() const;
    bool history_confirmed(std::span<const uint8_t> update) const;
    bool on_local_update(LocalReplicaUpdate callback);
    bool on_local_caret(LocalReplicaUpdate callback);
    bool on_local_selection(LocalSelectionUpdate callback);
    bool set_peer_selection(uint32_t actor, const RelativeSelection &selection, GdkRGBA color);
    std::optional<SourceSelection> peer_selection(uint32_t actor) const;
    bool set_peer_caret(uint32_t actor, std::span<const uint8_t> anchor, GdkRGBA color);
    std::optional<size_t> peer_caret(uint32_t actor) const;
    void schedule_presence();
    void release_presence();
    void refresh_peer_highlights();
    void release_updates();
    std::optional<std::vector<uint8_t>> state_vector() const;
    std::optional<std::vector<uint8_t>> update_since(std::span<const uint8_t> vector) const;
    ReplicaUpdate apply_update(std::span<const uint8_t> update);
    void finish_replica_action(const Checkpoint &before, bool failed);
    bool can_replay_replica(bool backward) const;
    void replay_replica(bool backward);
#ifdef HICK_EDITOR_GTK_COLLABORATION
    ReplicaUpdate update_replica(const std::function<ReplicaUpdate()> &change);
    void queue_local_update(const HickEditorBlob *blob);
    void refresh_peer_carets();
    void snapshot_peer_carets(GtkSnapshot *layer);
    struct PeerCaret {
        RelativeSelection position;
        GdkRGBA color;
        std::optional<size_t> caret, anchor;
        GtkTextTag *highlight = nullptr;
    };
    void resolve_peer_caret(PeerCaret &peer) const;
    void refresh_peer_highlight(PeerCaret &peer);
    std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)>
        replica{nullptr, hick_editor_replica_close};
    std::optional<Draft> draft;
    LocalReplicaUpdate local_update;
    std::deque<std::vector<uint8_t>> pending_updates;
    guint update_idle = 0;
    uint32_t replica_actor = 0;
    struct CompositionSelection { RelativeSelection before, after; };
    std::map<uint64_t, CompositionSelection> composition_selections;
    std::optional<RelativeSelection> relative_selection(const HickEditorSnapshot* base, Selection selected) const;
    std::map<uint32_t, PeerCaret> peers;
    LocalReplicaUpdate local_caret;
    std::vector<uint8_t> sent_caret;
    LocalSelectionUpdate local_selection;
    std::optional<RelativeSelection> sent_selection;
    guint presence_idle = 0;
#endif
    bool replace(int first, int end, std::string_view text);
    bool restore(const Checkpoint &checkpoint);
    bool show_checkpoint(const Checkpoint &checkpoint);
    void replay(bool backward);
    void update_history_actions();
    Checkpoint checkpoint() const;
    void finish_action();

    std::optional<Checkpoint> pending;
    std::deque<Action> history;
    size_t history_cursor = 0;
    bool grouping = false;
    bool refused = false;
    bool preediting = false;
    GtkIMContext* ime_context = nullptr; // Borrowed from GtkTextView's controller.
    std::vector<std::pair<guint, gulong>> ime_hooks;
    std::optional<Checkpoint> ime_checkpoint;
    guint ime_idle = 0;
    bool ime_committing = false;
    std::string ime_candidate;
    void attach_ime();
    void release_ime();
    void begin_ime();
    void finish_ime(const char* candidate);
};
</gtkhost:copy>

## Keep GTK edits on the exact source revision

The GtkTextBuffer emits insertion and deletion signals before its default
handlers change the view. Translate their exact intervals and update the Rust
buffer first. Stop the GTK signal if Rust rejects the edit. This preserves
the intended offset even when neighboring characters are identical. The
projection stays mounted between edits, so typing retains GTK's cursor and
scroll position.
The window reserves space for typing. Reject edits that exceed that space
or join a visible lone CR to another line's LF across the edit boundary.
Pointer-driven selection across windows requires further host work.

## Prepare whole-source coordinates without blocking readable text

An accessibility client needs positions beyond the mounted native slice. Reuse
Rust's immutable CRLF coordinate index, but never build it inside a GTK getter.
The public capture returns unavailable immediately on a cold cache, coalesces
one worker per editor, and retains an admitted index for subsequent captures.
Parsing, wrapping, selection and native text installation do not wait for it.
The public API and the GTK 4.22+ GtkAccessibleText bridge share this coordinate capability.

The worker owns its immutable source and only a weak native view. On the GTK
thread, resolve the current owner and require exact published revision identity
before attaching. A stale completion requests the latest revision instead;
closing or detaching the owner discards it. Captures during an unfinished native
action or IME refuse rather than mixing private drafts with published positions.
A retained old index remains usable for its own source, never for a newer view.

Embedders can subscribe to current-result admission instead of polling a cold
getter. Registration starts preparation but never invokes the subscriber inline;
a caller still captures immediately to handle an already-warm index. Repeated
requests share one in-flight worker, and obsolete completions do not notify.
Copy the callback before invoking it because a subscriber may close the editor;
then touch only the independently retained native view, not its destroyed owner.
Clearing the subscriber prevents later completion notifications. Internal native
accessibility processing runs before the public subscriber, so replacing that
subscriber does not disable source announcements.
While this editor's worker is pending, keep captures unavailable even if the
worker has already warmed Rust's shared cache: readiness follows GTK admission,
so a caller cannot observe ready state before the completion/subscriber boundary.

<gtkhost:copy id="editor-gtk-document-coordinates">
struct DocumentCoordinateRequest {
    Snapshot source;
    GWeakRef view;
    DocumentCoordinateRequest(Snapshot captured, GtkTextView *widget) : source(std::move(captured)) {
        g_weak_ref_init(&view, G_OBJECT(widget));
    }
    ~DocumentCoordinateRequest() { g_weak_ref_clear(&view); }
};

void Editor::prepare_document_coordinates() {
    if (document_coordinates_pending || grouping || pending || installing || ime_checkpoint) return;
    if (document_coordinates && hick_editor_projection_matches(document_coordinates.get(), published_snapshot())) return;
    document_coordinates_pending = true;
    auto *task = g_task_new(nullptr, nullptr, +[](GObject *, GAsyncResult *result, gpointer) {
        auto *task = G_TASK(result);
        auto &request = *static_cast<DocumentCoordinateRequest *>(g_task_get_task_data(task));
        DocumentCoordinates index(static_cast<HickEditorProjection *>(g_task_propagate_pointer(task, nullptr)), hick_editor_projection_close);
        auto *widget = g_weak_ref_get(&request.view);
        if (!widget) return;
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (editor) {
            editor->document_coordinates_pending = false;
            if (index && hick_editor_snapshot_matches(request.source.get(), editor->published_snapshot())) {
                editor->document_coordinates = std::move(index);
                editor->accessibility_changed();
                // The subscriber may destroy the owner. Retain the callable and
                // never access editor again after invoking it.
                auto ready = editor->document_coordinates_ready;
                if (ready) ready();
            } else if (index) editor->prepare_document_coordinates();
        }
        g_object_unref(widget);
    }, nullptr);
    Snapshot captured(hick_editor_preview_replace(published_snapshot(), 0, 0, nullptr, 0), hick_editor_release);
    g_task_set_task_data(task, new DocumentCoordinateRequest(std::move(captured), view),
        +[](gpointer data) { delete static_cast<DocumentCoordinateRequest *>(data); });
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer data, GCancellable *) {
        const auto &request = *static_cast<DocumentCoordinateRequest *>(data);
        g_task_return_pointer(task, hick_editor_projection_open(request.source.get()),
            +[](gpointer data) { hick_editor_projection_close(static_cast<HickEditorProjection *>(data)); });
    });
    g_object_unref(task);
}
</gtkhost:copy>

<gtkhost:copy id="editor-gtk-edits">
bool Editor::replace(int first, int end, std::string_view text) {
    if (!gtk_text_view_get_editable(view) || parked || first < 0 || end < first ||
        static_cast<size_t>(end) >= boundaries.size() ||
        text.find('\r') != std::string_view::npos || text.find('\0') != std::string_view::npos ||
        (!text.empty() && !g_utf8_validate(text.data(), text.size(), nullptr)))
        return false;
    const bool replaces_document = whole_selection && first == 0 && end != 0 &&
                                   static_cast<size_t>(end) == boundaries.size() - 1 && text.empty();
    if (whole_selection && !replaces_document)
        return false;
    const auto start = replaces_document ? 0 : boundaries[first];
    const auto stop = replaces_document ? hick_editor_utf16_length(snapshot.get()) : boundaries[end];

    const bool left_cr = start > 0 && read(snapshot.get(), start - 1, start) == "\r";
    if (text.empty() && left_cr && read(snapshot.get(), stop, stop + 1) == "\n")
        return false;
    const auto inserted = native_input(start, text);
    if (!inserted)
        return false;
    Projection projected(start);
    projected.append(*inserted);
    const auto length = projected.boundaries.back() - start;
    if (!replaces_document && boundaries.back() - boundaries.front() - (stop - start) + length > window_units)
        return false;

    auto before = pending ? std::nullopt : std::optional{checkpoint()};
    if (!stage_native_edit(start, stop, *inserted, length))
        return false;
    if (before)
        pending = std::move(before);
    rich_changed();

    // Keep offsets after the edit relative to the new end of the insertion.
    if (replaces_document) {
        whole_selection = false;
        boundaries = std::move(projected.boundaries);
        installing = true;
        gtk_adjustment_set_value(rows, 0);
        installing = false;
    } else {
        for (auto following = boundaries.begin() + end + 1; following != boundaries.end(); ++following)
            *following = *following - stop + start + length;
        auto point = boundaries.erase(boundaries.begin() + first + 1, boundaries.begin() + end + 1);
        boundaries.insert(point, projected.boundaries.begin() + 1, projected.boundaries.end());
    }
    gtk_adjustment_set_upper(rows, std::max(gtk_adjustment_get_value(rows) + 1,
        static_cast<double>(hick_editor_line_count(snapshot.get()))));
    return true;
}

std::optional<std::string> Editor::native_input(size_t start, std::string_view text) const {
    size_t row;
    HickEditorRange line;
    if (hick_editor_line_at(snapshot.get(), start, &row) != HICK_EDITOR_OK ||
        hick_editor_line_utf16(snapshot.get(), row, &line) != HICK_EDITOR_OK)
        return std::nullopt;
    const bool crlf = (start > 0 && text.starts_with('\n') && read(snapshot.get(), start - 1, start) == "\r") ||
                      (line.end - line.start >= 2 && read(snapshot.get(), line.end - 2, line.end) == "\r\n");
    if (!crlf)
        return std::string(text);
    std::string inserted;
    inserted.reserve(text.size());
    for (const char value : text) {
        if (value == '\n')
            inserted += '\r';
        inserted += value;
    }
    return inserted;
}
</gtkhost:copy>

## Follow GTK's native vertical adjustment

GTK still processes the wheel and trackpad. Read the top visible source row
from GTK's pixel adjustment, then move the source scrollbar to match. Near
the edge of a mounted window, reload around that same source row and restore
the pixel inset into the row after GTK validates its new layout. This keeps
the scroll event independent of rope size.
When a wrapped window ends inside one authored line, the logical row number
does not advance. Move the slice using the first visible display row's source
offset and reuse its pixel inset. Keep overlapping display rows on a forward
move so GTK has the same break near the viewport. When moving back, load
earlier source and anchor the display row that contains the old top offset.
During a held pointer gesture, finish the bounded reading viewport before the
next dependent native input event. Retire its checkpoint after applying it, so
an older deferred restore cannot override later drag motion. Ordinary non-pointer
layout keeps the deferred path. Both paths reuse the viewport mechanism with a
nested installation guard, so native notifications cannot become source edits.
Applying the old pixel adjustment to a new slice can temporarily select its tail
and then reverse when the proper reading position arrives.
GTK can still report estimated paragraph heights before its first validation
idle. Before restoring a held-pointer viewport, request a temporary native
snapshot of the already mapped text view. Its snapshot completes GTK's pending
text-layout validation; immediately release the bounded render node without
allocating a texture or presenting an extra frame. The normal frame loop remains
in charge of painting. A single same-size allocation pass did not finish those
validations in the fast-input probe. No pointer event is discarded or synthesized
to hide an obsolete viewport.

Code and balanced-prose tags can change native paragraph heights after a replacement slice
has already been shown. The native allocation can keep exactly the same width
and height while GTK's incremental validation shifts the reading position. Keep
a source-bound reading reference through those passive extent corrections, rather
than trusting their pixel delta as user scrolling. On a native adjustment extent
change, restore that reference under the installation guard. Do not recapture it
from the correction's transient coordinates. Normal native horizontal and vertical
adjustment changes record the next reference while no correction is pending.
Immediately before the next native
input, restore it once more, then allow ordinary drag scrolling to record the
next source reading position. Refresh dirty code or prose tags before finishing a new pointer viewport, so the
initial reference uses the requested wrapping policy.

The reference carries its immutable source snapshot and must still map into the
mounted window. Reject obsolete revisions and leave private edits, preedit and
unmapped views alone. Save and restore the existing reveal mark while applying
an extent correction; this does not change the source selection. Clear the
reference at gesture boundaries and wrapping-mode changes so it cannot retain
an old source or steer a later gesture. Pointer events and their native source
endpoints are not discarded or clamped.

Keep the directed source selection during either kind of scroll. If an
endpoint falls outside the mounted slice, park it in source coordinates and
clip only the native highlight. Copy, Cut and Paste still use the complete
range. Clear parked state when GTK moves the selection or caret. Reject
direct GtkTextBuffer edits while a selection is parked so an edit cannot
silently hit the clipped endpoints.
A primary click starts a native selection in the visible window even when
it happens to hit the position of the clipped caret. While that button remains
down, a rebase can park its anchor outside the mounted slice. Subsequent native
mark changes extend the source caret from that original anchor; GTK's internal
drag marks refer only to its current buffer and must not replace it. Project the
retained anchor back to the slice edge for the native highlight. Release, loss of
focus or a broken grab ends this special handling; the parked final source range
remains available to Copy/Cut until a new native selection replaces it.
During native preedit, keep the current source window mounted. Retain the last
scrollbar request and apply it from the idle callback after GTK finishes the
input event. At that point source navigation sees the committed revision.

Oversized unwrapped rows need a document-wide horizontal position, independent
of the current GTK text slice. Keep that position in a UTF-16 source adjustment
and expose one bottom scrollbar only for those rows. Normal rows retain GTK's
own pixel scrollbar. Pan inside the mounted slice when possible; otherwise
remount a bounded slice with overlap. Restore a source-addressed reading mark
after GTK validates layout, retaining off-screen source selection and history.
Defer panning during native edit groups and IME, and normalize scalar/CRLF edges.
GTK continues to process native wheel deltas and device-specific scroll speed.
Mirror its visible source glyph into the global adjustment, then rebase near
slice edges with overlap and the glyph's fractional pixel inset intact. Track
native pixel travel from a known source head across those rebases. Integer GTK
glyph rectangles can otherwise leave a one-character residual after reversing
equal wheel deltas. Reconcile the head when native travel reaches it; invalidate
that reference on source changes, explicit jumps, resize and wrapping. A source
head on the visual right has no left-edge travel reference; keep native RTL
movement free to move toward its logical end. Admit that reference only when
Pango finds an LTR base direction in a bounded source-head prefix; neutral or
RTL prefixes conservatively keep native movement without this reconciliation.
The native slice uses four viewport widths with a 512-unit floor so reaching a
distant source column does not require shaping a giant line.

<gtkhost:copy id="editor-gtk-scroll">
void Editor::clear_pointer_reading() {
    pointer_reading.reset();
    pointer_reading_source.reset();
    pointer_extent_pending = false;
}

void Editor::remember_pointer_reading() {
    if (pointer_extent_pending || !primary_selecting || (!code_wrap && !prose_wrap) || installing || positioning
        || preediting || ime_checkpoint || grouping || pending || !gtk_widget_get_mapped(GTK_WIDGET(view))) return;
    pointer_reading = reading_position();
    pointer_reading_source = retain_source();
}

void Editor::restore_pointer_extent() {
    if (!primary_selecting || (!code_wrap && !prose_wrap) || installing || positioning || preediting || ime_checkpoint
        || grouping || pending || !pointer_reading || !gtk_widget_get_mapped(GTK_WIDGET(view))
        || !hick_editor_snapshot_matches(pointer_reading_source.get(), snapshot.get())) return;
    const auto [offset, position] = *pointer_reading;
    const auto at = std::lower_bound(boundaries.begin(), boundaries.end(), offset);
    if (at == boundaries.end() || *at != offset) return;
    pointer_extent_pending = true;
    const bool guarded = std::exchange(installing, true);
    GtkTextIter prior, target;
    gtk_text_buffer_get_iter_at_mark(buffer, &prior, reveal_mark);
    gtk_text_buffer_get_iter_at_offset(buffer, &target, int(at - boundaries.begin()));
    gtk_text_buffer_move_mark(buffer, reveal_mark, &target);
    apply_viewport(position);
    gtk_text_buffer_move_mark(buffer, reveal_mark, &prior);
    installing = guarded;
}

void Editor::before_pointer_input() {
    if (pointer_extent_pending) {
        restore_pointer_extent();
        pointer_extent_pending = false;
    }
    finish_pointer_viewport();
}

void Editor::validate_pointer_layout() {
    // GtkTextView's snapshot completes its pending native layout validation.
    // A coordinate query alone can still read estimated paragraph heights.
    auto *native_snapshot = gtk_snapshot_new();
    GTK_WIDGET_GET_CLASS(view)->snapshot(GTK_WIDGET(view), native_snapshot);
    auto *node = gtk_snapshot_free_to_node(native_snapshot);
    if (node) gsk_render_node_unref(node);
}

bool Editor::finish_pointer_viewport() {
    if (!primary_selecting || !positioning || !queued_viewport || preediting || ime_checkpoint || grouping || pending
        || !gtk_widget_get_mapped(GTK_WIDGET(view))) return false;
    if (prose_scroll_source && !hick_editor_snapshot_matches(prose_scroll_source.get(), snapshot.get())) {
        cancel_prose_scroll();
        return false;
    }
    const auto position = *std::exchange(queued_viewport, std::nullopt);
    const bool guarded = std::exchange(installing, true);
    if ((code_wrap || prose_wrap) && std::exchange(wrap_dirty, false)) refresh_wrap();
    validate_pointer_layout();
    apply_viewport(position);
    if (code_wrap || prose_wrap) {
        GtkTextIter point;
        gtk_text_buffer_get_iter_at_mark(buffer, &point, reveal_mark);
        pointer_reading = std::pair{boundaries.at(gtk_text_iter_get_offset(&point)), position};
        pointer_reading_source = retain_source();
    }
    previous_scroll = gtk_adjustment_get_value(vertical);
    positioning = false;
    prose_scroll_pending = false;
    prose_scroll_source.reset();
    installing = guarded;
    return true;
}

void Editor::apply_viewport(const Viewport &position) {
    GtkTextIter iter;
    gtk_text_buffer_get_iter_at_mark(buffer, &iter, reveal_mark);
    int top;
    int inset = position.inset;
    if (position.display_row) {
        GdkRectangle glyph;
        gtk_text_view_get_iter_location(view, &iter, &glyph);
        top = glyph.y;
        inset = std::min(inset, std::max(0, glyph.height - 1));
    } else {
        gtk_text_view_get_line_yrange(view, &iter, &top, nullptr);
    }
    const bool guarded = std::exchange(installing, true);
    gtk_adjustment_set_value(vertical, top + inset);
    double horizontal = position.horizontal;
    if (position.source_column) {
        const auto at = std::lower_bound(boundaries.begin(), boundaries.end(), *position.source_column);
        if (at != boundaries.end() && *at == *position.source_column) {
            GtkTextIter origin;
            gtk_text_buffer_get_iter_at_offset(buffer, &origin, int(at - boundaries.begin()));
            GdkRectangle glyph; gtk_text_view_get_iter_location(view, &origin, &glyph);
            horizontal = glyph.x + position.horizontal;
        }
    }
    gtk_adjustment_set_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)), horizontal);
    if (position.source_column && horizontal_row) {
        HickEditorRange row{};
        if (hick_editor_line_utf16(snapshot.get(), *horizontal_row, &row) == HICK_EDITOR_OK && *position.source_column >= row.start)
            gtk_adjustment_set_value(columns, double(*position.source_column - row.start));

    }
    installing = guarded;
    if (position.reveal_caret && !parked)
        gtk_text_view_scroll_mark_onscreen(view, gtk_text_buffer_get_insert(buffer));
}

Viewport Editor::viewport(int inset) const {
    return {inset, gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)))};
}

size_t Editor::horizontal_page() const {
    auto *layout = gtk_widget_create_pango_layout(GTK_WIDGET(view), "0");
    int width = 1; pango_layout_get_pixel_size(layout, &width, nullptr); g_object_unref(layout);
    return size_t(std::max(1, std::max(1, gtk_widget_get_width(GTK_WIDGET(view))) / std::max(1, width)));
}

std::optional<size_t> Editor::configure_horizontal(size_t row, std::optional<size_t> caret) {
    HickEditorRange line{};
    const bool wide = gtk_text_view_get_wrap_mode(view) == GTK_WRAP_NONE &&
        hick_editor_line_utf16(snapshot.get(), row, &line) == HICK_EDITOR_OK && line.end - line.start > initial_units;
    const bool guarded = std::exchange(installing, true);
    if (!wide) {
        const bool leaving = horizontal_row.has_value();
        horizontal_row.reset();
        horizontal_reference.reset();
        if (leaving) gtk_adjustment_set_value(native_horizontal, 0);
        gtk_widget_set_visible(horizontal_bar, FALSE);
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller), GTK_POLICY_AUTOMATIC, GTK_POLICY_EXTERNAL);
        gtk_adjustment_configure(columns, 0, 0, 0, 1, 1, 0);
        installing = guarded;
        return std::nullopt;
    }
    if (horizontal_row != row) horizontal_reference.reset();
    const auto page = horizontal_page();
    const auto length = line.end - line.start;
    const auto maximum = length - std::min(length, page);
    auto column = horizontal_row == row ? size_t(gtk_adjustment_get_value(columns))
        : boundaries.empty() ? size_t(0) : std::clamp(boundaries.front(), line.start, line.end) - line.start;
    horizontal_row = row;
    if (caret && *caret >= line.start && *caret <= line.end) {
        const auto at = *caret - line.start;
        if (at < column) column = at;
        else if (at >= column + page) column = at - page + 1;
    }
    column = std::min(column, maximum);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller), GTK_POLICY_EXTERNAL, GTK_POLICY_EXTERNAL);
    gtk_widget_set_visible(horizontal_bar, TRUE);
    gtk_adjustment_configure(columns, double(column), 0, double(length), 1, double(page), double(page));
    installing = guarded;
    return line.start + column;
}

void Editor::remember_horizontal_head() {
    horizontal_reference.reset();
    if (!horizontal_row) return;
    HickEditorRange row{};
    if (hick_editor_line_utf16(snapshot.get(), *horizontal_row, &row) != HICK_EDITOR_OK) return;
    auto end = row.start + std::min(size_t(64), row.end - row.start);
    auto prefix = read(snapshot.get(), row.start, end);
    if (!prefix && end > row.start) prefix = read(snapshot.get(), row.start, --end);
    if (prefix && pango_find_base_dir(prefix->data(), int(prefix->size())) == PANGO_DIRECTION_LTR) {
        horizontal_reference = retain_source();
        horizontal_travel = 0;
    }
}

void Editor::mirror_horizontal() {
    if (!horizontal_row || positioning || installing || preediting || grouping || pending) return;
    GdkRectangle visible;
    GtkTextIter first;
    gtk_text_view_get_visible_rect(view, &visible);
    gtk_text_view_get_iter_at_location(view, &first, visible.x, visible.y);
    const auto offset = size_t(gtk_text_iter_get_offset(&first));
    HickEditorRange row{};
    if (offset >= boundaries.size() || hick_editor_line_utf16(snapshot.get(), *horizontal_row, &row) != HICK_EDITOR_OK
        || boundaries[offset] < row.start || boundaries[offset] >= row.end) return;
    if (horizontal_reference && !hick_editor_snapshot_matches(horizontal_reference.get(), snapshot.get())) horizontal_reference.reset();
    if (horizontal_reference && horizontal_travel <= 0.000001 &&
        (boundaries[offset] != row.start || gtk_adjustment_get_value(native_horizontal) > 0.000001)) {
        horizontal_travel = 0;
        installing = true; gtk_adjustment_set_value(columns, 0); installing = false;
        pan_horizontal(0);
        return;
    }
    installing = true;
    gtk_adjustment_set_value(columns, double(boundaries[offset] - row.start));
    installing = false;
    const auto origin = boundaries[offset];
    const bool near_head = boundaries.front() > row.start && origin - boundaries.front() < horizontal_page();
    const bool near_tail = boundaries.back() < row.end && origin + horizontal_page() * 2 > boundaries.back();
    if (near_head || near_tail) {
        GdkRectangle glyph; gtk_text_view_get_iter_location(view, &first, &glyph);
        pan_horizontal(origin - row.start, gtk_adjustment_get_value(native_horizontal) - glyph.x);
    }
}

void Editor::pan_horizontal(size_t column, double inset) {
    if (!horizontal_row) return;
    close_rich_preview();
    if (preediting || grouping || pending) { deferred_column = column; return; }
    HickEditorRange line{};
    if (hick_editor_line_utf16(snapshot.get(), *horizontal_row, &line) != HICK_EDITOR_OK) return;
    auto origin = line.start + std::min(column, line.end - line.start);
    if (!read(snapshot.get(), origin, origin)) --origin;
    if (origin && read(snapshot.get(), origin - 1, origin + 1) == "\r\n") --origin;
    const auto needed = origin + std::min(line.end - origin, horizontal_page() * 2);
    if (origin < boundaries.front() || needed > boundaries.back()
        || (boundaries.front() > line.start && origin - boundaries.front() < horizontal_page())) {
        const auto start = origin - std::min(origin - line.start, horizontal_budget() / 4);
        show(*horizontal_row, origin, std::nullopt, whole_selection, Viewport{0, inset, false, origin}, selection(), start);
        return;
    }
    const auto point = std::lower_bound(boundaries.begin(), boundaries.end(), origin);
    if (point == boundaries.end() || *point != origin) return;
    GtkTextIter mark;
    gtk_text_buffer_get_iter_at_offset(buffer, &mark, int(point - boundaries.begin()));
    gtk_text_buffer_move_mark(buffer, reveal_mark, &mark);
    positioning = true;
    queued_viewport = Viewport{0, inset, false, origin};
    finish_pointer_viewport();
    schedule_scroll();
}

void Editor::schedule_scroll() {
    if (scroll_idle)
        return;
    scroll_idle = g_idle_add(+[](gpointer data) -> gboolean {
        auto &editor = *static_cast<Editor *>(data);
        editor.scroll_idle = 0;
        editor.synchronize_scroll();
        return G_SOURCE_REMOVE;
    }, this);
}

void Editor::synchronize_scroll() {
    if (preediting)
        return;
    if (prose_scroll_source && !hick_editor_snapshot_matches(prose_scroll_source.get(), snapshot.get())) cancel_prose_scroll();
    if (!grouping && !pending) {
        if (auto column = std::exchange(deferred_column, std::nullopt)) { pan_horizontal(*column); return; }
        if (auto mode = std::exchange(deferred_wrap, std::nullopt))
            set_native_wrap(mode->native, mode->code, mode->prose);
        if (projection_dirty) {
            if (!reproject_prose()) return;
        }
        if (horizontal_row) configure_horizontal(*horizontal_row);
        if (std::exchange(wrap_dirty, false))
            refresh_wrap();
        if (auto row = std::exchange(deferred_source_row, std::nullopt)) {
            scroll_to_source_row(*row);
            return;
        }
    }
    if (positioning) {
        if (finish_pointer_viewport()) return;
        // GTK's pending mark scroll validates changed paragraph heights. Let it
        // run before applying a precise pixel inset against those new heights.
        if (std::exchange(prose_scroll_pending, false)) { schedule_scroll(); return; }
        if (auto position = std::exchange(queued_viewport, std::nullopt)) apply_viewport(*position);
        previous_scroll = gtk_adjustment_get_value(vertical);
        positioning = false;
        prose_scroll_source.reset();
        return;
    }
    if (installing || grouping || !gtk_widget_get_mapped(GTK_WIDGET(view)))
        return;

    mirror_horizontal();
    const auto y = gtk_adjustment_get_value(vertical);
    const auto old_y = std::exchange(previous_scroll, y);
    if (old_y == y)
        return;
    GdkRectangle visible;
    GtkTextIter iter;
    int top;
    gtk_text_view_get_visible_rect(view, &visible);
    gtk_text_view_get_line_at_y(view, &iter, visible.y, &top);
    GdkRectangle glyph;
    gtk_text_view_get_iter_location(view, &iter, &glyph);
    size_t row;
    if (hick_editor_line_at(snapshot.get(), boundaries.at(gtk_text_iter_get_offset(&iter)), &row) != HICK_EDITOR_OK)
        return;
    size_t first;
    if (hick_editor_line_at(snapshot.get(), boundaries.front(), &first) != HICK_EDITOR_OK)
        return;
    const auto edge = std::max(1, glyph.height) * 4;
    const auto remaining = gtk_adjustment_get_upper(vertical) - gtk_adjustment_get_page_size(vertical) - y;
    if (gtk_text_view_get_wrap_mode(view) != GTK_WRAP_NONE
        && (y > old_y ? remaining <= edge : y <= edge)
        && scroll_wrapped_slice(y > old_y, visible))
        return;
    const bool down = y > old_y && remaining <= edge && row > first + overscan_rows &&
                      boundaries.back() < hick_editor_utf16_length(snapshot.get());
    const bool up = y < old_y && y <= edge && first > 0 && row < first + overscan_rows;
    if ((up || down) && show(row, std::nullopt, std::nullopt, whole_selection,
                             viewport(std::max(0, visible.y - top))))
        return;
    configure_horizontal(row);
    installing = true;
    gtk_adjustment_set_value(rows, row);
    installing = false;
}

bool Editor::scroll_wrapped_slice(bool down, const GdkRectangle &visible) {
    const auto edge = down ? boundaries.back() : boundaries.front();
    size_t edge_row;
    HickEditorRange line;
    if (hick_editor_line_at(snapshot.get(), edge, &edge_row) != HICK_EDITOR_OK
        || hick_editor_line_utf16(snapshot.get(), edge_row, &line) != HICK_EDITOR_OK
        || edge <= line.start || edge >= line.end)
        return false;

    GtkTextIter top;
    gtk_text_view_get_iter_at_location(view, &top, 0, visible.y);
    if (!gtk_text_view_starts_display_line(view, &top))
        gtk_text_view_backward_display_line_start(view, &top);
    const auto offset = boundaries.at(gtk_text_iter_get_offset(&top));
    size_t row;
    if (hick_editor_line_at(snapshot.get(), offset, &row) != HICK_EDITOR_OK)
        return false;

    size_t start = edge - std::min(edge - line.start, initial_units / 2);
    if (down) {
        auto overlap = top;
        for (int i = 0; i < 8 && gtk_text_view_backward_display_line(view, &overlap); ++i) {}
        start = boundaries.at(gtk_text_iter_get_offset(&overlap));
        if (start <= boundaries.front())
            return false;
    }
    GdkRectangle glyph;
    gtk_text_view_get_iter_location(view, &top, &glyph);
    auto position = viewport(std::max(0, visible.y - glyph.y));
    position.display_row = true;
    return show(row, offset, std::nullopt, whole_selection, position, std::nullopt, start);
}

void Editor::scroll_to_source_row(size_t row) {
    cancel_prose_scroll();
    if (preediting || grouping || pending) {
        deferred_source_row = row;
        return;
    }
    deferred_source_row.reset();
    const auto count = hick_editor_line_count(snapshot.get());
    show(std::min(count - 1, row), std::nullopt, std::nullopt, whole_selection, viewport());
}
</gtkhost:copy>

## Wrap with GTK's native display lines

Let the embedder choose GTK's wrap mode. The view reflows the existing
GtkTextBuffer, so source offsets, marks and undo history stay in place.
Place a mark at the start of the first visible display row before switching
modes or allocating a new width.
After GTK lays out the new rows, use the glyph position at that mark to put
the same source offset back in the top row with its previous pixel inset.
If a candidate is active, queue the new mode with other viewport work.
GTK owns display-line movement and hit testing at the current view width.
The host still mounts a bounded source slice. Vertical scrolling can bring
the rest of one very long wrapped line into that slice.

Code mode uses the Rust index to identify spans with no legal internal
break. Apply GTK break restrictions to those spans and let Pango choose
the actual display rows. The text and its native marks stay in place.
Prepare large indexes off the UI thread and apply their tags only to the
matching revision. Explicitly notify GTK that changed break restrictions affect
size, both before removing old ranges and after applying new ranges. Without
that notification a view already in the same native wrap mode can retain its
greedy cached rows. Keep native wrapping available while a scan runs or when
the viewport contains only a partial source row.

## Attach revision-bound paragraph endings without blocking text

A document model identifies which source endings are soft; the editor must not
guess from punctuation or fold code fences. Prepare an immutable classification
from an independently retained source on a worker, then admit it on the GTK thread
only if that revision is still current and no native edit/IME is active. Admission
does not scan a large vector on the UI thread. A failed/null preparation is
refused; clearing folding requires a valid empty classification of current source. Same-revision request ordering and
classification semantics remain the document model's responsibility.

A folded ending still occupies one native character, mapped to the whole source
LF, CRLF or CR. Rebuild only the bounded window while retaining the source selection
and reading mark. An edit retires the old revision's classification and queues
literal projection; Undo does not make an old classification current merely
because bytes match. GTK initially estimates heights after changing physical
paragraph structure. Let its pending mark scroll validate those heights before
restoring a precise pixel inset on the following main-loop turn. Retain the
source revision for that correction; edits, input and newer navigation cancel it
so an obsolete correction cannot pull the reader back. Capture the same display-row
source anchor and inset before a Yrs update. A logical source row alone loses
continuation position and sub-row scrolling when old paragraph metadata retires.
If an explicit reveal is still pending, capture its mark rather than the old
visible surface, including reveals without an explicitly queued pixel viewport. No source edits or history entries are created by attachment,
retirement or a mode toggle.

<gtkhost:copy id="editor-gtk-paragraph-projection">
void Editor::cancel_prose_scroll() {
    if (!prose_scroll_source) return;
    prose_scroll_source.reset();
    prose_scroll_pending = false;
    positioning = false;
    queued_viewport.reset();
}

bool Editor::prose_current() const {
    return prose_endings && hick_editor_snapshot_matches(prose_endings->source.get(), snapshot.get());
}

bool Editor::set_prose_endings(std::shared_ptr<const ProseEndings> endings) {
    if (!endings || preediting || grouping || pending || installing ||
        !hick_editor_snapshot_matches(endings->source.get(), snapshot.get())) return false;
    prose_endings = std::move(endings);
    if (prose_wrap || projected_soft) {
        projection_dirty = true;
        schedule_scroll();
    }
    return true;
}

void Editor::retire_prose() {
    if (projected_soft && !prose_current()) {
        projection_dirty = true;
        schedule_scroll();
    }
}

std::pair<size_t, Viewport> Editor::reading_position() const {
    GtkTextIter anchor;
    auto position = queued_viewport;
    if (positioning) {
        gtk_text_buffer_get_iter_at_mark(buffer, &anchor, reveal_mark);
        if (!position) position = viewport();
    } else {
        GdkRectangle visible, glyph;
        gtk_text_view_get_visible_rect(view, &visible);
        gtk_text_view_get_iter_at_location(view, &anchor, horizontal_row ? visible.x : 0, visible.y);
        if (!horizontal_row && !gtk_text_view_starts_display_line(view, &anchor)) gtk_text_view_backward_display_line_start(view, &anchor);
        gtk_text_view_get_iter_location(view, &anchor, &glyph);
        position = viewport(std::max(0, visible.y - glyph.y));
        if (horizontal_row) position->horizontal = gtk_adjustment_get_value(native_horizontal) - glyph.x;
    }
    position->display_row = true;
    if (horizontal_row) position->source_column = boundaries.at(gtk_text_iter_get_offset(&anchor));
    return {boundaries.at(gtk_text_iter_get_offset(&anchor)), *position};
}

bool Editor::reproject_prose() {
    if (preediting || grouping || pending || installing) return false;
    const auto selected = selection();
    const auto [offset, position] = reading_position();
    size_t line;
    if (hick_editor_line_at(snapshot.get(), offset, &line) != HICK_EDITOR_OK
        || !show(line, offset, std::nullopt, whole_selection, position, selected)) return false;
    prose_scroll_source = retain_source();
    prose_scroll_pending = true;
    return true;
}

</gtkhost:copy>

<gtkhost:copy id="editor-gtk-native-wrap">
void Editor::set_native_wrap(GtkWrapMode mode, bool code, bool prose) {
    if (preediting || grouping || pending) {
        deferred_wrap = WrapMode{mode, code, prose};
        return;
    }
    deferred_wrap.reset();
    if (mode == gtk_text_view_get_wrap_mode(view) && code_wrap == code && prose_wrap == prose)
        return;
    horizontal_reference.reset();
    const bool was_horizontal = horizontal_row.has_value();
    remember_reading_position();
    clear_pointer_reading();
    if (prose_wrap != prose && (projected_soft || prose_current())) projection_dirty = true;
    code_wrap = code;
    prose_wrap = prose;
    if (!code) {
        code_source.reset();
        code_index.reset();
    }
    wrap_dirty = false;
    gtk_text_view_set_wrap_mode(view, mode);
    size_t source_row = 0;
    if (!boundaries.empty() && hick_editor_line_at(snapshot.get(), boundaries.front(), &source_row) == HICK_EDITOR_OK)
        configure_horizontal(source_row);
    if (horizontal_row && queued_viewport && mode == GTK_WRAP_NONE) {
        GtkTextIter mark;
        gtk_text_buffer_get_iter_at_mark(buffer, &mark, reveal_mark);
        const auto source = boundaries.at(gtk_text_iter_get_offset(&mark));
        queued_viewport->source_column = source;
        HickEditorRange row{};
        if (hick_editor_line_utf16(snapshot.get(), *horizontal_row, &row) == HICK_EDITOR_OK) {
            const bool old = std::exchange(installing, true);
            gtk_adjustment_set_value(columns, double(source - row.start));
            installing = old;
        }
    }
    if ((was_horizontal || horizontal_row) && queued_viewport) {
        GtkTextIter mark;
        gtk_text_buffer_get_iter_at_mark(buffer, &mark, reveal_mark);
        const auto reading = boundaries.at(gtk_text_iter_get_offset(&mark));
        auto position = *queued_viewport;
        if (mode == GTK_WRAP_NONE) position.source_column = reading;
        else position.source_column.reset();
        if (hick_editor_line_at(snapshot.get(), reading, &source_row) == HICK_EDITOR_OK &&
            show(source_row, reading, std::nullopt, whole_selection, position, selection())) return;
    }
    if (!projection_dirty) refresh_wrap();
    else schedule_scroll();
    if (positioning) {
        gtk_text_view_scroll_to_mark(view, reveal_mark, 0, TRUE, 0, 0);
        schedule_scroll();
    }
}

void Editor::prepare_code_wrap() {
    if (!code_wrap || hick_editor_snapshot_matches(code_source.get(), snapshot.get()))
        return;
    code_index.reset();
    code_source.reset();
    const auto length = hick_editor_utf16_length(snapshot.get());
    if (length <= 262'144) {
        code_source = retain_source();
        code_index.reset(hick_editor_code_wrap_index_snapshot(code_source.get(), 0, length));
        return;
    }
    if (code_wrap_pending)
        return;
    code_wrap_pending = true;
    auto *task = g_task_new(nullptr, nullptr, +[](GObject *, GAsyncResult *answer, gpointer) {
        auto *task = G_TASK(answer);
        auto &request = *static_cast<CodeWrapRequest *>(g_task_get_task_data(task));
        CodeIndex index(static_cast<HickEditorCodeWrapIndex *>(g_task_propagate_pointer(task, nullptr)),
                        hick_editor_code_wrap_index_close);
        auto *widget = g_weak_ref_get(&request.view);
        if (!widget)
            return;
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (editor) {
            editor->code_wrap_pending = false;
            if (editor->code_wrap && hick_editor_snapshot_matches(editor->snapshot.get(), request.source.get())) {
                editor->code_source = std::move(request.source);
                editor->code_index = std::move(index);
            }
            if (editor->code_wrap) {
                editor->wrap_dirty = true;
                editor->schedule_scroll();
            }
        }
        g_object_unref(widget);
    }, nullptr);
    g_task_set_task_data(task, new CodeWrapRequest(view, retain_source()),
                        +[](gpointer request) { delete static_cast<CodeWrapRequest *>(request); });
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer data, GCancellable *) {
        const auto &request = *static_cast<CodeWrapRequest *>(data);
        auto *index = hick_editor_code_wrap_index_snapshot(request.source.get(), 0,
                                                         hick_editor_utf16_length(request.source.get()));
        g_task_return_pointer(task, index, +[](gpointer value) {
            hick_editor_code_wrap_index_close(static_cast<HickEditorCodeWrapIndex *>(value));
        });
    });
    g_object_unref(task);
}

void Editor::refresh_wrap() {
    if (!code_wrap && !prose_wrap && !code_tags[0] && !prose_tag)
        return;
    remember_reading_position();
    GtkTextIter first, last;
    gtk_text_buffer_get_bounds(buffer, &first, &last);
    if (code_tags[0]) {
        for (auto *tag : code_tags) {
            gtk_text_tag_changed(tag, TRUE);
            gtk_text_buffer_remove_tag(buffer, tag, &first, &last);
        }
    }
    if (prose_tag) {
        gtk_text_tag_changed(prose_tag, TRUE);
        gtk_text_buffer_remove_tag(buffer, prose_tag, &first, &last);
    }
    if (prose_wrap) { refresh_prose_wrap(); return; }
    if (!code_wrap || boundaries.empty())
        return;
    prepare_code_wrap();
    if (!code_index)
        return;
    size_t first_row, last_row;
    HickEditorRange head, tail;
    if (hick_editor_line_at(snapshot.get(), boundaries.front(), &first_row) != HICK_EDITOR_OK ||
        hick_editor_line_at(snapshot.get(), boundaries.back(), &last_row) != HICK_EDITOR_OK ||
        hick_editor_line_utf16(snapshot.get(), first_row, &head) != HICK_EDITOR_OK ||
        hick_editor_line_utf16(snapshot.get(), last_row, &tail) != HICK_EDITOR_OK)
        return;
    const auto start = head.start == boundaries.front() ? head.start : head.end;
    const auto end = tail.end <= boundaries.back() ? tail.end : tail.start;
    if (end <= start)
        return;
    if (!code_tags[0]) {
        for (auto &tag : code_tags)
            tag = gtk_text_buffer_create_tag(buffer, nullptr, "allow-breaks", FALSE, "insert-hyphens", FALSE, nullptr);
    }
    struct Tagging { Editor &editor; unsigned next = 0; } tagging{*this};
    hick_editor_code_wrap_visit_runs(code_index.get(), start, end, &tagging,
        +[](void *data, size_t start, size_t end) {
            auto &tagging = *static_cast<Tagging *>(data);
            auto &editor = tagging.editor;
            const auto lower = std::lower_bound(editor.boundaries.begin(), editor.boundaries.end(), start);
            const auto upper = std::lower_bound(lower, editor.boundaries.end(), end);
            if (upper == editor.boundaries.end() || *lower != start || *upper != end)
                return true;
            GtkTextIter first, last;
            gtk_text_buffer_get_iter_at_offset(editor.buffer, &first, int(lower - editor.boundaries.begin()));
            gtk_text_buffer_get_iter_at_offset(editor.buffer, &last, int(upper - editor.boundaries.begin()));
            gtk_text_buffer_apply_tag(editor.buffer, editor.code_tags[tagging.next++ % 2], &first, &last);
            return true;
        });
    for (auto *tag : code_tags) gtk_text_tag_changed(tag, TRUE);
}

</gtkhost:copy>

## Balance native prose without rewriting its text

Shape each complete mounted source line once with the view's Pango context.
Reject incomplete, overlapping or overflowing measurements and keep native
wrapping available rather than inventing zero-width text. Logical character
advances sum in source order even when glyph runs are visually reordered; they also account for ligatures and zero-width combining characters.
Pass those cumulative advances to the shared Rust paragraph balancer. For each
chosen row, prohibit interior breaks with a native tag, leaving its first and
last whole graphemes untagged so its boundary opportunities stay available and
Pango cannot merge adjacent restrictions across a chosen break. GTK still owns selection, IME, hit testing and the underlying literal
buffer. No artificial newlines or source-offset aliases are introduced.

Only complete paragraphs in the bounded window receive balancing. Clipped
paragraphs retain native wrapping and readable content. Authored endings remain
hard breaks unless the document model supplies revision-bound soft endings; the
editor does not infer Markdown semantics. Width, CSS, native margins or tab changes
invalidate the measured restrictions, and the existing reading mark restores the
source position after reflow. Native editing/IME boundaries defer that work.
This first host implementation measures the default source font; arbitrary
per-span font tags need separate advance handling and acceptance evidence.

<gtkhost:copy id="editor-gtk-balanced-prose">
void Editor::refresh_prose_wrap() {
    GdkRectangle visible;
    gtk_text_view_get_visible_rect(view, &visible);
    const auto room = visible.width - gtk_text_view_get_left_margin(view) - gtk_text_view_get_right_margin(view);
    if (room <= 0 || uint64_t(room) * PANGO_SCALE > std::numeric_limits<uint32_t>::max()) return;
    if (!prose_tag) prose_tag = gtk_text_buffer_create_tag(buffer, nullptr, "allow-breaks", FALSE, "insert-hyphens", FALSE, nullptr);
    GtkTextIter first;
    gtk_text_buffer_get_start_iter(buffer, &first);
    while (!gtk_text_iter_is_end(&first)) {
        auto end = first;
        gtk_text_iter_forward_to_line_end(&end);
        const auto begin_offset = gtk_text_iter_get_offset(&first), end_offset = gtk_text_iter_get_offset(&end);
        const auto after_offset = end_offset + (!gtk_text_iter_is_end(&end) ? 1 : 0);
        size_t line = 0, tail_line = 0;
        HickEditorRange source_row{}, tail_row{};
        const auto begin_source = boundaries[begin_offset];
        const auto soft_before = [&](size_t width) {
            return begin_source >= width && prose_current()
                && std::binary_search(prose_endings->starts.begin(), prose_endings->starts.end(), begin_source - width);
        };
        const bool clipped_head = begin_offset == 0 && (soft_before(1)
            || (soft_before(2) && read(snapshot.get(), begin_source - 2, begin_source) == "\r\n"));
        const bool complete = !clipped_head && size_t(after_offset) < boundaries.size()
            && hick_editor_line_at(snapshot.get(), begin_source, &line) == HICK_EDITOR_OK
            && hick_editor_line_utf16(snapshot.get(), line, &source_row) == HICK_EDITOR_OK
            && hick_editor_line_at(snapshot.get(), boundaries[end_offset], &tail_line) == HICK_EDITOR_OK
            && hick_editor_line_utf16(snapshot.get(), tail_line, &tail_row) == HICK_EDITOR_OK
            && source_row.start == begin_source && tail_row.end == boundaries[after_offset];
        if (complete && end_offset > begin_offset) {
            const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_iter_get_slice(&first, &end), g_free);
            const std::string row(text.get());
            const std::unique_ptr<PangoLayout, decltype(&g_object_unref)> layout(
                gtk_widget_create_pango_layout(GTK_WIDGET(view), row.c_str()), g_object_unref);
            pango_layout_set_single_paragraph_mode(layout.get(), TRUE);
            pango_layout_set_auto_dir(layout.get(), TRUE);
            auto *tabs = gtk_text_view_get_tabs(view);
            pango_layout_set_tabs(layout.get(), tabs);
            if (tabs) pango_tab_array_free(tabs);
</gtkhost:copy>

Sum shaped advances in logical character order, not cursor x coordinates: a
right-to-left run can move visually backwards. Pango splits a ligature's advance
among its characters and gives combining characters their logical contribution.
Every source character must be covered exactly once. Reject missing runs,
negative advances and overflow before passing fixed Pango units to Rust; a
failed measurement leaves ordinary native wrapping available.

<gtkhost:copy id="editor-gtk-prose-measurements">
            std::vector<size_t> offsets{0};
            for (const char *at = row.c_str(); *at;) {
                at = g_utf8_next_char(at);
                offsets.push_back(size_t(at - row.c_str()));
            }
            std::vector<int> widths(offsets.size() - 1);
            std::vector<bool> measured(widths.size());
            bool valid = true;
            auto *native_line = pango_layout_get_line_readonly(layout.get(), 0);
            if (!native_line) valid = false;
            for (auto *run = native_line ? native_line->runs : nullptr; run; run = run->next) {
                auto *item = static_cast<PangoGlyphItem *>(run->data);
                const auto found = std::lower_bound(offsets.begin(), offsets.end(), size_t(item->item->offset));
                const auto index = size_t(found - offsets.begin());
                if (found == offsets.end() || *found != size_t(item->item->offset)
                    || index + item->item->num_chars > widths.size()
                    || offsets[index + item->item->num_chars] != size_t(item->item->offset + item->item->length)) { valid = false; break; }
                for (size_t at = index; at < index + item->item->num_chars; ++at) {
                    if (measured[at]) valid = false;
                    measured[at] = true;
                }
                pango_glyph_item_get_logical_widths(item, row.c_str(), widths.data() + index);
            }
            valid = valid && std::all_of(measured.begin(), measured.end(), [](bool value) { return value; });
            std::vector<uint32_t> advances{0};
            uint64_t total = 0;
            for (const auto width : widths) {
                if (width < 0 || (total += uint64_t(width)) > std::numeric_limits<uint32_t>::max()) { valid = false; break; }
                advances.push_back(uint32_t(total));
            }
            if (valid) {
                struct Measure { const std::vector<size_t> &offsets; const std::vector<uint32_t> &advances; } measure{offsets, advances};
                const std::unique_ptr<HickEditorWrap, decltype(&hick_editor_wrap_close)> wrapped(
                    hick_editor_wrap_prose(bytes(row), row.size(), uint32_t(room) * PANGO_SCALE, TRUE, &measure,
                        +[](void *context, size_t offset, uint32_t *width) -> bool {
                            const auto &measure = *static_cast<Measure *>(context);
                            const auto found = std::lower_bound(measure.offsets.begin(), measure.offsets.end(), offset);
                            if (found == measure.offsets.end() || *found != offset) return false;
                            *width = measure.advances[found - measure.offsets.begin()];
                            return true;
                        }), hick_editor_wrap_close);
</gtkhost:copy>

Apply the chosen rows only as break restrictions. Leave both edge graphemes
outside each restriction, using Pango's cursor boundaries to keep combining
sequences together. Native positions still refer to the same literal characters.
Notify GTK explicitly that the tags affect size, otherwise an already wrapped
buffer can retain its cached greedy layout. The same notification accompanies
removal, so disabling the capability restores ordinary native rows.

<gtkhost:copy id="editor-gtk-prose-restrictions">
                int attr_count = 0;
                const auto *attrs = pango_layout_get_log_attrs_readonly(layout.get(), &attr_count);
                for (size_t index = 0; index < hick_editor_wrap_count(wrapped.get()); ++index) {
                    HickEditorWrapRow visual{};
                    if (!hick_editor_wrap_row(wrapped.get(), index, &visual)) break;
                    const auto start = std::lower_bound(offsets.begin(), offsets.end(), visual.start);
                    auto stop = std::lower_bound(offsets.begin(), offsets.end(), visual.end);
                    if (start == offsets.end() || stop == offsets.end() || *start != visual.start || *stop != visual.end) continue;
                    // Leave edge graphemes untagged, keeping chosen boundary
                    // opportunities and preventing adjacent range merging.
                    auto last = size_t(stop - offsets.begin());
                    while (last > size_t(start - offsets.begin())) {
                        --last;
                        if (last < size_t(attr_count) && attrs[last].is_cursor_position) break;
                    }
                    auto first_grapheme_end = size_t(start - offsets.begin());
                    while (first_grapheme_end < last) {
                        ++first_grapheme_end;
                        if (first_grapheme_end < size_t(attr_count) && attrs[first_grapheme_end].is_cursor_position) break;
                    }
                    if (last <= first_grapheme_end) continue;
                    GtkTextIter tag_start, tag_end;
                    gtk_text_buffer_get_iter_at_offset(buffer, &tag_start, begin_offset + int(first_grapheme_end));
                    gtk_text_buffer_get_iter_at_offset(buffer, &tag_end, begin_offset + int(last));
                    gtk_text_buffer_apply_tag(buffer, prose_tag, &tag_start, &tag_end);
                }
            }
        }
        first = end;
        if (!gtk_text_iter_forward_char(&first)) break;
    }
    gtk_text_tag_changed(prose_tag, TRUE);
}

</gtkhost:copy>

Keep the reading mark in the unchanged GtkTextBuffer while its tags reflow.
The mark's source boundary and pixel inset survive the new display rows.

<gtkhost:copy id="editor-gtk-wrap-reading">
bool Editor::remember_reading_position() {
    if (positioning || installing || preediting || grouping || pending || !gtk_widget_get_mapped(GTK_WIDGET(view)))
        return false;
    GdkRectangle visible, glyph;
    GtkTextIter line;
    gtk_text_view_get_visible_rect(view, &visible);
    gtk_text_view_get_iter_at_location(view, &line, horizontal_row ? visible.x : 0, visible.y);
    if (!horizontal_row && !gtk_text_view_starts_display_line(view, &line))
        gtk_text_view_backward_display_line_start(view, &line);
    gtk_text_view_get_iter_location(view, &line, &glyph);
    gtk_text_buffer_move_mark(buffer, reveal_mark, &line);
    positioning = true;
    queued_viewport = viewport(visible.y - glyph.y);
    queued_viewport->display_row = true;
    if (horizontal_row) {
        queued_viewport->source_column = boundaries.at(gtk_text_iter_get_offset(&line));
        queued_viewport->horizontal = gtk_adjustment_get_value(native_horizontal) - glyph.x;
    }
    return true;
}
</gtkhost:copy>

## Keep undo and redo across source windows

Retain the rope snapshot and directed selection at both ends of GTK's
outermost user action. A selection replacement can emit a deletion and an
insertion, so finish history at the end of that whole action. When an
edit is refused after a prior signal changed the draft, discard that draft
and reinstall the pre-action checkpoint. Edits without a user action finish on GTK's
changed signal. New edits after undo remove the redo branch.

The native text widget routes its keyboard shortcuts and context-menu
items to `text.undo` and `text.redo`. Override those actions in a
GtkTextView subclass. Restore source through the guarded Rust API, then
mount the window containing the saved caret and restore the selection
where its anchor fits. Keep the last 128 actions using GTK's action
boundaries. Each checkpoint shares
the rope tree and does not retain a second full copy of the document.

A visible caret is not the reading origin: aligning it at the left edge during
Undo hides the prefix the reader was viewing. Capture the visible source glyph
and its native pixel inset with each stable, mapped checkpoint. Restore that
reading mark through the same bounded projection path used for scrolling, while
restoring the saved selection independently. Skip an unstable pending reveal;
its checkpoint still falls back to revealing the caret. Whole-document selection
keeps its existing source-row restoration. The reading coordinate belongs to the
same immutable source snapshot, so Undo and Redo cannot reuse it on other bytes.

At a viewport edge, GTK may not have completed its automatic scroll when the
after-edit checkpoint is taken. Preserve whether the edit began with its caret
visible. After restoring that reading mark, let GTK minimally reveal the caret
only for such an edit; this keeps a restored character from remaining clipped
without snapping the saved reading origin to the caret. Original typing keeps
GTK's own automatic scroll behavior. Parked off-window selections do not
authorize a reveal of their clamped native endpoints.

For a plain editor, keep native user-action changes in immutable previews while
GTK immediately updates its existing text widget. Public source readers retain
the pre-action revision until the entire action commits. Track the union of its
changed UTF-16 interval, including intervening untouched text for disjoint native
signals. At action end, replace that interval once against the original source
revision. A selection deletion plus insertion then has one source receipt and
one Undo checkpoint, without exposing an intermediate deletion as published text.

Read at most the normal window budget for that replacement. If an unusual action
spans more draft text, atomically share its final rope through guarded restore;
that path may lack a change receipt but does not copy the whole envelope. Check
current editability and the original revision at commit. If any signal or commit
is refused, discard the preview and reinstall the authoritative source with its
original directed selection and reading mark. Cancel capabilities prepared for
the preview revision and let them attach to the final published revision later.

<gtkhost:copy id="editor-gtk-history">
Checkpoint Editor::checkpoint() const {
    auto row = whole_selection ? std::optional{static_cast<size_t>(gtk_adjustment_get_value(rows))}
                               : std::nullopt;
    std::optional<std::pair<size_t, Viewport>> reading;
    if (!row && !positioning && gtk_widget_get_mapped(GTK_WIDGET(view))) {
        GdkRectangle visible, glyph;
        GtkTextIter first;
        gtk_text_view_get_visible_rect(view, &visible);
        gtk_text_view_get_iter_at_location(view, &first, visible.x, visible.y);
        const auto offset = size_t(gtk_text_iter_get_offset(&first));
        if (offset < boundaries.size()) {
            gtk_text_view_get_iter_location(view, &first, &glyph);
            const auto source = boundaries[offset];
            GtkTextIter caret;
            GdkRectangle cursor;
            gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
            gtk_text_view_get_cursor_locations(view, &caret, &cursor, nullptr);
            const bool caret_visible = !parked && cursor.x >= visible.x && cursor.x < visible.x + visible.width
                && cursor.y >= visible.y && cursor.y < visible.y + visible.height;
            reading = std::pair{source, Viewport{visible.y - glyph.y,
                gtk_adjustment_get_value(native_horizontal) - glyph.x, true, source, caret_visible}};
        }
    }
    return {retain_source(), selection(), row, reading};
}

bool Editor::restore(const Checkpoint &point) {
    if (hick_editor_restore(source.get(), snapshot.get(), point.source.get()) != HICK_EDITOR_OK)
        return false;
    snapshot.reset(hick_editor_snapshot(source.get()));
    rich_changed();
    return show_checkpoint(point);
}

bool Editor::show_checkpoint(const Checkpoint &point) {
    if (point.whole_selection_row)
        return show(*point.whole_selection_row, std::nullopt, std::nullopt, true);
    size_t line;
    if (point.reading && hick_editor_line_at(snapshot.get(), point.reading->first, &line) == HICK_EDITOR_OK)
        return show(line, point.reading->first, std::nullopt, false,
                    point.reading->second, point.selection);
    const auto [anchor, caret] = point.selection;
    return hick_editor_line_at(snapshot.get(), caret, &line) == HICK_EDITOR_OK &&
           show(line, caret, anchor);
}

void Editor::update_history_actions() {
    const bool editable = !preediting && gtk_text_view_get_editable(view);
    const bool undo = is_collaborative() ? can_replay_replica(true) : history_cursor > 0;
    const bool redo = is_collaborative() ? can_replay_replica(false) : history_cursor < history.size();
    gtk_widget_action_set_enabled(GTK_WIDGET(view), "text.undo", editable && undo);
    gtk_widget_action_set_enabled(GTK_WIDGET(view), "text.redo", editable && redo);
    update_find_actions();
}

bool Editor::finish_plain_action(const Checkpoint &before, bool failed) {
    const auto staged = std::exchange(plain_draft, std::nullopt);
    if (!staged) return true;
    bool committed = false;
    if (!failed && gtk_text_view_get_editable(view)) {
        if (staged->new_end - staged->first <= window_units) {
            const auto replacement = read(snapshot.get(), staged->first, staged->new_end);
            if (replacement)
                committed = replace_source(before.source.get(), staged->first, staged->old_end, *replacement);
        } else {
            // An unusually wide action still publishes atomically by sharing
            // rope nodes; it does not copy an unbounded envelope on the UI path.
            committed = hick_editor_restore(source.get(), before.source.get(), snapshot.get()) == HICK_EDITOR_OK;
            if (committed) snapshot = retain_source();
        }
    }
    if (!committed) {
        snapshot = retain_source();
        if (!show_checkpoint(before)) show(0);
    }
    rich_changed();
    update_history_actions();
    return committed;
}

void Editor::finish_action() {
    auto before = std::exchange(pending, std::nullopt);
    schedule_primary();
    const auto failed = std::exchange(refused, false);
    if (before && (code_wrap || prose_wrap)) {
        wrap_dirty = true;
        schedule_scroll();
    }
    if (before && is_collaborative()) {
        finish_replica_action(*before, failed);
        return;
    }
    if (before && plain_draft && !finish_plain_action(*before, failed)) return;
    if (!before || hick_editor_snapshot_matches(before->source.get(), snapshot.get()))
        return;
    if (failed) {
        restore(*before);
        return;
    }
    history.erase(history.begin() + history_cursor, history.end());
    auto after = checkpoint();
    const bool visible_edit = before->reading && before->reading->second.reveal_caret;
    if (after.reading) after.reading->second.reveal_caret = visible_edit;
    history.push_back({std::move(*before), std::move(after)});
    if (history.size() > 128)
        history.pop_front();
    history_cursor = history.size();
    update_history_actions();
    schedule_primary();
}

void Editor::replay(bool backward) {
    if (installing || grouping || pending || preediting || !gtk_text_view_get_editable(view))
        return;
    if (is_collaborative()) {
        replay_replica(backward);
        return;
    }
    if (backward && history_cursor > 0 && restore(history[history_cursor - 1].before))
        --history_cursor;
    if (!backward && history_cursor < history.size() && restore(history[history_cursor].after))
        ++history_cursor;
    update_history_actions();
}

struct HistoryTextView {
    GtkTextView parent;
};

using HistoryTextViewClass = GtkTextViewClass;
#if GTK_CHECK_VERSION(4, 22, 0)
void source_accessible_text_init(GtkAccessibleTextInterface *api);
G_DEFINE_TYPE_WITH_CODE(HistoryTextView, history_text_view, GTK_TYPE_TEXT_VIEW,
    G_IMPLEMENT_INTERFACE(GTK_TYPE_ACCESSIBLE_TEXT, source_accessible_text_init))
#else
G_DEFINE_TYPE(HistoryTextView, history_text_view, GTK_TYPE_TEXT_VIEW)
#endif

void history_text_view_init(HistoryTextView *) {}

void history_text_view_class_init(HistoryTextViewClass *klass) {
    GTK_WIDGET_CLASS(klass)->realize = +[](GtkWidget *widget) {
        GTK_WIDGET_CLASS(history_text_view_parent_class)->realize(widget);
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (!editor) return;
        editor->primary_clipboard = GDK_CLIPBOARD(g_object_ref(gtk_widget_get_primary_clipboard(widget)));
        const bool guarded = std::exchange(editor->installing, true);
        gtk_text_buffer_remove_selection_clipboard(editor->buffer, editor->primary_clipboard);
        editor->installing = guarded;
        g_signal_connect(editor->primary_clipboard, "changed", G_CALLBACK(+[](GdkClipboard *clipboard, gpointer data) {
            auto &editor = *static_cast<Editor *>(data);
            if (editor.primary_changing || !editor.primary_content
                || gdk_clipboard_get_content(clipboard) == editor.primary_content) return;
            g_clear_object(&editor.primary_content);
            if (editor.primary_idle) g_source_remove(std::exchange(editor.primary_idle, 0));
            const auto caret = editor.selection().caret;
            const bool guarded = std::exchange(editor.installing, true);
            GtkTextIter at;
            gtk_text_buffer_get_iter_at_mark(editor.buffer, &at, gtk_text_buffer_get_insert(editor.buffer));
            gtk_text_buffer_place_cursor(editor.buffer, &at);
            editor.whole_selection = false;
            editor.parked = Selection();
            editor.parked->anchor = editor.parked->caret = caret;
            editor.installing = guarded;
            ++editor.selection_version;
            editor.schedule_presence();
        }), editor);
        editor->schedule_primary();
    };
    GTK_WIDGET_CLASS(klass)->unrealize = +[](GtkWidget *widget) {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (editor && editor->primary_clipboard) {
            auto *clipboard = GDK_CLIPBOARD(g_object_ref(editor->primary_clipboard));
            editor->release_primary();
            gtk_text_buffer_add_selection_clipboard(editor->buffer, clipboard);
            g_object_unref(clipboard);
        }
        GTK_WIDGET_CLASS(history_text_view_parent_class)->unrealize(widget);
    };
    GTK_WIDGET_CLASS(klass)->size_allocate = +[](GtkWidget *widget, int width, int height, int baseline) {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        const bool changed = editor && std::exchange(editor->allocated_width, width) != width;
        const bool restore = changed && gtk_text_view_get_wrap_mode(GTK_TEXT_VIEW(widget)) != GTK_WRAP_NONE
            && editor->remember_reading_position();
        GTK_WIDGET_CLASS(history_text_view_parent_class)->size_allocate(widget, width, height, baseline);
        if (changed && editor->horizontal_row) {
            editor->horizontal_reference.reset();
            editor->deferred_column = size_t(gtk_adjustment_get_value(editor->columns));
        }
        if (changed && editor->prose_wrap) editor->wrap_dirty = true;
        if (restore || (changed && (editor->prose_wrap || editor->horizontal_row))) editor->schedule_scroll();
    };
    GTK_WIDGET_CLASS(klass)->css_changed = +[](GtkWidget *widget, GtkCssStyleChange *change) {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (editor && editor->prose_wrap) editor->remember_reading_position();
        GTK_WIDGET_CLASS(history_text_view_parent_class)->css_changed(widget, change);
        if (editor && editor->prose_wrap) { editor->wrap_dirty = true; editor->schedule_scroll(); }
    };
#ifdef HICK_EDITOR_GTK_COLLABORATION
    klass->snapshot_layer = +[](GtkTextView *view, GtkTextViewLayer layer, GtkSnapshot *snapshot) {
        auto *parent = GTK_TEXT_VIEW_CLASS(history_text_view_parent_class);
        if (parent->snapshot_layer)
            parent->snapshot_layer(view, layer, snapshot);
        if (layer == GTK_TEXT_VIEW_LAYER_ABOVE_TEXT) {
            auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(view), owner_key));
            if (editor)
                editor->snapshot_peer_carets(snapshot);
        }
    };
#endif
    auto activate = +[](GtkWidget *widget, const char *name, GVariant *) {
        if (auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key)))
            editor->replay(g_str_equal(name, "text.undo"));
    };
    gtk_widget_class_install_action(GTK_WIDGET_CLASS(klass), "text.undo", nullptr, activate);
    gtk_widget_class_install_action(GTK_WIDGET_CLASS(klass), "text.redo", nullptr, activate);
    gtk_widget_class_install_action(GTK_WIDGET_CLASS(klass), "selection.select-all", nullptr,
        +[](GtkWidget *widget, const char *, GVariant *) {
            if (auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key)))
                editor->select_all();
        });
    gtk_widget_class_install_action(GTK_WIDGET_CLASS(klass), "search.find", nullptr,
        +[](GtkWidget *widget, const char *, GVariant *) {
            if (auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key)))
                editor->open_find();
        });
    gtk_widget_class_install_action(GTK_WIDGET_CLASS(klass), "rich.preview-table", nullptr,
        +[](GtkWidget *widget, const char *, GVariant *) {
            if (auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key)))
                editor->show_table_preview();
        });
    gtk_widget_class_install_action(GTK_WIDGET_CLASS(klass), "rich.preview-equation", nullptr,
        +[](GtkWidget *widget, const char *, GVariant *) {
            if (auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key)))
                editor->show_equation_preview();
        });
}
</gtkhost:copy>

## Select the source and copy its authored text

Select All projects the selection onto the current GtkTextBuffer and retains
its source-wide meaning while the scrollbar loads other windows. A caret or
selection change from GTK ends this mode. An exact deletion of the projected
selection removes the whole source, so Backspace and Cut affect the same
range Copy reads. Undo restores both the source and the selection mode.
Keep the logical scrollbar row in the checkpoint when the whole source is
selected. The edge of the mounted projection includes overscan and would
otherwise shift the viewport each time that selection returns.

Clipboard transfers use the source snapshot. This preserves CRLF and a lone
carriage return even though GTK displays them differently. The clipboard
provider takes ownership of a UTF-8 copy only when the user requests it.
A string containing NUL cannot be represented by GTK's text clipboard.
Keep the existing clipboard and source intact in that case. Cut also
requires successful clipboard ownership before requesting a native deletion.
Read Paste asynchronously through GDK. Keep the request tied to a revision,
the current selection and the live widget. Apply the text as one source edit
and mount the caret after it. This also keeps large pastes out of GtkTextBuffer.

## Keep native composition preparation out of authored source

GtkTextView removes a selected range before its public preedit-changed signal.
Listening only to that signal publishes a deletion before a candidate exists.
Observe the input context on the native key controller instead. Filter emission
hooks to this exact context and capture source/selection before GTK's preparation
handlers run. The native buffer may change privately, while source writes,
history groups and mark publication remain held against the captured revision.

Commit at an idle boundary after all GTK commit handlers complete: validate the same source and current write
permission, normalize the candidate once, apply one guarded source replacement
and record one local history action. A cancellation only reprojects current
source; it never restores an old revision over a newer one. Defer preedit-end to
an idle boundary so a following commit can finish first. Ordinary commits without
preedit retain the existing typing path. Keep the native context borrowed, remove
all hooks/handlers/idles on disposal, and refuse native-offset queries while the
private draft makes the old display map ambiguous.

For collaborative composition, remember relative selection boundaries under the
actual Yrs history token. Use surviving outer neighbors for the old selected
word; anchors inside deleted characters can no longer identify both ends after
Undo. On history replay, resolve the record for the item Yrs actually popped,
including when it skips an already deleted action. Keep generic replica history's
existing selection policy when no composition record exists. Only the local
candidate is undone; these selection records never restore a source snapshot or
enter the room protocol.

## Expose source text instead of a clipped accessibility window

On GTK 4.22+, the native view's text interface maps whole-source scalar positions
through the independently prepared coordinate index. Accessible text follows
authored source with CRLF collapsed and visible placeholders for lone CR/NUL;
prose folding and rich previews do not replace source in this interface. Busy
queries do not scan source to build that index. Keep native hit testing and extents for mounted
characters, translated back to source; unavailable off-window geometry refuses
instead of constructing a whole-document native layout on GTK. Logical boundaries for oversized paragraphs are prepared on the worker;
visual-line queries, including Unicode separators, use a separate native-style
worker below. Logical queries partition oversized source lines at U+2029 as GTK does. Older GTK retains its original interface.

Block the native view's window-relative insertion/deletion notifications. Once
accessibility is requested, normalize and diff immutable source on a worker;
keep readable native content and input in place. Admit only the current source,
provide exact removed/inserted payloads while notifying, then retain the announced
revision. Keep the in-flight guard through notification callbacks, which may
query the same interface; they must not queue a duplicate diff before the
announced revision advances. A late result is discarded and retried against
the latest source. The optional diagnostic trace pairs worker begin/end with
source admission using a request identity and monotonic timestamps. A Busy flag
alone cannot prove real input happened during computation; require an observed
native key result between the same worker's begin and end, then verify that its
obsolete source is refused before the current result is admitted.
Exact single-edit receipts bound the notification diff to a local source window.
Include neighboring scalars and expand both ends to valid CRLF projection
boundaries before normalizing, so edits that form or break CRLF still report
correct global offsets. Missing, oversized or incompatible receipts retain the
whole-source worker fallback. This bounds materialized delta text for qualifying
edits; it does not bound coordinate-index construction, GetText, layout or latency.
The optional trace counts payload and semantic source strings, including line
boundary probes. It does not measure allocations or total editor work.

## Prepare oversized logical boundaries off the GTK thread

A word query must see the complete paragraph, including text outside the mounted
window, without rescanning that paragraph on GTK. Build native Pango cursor,
word and sentence boundaries on an independent logical-analysis worker. Keep one UTF-8 checkpoint per 256 scalars rather than a byte offset for
every character. Logical-boundary search remains a binary search; each endpoint then
needs at most 255 local character advances. Reuse the same immutable sparse-text
mechanism as GetText, including an endpoint exactly on a checkpoint. Keep the
normalized paragraph immutable and share its bytes with
the returned GBytes; a large paragraph result does not copy or scan it on GTK.
Keep text ownership separate from cursor/word/sentence arrays, so retained byte
views do not keep those analysis arrays alive after their index is discarded.
Visual rows use current display spans independently; they do not own the logical
arrays. Returned row bytes can retain the whole normalized display buffer, just
like GetText slices. Source and style admission guards remain authoritative.

Keep a worker-prepared normalized display string as well as paragraph analysis.
Index every 256th scalar so a slice needs at most 255 local character advances
per endpoint. GBytes retains the immutable display payload, independently of
editor lifetime. No requested-range normalization or full-file copy runs on GTK
once that exact source is admitted. A small slice can retain the whole payload;
consumer lifetime is therefore part of memory cost.

An exact receipt patches copied cached display bytes using the validated local
normalized window, then rebuilds the sparse index on the worker. This still
copies and scans the complete normalized cache per edited source. It bounds GTK
getter work, not background update time or total memory; the source-read trace
does not include these cached copies. Missing or mismatched windows fall back
to full-source preparation. Never serve a prior source's text as current.

Capture the context language on GTK. Admit source and language together, and
refresh after either changes. If the language reverts while obsolete work is
pending, serve the already-valid cache and clear Busy immediately; an irrelevant
worker must not keep a valid capability unavailable. Verify each normalized paragraph against its exact
source line before caching it. GTK's native text buffer starts a new paragraph
at U+2029 and strips that delimiter from its Pango text; U+2028 remains inside
the paragraph. Preserve these logical partitions inside the immutable source-line
payload. Run Pango boundary analysis separately for each partition, then rebase
its scalar boundaries into the owning payload. Constrain every logical answer to
the selected partition so a delimiter returns the preceding paragraph's terminal
position instead of leaking into the next paragraph. Adjacent and trailing
U+2029 delimiters retain empty partitions. A non-separator line has one partition
and keeps the existing behavior. This follows the GTK 4.22.4
[paragraph-layout implementation](https://github.com/GNOME/gtk/blob/4.22.4/gtk/gtktextlayout.c)
and is checked against a live stock control below.

Most scalar positions are cursor boundaries, so storing a 32-bit offset for each
one wastes retained memory on large paragraphs. Keep one bit per scalar position,
including the terminal position, plus a sorted index of nonempty 64-bit blocks.
A successor query masks the rest of its current block, then binary-searches the
nonempty index if needed. It never scans an arbitrarily long combining run on
GTK. Once all flags are known, compare retained bitmap capacity with a sparse
32-bit offset list. If the list is cheaper, convert on the worker and release
both bitmap allocations. Sparse cursor queries use binary search. This avoids
retaining a whole bitmap for a line dominated by combining marks. Pango still
computes the same cursor flags on the worker; word/sentence
indexes and partition clamps remain unchanged. Trace actual vector capacities
for the cursor index separately from sparse byte checkpoints. These counters
exclude temporary Pango attributes, text/source storage and process RSS.
Logical paragraph analysis alone
does not establish native visual-row context; the next cache prepares that
independently for untagged paragraphs.

<gtkhost:copy id="editor-gtk-accessible-semantics">
#if GTK_CHECK_VERSION(4, 22, 0)
std::string accessible_language(GtkTextView *view) {
    auto *language = pango_context_get_language(gtk_text_view_get_ltr_context(view));
    return language ? pango_language_to_string(language) : "";
}
std::string accessible_plain_text(std::string_view source);
struct AccessibleDisplayText {
    std::string text;
    std::vector<size_t> checkpoints{0};
    size_t length = 0;
    explicit AccessibleDisplayText(std::string value) : text(std::move(value)) {
        for (size_t byte = 0; byte < text.size();) {
            byte = size_t(g_utf8_next_char(text.data() + byte) - text.data());
            if (++length % 256 == 0) checkpoints.push_back(byte);
        }
    }
    size_t byte_at(size_t scalar) const {
        scalar = std::min(scalar, length);
        size_t byte = checkpoints.at(scalar / 256);
        for (size_t n = scalar % 256; n; --n) byte = size_t(g_utf8_next_char(text.data() + byte) - text.data());
        return byte;
    }
};
GBytes *accessible_display_bytes(const std::shared_ptr<const AccessibleDisplayText> &display, size_t first, size_t last) {
    first = std::min(first, display->length); last = std::min(last, display->length);
    if (first > last) return g_bytes_new(nullptr, 0);
    const auto a = display->byte_at(first), b = display->byte_at(last);
    auto *owner = new std::shared_ptr<const AccessibleDisplayText>(display);
    return g_bytes_new_with_free_func(display->text.data() + a, b - a,
        +[](gpointer value) { delete static_cast<std::shared_ptr<const AccessibleDisplayText> *>(value); }, owner);
}
struct AccessibleSemanticIndex {
    struct Payload {
        std::shared_ptr<const AccessibleDisplayText> display;
        std::vector<uint32_t> words, sentences;
        std::vector<uint64_t> cursor_bits;
        std::vector<uint32_t> cursor_blocks, cursor_sparse;
        std::vector<std::pair<uint32_t, uint32_t>> parts;
        explicit Payload(std::string text) : display(std::make_shared<AccessibleDisplayText>(std::move(text))),
            cursor_bits((display->length + 64) / 64, 0) {}
        void add_cursor(size_t point) {
            const auto index = point / 64;
            auto &block = cursor_bits.at(index);
            if (!block) cursor_blocks.push_back(uint32_t(index));
            block |= uint64_t{1} << (point % 64);
        }
        void compact_cursors() {
            size_t count = 0;
            for (auto index : cursor_blocks) count += std::popcount(cursor_bits[index]);
            const auto bitmap_bytes = cursor_bits.capacity() * sizeof(uint64_t) + cursor_blocks.capacity() * sizeof(uint32_t);
            if (count * sizeof(uint32_t) >= bitmap_bytes) return;
            cursor_sparse.reserve(count);
            for (auto index : cursor_blocks) {
                auto bits = cursor_bits[index];
                while (bits) {
                    cursor_sparse.push_back(uint32_t(size_t(index) * 64 + std::countr_zero(bits)));
                    bits &= bits - 1;
                }
            }
            std::vector<uint64_t>().swap(cursor_bits);
            std::vector<uint32_t>().swap(cursor_blocks);
        }
        size_t cursor_after(size_t point) const {
            if (cursor_bits.empty()) {
                const auto next = std::upper_bound(cursor_sparse.begin(), cursor_sparse.end(), point);
                return next == cursor_sparse.end() ? display->length : *next;
            }
            const auto next = point + 1, index = next / 64;
            if (index >= cursor_bits.size()) return display->length;
            const auto rest = cursor_bits[index] & (~uint64_t{0} << (next % 64));
            if (rest) return index * 64 + std::countr_zero(rest);
            const auto block = std::upper_bound(cursor_blocks.begin(), cursor_blocks.end(), index);
            return block == cursor_blocks.end() ? display->length
                : size_t(*block) * 64 + std::countr_zero(cursor_bits[*block]);
        }
    };
    struct Paragraph {
        HickEditorRange source;
        size_t base;
        std::shared_ptr<const Payload> data;
        size_t byte_first = 0, byte_last = 0, scalar_length = 0;
    };
    std::string language;
    std::shared_ptr<const AccessibleDisplayText> display;
    DocumentCoordinates coordinates{nullptr, hick_editor_projection_close};
    std::vector<Paragraph> paragraphs;
    size_t source_read_bytes = 0, reused = 0, rebuilt = 0;
    bool logical_ready = false;
};
bool accessible_paragraph_slot(AccessibleSemanticIndex &index, HickEditorRange line, size_t base,
    std::shared_ptr<const AccessibleSemanticIndex::Payload> data = {}) {
    size_t end;
    if (hick_editor_projection_from_utf16(index.coordinates.get(), line.end, &end) != HICK_EDITOR_OK
        || end < base || end > index.display->length) return false;
    const auto first = index.display->byte_at(base); auto last = index.display->byte_at(end);
    const bool terminated = last > first && index.display->text[last - 1] == '\n';
    if (terminated) --last;
    const auto length = end - base - size_t(terminated);
    if (data && data->display->length != length) return false;
    index.paragraphs.push_back({line, base, std::move(data), first, last, length});
    return true;
}
bool logical_cancelled(const std::atomic_bool &cancel) { return cancel.load(std::memory_order_relaxed); }
std::shared_ptr<const AccessibleSemanticIndex::Payload> accessible_paragraph_data(std::string_view text,
    const std::string &language, const std::atomic_bool &cancel) {
    if (logical_cancelled(cancel)) return {};
    const auto length = size_t(g_utf8_strlen(text.data(), text.size()));
    if (text.size() > G_MAXINT || length >= G_MAXINT || logical_cancelled(cancel)) return {};
    auto data = std::make_shared<AccessibleSemanticIndex::Payload>(std::string(text));
    size_t begin = 0, base = 0;
    for (;;) {
        if (logical_cancelled(cancel)) return {};
        const auto separator = text.find("\xe2\x80\xa9", begin);
        const auto end = separator == std::string_view::npos ? text.size() : separator;
        const auto part = text.substr(begin, end - begin);
        const auto count = size_t(g_utf8_strlen(part.data(), part.size()));
        data->parts.emplace_back(uint32_t(base), uint32_t(base + count));
        std::vector<PangoLogAttr> attrs(count + 1);
        const bool trace_pango = count > window_units && g_getenv("HICKORY_A11Y_TRACE_DELTA");
        if (trace_pango) g_printerr("A11Y_LOGICAL token=%p stage=pango-begin time_us=%" G_GINT64_FORMAT "\n",
            static_cast<const void *>(&cancel), g_get_monotonic_time());
        pango_get_log_attrs(part.data(), int(part.size()), -1,
            language.empty() ? nullptr : pango_language_from_string(language.c_str()), attrs.data(), int(attrs.size()));
        if (trace_pango) g_printerr("A11Y_LOGICAL token=%p stage=pango-end time_us=%" G_GINT64_FORMAT "\n",
            static_cast<const void *>(&cancel), g_get_monotonic_time());
        if (logical_cancelled(cancel)) return {};
        for (size_t at = 0; at <= count; ++at) {
            if (!(at % 1024) && logical_cancelled(cancel)) return {};
            if (attrs[at].is_cursor_position) data->add_cursor(base + at);
            if (attrs[at].is_word_start) data->words.push_back(uint32_t(base + at));
            if (attrs[at].is_sentence_start) data->sentences.push_back(uint32_t(base + at));
        }
        if (separator == std::string_view::npos) break;
        begin = end + 3; base += count + 1;
    }
    if (logical_cancelled(cancel)) return {};
    data->compact_cursors();
    return logical_cancelled(cancel) ? nullptr : data;
}
std::shared_ptr<const AccessibleSemanticIndex> prepare_accessible_semantics(
    const HickEditorSnapshot *source, const std::string &display, const std::string &language, size_t source_read_bytes = 0) {
    auto result = std::make_shared<AccessibleSemanticIndex>(); result->language = language;
    result->source_read_bytes = source_read_bytes;
    result->display = std::make_shared<AccessibleDisplayText>(display);
    result->coordinates = DocumentCoordinates(hick_editor_projection_open(source), hick_editor_projection_close);
    if (!result->coordinates) return result;
    size_t begin = 0, base = 0;
    while (begin < display.size()) {
        const auto found = display.find('\n', begin);
        const auto end = found == std::string::npos ? display.size() : found;
        const bool terminated = found != std::string::npos;
        const std::string_view text(display.data() + begin, end - begin);
        const auto length = size_t(g_utf8_strlen(text.data(), text.size()));
        if (text.size() > window_units) {
            size_t first, last, row; HickEditorRange line;
            if (hick_editor_projection_to_utf16(result->coordinates.get(), base, &first) == HICK_EDITOR_OK
                && hick_editor_projection_to_utf16(result->coordinates.get(), base + length + size_t(terminated), &last) == HICK_EDITOR_OK
                && hick_editor_line_at(source, first, &row) == HICK_EDITOR_OK
                && hick_editor_line_utf16(source, row, &line) == HICK_EDITOR_OK
                && line.start == first && line.end == last && last - first > window_units) {
                result->paragraphs.push_back({line, base, {}, begin, end, length}); ++result->rebuilt;
            }
        }
        base += length + size_t(terminated); begin = end + size_t(terminated);
    }
    result->logical_ready = result->paragraphs.empty();
    return result;
}

</gtkhost:copy>

After admission, validate the paragraph range, source revision and language
before using the cache. Binary-search logical boundaries and index byte offsets
directly. Give each returned GBytes a shared owner of the immutable cache so its
range remains valid across later analysis or editor teardown. These queries do
not change native text, selection or reading position.

`--accessibility-logical-only NEW_DIRECTORY` compares character, word, sentence
and paragraph ranges with stock GTK on a long mixed-script paragraph. It checks
reading/selection preservation, a language change reverted before worker
admission, and paragraph bytes held after the editor's weak root is released.
The normal granularity profile still includes visual-line queries; this logical
profile does not establish row-layout or separator-sensitive model parity.

For an exact single edit, reuse paragraph payloads wholly outside the replaced
source interval. Recheck each shifted range against the new source's line and
LF boundaries, and calculate its new projected base through the new index.
Rebuild affected lines, including joins and splits; never infer unchanged text
from a missing receipt. Language changes keep the complete rebuild path.
The index retains its source coordinates, while returned GBytes retains only
its paragraph payload, so retaining a word does not retain the source revision.

<gtkhost:copy id="editor-gtk-accessible-semantic-edits">
bool accessible_paragraph_range(const HickEditorSnapshot *source, HickEditorRange line, size_t &materialized_bytes) {
    size_t row; HickEditorRange actual;
    if (hick_editor_line_at(source, line.start, &row) != HICK_EDITOR_OK
        || hick_editor_line_utf16(source, row, &actual) != HICK_EDITOR_OK
        || actual.start != line.start || actual.end != line.end) return false;
    const auto boundary = [&](size_t point) {
        const auto text = read(source, point - 1, point);
        if (text) materialized_bytes += text->size();
        return text == "\n";
    };
    return (!line.start || boundary(line.start))
        && (line.end == hick_editor_utf16_length(source) || boundary(line.end));
}
std::shared_ptr<const AccessibleSemanticIndex> update_accessible_semantics(
    const AccessibleSemanticIndex &previous, const HickEditorSnapshot *source, DocumentCoordinates coordinates,
    HickEditorRange removed, HickEditorRange inserted, size_t base, const std::string &before, const std::string &after) {
    if (!previous.display || base > previous.display->length) return {};
    const auto old_length = size_t(g_utf8_strlen(before.data(), before.size()));
    if (old_length > previous.display->length - base) return {};
    const auto display_first = previous.display->byte_at(base), display_last = previous.display->byte_at(base + old_length);
    if (std::string_view(previous.display->text).substr(display_first, display_last - display_first) != before) return {};
    std::string text;
    text.reserve(previous.display->text.size() - (display_last - display_first) + after.size());
    text.append(previous.display->text, 0, display_first); text += after;
    text.append(previous.display->text, display_last, std::string::npos);
    auto result = std::make_shared<AccessibleSemanticIndex>(); result->language = previous.language;
    result->display = std::make_shared<AccessibleDisplayText>(std::move(text));
    result->coordinates = std::move(coordinates);
    if (result->display->length != hick_editor_projection_length(result->coordinates.get())) return {};
    for (const auto &paragraph : previous.paragraphs) {
        auto line = paragraph.source;
        if (line.end <= removed.start) {}
        else if (line.start >= removed.end) {
            line.start = inserted.end + (line.start - removed.end);
            line.end = inserted.end + (line.end - removed.end);
        } else continue;
        size_t base;
        if (accessible_paragraph_range(source, line, result->source_read_bytes)
            && hick_editor_projection_from_utf16(result->coordinates.get(), line.start, &base) == HICK_EDITOR_OK) {
            if (!accessible_paragraph_slot(*result, line, base, paragraph.data)) return {};
            if (paragraph.data) ++result->reused; else ++result->rebuilt;
        }
    }
    size_t first, last;
    if (hick_editor_line_at(source, inserted.start, &first) != HICK_EDITOR_OK
        || hick_editor_line_at(source, inserted.end, &last) != HICK_EDITOR_OK) return {};
    for (size_t row = first; row <= last; ++row) {
        HickEditorRange line; size_t base;
        if (hick_editor_line_utf16(source, row, &line) != HICK_EDITOR_OK) return {};
        if (line.end - line.start <= window_units || !accessible_paragraph_range(source, line, result->source_read_bytes)) continue;
        if (std::any_of(result->paragraphs.begin(), result->paragraphs.end(), [&](const auto &p) {
            return p.source.start == line.start && p.source.end == line.end; })) continue;
        if (hick_editor_projection_from_utf16(result->coordinates.get(), line.start, &base) != HICK_EDITOR_OK
            || !accessible_paragraph_slot(*result, line, base)) return {};
        ++result->rebuilt;
    }
    std::sort(result->paragraphs.begin(), result->paragraphs.end(), [](const auto &a, const auto &b) { return a.source.start < b.source.start; });
    result->logical_ready = std::all_of(result->paragraphs.begin(), result->paragraphs.end(), [](const auto &p) { return bool(p.data); });
    return result;
}
</gtkhost:copy>

## Attach paragraph analysis after text admission

Current normalized text must not wait for word or sentence analysis. The text
worker plans oversized paragraph spans and reuses proven unchanged payloads,
then admits display bytes and text notifications immediately. A separate worker
fills missing Pango payloads from those immutable display spans. No second large
source read or normalization is needed. GetText stays current and available
while logical analysis is Busy. Missing logical payloads refuse independently.

Admit paragraph analysis only for the exact source, language and index it was
requested from. A late reply must not overwrite a newer text cache. Retain a
weak native view and a strong root during delivery, with one logical job in
flight per editor. An obsolete job can finish, then queue the latest index;
a valid current cache remains usable even while irrelevant work is pending.
The text trace counts planned rebuilds; the logical trace counts completed ones.

An obsolete or closed editor must not finish collecting a logical result just to
discard it. Give each request a fresh shared atomic cancellation token. On GTK,
request cancellation after source/index/language invalidation, or before the
editor tears down. On the worker, check before expensive stages, after each
noninterruptible Pango call, between paragraphs and every 1,024 collected flags.
Discard the entire partial result when cancelled; never mark a partial index
ready. A token is one-way and only describes cancellation, so relaxed atomic
access is sufficient; immutable request data still carries its own ownership.

Keep one logical worker in flight and retain all source/language/index admission
guards, including the cancellation flag itself. Reset the editor's active token
and index before scheduling the latest work. Pango analysis and text/index
construction are not interruptible here: cancellation is cooperative, not an
instant stop or a concurrency increase. Diagnostics identify each token and
report discarded result capacities as zero, independently of task-held input.
For oversized Pango partitions, trace entry/exit so an external driver can deliver
a real key or close the native editor during that actual call. Earlier cooperative
stops are valid, but cannot be required to outlive a later current-text read.
Keep the original timing guard by synchronizing this focused replay at Pango
entry, without introducing a worker barrier or artificial delay.

<gtkhost:copy id="editor-gtk-accessible-logical-worker">
#if GTK_CHECK_VERSION(4, 22, 0)
struct AccessibleLogicalRequest {
    Snapshot source;
    std::shared_ptr<const AccessibleSemanticIndex> index;
    GWeakRef view;
    std::shared_ptr<std::atomic_bool> cancel;
    AccessibleLogicalRequest(Snapshot source, std::shared_ptr<const AccessibleSemanticIndex> index, GtkTextView *widget,
        std::shared_ptr<std::atomic_bool> cancel)
        : source(std::move(source)), index(std::move(index)), cancel(std::move(cancel)) {
        g_weak_ref_init(&view, G_OBJECT(widget));
        if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
            g_printerr("A11Y_LOGICAL job=%p stage=queued time_us=%" G_GINT64_FORMAT " token=%p\n",
                static_cast<const void *>(this), g_get_monotonic_time(), static_cast<const void *>(this->cancel.get()));
    }
    ~AccessibleLogicalRequest() {
        g_weak_ref_clear(&view); index.reset(); source.reset();
        if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
            g_printerr("A11Y_LOGICAL job=%p stage=release time_us=%" G_GINT64_FORMAT "\n", static_cast<const void *>(this), g_get_monotonic_time());
    }
};
void Editor::cancel_accessible_logical(const char *reason) {
    if (accessible_logical_cancel && !accessible_logical_cancel->exchange(true, std::memory_order_relaxed)
        && g_getenv("HICKORY_A11Y_TRACE_DELTA"))
        g_printerr("A11Y_LOGICAL cancel_requested token=%p time_us=%" G_GINT64_FORMAT " reason=%s\n",
            static_cast<const void *>(accessible_logical_cancel.get()), g_get_monotonic_time(), reason);
}
void Editor::prepare_accessible_logical() {
    if (!accessible_semantics || accessible_semantics->logical_ready || accessible_logical_pending
        || !hick_editor_projection_matches(accessible_semantics->coordinates.get(), published_snapshot())) return;
    accessible_logical_pending = true;
    accessible_logical_cancel = std::make_shared<std::atomic_bool>(false);
    accessible_logical_index = accessible_semantics;
    auto *task = g_task_new(nullptr, nullptr, +[](GObject *, GAsyncResult *answer, gpointer) {
        auto &request = *static_cast<AccessibleLogicalRequest *>(g_task_get_task_data(G_TASK(answer)));
        std::unique_ptr<AccessibleSemanticIndex> result(static_cast<AccessibleSemanticIndex *>(g_task_propagate_pointer(G_TASK(answer), nullptr)));
        auto *widget = g_weak_ref_get(&request.view);
        if (!widget) {
            if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
                g_printerr("A11Y_LOGICAL job=%p stage=discard time_us=%" G_GINT64_FORMAT " reason=widget-gone\n",
                    static_cast<const void *>(&request), g_get_monotonic_time());
            return;
        }
        if (auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key))) {
            const std::unique_ptr<GtkWidget, decltype(&g_object_unref)> keep(GTK_WIDGET(g_object_ref(editor->root)), g_object_unref);
            const bool current_source = hick_editor_snapshot_matches(request.source.get(), editor->published_snapshot());
            const bool current_index = editor->accessible_semantics == request.index;
            const bool current_language = request.index->language == accessible_language(editor->view);
            const bool cancelled = logical_cancelled(*request.cancel);
            const bool admit = result && !cancelled && current_source && current_index && current_language
                && !editor->installing && !editor->grouping && !editor->pending && !editor->preediting && !editor->ime_checkpoint;
            if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
                g_printerr("A11Y_LOGICAL job=%p stage=deliver time_us=%" G_GINT64_FORMAT " source=%d admitted=%d index=%d language=%d cancelled=%d\n",
                    static_cast<const void *>(&request), g_get_monotonic_time(), current_source, admit, current_index, current_language, cancelled);
            if (admit) editor->accessible_semantics = std::shared_ptr<const AccessibleSemanticIndex>(std::move(result));
            editor->accessible_logical_pending = false;
            editor->accessible_logical_cancel.reset(); editor->accessible_logical_index.reset();
            editor->accessibility_changed();
        } else if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
            g_printerr("A11Y_LOGICAL job=%p stage=discard time_us=%" G_GINT64_FORMAT " reason=owner-gone\n",
                static_cast<const void *>(&request), g_get_monotonic_time());
        g_object_unref(widget);
    }, nullptr);
    Snapshot source(hick_editor_preview_replace(published_snapshot(), 0, 0, nullptr, 0), hick_editor_release);
    g_task_set_task_data(task, new AccessibleLogicalRequest(std::move(source), accessible_semantics, view, accessible_logical_cancel),
        +[](gpointer value) { delete static_cast<AccessibleLogicalRequest *>(value); });
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer value, GCancellable *) {
        const auto &request = *static_cast<AccessibleLogicalRequest *>(value);
        if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
            g_printerr("A11Y_LOGICAL job=%p stage=begin time_us=%" G_GINT64_FORMAT "\n",
                static_cast<const void *>(&request), g_get_monotonic_time());
        auto result = std::make_unique<AccessibleSemanticIndex>();
        result->language = request.index->language; result->display = request.index->display;
        result->coordinates = DocumentCoordinates(hick_editor_projection_open(request.source.get()), hick_editor_projection_close);
        result->paragraphs = request.index->paragraphs; result->source_read_bytes = request.index->source_read_bytes;
        result->reused = request.index->reused;
        for (auto &paragraph : result->paragraphs) {
            if (logical_cancelled(*request.cancel)) break;
            if (paragraph.data) continue;
            const auto &text = result->display->text;
            if (paragraph.byte_first <= paragraph.byte_last && paragraph.byte_last <= text.size()) {
                paragraph.data = accessible_paragraph_data(std::string_view(text).substr(paragraph.byte_first,
                    paragraph.byte_last - paragraph.byte_first), result->language, *request.cancel);
                if (paragraph.data) ++result->rebuilt;
            }
        }
        const bool cancelled = logical_cancelled(*request.cancel);
        if (cancelled) result.reset(); else result->logical_ready = true;
        if (g_getenv("HICKORY_A11Y_TRACE_DELTA")) {
            size_t byte_index_bytes = 0;
            if (result) for (const auto &paragraph : result->paragraphs)
                if (paragraph.data) byte_index_bytes += paragraph.data->display->checkpoints.capacity() * sizeof(size_t);
            size_t cursor_index_bytes = 0, cursor_sparse_bytes = 0;
            if (result) for (const auto &paragraph : result->paragraphs) {
                if (!paragraph.data) continue;
                const auto sparse = paragraph.data->cursor_sparse.capacity() * sizeof(uint32_t);
                cursor_sparse_bytes += sparse;
                cursor_index_bytes += paragraph.data->cursor_bits.capacity() * sizeof(uint64_t)
                    + paragraph.data->cursor_blocks.capacity() * sizeof(uint32_t) + sparse;
            }
            g_printerr("A11Y_LOGICAL job=%p stage=end time_us=%" G_GINT64_FORMAT " rebuilt=%zu byte_index_bytes=%zu cursor_index_bytes=%zu cursor_sparse_bytes=%zu cancelled=%d\n",
                static_cast<const void *>(&request), g_get_monotonic_time(), result ? result->rebuilt : 0, byte_index_bytes, cursor_index_bytes, cursor_sparse_bytes, cancelled);
        }
        g_task_return_pointer(task, result.release(), +[](gpointer value) { delete static_cast<AccessibleSemanticIndex *>(value); });
    });
    g_object_unref(task);
}
#endif
</gtkhost:copy>

## Yield native rows without keeping every glyph alive

Accessible LINE needs source ranges after shaping, not every paragraph glyph.
We can release completed Pango pieces while retaining their absolute byte ranges.
Use the same producer for other native row consumers: each callback borrows a
Pango line only for that call, with its byte base in the immutable paragraph.
The caller copies the fields it needs and keeps the source/style admission guard.

Chunk only large, zero-indent LTR paragraphs without mirrored characters, explicit
bidi context, Arabic-number types or internal paragraph breaks. A strong LTR
character makes the paragraph direction independent of the piece's first word.
Other text keeps the complete native paragraph. Choose piece ends at spaces
followed by a letter or number, and grow past a long word when no such boundary
is available. This is a nominal glyph budget, not an absolute allocation bound.

<gtkhost:copy id="editor-gtk-native-row-boundaries">
#if GTK_CHECK_VERSION(4, 22, 0)
constexpr size_t native_paragraph_chunk_bytes = 32768;

bool simple_native_ltr_paragraph(std::string_view text) {
    bool strong = false;
    for (const char *at=text.data(); at<text.data()+text.size(); at=g_utf8_next_char(at)) {
        const auto c=g_utf8_get_char(at);
        if (c=='\n' && g_utf8_next_char(at)==text.data()+text.size()) continue;
        gunichar mirror;
        if (c<0x20 || c==0x85 || c==0x2028 || c==0x2029 || g_unichar_get_mirror_char(c,&mirror)) return false;
        const auto type=pango_bidi_type_for_unichar(c);
        strong |= type==PANGO_BIDI_TYPE_L;
        switch(type) {
        case PANGO_BIDI_TYPE_L: case PANGO_BIDI_TYPE_EN: case PANGO_BIDI_TYPE_ES: case PANGO_BIDI_TYPE_ET:
        case PANGO_BIDI_TYPE_CS: case PANGO_BIDI_TYPE_NSM: case PANGO_BIDI_TYPE_WS: case PANGO_BIDI_TYPE_ON:
        case PANGO_BIDI_TYPE_BN: break;
        default: return false;
        }
    }
    return strong;
}

size_t native_paragraph_chunk_end(std::string_view text, size_t first, size_t target, size_t minimum) {
    if (target>=text.size()) return text.size();
    auto space=text.rfind(' ',target-1);
    while (space!=std::string_view::npos && space>=first) {
        const auto next=space+1;
        if (next<=minimum) break;
        if (g_unichar_isalnum(g_utf8_get_char(text.data()+next))) return next;
        if (!space) break;
        space=text.rfind(' ',space-1);
    }
    space=text.find(' ',target);
    while (space!=std::string_view::npos) {
        const auto next=space+1;
        if (next>=text.size() || g_unichar_isalnum(g_utf8_get_char(text.data()+next))) return next;
        space=text.find(' ',next);
    }
    return text.size();
}

</gtkhost:copy>

Configure each layout from the copied worker context and existing native wrap
settings. The whole-paragraph path preserves native handling for complex context.
Validate the borrowed line's byte range before the callback; a rejected callback
stops production so its caller can discard partial output. The byte-oriented
interface leaves UTF-16 and accessible scalar mapping with their owning callers.

<gtkhost:copy id="editor-gtk-native-row-visitor">
using NativeParagraphRowSink = std::function<bool(size_t, const PangoLayoutLine *)>;

bool visit_native_paragraph_rows(std::string_view text, PangoContext *context, int width, int indent,
    GtkWrapMode wrap, PangoTabArray *tabs, const NativeParagraphRowSink &emit) {
    if (!context || text.size()>G_MAXINT || width<=0 || width>G_MAXINT/PANGO_SCALE
        || indent>G_MAXINT/PANGO_SCALE || indent<G_MININT/PANGO_SCALE) return false;
    const auto layout_for = [&](std::string_view part, bool fixed_direction) {
        std::unique_ptr<PangoLayout,decltype(&g_object_unref)> layout(pango_layout_new(context),g_object_unref);
        pango_layout_set_text(layout.get(),part.empty() ? "" : part.data(),int(part.size()));
        pango_layout_set_width(layout.get(),wrap==GTK_WRAP_NONE ? -1 : width*PANGO_SCALE);
        pango_layout_set_indent(layout.get(),indent*PANGO_SCALE);
        pango_layout_set_tabs(layout.get(),tabs);
        pango_layout_set_wrap(layout.get(),wrap==GTK_WRAP_CHAR ? PANGO_WRAP_CHAR : wrap==GTK_WRAP_WORD ? PANGO_WRAP_WORD : PANGO_WRAP_WORD_CHAR);
        pango_layout_set_auto_dir(layout.get(),!fixed_direction);
        return layout;
    };
    const auto emit_line = [&](size_t first, size_t size, const PangoLayoutLine *line) {
        if (line->start_index<0 || line->length<0 || size_t(line->start_index)>size
            || size_t(line->length)>size-size_t(line->start_index)) return false;
        return emit(first,line);
    };
    const bool chunked = text.size()>native_paragraph_chunk_bytes && !indent && wrap!=GTK_WRAP_NONE
        && simple_native_ltr_paragraph(text);
    if (!chunked) {
        const auto layout=layout_for(text,false);
        for (auto *node=pango_layout_get_lines_readonly(layout.get()); node; node=node->next)
            if (!emit_line(0,text.size(),static_cast<const PangoLayoutLine *>(node->data))) return false;
        return true;
    }
</gtkhost:copy>

For eligible text, fix each piece to the already-established LTR base direction.
Keep the last row provisional until the following piece supplies its continuation.
If a piece has no completed row, enlarge it and require the boundary to advance;
otherwise a short tail before a long word could repeat forever. Restore the
borrowed worker context's direction on every exit. No GTK view or mutable editor
state crosses into this producer.

<gtkhost:copy id="editor-gtk-native-row-chunks">
    struct RestoreDirection {
        PangoContext *context; PangoDirection direction;
        ~RestoreDirection() { pango_context_set_base_dir(context,direction); }
    } restore{context,pango_context_get_base_dir(context)};
    pango_context_set_base_dir(context,PANGO_DIRECTION_LTR);
    size_t first=0;
    while (first<text.size()) {
        auto end=native_paragraph_chunk_end(text,first,first+std::min(native_paragraph_chunk_bytes,text.size()-first),first);
        size_t next=first;
        for (;;) {
            const auto layout=layout_for(text.substr(first,end-first),true);
            auto *lines=pango_layout_get_lines_readonly(layout.get());
            const bool final=end==text.size();
            if (!final && (!lines || !lines->next)) {
                const auto target=end+std::min(std::max(native_paragraph_chunk_bytes,end-first),text.size()-end);
                end=native_paragraph_chunk_end(text,first,target,end);
                continue;
            }
            for (auto *node=lines; node; node=node->next) {
                const auto *line=static_cast<const PangoLayoutLine *>(node->data);
                if (!final && !node->next) {
                    if (line->start_index<0 || size_t(line->start_index)>end-first) return false;
                    next=first+size_t(line->start_index);
                    break;
                }
                if (!emit_line(first,end-first,line)) return false;
            }
            if (final) next=text.size();
            break;
        }
        if (next<=first) return false;
        first=next;
    }
    return true;
}
#endif

</gtkhost:copy>

## Prepare native visual ranges independently of logical analysis

A LINE query depends on native width and font settings as well as source.
Capture copied style and an immutable current-text span on GTK, then shape it
with an isolated PangoCairo map on a worker. No completed word/cursor payload is
required. The worker reads an owned span of the current normalized display;
GetTextAt LINE returns a retained current-display slice without copying on GTK. Cache local row ranges by exact source line and style, independently
of logical-index replacement. Retain current display text only in the request;
the completed row index needs its source/style/range and row boundaries. Cache scalar row ranges separately so word
queries and shared paragraph bytes do not depend on layout completion. Admission
requires the same source and native style; keep only a weak view in flight and
retain the root during delivery. A stale result refuses and a later query queues
the current request. Neither admission nor querying remounts or scrolls content.

This first native-row path handles untagged paragraphs. Refuse tag-bearing native
buffers rather than assert that copied base style describes arbitrary tag spans.
Let Pango retain Unicode line/paragraph separator breaks even without wrapping;
its row lengths exclude the separator scalar, matching stock LINE ranges.
Logical granularities use the separately prepared U+2029 partitions above. For untagged text
without wrapping or separators/control breaks (tabs allowed), LINE is the complete source paragraph;
return that range on the worker without font shaping. Cache unsupported outcomes
by source and style so repeated queries do not repeatedly launch unusable work. Busy describes
pending requested layout work while readable text and unrelated input stay live.
While native edits or composition are provisional, refuse cached rows as well:
committed source alone does not describe that temporary layout. Verify that
preedit refusal leaves committed GetText readable and cancellation restores the
cached row. Signal replay checks this guard; it does not prove system-IME parity.

Walk Pango's borrowed line list once when collecting source ranges. Fetching each
line by index repeatedly walks the same linked list and becomes expensive on an
oversized wrapped paragraph. The layout retains ownership throughout collection;
we copy only scalar start/end ranges. Native shaping, source/style admission and
late-result rejection keep their existing guards.

<gtkhost:copy id="editor-gtk-accessible-visual-rows">
#if GTK_CHECK_VERSION(4, 22, 0)
struct AccessibleRowsStyle {
    int width, indent; GtkWrapMode wrap; guint serial, map_serial;
    PangoDirection direction; PangoGravity gravity; PangoGravityHint hint;
    bool round; double dpi; cairo_font_type_t type;
    std::string language, tab_key;
    std::optional<PangoMatrix> matrix;
    std::unique_ptr<PangoFontDescription, decltype(&pango_font_description_free)> font{nullptr, pango_font_description_free};
    std::unique_ptr<cairo_font_options_t, decltype(&cairo_font_options_destroy)> options{nullptr, cairo_font_options_destroy};
    std::unique_ptr<PangoTabArray, decltype(&pango_tab_array_free)> tabs{nullptr, pango_tab_array_free};
    static std::shared_ptr<AccessibleRowsStyle> capture(GtkTextView *view) {
        if (!gtk_widget_get_mapped(GTK_WIDGET(view))
            || gtk_text_tag_table_get_size(gtk_text_buffer_get_tag_table(gtk_text_view_get_buffer(view))) != 0) return {};
        auto *context = gtk_text_view_get_ltr_context(view);
        auto *map = pango_context_get_font_map(context);
        auto *description = pango_context_get_font_description(context);
        if (!PANGO_IS_CAIRO_FONT_MAP(map) || !description) return {};
        GdkRectangle visible; gtk_text_view_get_visible_rect(view, &visible);
        const auto width = gint64(visible.width) - 1 - gtk_text_view_get_left_margin(view) - gtk_text_view_get_right_margin(view);
        if (width <= 0 || width > G_MAXINT / PANGO_SCALE) return {};
        auto style = std::make_shared<AccessibleRowsStyle>();
        style->width = int(width); style->indent = gtk_text_view_get_indent(view); style->wrap = gtk_text_view_get_wrap_mode(view);
        style->serial = pango_context_get_serial(context); style->map_serial = pango_font_map_get_serial(map);
        style->direction = pango_context_get_base_dir(context); style->gravity = pango_context_get_base_gravity(context);
        style->hint = pango_context_get_gravity_hint(context); style->round = pango_context_get_round_glyph_positions(context);
        style->dpi = pango_cairo_font_map_get_resolution(PANGO_CAIRO_FONT_MAP(map));
        style->type = pango_cairo_font_map_get_font_type(PANGO_CAIRO_FONT_MAP(map));
        style->language = pango_language_to_string(pango_context_get_language(context));
        if (const auto *matrix = pango_context_get_matrix(context)) style->matrix = *matrix;
        style->font.reset(pango_font_description_copy(description));
        const auto *options = pango_cairo_context_get_font_options(context);
        style->options.reset(options ? cairo_font_options_copy(options) : cairo_font_options_create());
        style->tabs.reset(gtk_text_view_get_tabs(view));
        if (style->tabs) { char *text = pango_tab_array_to_string(style->tabs.get()); style->tab_key = text; g_free(text); }
        return style;
    }
    bool same(const AccessibleRowsStyle &other) const {
        const auto equal_matrix = [&] {
            if (bool(matrix) != bool(other.matrix)) return false;
            if (!matrix) return true;
            const auto &a = *matrix, &b = *other.matrix;
            return a.xx == b.xx && a.xy == b.xy && a.yx == b.yx && a.yy == b.yy && a.x0 == b.x0 && a.y0 == b.y0;
        };
        return width == other.width && indent == other.indent && wrap == other.wrap && serial == other.serial && map_serial == other.map_serial
            && direction == other.direction && gravity == other.gravity && hint == other.hint && round == other.round
            && dpi == other.dpi && type == other.type && language == other.language && tab_key == other.tab_key
            && equal_matrix() && pango_font_description_equal(font.get(), other.font.get()) && cairo_font_options_equal(options.get(), other.options.get());
    }
};
std::vector<std::pair<unsigned,unsigned>> shape_accessible_rows(std::string_view text, size_t length, const AccessibleRowsStyle &style) {
    if (text.size() > G_MAXINT || length >= G_MAXINT) return {};
    const bool separators = text.find("\xe2\x80\xa8") != std::string_view::npos
        || text.find("\xe2\x80\xa9") != std::string_view::npos;
    if (style.wrap == GTK_WRAP_NONE && !separators && text.find("\xc2\x85") == std::string_view::npos
        && std::none_of(text.begin(), text.end(), [](unsigned char byte) { return byte < 0x20 && byte != '\t'; }))
        return {{0, unsigned(length)}};
    if (style.indent > G_MAXINT / PANGO_SCALE || style.indent < G_MININT / PANGO_SCALE) return {};
    const std::unique_ptr<PangoFontMap, decltype(&g_object_unref)> map(pango_cairo_font_map_new_for_font_type(style.type), g_object_unref);
    if (!map) return {};
    pango_cairo_font_map_set_resolution(PANGO_CAIRO_FONT_MAP(map.get()), style.dpi);
    const std::unique_ptr<PangoContext, decltype(&g_object_unref)> context(pango_font_map_create_context(map.get()), g_object_unref);
    pango_context_set_font_description(context.get(), style.font.get());
    pango_context_set_language(context.get(), pango_language_from_string(style.language.c_str()));
    pango_context_set_base_dir(context.get(), style.direction); pango_context_set_base_gravity(context.get(), style.gravity);
    pango_context_set_gravity_hint(context.get(), style.hint); pango_context_set_round_glyph_positions(context.get(), style.round);
    if (style.matrix) pango_context_set_matrix(context.get(), &*style.matrix);
    pango_cairo_context_set_font_options(context.get(), style.options.get());
    std::vector<std::pair<unsigned,unsigned>> rows;
    size_t byte = 0; unsigned scalar = 0;
    const auto advance = [&](size_t target) {
        while (byte < target) { byte = size_t(g_utf8_next_char(text.data() + byte) - text.data()); ++scalar; }
        return scalar;
    };
    if (!visit_native_paragraph_rows(text,context.get(),style.width,style.indent,style.wrap,style.tabs.get(),
        [&](size_t base, const PangoLayoutLine *line) {
            const auto first=advance(base+size_t(line->start_index));
            const auto last=advance(base+size_t(line->start_index)+size_t(line->length));
            rows.emplace_back(first,last);
            return true;
        })) return {};
    return rows;
}

struct AccessibleRowIndex {
    Snapshot source{nullptr, hick_editor_release};
    std::shared_ptr<const AccessibleRowsStyle> style;
    HickEditorRange line;
    std::vector<std::pair<unsigned, unsigned>> rows;
};
struct AccessibleRowsRequest {
    GWeakRef view;
    std::shared_ptr<AccessibleRowIndex> result;
    std::shared_ptr<const AccessibleDisplayText> display;
    size_t first, last, length;
    AccessibleRowsRequest(GtkTextView *widget, std::shared_ptr<AccessibleRowIndex> result,
        std::shared_ptr<const AccessibleDisplayText> display, size_t first, size_t last, size_t length)
        : result(std::move(result)), display(std::move(display)), first(first), last(last), length(length) { g_weak_ref_init(&view, G_OBJECT(widget)); }
    ~AccessibleRowsRequest() {
        g_weak_ref_clear(&view); result.reset(); display.reset();
        if (g_getenv("HICKORY_A11Y_TRACE_DELTA")) g_printerr("A11Y_ROWS request-released\n");
    }
};
std::optional<std::pair<unsigned, unsigned>> accessible_visual_range(Editor &editor,
    const std::shared_ptr<const AccessibleSemanticIndex> &index, const AccessibleSemanticIndex::Paragraph &paragraph, unsigned local) {
    if (editor.installing || editor.grouping || editor.pending || editor.preediting || editor.ime_checkpoint) {
        gtk_accessible_update_state(GTK_ACCESSIBLE(editor.view), GTK_ACCESSIBLE_STATE_BUSY, TRUE, -1);
        return {};
    }
    const auto style = AccessibleRowsStyle::capture(editor.view);
    if (!style) return {};
    Snapshot source(hick_editor_preview_replace(editor.published_snapshot(), 0, 0, nullptr, 0), hick_editor_release);
    if (!hick_editor_projection_matches(index->coordinates.get(), source.get())) return {};
    const auto &cached = editor.accessible_rows;
    if (cached && cached->line.start == paragraph.source.start && cached->line.end == paragraph.source.end
        && hick_editor_snapshot_matches(cached->source.get(), source.get()) && cached->style->same(*style)) {
        auto at = std::upper_bound(cached->rows.begin(), cached->rows.end(), local,
            [](unsigned point, const auto &row) { return point < row.first; });
        if (at == cached->rows.begin()) return {};
        return *std::prev(at);
    }
    if (editor.accessible_rows_pending) return {};
    editor.accessible_rows_pending = true;
    gtk_accessible_update_state(GTK_ACCESSIBLE(editor.view), GTK_ACCESSIBLE_STATE_BUSY, TRUE, -1);
    auto result = std::make_shared<AccessibleRowIndex>();
    result->source = std::move(source); result->line = paragraph.source;
    result->style = style;
    auto *task = g_task_new(nullptr, nullptr, +[](GObject *, GAsyncResult *answer, gpointer) {
        auto &request = *static_cast<AccessibleRowsRequest *>(g_task_get_task_data(G_TASK(answer)));
        const auto completed = g_task_propagate_boolean(G_TASK(answer), nullptr);
        auto *widget = g_weak_ref_get(&request.view);
        if (!widget) {
            if (g_getenv("HICKORY_A11Y_TRACE_DELTA")) g_printerr("A11Y_ROWS discard=widget-gone\n");
            return;
        }
        if (auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key))) {
            const std::unique_ptr<GtkWidget, decltype(&g_object_unref)> keep(GTK_WIDGET(g_object_ref(editor->root)), g_object_unref);
            const auto current = AccessibleRowsStyle::capture(editor->view);
            if (!completed) request.result->rows.clear();
            const bool current_style = current && request.result->style->same(*current);
            const bool current_source = hick_editor_snapshot_matches(request.result->source.get(), editor->published_snapshot());
            const bool cache = current_style && current_source
                && !editor->installing && !editor->grouping && !editor->pending && !editor->preediting && !editor->ime_checkpoint;
            if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
                g_printerr("A11Y_ROWS delivery time_us=%" G_GINT64_FORMAT " source=%d style=%d cached=%d supported=%d\n",
                    g_get_monotonic_time(), current_source, current_style, cache, completed);
            if (cache) editor->accessible_rows = request.result;
            editor->accessible_rows_pending = false;
            editor->accessibility_changed();
        } else if (g_getenv("HICKORY_A11Y_TRACE_DELTA")) g_printerr("A11Y_ROWS discard=owner-gone\n");
        g_object_unref(widget);
    }, nullptr);
    if (g_getenv("HICKORY_A11Y_TRACE_DELTA")) g_printerr("A11Y_ROWS request-queued\n");
    g_task_set_task_data(task, new AccessibleRowsRequest(editor.view, std::move(result), index->display,
        paragraph.byte_first, paragraph.byte_last, paragraph.scalar_length),
        +[](gpointer value) { delete static_cast<AccessibleRowsRequest *>(value); });
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer value, GCancellable *) {
        auto &request = *static_cast<AccessibleRowsRequest *>(value);
        const auto &text = request.display->text;
        if (request.first <= request.last && request.last <= text.size())
            request.result->rows = shape_accessible_rows(std::string_view(text).substr(request.first, request.last - request.first),
                request.length, *request.result->style);
        g_task_return_boolean(task, !request.result->rows.empty());
    });
    g_object_unref(task);
    return {};
}
#endif
</gtkhost:copy>

<gtkhost:copy id="editor-gtk-accessible-semantic-queries">
GBytes *Editor::accessible_semantic_contents(HickEditorRange line, size_t offset,
    GtkAccessibleTextGranularity granularity, unsigned *start, unsigned *end) {
    accessibility_changed();
    const auto index = accessible_semantics;
    if (!index || !accessible_announced_source
        || !hick_editor_snapshot_matches(accessible_announced_source.get(), published_snapshot())
        || !hick_editor_projection_matches(index->coordinates.get(), published_snapshot())) return nullptr;
    const auto &paragraphs = index->paragraphs;
    auto at = std::lower_bound(paragraphs.begin(), paragraphs.end(), line.start,
        [](const auto &paragraph, size_t source) { return paragraph.source.start < source; });
    if (at == paragraphs.end() || at->source.start != line.start || at->source.end != line.end || offset < at->base) return nullptr;
    const auto local = offset - at->base;
    if (local > at->scalar_length) return nullptr;
    if (granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE) {
        const auto range = accessible_visual_range(*this, index, *at, unsigned(local));
        if (!range) return nullptr;
        if (start) *start = unsigned(at->base + range->first); if (end) *end = unsigned(at->base + range->second);
        return accessible_display_bytes(index->display, at->base + range->first, at->base + range->second);
    }
    if (!at->data || index->language != accessible_language(view)) return nullptr;
    const auto &data = *at->data;
    const auto length = data.display->length;
    auto part = std::upper_bound(data.parts.begin(), data.parts.end(), local,
        [](size_t point, const auto &range) { return point < range.first; });
    if (part == data.parts.begin()) return nullptr;
    const auto [part_first, part_last] = *std::prev(part);
    size_t first = local, last = local;
    if (granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_PARAGRAPH) { first = part_first; last = part_last; }
    else {
        if (granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_CHARACTER) last = data.cursor_after(local);
        else {
            const auto &boundaries = granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD ? data.words : data.sentences;
            const auto next = std::upper_bound(boundaries.begin(), boundaries.end(), local);
            first = next == boundaries.begin() ? 0 : *std::prev(next);
            last = next == boundaries.end() ? length : *next;
        }
        first = std::clamp<size_t>(first, part_first, part_last);
        last = std::clamp<size_t>(last, part_first, part_last);
    }
    if (start) *start = unsigned(at->base + first); if (end) *end = unsigned(at->base + last);
    return accessible_display_bytes(at->data->display, first, last);
}
#endif
</gtkhost:copy>

<gtkhost:copy id="editor-gtk-accessible-source">
#if GTK_CHECK_VERSION(4, 22, 0)
struct SourceAccessibleRequest {
    Snapshot before, after;
    std::string language;
    std::shared_ptr<const AccessibleSemanticIndex> previous;
    bool force_full = g_getenv("HICKORY_A11Y_FORCE_FULL_DELTA") != nullptr;
    GWeakRef view;
    SourceAccessibleRequest(Snapshot before, Snapshot after, std::string language,
        std::shared_ptr<const AccessibleSemanticIndex> previous, GtkTextView *widget)
        : before(std::move(before)), after(std::move(after)), language(std::move(language)), previous(std::move(previous)) { g_weak_ref_init(&view, G_OBJECT(widget)); }
    ~SourceAccessibleRequest() { g_weak_ref_clear(&view); }
};
struct SourceAccessibleDelta {
    unsigned first, old_end, new_end;
    std::string removed, inserted;
    std::shared_ptr<const AccessibleSemanticIndex> semantics;
    size_t source_bytes = 0;
    bool bounded = false;
};
std::string accessible_plain_text(std::string_view source) {
    std::string display;
    display.reserve(source.size());
    for (size_t i = 0; i < source.size(); ++i) {
        if (source[i] == '\r' && i + 1 < source.size() && source[i + 1] == '\n') { display += '\n'; ++i; }
        else if (source[i] == '\r') display += "␍";
        else if (source[i] == 0) display += "␀";
        else display += source[i];
    }
    return display;
}

struct AccessibleReceiptWindow {
    HickEditorRange removed, inserted;
    size_t base, source_bytes;
    std::string before, after;
};
std::optional<AccessibleReceiptWindow> accessible_receipt_window(const SourceAccessibleRequest &request, const HickEditorProjection *next) {
    if (request.force_full || !request.before || !request.previous
        || !hick_editor_projection_matches(request.previous->coordinates.get(), request.before.get())) return {};
    const auto *old = request.before.get(), *source = request.after.get();
    HickEditorRange removed{}, inserted{};
    if (hick_editor_snapshot_change(source, old, &removed, &inserted) != HICK_EDITOR_OK
        || removed.end - removed.start > 65536 || inserted.end - inserted.start > 65536) return {};
    size_t first, old_last, new_first, new_last, start, old_end, new_end;
    if (hick_editor_byte_to_utf16(old, removed.start, &first) != HICK_EDITOR_OK
        || hick_editor_byte_to_utf16(old, removed.end, &old_last) != HICK_EDITOR_OK
        || hick_editor_byte_to_utf16(source, inserted.start, &new_first) != HICK_EDITOR_OK || first != new_first
        || hick_editor_byte_to_utf16(source, inserted.end, &new_last) != HICK_EDITOR_OK
        || hick_editor_utf16_to_scalar(old, first, &start) != HICK_EDITOR_OK
        || hick_editor_utf16_to_scalar(old, old_last, &old_end) != HICK_EDITOR_OK
        || hick_editor_utf16_to_scalar(source, new_last, &new_end) != HICK_EDITOR_OK) return {};
    auto left = start ? start - 1 : 0;
    size_t left_units, old_left, new_left;
    while (true) {
        if (hick_editor_scalar_to_utf16(old, left, &left_units) != HICK_EDITOR_OK) return {};
        if (hick_editor_projection_from_utf16(request.previous->coordinates.get(), left_units, &old_left) == HICK_EDITOR_OK
            && hick_editor_projection_from_utf16(next, left_units, &new_left) == HICK_EDITOR_OK) break;
        if (!left) return {}; --left;
    }
    if (old_left != new_left) return {};
    const auto old_count = hick_editor_scalar_length(old), new_count = hick_editor_scalar_length(source);
    auto suffix = std::min(size_t(2), old_count - old_end);
    size_t old_right, new_right, ignored;
    while (true) {
        if (suffix > new_count - new_end
            || hick_editor_scalar_to_utf16(old, old_end + suffix, &old_right) != HICK_EDITOR_OK
            || hick_editor_scalar_to_utf16(source, new_end + suffix, &new_right) != HICK_EDITOR_OK) return {};
        if (hick_editor_projection_from_utf16(request.previous->coordinates.get(), old_right, &ignored) == HICK_EDITOR_OK
            && hick_editor_projection_from_utf16(next, new_right, &ignored) == HICK_EDITOR_OK) break;
        if (old_end + suffix == old_count) return {}; ++suffix;
    }
    const auto before = read(old, left_units, old_right), after = read(source, left_units, new_right);
    if (!before || !after) return {};
    return AccessibleReceiptWindow{{first, old_last}, {new_first, new_last}, old_left, before->size() + after->size(),
        accessible_plain_text(*before), accessible_plain_text(*after)};
}
std::unique_ptr<SourceAccessibleDelta> source_accessible_delta(const SourceAccessibleRequest &request) {
    DocumentCoordinates next(hick_editor_projection_open(request.after.get()), hick_editor_projection_close);
    auto window = accessible_receipt_window(request, next.get());
    std::string before, after; size_t base = 0, source_bytes = 0;
    std::shared_ptr<const AccessibleSemanticIndex> semantics;
    if (window) {
        base = window->base; source_bytes = window->source_bytes;
        before = std::move(window->before); after = std::move(window->after);
        if (request.previous->language == request.language)
            semantics = update_accessible_semantics(*request.previous, request.after.get(), std::move(next), window->removed, window->inserted, base, before, after);
        if (!semantics) {
            const auto text = read(request.after.get(), 0, hick_editor_utf16_length(request.after.get()));
            if (!text) return {};
            semantics = prepare_accessible_semantics(request.after.get(), accessible_plain_text(*text), request.language, text->size());
        }
    } else {
        const auto old = request.before ? read(request.before.get(), 0, hick_editor_utf16_length(request.before.get())) : std::optional<std::string>{std::string{}};
        const auto text = read(request.after.get(), 0, hick_editor_utf16_length(request.after.get()));
        if (!old || !text) return {};
        source_bytes = old->size() + text->size();
        before = accessible_plain_text(*old); after = accessible_plain_text(*text);
        semantics = prepare_accessible_semantics(request.after.get(), after, request.language);
    }
    size_t prefix = 0, suffix = 0;
    while (prefix < before.size() && prefix < after.size() && before[prefix] == after[prefix]) ++prefix;
    while (prefix && prefix < before.size() && (uint8_t(before[prefix]) & 0xc0) == 0x80) --prefix;
    while (suffix < before.size() - prefix && suffix < after.size() - prefix
        && before[before.size() - suffix - 1] == after[after.size() - suffix - 1]) ++suffix;
    while (suffix && (uint8_t(before[before.size() - suffix]) & 0xc0) == 0x80) --suffix;
    const auto first = unsigned(base + g_utf8_strlen(before.data(), prefix));
    const auto removed = before.size() - prefix - suffix, inserted = after.size() - prefix - suffix;
    return std::make_unique<SourceAccessibleDelta>(SourceAccessibleDelta{first,
        first + unsigned(g_utf8_strlen(before.data() + prefix, removed)), first + unsigned(g_utf8_strlen(after.data() + prefix, inserted)),
        before.substr(prefix, removed), after.substr(prefix, inserted), std::move(semantics), source_bytes, bool(window)});
}

void Editor::accessibility_changed() {
    if (view && accessible_logical_index && (accessible_semantics != accessible_logical_index
        || !hick_editor_projection_matches(accessible_logical_index->coordinates.get(), published_snapshot())
        || accessible_logical_index->language != accessible_language(view)))
        cancel_accessible_logical("source-index-language");
    if (!accessible_active || !view || installing || grouping || pending || preediting || ime_checkpoint) return;
    if (accessible_announced_source && hick_editor_snapshot_matches(accessible_announced_source.get(), published_snapshot())
        && accessible_semantics && hick_editor_projection_matches(accessible_semantics->coordinates.get(), published_snapshot())
        && accessible_semantics->language == accessible_language(view)) {
        prepare_accessible_logical();
        gtk_accessible_update_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, accessible_rows_pending || !accessible_semantics->logical_ready, -1);
        return;
    }
    gtk_accessible_update_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, TRUE, -1);
    if (accessible_diff_pending) return;
    if (document_coordinates_pending || !document_coordinates
        || !hick_editor_projection_matches(document_coordinates.get(), published_snapshot())) {
        prepare_document_coordinates();
        return;
    }
    accessible_diff_pending = true;
    auto *task = g_task_new(nullptr, nullptr, +[](GObject *, GAsyncResult *result, gpointer) {
        auto *task = G_TASK(result);
        auto &request = *static_cast<SourceAccessibleRequest *>(g_task_get_task_data(task));
        const std::unique_ptr<SourceAccessibleDelta> delta(static_cast<SourceAccessibleDelta *>(g_task_propagate_pointer(task, nullptr)));
        auto *widget = g_weak_ref_get(&request.view);
        if (!widget) return;
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (editor) {
            const std::unique_ptr<GtkWidget, decltype(&g_object_unref)> keep(GTK_WIDGET(g_object_ref(editor->root)), g_object_unref);
            const bool current_source = hick_editor_snapshot_matches(request.after.get(), editor->published_snapshot());
            const bool admit = delta && current_source && request.language == accessible_language(editor->view)
                && !editor->installing && !editor->grouping && !editor->pending && !editor->ime_checkpoint;
            if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
                g_printerr("A11Y_SOURCE job=%p stage=deliver time_us=%" G_GINT64_FORMAT " source=%d admitted=%d\n",
                    static_cast<const void *>(&request), g_get_monotonic_time(), current_source, admit);
            if (admit) {
                editor->accessible_semantics = delta->semantics;
                if (g_getenv("HICKORY_A11Y_TRACE_DELTA")) g_printerr("A11Y_DELTA mode=%s payload_source_bytes=%zu semantic_source_bytes=%zu reused=%zu rebuild_pending=%zu\n",
                    delta->bounded ? "receipt" : "full", delta->source_bytes, delta->semantics->source_read_bytes,
                    delta->semantics->reused, delta->semantics->rebuilt);
                const auto publish = [&](GtkAccessibleTextContentChange kind, unsigned last, const std::string &text) {
                    if (last == delta->first) return;
                    editor->accessible_payload = AccessiblePayload{delta->first, last, text};
                    gtk_accessible_text_update_contents(GTK_ACCESSIBLE_TEXT(widget), kind, delta->first, last);
                    editor->accessible_payload.reset();
                };
                publish(GTK_ACCESSIBLE_TEXT_CONTENT_CHANGE_REMOVE, delta->old_end, delta->removed);
                publish(GTK_ACCESSIBLE_TEXT_CONTENT_CHANGE_INSERT, delta->new_end, delta->inserted);
                editor->accessible_announced_source = Snapshot(hick_editor_preview_replace(request.after.get(), 0, 0, nullptr, 0), hick_editor_release);
                gtk_accessible_update_state(GTK_ACCESSIBLE(widget), GTK_ACCESSIBLE_STATE_BUSY,
                    editor->accessible_rows_pending || !editor->accessible_semantics->logical_ready, -1);
                gtk_accessible_text_update_caret_position(GTK_ACCESSIBLE_TEXT(widget));
                gtk_accessible_text_update_selection_bound(GTK_ACCESSIBLE_TEXT(widget));
            }
            // Native notification callbacks may query this interface again.
            // Keep the in-flight guard until every payload has been published.
            editor->accessible_diff_pending = false;
            editor->accessibility_changed();
        }
        g_object_unref(widget);
    }, nullptr);
    Snapshot before(accessible_announced_source ? hick_editor_preview_replace(accessible_announced_source.get(), 0, 0, nullptr, 0) : nullptr, hick_editor_release);
    Snapshot after(hick_editor_preview_replace(published_snapshot(), 0, 0, nullptr, 0), hick_editor_release);
    g_task_set_task_data(task, new SourceAccessibleRequest(std::move(before), std::move(after), accessible_language(view), accessible_semantics, view),
        +[](gpointer data) { delete static_cast<SourceAccessibleRequest *>(data); });
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer data, GCancellable *) {
        const auto &request = *static_cast<SourceAccessibleRequest *>(data);
        if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
            g_printerr("A11Y_SOURCE job=%p stage=begin time_us=%" G_GINT64_FORMAT "\n",
                static_cast<const void *>(&request), g_get_monotonic_time());
        auto delta = source_accessible_delta(request);
        if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
            g_printerr("A11Y_SOURCE job=%p stage=end time_us=%" G_GINT64_FORMAT "\n",
                static_cast<const void *>(&request), g_get_monotonic_time());
        g_task_return_pointer(task, delta.release(), +[](gpointer data) { delete static_cast<SourceAccessibleDelta *>(data); });
    });
    g_object_unref(task);
}

</gtkhost:copy>

Serve current admitted display bytes through the sparse index. While preparation
is unavailable, normalize only bounded source requests. Large unavailable reads
return no text with Busy set, matching the interface's existing cold-coordinate
behavior; readable native content remains mounted and interaction stays live.
For character/word/sentence queries, keep the paragraph context and use native
Pango boundaries; separator-sensitive and visual-line queries use a bounded
native model with the same font and view settings. Oversized logical queries
use the prepared cache; untagged visual-line queries request the separate worker
and refuse until a current result is admitted. Unsupported model queries refuse
rather than shape the paragraph synchronously. Hit tests and extents translate
only exact mounted endpoints; off-window geometry remains unavailable.

<gtkhost:copy id="editor-gtk-accessible-queries">
GtkAccessibleTextInterface *native_accessible_text = nullptr;
using AccessibleModel = std::unique_ptr<GtkTextView, decltype(&g_object_unref)>;
AccessibleModel accessible_model(Editor &editor, std::string_view text, bool full_document = false) {
        auto *model = GTK_TEXT_VIEW(gtk_text_view_new()); g_object_ref_sink(model);
        std::unique_ptr<GtkTextView, decltype(&g_object_unref)> owned(model, g_object_unref);
        gtk_text_view_set_monospace(model, gtk_text_view_get_monospace(editor.view));
        gtk_text_view_set_wrap_mode(model, gtk_text_view_get_wrap_mode(editor.view));
        gtk_text_view_set_left_margin(model, gtk_text_view_get_left_margin(editor.view));
        gtk_text_view_set_right_margin(model, gtk_text_view_get_right_margin(editor.view));
        gtk_text_view_set_indent(model, gtk_text_view_get_indent(editor.view));
        gtk_text_view_set_pixels_above_lines(model, gtk_text_view_get_pixels_above_lines(editor.view));
        gtk_text_view_set_pixels_below_lines(model, gtk_text_view_get_pixels_below_lines(editor.view));
        gtk_text_view_set_pixels_inside_wrap(model, gtk_text_view_get_pixels_inside_wrap(editor.view));
        if (auto *tabs = gtk_text_view_get_tabs(editor.view)) { gtk_text_view_set_tabs(model, tabs); pango_tab_array_free(tabs); }
        gtk_text_buffer_set_text(gtk_text_view_get_buffer(model), text.data(), int(text.size()));
        auto *source_context = gtk_text_view_get_ltr_context(editor.view);
        auto *description = pango_context_get_font_description(source_context);
        auto *tag = gtk_text_buffer_create_tag(gtk_text_view_get_buffer(model), nullptr, "font-desc", description, nullptr);
        if (auto *language = pango_context_get_language(source_context))
            g_object_set(tag, "language", pango_language_to_string(language), nullptr);
        GtkTextIter first_model, last_model;
        gtk_text_buffer_get_bounds(gtk_text_view_get_buffer(model), &first_model, &last_model);
        gtk_text_buffer_apply_tag(gtk_text_view_get_buffer(model), tag, &first_model, &last_model);

        gtk_widget_allocate(GTK_WIDGET(model), gtk_widget_get_width(GTK_WIDGET(editor.view)), (full_document ? G_MAXINT / 4 : gtk_widget_get_height(GTK_WIDGET(editor.view))), -1, nullptr);
        return owned;
}
void source_accessible_text_init(GtkAccessibleTextInterface *api) {
    native_accessible_text = static_cast<GtkAccessibleTextInterface *>(g_type_interface_peek_parent(api));
    api->get_contents = +[](GtkAccessibleText *self, unsigned int start, unsigned int end) -> GBytes * {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->get_contents(self, start, end);
        if (editor->accessible_payload && editor->accessible_payload->first == start && editor->accessible_payload->last == end)
            return g_bytes_new(editor->accessible_payload->text.data(), editor->accessible_payload->text.size());

        const auto length = hick_editor_projection_length(editor->accessible_projection());
        const auto &prepared = editor->accessible_semantics;
        if (prepared && prepared->display && prepared->display->length == length
            && hick_editor_projection_matches(prepared->coordinates.get(), editor->published_snapshot()))
            return accessible_display_bytes(prepared->display, start, end);
        const auto first = editor->accessible_source(std::min<size_t>(start, length));
        const auto last = editor->accessible_source(std::min<size_t>(end, length));
        if (!first || !last || *first > *last) return g_bytes_new(nullptr, 0);
        if (*last - *first > window_units) {
            gtk_accessible_update_state(GTK_ACCESSIBLE(self), GTK_ACCESSIBLE_STATE_BUSY, TRUE, -1);
            return g_bytes_new(nullptr, 0);
        }
        const auto text = read(editor->published_snapshot(), *first, *last);
        if (!text) return g_bytes_new(nullptr, 0);
        Projection display(*first); display.append(*text);
        return g_bytes_new(display.text.data(), display.text.size());
    };
    api->get_contents_at = +[](GtkAccessibleText *self, unsigned int offset, GtkAccessibleTextGranularity granularity,
                               unsigned int *start, unsigned int *end) -> GBytes * {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->get_contents_at(self, offset, granularity, start, end);
        const auto position = editor->accessible_source(offset);
        const auto *source = editor->published_snapshot();
        size_t row; HickEditorRange line;
        if (!position || hick_editor_line_at(source, *position, &row) != HICK_EDITOR_OK
            || hick_editor_line_utf16(source, row, &line) != HICK_EDITOR_OK) return nullptr;
        if (line.end - line.start > window_units)
            return editor->accessible_semantic_contents(line, offset, granularity, start, end);
        const auto base = editor->accessible_position(line.start);
        const auto text = read(source, line.start, line.end);
        if (!base || !text) return nullptr;
        Projection display(line.start); display.append(*text);
        std::string_view semantic(display.text);
        const bool terminated = !semantic.empty() && semantic.back() == '\n';
        if (terminated) semantic.remove_suffix(1);
        const auto length = display.boundaries.size() - 1 - size_t(terminated);
        const auto local = size_t(offset - *base);
        if (local > length || semantic.size() > G_MAXINT || length >= G_MAXINT) return nullptr;
        const auto answer = [&](size_t first, size_t last) {
            if (start) *start = unsigned(*base + first); if (end) *end = unsigned(*base + last);
            const auto *a = g_utf8_offset_to_pointer(semantic.data(), first);
            const auto *b = g_utf8_offset_to_pointer(semantic.data(), last);
            return g_bytes_new(a, b - a);
        };
        const bool separators = semantic.find("\xe2\x80\xa8") != std::string_view::npos
            || semantic.find("\xe2\x80\xa9") != std::string_view::npos;
        const bool model_only = separators;
        if (!model_only && granularity != GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE) {
            size_t first = local, last = local;
            if (granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_PARAGRAPH) { first = 0; last = length; }
            else {
                std::vector<PangoLogAttr> attrs(length + 1);
                pango_get_log_attrs(semantic.data(), int(semantic.size()), -1,
                    pango_context_get_language(gtk_text_view_get_ltr_context(editor->view)), attrs.data(), int(attrs.size()));
                if (granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_CHARACTER) {
                    if (last < length) { ++last; while (last < length && !attrs[last].is_cursor_position) ++last; }
                } else {
                    const auto boundary = [&](size_t at) {
                        return granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD ? attrs[at].is_word_start : attrs[at].is_sentence_start;
                    };
                    while (first && !boundary(first)) --first;
                    if (last < length && boundary(last)) ++last;
                    while (last < length && !boundary(last)) ++last;
                }
            }
            return answer(first, last);
        }
        auto owned = accessible_model(*editor, display.text); auto *model = owned.get();
        GtkTextIter at; gtk_text_buffer_get_iter_at_offset(gtk_text_view_get_buffer(model), &at, int(offset - *base));
        GdkRectangle rect; gtk_text_view_get_iter_location(model, &at, &rect);
        unsigned int first = 0, last = 0;
        auto *result = native_accessible_text->get_contents_at(GTK_ACCESSIBLE_TEXT(model), unsigned(offset - *base), granularity, &first, &last);
        if (start) *start = unsigned(*base + first); if (end) *end = unsigned(*base + last);
        return result;
    };
    api->get_offset = +[](GtkAccessibleText *self, const graphene_point_t *point, unsigned int *offset) -> gboolean {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->get_offset(self, point, offset);
        if (!point || !offset || editor->installing || editor->grouping || editor->pending || editor->preediting || editor->ime_checkpoint) return FALSE;
        unsigned int local = 0;
        if (!native_accessible_text->get_offset(self, point, &local) || local >= editor->boundaries.size()) return FALSE;
        const auto mapped = editor->accessible_position(editor->boundaries[local]);
        if (!mapped) return FALSE;
        *offset = unsigned(*mapped); return TRUE;
    };
    api->get_extents = +[](GtkAccessibleText *self, unsigned int start, unsigned int end, graphene_rect_t *rect) -> gboolean {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->get_extents(self, start, end, rect);
        if (!rect || start > end || editor->installing || editor->grouping || editor->pending || editor->preediting || editor->ime_checkpoint) return FALSE;
        const auto first = editor->accessible_source(start), last = editor->accessible_source(end);
        if (!first || !last) return FALSE;
        const auto native = [&](size_t source) -> std::optional<unsigned int> {
            auto at = std::lower_bound(editor->boundaries.begin(), editor->boundaries.end(), source);
            if (at == editor->boundaries.end() || *at != source) return {};
            return unsigned(at - editor->boundaries.begin());
        };
        const auto a = native(*first), b = native(*last);
        if (a && b) return native_accessible_text->get_extents(self, *a, *b, rect);
        return FALSE;
    };
</gtkhost:copy>

Attribute ranges also use document coordinates. Query the actual native run when
its source point is mounted; otherwise query a bounded logical-line model and
translate the returned ranges. Reject invalid spans and free all native arrays
on refusal. This provides default/off-window runs without constructing a whole
source layout; custom styles outside the mounted window still need verification.

<gtkhost:copy id="editor-gtk-accessible-attributes">
    api->get_attributes = +[](GtkAccessibleText *self, unsigned int offset, gsize *n_ranges,
        GtkAccessibleTextRange **ranges, char ***names, char ***values) -> gboolean {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->get_attributes(self, offset, n_ranges, ranges, names, values);
        if (n_ranges) *n_ranges = 0; if (ranges) *ranges = nullptr;
        if (names) *names = nullptr; if (values) *values = nullptr;
        if (editor->installing || editor->grouping || editor->pending || editor->preediting || editor->ime_checkpoint) return FALSE;
        const auto position = editor->accessible_source(offset);
        if (!position) return FALSE;
        auto at = std::lower_bound(editor->boundaries.begin(), editor->boundaries.end(), *position);
        GtkAccessibleText *query = self;
        std::unique_ptr<GtkTextView, decltype(&g_object_unref)> model(nullptr, g_object_unref);
        size_t base = 0, local = 0, model_length = 0;
        if (at != editor->boundaries.end() && *at == *position) local = at - editor->boundaries.begin();
        else {
            const auto *source = editor->published_snapshot(); size_t line_number = 0; HickEditorRange line;
            if (hick_editor_line_at(source, *position, &line_number) != HICK_EDITOR_OK
                || hick_editor_line_utf16(source, line_number, &line) != HICK_EDITOR_OK) return FALSE;
            if (line.end - line.start > window_units) return FALSE;
            const auto start = editor->accessible_position(line.start);
            const auto text = read(source, line.start, line.end);
            if (!start || !text) return FALSE;
            Projection display(line.start); display.append(*text);
            if (display.text.size() > G_MAXINT || offset < *start) return FALSE;
            model.reset(GTK_TEXT_VIEW(gtk_text_view_new())); g_object_ref_sink(model.get());
            gtk_text_buffer_set_text(gtk_text_view_get_buffer(model.get()), display.text.data(), int(display.text.size()));
            query = GTK_ACCESSIBLE_TEXT(model.get()); base = *start; local = offset - base;
            model_length = display.boundaries.size() - 1;
            if (local > model_length) return FALSE;
        }
        gsize count = 0; GtkAccessibleTextRange *result = nullptr; char **keys = nullptr, **data = nullptr;
        const bool has = native_accessible_text->get_attributes(query, unsigned(local), &count, &result, &keys, &data);
        bool valid = true;
        for (size_t i = 0; i < count; ++i) {
            const auto first = result[i].start, span = result[i].length;
            if (model) {
                if (first > model_length || span > model_length - first) { valid = false; break; }
                result[i].start += base;
            } else {
                if (first >= editor->boundaries.size() || span > editor->boundaries.size() - 1 - first) { valid = false; break; }
                const auto a = editor->accessible_position(editor->boundaries[first]);
                const auto b = editor->accessible_position(editor->boundaries[first + span]);
                if (!a || !b || *b < *a) { valid = false; break; }
                result[i].start = *a; result[i].length = *b - *a;
            }
        }
        if (!valid) { g_free(result); g_strfreev(keys); g_strfreev(data); return FALSE; }
        if (n_ranges) *n_ranges = count;
        if (ranges) *ranges = result; else g_free(result);
        if (names) *names = keys; else g_strfreev(keys);
        if (values) *values = data; else g_strfreev(data);
        return has;
    };
</gtkhost:copy>

Caret and selection queries use saved published selection while a native action
or IME owns a private draft. Native accessibility actions first map document
scalars to source UTF-16, then use the existing guarded reveal/selection path.
The known zero endpoint maps immediately even on a cold index. Other busy
actions refuse rather than selecting a clamped native endpoint. Source
writes remain subject to the editor's revision and permission checks.

<gtkhost:copy id="editor-gtk-accessible-actions">
    api->get_caret_position = +[](GtkAccessibleText *self) -> unsigned int {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->get_caret_position(self);
        return static_cast<unsigned int>(editor->accessible_position(editor->accessible_selection().caret).value_or(0));
    };
    api->get_selection = +[](GtkAccessibleText *self, gsize *count, GtkAccessibleTextRange **ranges) -> gboolean {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->get_selection(self, count, ranges);
        if (count) *count = 0; if (ranges) *ranges = nullptr;
        const auto selection = editor->accessible_selection();
        const auto first = editor->accessible_position(std::min(selection.anchor, selection.caret));
        const auto last = editor->accessible_position(std::max(selection.anchor, selection.caret));
        if (!first || !last || *first == *last) return FALSE;
        if (count) *count = 1;
        if (ranges) { *ranges = g_new(GtkAccessibleTextRange, 1); **ranges = {*first, *last - *first}; }
        return TRUE;
    };
    api->set_caret_position = +[](GtkAccessibleText *self, unsigned int offset) -> gboolean {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->set_caret_position(self, offset);
        if (editor->installing || editor->grouping || editor->pending || editor->preediting || editor->ime_checkpoint) return FALSE;
        const auto source = editor->accessible_source(offset); size_t line;
        if (!source || hick_editor_line_at(editor->snapshot.get(), *source, &line) != HICK_EDITOR_OK) return FALSE;
        const auto changed = editor->show(line, *source);
        if (changed) editor->accessible_last = {*source, *source};
        return changed;
    };
    api->set_selection = +[](GtkAccessibleText *self, gsize index, GtkAccessibleTextRange *range) -> gboolean {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->set_selection(self, index, range);
        if (!range || index || editor->installing || editor->grouping || editor->pending || editor->preediting || editor->ime_checkpoint) return FALSE;
        const auto length = hick_editor_projection_length(editor->accessible_projection());
        if (range->start > length || range->length > length - range->start) return FALSE;
        const auto first = editor->accessible_source(range->start), last = editor->accessible_source(range->start + range->length);
        size_t line;
        if (!first || !last || hick_editor_line_at(editor->snapshot.get(), *first, &line) != HICK_EDITOR_OK) return FALSE;
        const auto changed = editor->show(line, *first, *last);
        if (changed) editor->accessible_last = {*last, *first};
        return changed;
    };
}
#else
void Editor::accessibility_changed() {}
#endif
</gtkhost:copy>

<gtkhost:copy id="editor-gtk-ime">
void Editor::release_ime() {
    if (ime_idle) g_source_remove(std::exchange(ime_idle, 0));
    for (const auto [signal, hook] : ime_hooks) g_signal_remove_emission_hook(signal, hook);
    ime_hooks.clear();
    if (ime_context) {
        g_signal_handlers_disconnect_by_data(ime_context, this);
        g_object_remove_weak_pointer(G_OBJECT(ime_context), reinterpret_cast<gpointer*>(&ime_context));
        ime_context = nullptr;
    }
}

void Editor::attach_ime() {
    const std::unique_ptr<GListModel, decltype(&g_object_unref)> controllers(
        gtk_widget_observe_controllers(GTK_WIDGET(view)), g_object_unref);
    for (guint i = 0; i < g_list_model_get_n_items(controllers.get()); ++i) {
        const std::unique_ptr<GObject, decltype(&g_object_unref)> controller(
            G_OBJECT(g_list_model_get_item(controllers.get(), i)), g_object_unref);
        if (GTK_IS_EVENT_CONTROLLER_KEY(controller.get())) {
            ime_context = gtk_event_controller_key_get_im_context(GTK_EVENT_CONTROLLER_KEY(controller.get()));
            if (ime_context) break;
        }
    }
    if (!ime_context) return;
    g_object_add_weak_pointer(G_OBJECT(ime_context), reinterpret_cast<gpointer*>(&ime_context));
    for (const auto* name : {"preedit-start", "commit"}) {
        const auto signal = g_signal_lookup(name, GTK_TYPE_IM_CONTEXT);
        const auto hook = g_signal_add_emission_hook(signal, 0, +[](GSignalInvocationHint* hint, guint count, const GValue* values, gpointer data) -> gboolean {
            auto& editor = *static_cast<Editor*>(data);
            if (!count || g_value_get_object(values) != editor.ime_context) return TRUE;
            if (g_str_equal(g_signal_name(hint->signal_id), "preedit-start")) editor.begin_ime();
            else if (editor.ime_checkpoint) {
                if (editor.ime_idle) g_source_remove(std::exchange(editor.ime_idle, 0));
                editor.ime_committing = true;
            }
            return TRUE;
        }, this, nullptr);
        if (hook) ime_hooks.emplace_back(signal, hook);
    }
    g_signal_connect(ime_context, "preedit-end", G_CALLBACK(+[](GtkIMContext*, gpointer data) {
        auto& editor = *static_cast<Editor*>(data);
        if (!editor.ime_checkpoint || editor.ime_committing || editor.ime_idle) return;
        editor.ime_idle = g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, +[](gpointer data) -> gboolean {
            auto& editor = *static_cast<Editor*>(data);
            editor.ime_idle = 0;
            if (editor.ime_checkpoint && !editor.ime_committing) editor.finish_ime(nullptr);
            return G_SOURCE_REMOVE;
        }, &editor, nullptr);
    }), this);
    g_signal_connect_after(ime_context, "commit", G_CALLBACK(+[](GtkIMContext*, const char* text, gpointer data) {
        auto& editor = *static_cast<Editor*>(data);
        if (!editor.ime_committing) return;
        editor.ime_candidate += text ? text : "";
        if (editor.ime_idle) g_source_remove(std::exchange(editor.ime_idle, 0));
        // GTK may finish changing marks in another commit handler. Reconcile
        // once the complete native emission has returned, retaining the draft
        // checkpoint and authoritative permission check until then.
        editor.ime_idle = g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, +[](gpointer data) -> gboolean {
            auto& editor = *static_cast<Editor*>(data);
            editor.ime_idle = 0;
            auto candidate = std::exchange(editor.ime_candidate, {});
            editor.finish_ime(candidate.c_str());
            return G_SOURCE_REMOVE;
        }, &editor, nullptr);
    }), this);
}

void Editor::begin_ime() {
    if (ime_committing) {
        auto candidate = std::exchange(ime_candidate, {});
        finish_ime(candidate.c_str());
    }
    if (ime_idle) g_source_remove(std::exchange(ime_idle, 0));
    if (!ime_checkpoint && !installing && !grouping && !pending && gtk_text_view_get_editable(view))
        ime_checkpoint = checkpoint();
    if (ime_checkpoint) {
        preediting = true;
        update_history_actions();
    }
}

void Editor::finish_ime(const char* candidate) {
    if (ime_idle) g_source_remove(std::exchange(ime_idle, 0));
    ime_committing = false;
    ime_candidate.clear();
    if (!ime_checkpoint) return;
    auto before = std::move(*ime_checkpoint);
    ime_checkpoint.reset();
    preediting = false;
    const bool current = hick_editor_snapshot_matches(before.source.get(), snapshot.get());
    const auto first = std::min(before.selection.anchor, before.selection.caret);
    const auto last = std::max(before.selection.anchor, before.selection.caret);
    const auto inserted = candidate && *candidate ? native_input(first, candidate) : std::nullopt;
#ifdef HICK_EDITOR_GTK_COLLABORATION
    const auto history_before = replica ? relative_selection(before.source.get(), before.selection) : std::nullopt;
#endif
    const bool applied = current && gtk_text_view_get_editable(view) && inserted
        && replace_source(before.source.get(), first, last, *inserted);
    if (applied) {
        rich_changed();
        const auto caret = first + utf16_units(*inserted);
#ifdef HICK_EDITOR_GTK_COLLABORATION
        if (replica && history_before) {
            const auto after = relative_selection(snapshot.get(), Selection{caret, caret});
            const auto token = hick_editor_replica_history_token(replica.get(), true);
            if (token && after) composition_selections[token] = {*history_before, *after};
        }
#endif
        size_t row = 0;
        if (hick_editor_line_at(snapshot.get(), caret, &row) != HICK_EDITOR_OK || !show(row, caret)) show(0);
        if (!is_collaborative()) { pending = std::move(before); finish_action(); }
    } else if (!current || !show_checkpoint(before)) show(0);
    update_history_actions();
    schedule_scroll();
    schedule_presence();
}

</gtkhost:copy>

Select All is a logical whole-document selection even when the native buffer
mounts only a slice. Return complete source endpoints to composition, history,
presence and callers; a private IME checkpoint keeps its captured selection until
reconciliation. When native marks move, validate the whole-selection flag against
the actual mounted marks rather than asking this logical query to validate itself.
That preserves normal deselection while keeping source consumers out of the
native clipping coordinate space.

PRIMARY must describe the same logical source range as Copy. A lazy content
provider retains an immutable source snapshot and byte range, so moving a native
mark does not copy the selected document. GDK serializes its string value only
when a consumer requests it. Reject unsupported values and embedded NUL rather
than exporting a silently truncated string. The snapshot stays valid even if
the editor changes or closes while a reader retains its provider.

The native text view registers its clipped buffer when realized. Replace that
registration after the parent realizes, and restore the registration before the
parent unrealizes so GTK's reference counts remain balanced. A coalesced idle
publishes only after both native marks and logical selection state settle. While
preedit or a source transaction is pending, retain the last committed offer.
On foreign ownership, cancel a queued offer and collapse the logical selection
at its caret without claiming PRIMARY back. Suppress ownership callbacks while
replacing or releasing our own offer; disconnect before releasing editor state.

<gtkhost:copy id="editor-gtk-clipboard">
struct SourceSelectionContent {
    GdkContentProvider parent;
    struct Value { Snapshot source; HickEditorRange range; } *value;
};
using SourceSelectionContentClass = GdkContentProviderClass;
G_DEFINE_TYPE(SourceSelectionContent, source_selection_content, GDK_TYPE_CONTENT_PROVIDER)
void source_selection_content_init(SourceSelectionContent *content) { content->value = nullptr; }
void source_selection_content_class_init(SourceSelectionContentClass *klass) {
    G_OBJECT_CLASS(klass)->finalize = +[](GObject *object) {
        delete reinterpret_cast<SourceSelectionContent *>(object)->value;
        G_OBJECT_CLASS(source_selection_content_parent_class)->finalize(object);
    };
    klass->ref_formats = +[](GdkContentProvider *) { return gdk_content_formats_new_for_gtype(G_TYPE_STRING); };
    klass->get_value = +[](GdkContentProvider *provider, GValue *value, GError **error) -> gboolean {
        auto *data = reinterpret_cast<SourceSelectionContent *>(provider)->value;
        if (!data || !G_VALUE_HOLDS_STRING(value)) {
            g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED, "Source selection is available as text"); return FALSE;
        }
        const auto length = data->range.end - data->range.start;
        auto *text = static_cast<char *>(g_malloc(length + 1));
        if (hick_editor_read_utf8(data->source.get(), data->range.start, data->range.end,
                reinterpret_cast<uint8_t *>(text), length) != HICK_EDITOR_OK || std::memchr(text, '\0', length)) {
            g_free(text); g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA, "Source selection cannot be exported as text"); return FALSE;
        }
        text[length] = '\0'; g_value_take_string(value, text); return TRUE;
    };
}

void Editor::release_primary() {
    if (primary_idle) g_source_remove(std::exchange(primary_idle, 0));
    if (primary_clipboard) {
        g_signal_handlers_disconnect_by_data(primary_clipboard, this);
        if (primary_content && gdk_clipboard_get_content(primary_clipboard) == primary_content)
            gdk_clipboard_set_content(primary_clipboard, nullptr);
    }
    g_clear_object(&primary_content);
    g_clear_object(&primary_clipboard);
}

void Editor::schedule_primary() {
    if (!primary_clipboard || primary_idle) return;
    primary_idle = g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, +[](gpointer data) -> gboolean {
        auto &editor = *static_cast<Editor *>(data);
        editor.primary_idle = 0; editor.publish_primary(); return G_SOURCE_REMOVE;
    }, this, nullptr);
}

void Editor::publish_primary() {
    if (!primary_clipboard || installing || grouping || pending || ime_checkpoint || preediting) return;
    const auto selected = selection();
    const auto [first, last] = std::minmax(selected.anchor, selected.caret);
    const bool guarded = std::exchange(primary_changing, true);
    if (first == last) {
        if (primary_content && gdk_clipboard_get_content(primary_clipboard) == primary_content)
            gdk_clipboard_set_content(primary_clipboard, nullptr);
        g_clear_object(&primary_content);
    } else {
        auto retained = retain_source(); HickEditorRange range;
        if (retained && hick_editor_snapshot_matches(retained.get(), snapshot.get())
            && hick_editor_utf8_range(retained.get(), first, last, &range) == HICK_EDITOR_OK) {
            auto *previous = primary_content ? reinterpret_cast<SourceSelectionContent *>(primary_content)->value : nullptr;
            if (!previous || !hick_editor_snapshot_matches(previous->source.get(), retained.get())
                || previous->range.start != range.start || previous->range.end != range.end) {
                auto *content = reinterpret_cast<SourceSelectionContent *>(g_object_new(source_selection_content_get_type(), nullptr));
                content->value = new SourceSelectionContent::Value{std::move(retained), range};
                if (gdk_clipboard_set_content(primary_clipboard, GDK_CONTENT_PROVIDER(content))) {
                    g_clear_object(&primary_content); primary_content = GDK_CONTENT_PROVIDER(content);
                } else g_object_unref(content);
            }
        }
    }
    primary_changing = guarded;
}


Selection Editor::selection() const {
    if (ime_checkpoint) return ime_checkpoint->selection;
    if (whole_selection) return {hick_editor_utf16_length(snapshot.get()), 0};
    if (parked)
        return *parked;
    GtkTextIter anchor, caret;
    gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
    gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
    return {boundaries.at(gtk_text_iter_get_offset(&anchor)),
            boundaries.at(gtk_text_iter_get_offset(&caret))};
}

void Editor::select_all() {
    if (preediting && !installing)
        return;
    GtkTextIter first, last;
    gtk_text_buffer_get_bounds(buffer, &first, &last);
    const bool was_installing = std::exchange(installing, true);
    gtk_text_buffer_select_range(buffer, &first, &last);
    parked.reset();
    whole_selection = !gtk_text_iter_equal(&first, &last);
    ++selection_version;
    installing = was_installing;
    schedule_primary();
    schedule_presence();
}

void Editor::clipboard(bool cut) {
    if (installing || grouping || (cut && (preediting || !gtk_text_view_get_editable(view))))
        return;
    const auto [anchor, caret] = selection();
    const auto first = whole_selection ? 0 : std::min(anchor, caret);
    const auto last = whole_selection ? hick_editor_utf16_length(snapshot.get()) : std::max(anchor, caret);
    if (first == last)
        return;
    HickEditorRange byte_range;
    if (hick_editor_utf8_range(snapshot.get(), first, last, &byte_range) != HICK_EDITOR_OK)
        return;
    const auto length = byte_range.end - byte_range.start;
    std::unique_ptr<uint8_t, decltype(&g_free)> text(
        static_cast<uint8_t *>(g_malloc(length)), g_free);
    if (hick_editor_read_utf8(snapshot.get(), byte_range.start, byte_range.end, text.get(), length) != HICK_EDITOR_OK ||
        std::memchr(text.get(), '\0', length)) {
        gtk_widget_error_bell(GTK_WIDGET(view));
        return;
    }

    // Let the clipboard own the source allocation while it advertises these bytes.
    auto *transferred = g_bytes_new_take(text.release(), length);
    auto *provider = gdk_content_provider_new_for_bytes("text/plain;charset=utf-8", transferred);
    g_bytes_unref(transferred);
    const bool stored = gdk_clipboard_set_content(gtk_widget_get_clipboard(GTK_WIDGET(view)), provider);
    g_object_unref(provider);
    if (cut && stored) {
        if (parked) {
            replace_selection({});
        } else {
            gtk_text_buffer_delete_selection(buffer, TRUE, TRUE);
            gtk_text_view_scroll_mark_onscreen(view, gtk_text_buffer_get_insert(buffer));
        }
    }
}

void Editor::paste() {
    if (installing || grouping || preediting || !gtk_text_view_get_editable(view))
        return;

    struct Request {
        GWeakRef view;
        Snapshot revision;
        size_t version;

        Request(GtkTextView *widget, HickEditorSnapshot *source, size_t version)
            : revision(source, hick_editor_release), version(version) {
            g_weak_ref_init(&view, G_OBJECT(widget));
        }

        ~Request() { g_weak_ref_clear(&view); }
    };

    auto *request = new Request(view, retain_source().release(), ++selection_version);
    auto *clipboard = gtk_widget_get_clipboard(GTK_WIDGET(view));
    gdk_clipboard_read_text_async(clipboard, nullptr, +[](GObject *object, GAsyncResult *result, gpointer data) {
        const std::unique_ptr<Request> request(static_cast<Request *>(data));
        const std::unique_ptr<char, decltype(&g_free)> text(
            gdk_clipboard_read_text_finish(GDK_CLIPBOARD(object), result, nullptr), g_free);
        auto *widget = g_weak_ref_get(&request->view);
        if (!widget)
            return;
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (editor && text && *text && editor->selection_version == request->version &&
            hick_editor_snapshot_matches(editor->snapshot.get(), request->revision.get()))
            editor->replace_selection(text.get());
        g_object_unref(widget);
    }, request);
}

void Editor::replace_selection(std::string_view text) {
    if (installing || grouping)
        return;
    const auto [anchor, caret] = selection();
    const auto first = whole_selection ? 0 : std::min(anchor, caret);
    const auto last = whole_selection ? hick_editor_utf16_length(snapshot.get()) : std::max(anchor, caret);
    replace_range(snapshot.get(), first, last, text);
}

bool Editor::insert_oversized(std::string_view text) {
    if (installing || grouping || pending || preediting || parked || whole_selection || boundaries.empty())
        return false;
    const auto [anchor, caret] = selection();
    const auto retained = boundaries.back() - boundaries.front();
    const auto available = window_units - std::min(window_units, retained);
    if (text.size() <= available / 2 || text.find('\r') != std::string_view::npos ||
        !g_utf8_validate(text.data(), text.size(), nullptr))
        return false;
    const auto inserted = native_input(caret, text);
    if (!inserted)
        return false;
    const auto length = utf16_units(*inserted);
    if (length <= available)
        return false;
    // GtkTextView inserts at the caret and leaves the selection bound in place.
    const auto anchor_after = anchor == caret ? std::nullopt : std::optional{anchor + (anchor > caret ? length : 0)};
    replace_range(snapshot.get(), caret, caret, *inserted, anchor_after);
    return true;
}

bool Editor::replace_range(const HickEditorSnapshot *base, size_t first, size_t last, std::string_view text,
                           std::optional<size_t> anchor_after) {
    if (installing || grouping || pending || preediting || !gtk_text_view_get_editable(view) ||
        (first == last && text.empty()) ||
        !hick_editor_snapshot_matches(snapshot.get(), base) ||
        (!text.empty() && !g_utf8_validate(text.data(), text.size(), nullptr)))
        return false;
    auto before = checkpoint();
    if (!replace_source(base, first, last, text))
        return false;
    rich_changed();
    auto inserted_end = first + utf16_units(text);
    if (inserted_end > 0 && read(snapshot.get(), inserted_end - 1, inserted_end) == "\r" &&
        read(snapshot.get(), inserted_end, inserted_end + 1) == "\n")
        ++inserted_end;
    size_t line;
    if (hick_editor_line_at(snapshot.get(), inserted_end, &line) != HICK_EDITOR_OK ||
        !show(line, inserted_end, anchor_after)) {
        if (is_collaborative())
            show(0);
        else
            restore(before);
        return false;
    }
    if (is_collaborative()) {
        update_history_actions();
    } else {
        pending = std::move(before);
        finish_action();
    }
    return true;
}
</gtkhost:copy>

## Search source outside the GTK window

Find and Replace start from an immutable Rust snapshot. Scan bounded windows
with lookahead so a match at a window edge is still visible. Previous chooses
the rightmost occurrence, including overlaps. Replace All keeps nonoverlapping
matches and uses one Rust edit for all of them. The floating panel can close or
change its query while the worker is reading, without changing editor layout
or accepting an obsolete answer.

<gtkhost:copy id="editor-gtk-find">
bool splits_crlf(const HickEditorSnapshot *source, size_t point, size_t length) {
    return point > 0 && point < length && read(source, point - 1, point + 1) == "\r\n";
}

FindResult find_literal(const FindRequest &request, GCancellable *cancel) {
    const auto *source = request.source.get();
    const auto length = hick_editor_utf16_length(source);
    if (request.query.empty() || length == 0)
        return {};
    const bool backward = request.mode == FindMode::Previous;
    const bool batch = request.mode == FindMode::ReplaceAll;
    const auto width = utf16_units(request.query);
    const auto lookahead = (request.match_case ? width : width * 2) - 1;
    const auto scalar_floor = [source](size_t point) {
        size_t ignored = 0;
        return hick_editor_line_at(source, point, &ignored) == HICK_EDITOR_OK ? point : point - 1;
    };
    const bool native_exact = !backward && request.match_case;
    std::unique_ptr<GRegex, decltype(&g_regex_unref)> expression(nullptr, g_regex_unref);
    if (!native_exact) {
        const std::unique_ptr<gchar, decltype(&g_free)> escaped(
            g_regex_escape_string(request.query.data(), request.query.size()), g_free);
        const auto pattern = backward ? "(?=(" + std::string(escaped.get()) + "))" : std::string(escaped.get());
        const auto flags = request.match_case ? GRegexCompileFlags{} : G_REGEX_CASELESS;
        expression.reset(g_regex_new(pattern.c_str(), flags, GRegexMatchFlags{}, nullptr));
        if (!expression)
            return {};
    }

    FindResult result;
    const auto scan = [&](size_t low, size_t high, size_t ceiling) {
        constexpr size_t step = 65'536;
        for (auto edge = backward ? high : low; backward ? edge > low : edge < high;) {
            if (g_cancellable_is_cancelled(cancel))
                return;
            const auto first = backward ? scalar_floor(edge - std::min(step, edge - low)) : edge;
            const auto cut = backward ? edge : scalar_floor(edge + std::min(step, high - edge));
            const auto end = scalar_floor(cut + std::min(lookahead, ceiling - cut));
            std::optional<HickEditorRange> found;
            auto add = [&](HickEditorRange span) {
                if (span.start >= cut || g_cancellable_is_cancelled(cancel))
                    return false;
                if (!batch) {
                    found = span;
                    return backward;
                }
                if (result.matches.size() == find_limit) {
                    result.excess = true;
                    return false;
                }
                result.matches.push_back(span);
                return true;
            };
            if (native_exact) {
                hick_editor_visit_literal_utf16(source, first, end, bytes(request.query), request.query.size(),
                    &add, +[](void *state, HickEditorRange span) {
                        return (*static_cast<decltype(add) *>(state))(span);
                    });
            } else if (const auto window = read(source, first, end)) {
                GMatchInfo *info = nullptr;
                g_regex_match_full(expression.get(), window->data(), window->size(), 0,
                    GRegexMatchFlags{}, &info, nullptr);
                const std::unique_ptr<GMatchInfo, decltype(&g_match_info_free)> matches(info, g_match_info_free);
                size_t at = 0, units = first;
                while (info && g_match_info_matches(info)) {
                    gint begin = 0, finish = 0;
                    if (!g_match_info_fetch_pos(info, backward ? 1 : 0, &begin, &finish) || begin < 0 || finish < begin)
                        break;
                    const std::string_view text(*window);
                    units += utf16_units(text.substr(at, begin - at));
                    at = begin;
                    if (!add({units, units + utf16_units(text.substr(begin, finish - begin))}))
                        break;
                    g_match_info_next(info, nullptr);
                }
            }
            if (found) {
                result.matches.push_back(*found);
                return;
            }
            if (result.excess)
                return;
            edge = backward ? first : result.matches.empty() ? cut : std::max(cut, result.matches.back().end);
        }
    };
    if (batch) {
        scan(0, length, length);
    } else if (backward) {
        const auto origin = std::min(request.selection.anchor, request.selection.caret);
        scan(0, origin, origin);
        if (result.matches.empty())
            scan(0, length, length);
    } else {
        const auto origin = std::max(request.selection.anchor, request.selection.caret);
        scan(origin, length, length);
        if (result.matches.empty())
            scan(0, origin, length);
    }
    return result;
}

bool Editor::search_ready() const {
    return !installing && !grouping && !pending && !preediting;
}

bool Editor::can_replace_match() const {
    if (!search_ready() || !gtk_text_view_get_editable(view) || !find_match ||
        !hick_editor_snapshot_matches(snapshot.get(), find_source.get()))
        return false;
    const auto selected = selection();
    return selected.anchor == find_match->start && selected.caret == find_match->end;
}

void Editor::update_find_actions() {
    if (!find_panel)
        return;
    gtk_widget_set_sensitive(find_replace, can_replace_match());
    gtk_widget_set_sensitive(find_replace_all, search_ready() && gtk_text_view_get_editable(view) &&
        !find_job && *gtk_editable_get_text(GTK_EDITABLE(find_query)));
}

void Editor::stop_find() {
    if (find_job) {
        g_cancellable_cancel(find_job.get());
        find_job.reset();
    }
    find_source.reset();
    find_match.reset();
    gtk_label_set_text(find_status, "");
    update_find_actions();
}

void Editor::open_find() {
    if (preediting)
        return;
    close_rich_preview();
    gtk_widget_set_visible(find_panel, TRUE);
    gtk_widget_grab_focus(GTK_WIDGET(find_query));
    gtk_editable_select_region(GTK_EDITABLE(find_query), 0, -1);
    update_find_actions();
}

void Editor::close_find() {
    stop_find();
    gtk_widget_set_visible(find_panel, FALSE);
    gtk_widget_grab_focus(GTK_WIDGET(view));
}

void Editor::run_find(FindMode mode) {
    stop_find();
    const auto *query = gtk_editable_get_text(GTK_EDITABLE(find_query));
    if (!search_ready() || !*query || (mode == FindMode::ReplaceAll && !gtk_text_view_get_editable(view)))
        return;
    find_job.reset(g_cancellable_new());
    gtk_label_set_text(find_status, mode == FindMode::ReplaceAll ? "Finding matches…" : "Finding…");
    update_find_actions();
    auto *task = g_task_new(nullptr, find_job.get(), +[](GObject *, GAsyncResult *answer, gpointer) {
        auto *task = G_TASK(answer);
        auto &request = *static_cast<FindRequest *>(g_task_get_task_data(task));
        std::unique_ptr<FindResult> result(static_cast<FindResult *>(g_task_propagate_pointer(task, nullptr)));
        auto *widget = g_weak_ref_get(&request.view);
        if (!widget)
            return;
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (editor && editor->find_job.get() == g_task_get_cancellable(task)) {
            editor->find_job.reset();
            if (result)
                editor->finish_find(request, std::move(*result));
            editor->update_find_actions();
        }
        g_object_unref(widget);
    }, nullptr);
    g_task_set_task_data(task, new FindRequest(view, retain_source(), selection_version, selection(), query,
        gtk_editable_get_text(GTK_EDITABLE(find_replacement)), gtk_check_button_get_active(find_case), mode),
        +[](gpointer data) { delete static_cast<FindRequest *>(data); });
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer data, GCancellable *cancel) {
        auto *result = new FindResult(find_literal(*static_cast<const FindRequest *>(data), cancel));
        g_task_return_pointer(task, result, +[](gpointer result) { delete static_cast<FindResult *>(result); });
    });
    g_object_unref(task);
}

void Editor::finish_find(FindRequest &request, FindResult result) {
    const bool batch = request.mode == FindMode::ReplaceAll;
    if (!search_ready() || !hick_editor_snapshot_matches(snapshot.get(), request.source.get()) ||
        (!batch && selection_version != request.selection_version) ||
        (batch && !gtk_text_view_get_editable(view))) {
        gtk_label_set_text(find_status, "Source or selection changed. Find again.");
    } else if (result.excess) {
        gtk_label_set_text(find_status, "Too many matches. Narrow your search before replacing.");
    } else if (result.matches.empty()) {
        gtk_label_set_text(find_status, "No matches.");
    } else if (batch) {
        const auto status = replace_matches(request.source.get(), result.matches, request.replacement)
            ? "Replaced " + std::to_string(result.matches.size()) + " matches."
            : "The replacement could not be applied.";
        gtk_label_set_text(find_status, status.c_str());
    } else {
        const auto range = result.matches.front();
        size_t row = 0;
        if (hick_editor_line_at(snapshot.get(), range.end, &row) != HICK_EDITOR_OK || !show(row, range.end, range.start)) {
            gtk_label_set_text(find_status, "The match could not be shown.");
            return;
        }
        find_source = std::move(request.source);
        find_match = range;
        gtk_label_set_text(find_status, "");
    }
}

void Editor::replace_current_match() {
    if (!can_replace_match())
        return;
    const auto range = *find_match;
    const std::string text(gtk_editable_get_text(GTK_EDITABLE(find_replacement)));
    const auto length = hick_editor_utf16_length(snapshot.get());
    const bool accepted = !splits_crlf(snapshot.get(), range.start, length) && !splits_crlf(snapshot.get(), range.end, length) &&
        (read(snapshot.get(), range.start, range.end) == text || replace_range(find_source.get(), range.start, range.end, text));
    stop_find();
    gtk_label_set_text(find_status, accepted ? "Replaced match." : "The replacement could not be applied.");
}

bool Editor::replace_matches(const HickEditorSnapshot *base, std::span<const HickEditorRange> matches, std::string_view text) {
    if (!search_ready() || !gtk_text_view_get_editable(view) ||
        !hick_editor_snapshot_matches(snapshot.get(), base) || text.size() > G_MAXUINT32)
        return false;

    const auto length = hick_editor_utf16_length(base);
    const auto replacement_width = static_cast<int64_t>(utf16_units(text));
    std::vector<HickEditorRange> edits;
    std::vector<uint8_t> packed;
    const auto word = [&](uint32_t value) {
        for (unsigned shift = 0; shift < 32; shift += 8)
            packed.push_back(static_cast<uint8_t>(value >> shift));
    };
    for (const auto range : matches) {
        if (range.end > G_MAXUINT32 || splits_crlf(base, range.start, length) || splits_crlf(base, range.end, length))
            return false;
        if (read(base, range.start, range.end) == text)
            continue;
        edits.push_back(range);
        word(range.start);
        word(range.end);
        word(0);
        word(text.size());
    }
    if (edits.empty())
        return true;
    packed.insert(packed.end(), text.begin(), text.end());
    auto before = checkpoint();
    const auto translate = [&](size_t point) {
        int64_t delta = 0;
        for (const auto range : edits) {
            if (point <= range.start)
                break;
            if (point < range.end)
                return size_t(int64_t(range.start) + delta + replacement_width);
            delta += replacement_width - int64_t(range.end - range.start);
        }
        return size_t(int64_t(point) + delta);
    };
    Selection selected{translate(before.selection.anchor), translate(before.selection.caret)};
#ifdef HICK_EDITOR_GTK_COLLABORATION
    if (replica) {
        const std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)> packet(
            hick_editor_replica_replace_utf16_many(replica.get(), base, packed.data(), packed.size(), edits.size()),
            hick_editor_blob_close);
        if (!packet)
            return false;
        queue_local_update(packet.get());
    } else
#endif
    if (hick_editor_replace_utf16_many(source.get(), base, packed.data(), packed.size(), edits.size()) != HICK_EDITOR_OK)
        return false;
    snapshot = retain_source();
    rich_changed();
    const auto current_length = hick_editor_utf16_length(snapshot.get());
    selected.anchor += splits_crlf(snapshot.get(), selected.anchor, current_length);
    selected.caret += splits_crlf(snapshot.get(), selected.caret, current_length);
    size_t row = 0;
    if (hick_editor_line_at(snapshot.get(), selected.caret, &row) == HICK_EDITOR_OK) {
        if (!show(row, selected.caret, selected.anchor))
            show(row);
    }
    if (is_collaborative()) {
#ifdef HICK_EDITOR_GTK_COLLABORATION
        refresh_peer_carets();
#endif
        schedule_presence();
        update_history_actions();
    } else {
        pending = std::move(before);
        finish_action();
    }
    return true;
}
</gtkhost:copy>

## Open a native preview for the table under the caret

Opt in when linking a Rust library with Markdown support. Analyze a retained
snapshot away from the GTK thread. Debounce edits and run one index job at
a time per editor. When an equation renderer is installed, index tables
and equations in the same parser pass. Match the exact revision before
publishing results. Keep a current table index usable while adding math.
Plain text, scrolling and selection remain available during indexing.

Look up the caret's authored row in the shared Markdown table index. Mount
a GTK grid in a popover attached to the caret, keeping the editable source
window intact. Preview up to 64 cells and 8192 bytes in one popover. Larger
tables remain available through their source. Cells display their authored
text, including any inline syntax. The grid scrolls within the popover when
it is larger than the available space.

A literal cell has an exact source range and opens as a native text entry
in an editable view. Press Enter to commit the cell as one undoable source
edit. Keep authored padding and delimiters. Reject text that would add
Markdown syntax or that the shared literal check cannot represent. Cells
containing markup or inferred padding keep their plain-text previews.
The grid retains the revision that supplied the ranges. A detached grid
or a changed revision cannot apply a stale write.

Publish an opening index before building the exact index. Give each stage
one worker so an obsolete full scan cannot delay the bounded opening scan
for a newer edit. Both stages check the retained revision and renderer needs
before publishing. The opening
index supplies labels without cell write ranges. If the exact reading still
agrees on the open table's rows, replace the child of the same popover to
enable exact cell entries. Selection and scroll continue to belong to GTK.

<gtkhost:copy id="editor-gtk-tables">
#ifdef HICK_EDITOR_GTK_MARKDOWN
bool Editor::enable_tables(bool enabled) {
    if (enabled == tables_enabled)
        return true;
    tables_enabled = enabled;
    if (enabled)
        schedule_rich();
    else if (!equation_renderer)
        release_rich();
    else if (!preview_is_equation)
        close_rich_preview();
    return true;
}

void Editor::close_rich_preview() {
    preview_is_equation = false;
    opening_table_rows.reset();
    if (auto *popover = std::exchange(rich_popover, nullptr)) {
        gtk_popover_popdown(GTK_POPOVER(popover));
        gtk_widget_unparent(popover);
    }
}

void Editor::release_rich() {
    close_rich_preview();
    if (rich_timer)
        g_source_remove(std::exchange(rich_timer, 0));
    rich_index.reset();
    rich_index_includes_math = false;
    rich_index_opening = false;
    rich_needs_opening = true;
}

void Editor::rich_changed() {
    accessibility_changed();
    retire_prose();
    release_rich();
    schedule_rich();
}

void Editor::schedule_rich(guint delay) {
    if ((!tables_enabled && !equation_renderer) || rich_timer ||
        (rich_needs_opening ? rich_opening_worker : rich_exact_worker) ||
        (rich_index && !rich_index_opening && (rich_index_includes_math || !equation_renderer)))
        return;
    rich_timer = g_timeout_add(delay, +[](gpointer data) -> gboolean {
        auto &editor = *static_cast<Editor *>(data);
        editor.rich_timer = 0;
        editor.index_rich(editor.rich_needs_opening);
        return G_SOURCE_REMOVE;
    }, this);
}

void Editor::index_rich(bool opening) {
    struct Request {
        Snapshot source;
        GWeakRef view;
        bool math;
        bool opening;

        Request(GtkTextView *widget, HickEditorSnapshot *revision, bool math, bool opening)
            : source(revision, hick_editor_release), math(math), opening(opening) {
            g_weak_ref_init(&view, G_OBJECT(widget));
        }
        ~Request() { g_weak_ref_clear(&view); }
    };
    (opening ? rich_opening_worker : rich_exact_worker) = true;
    auto *task = g_task_new(nullptr, nullptr, +[](GObject *, GAsyncResult *result, gpointer) {
        auto *task = G_TASK(result);
        auto &request = *static_cast<Request *>(g_task_get_task_data(task));
        std::unique_ptr<HickEditorTableIndex, decltype(&hick_editor_table_index_close)> index(
            static_cast<HickEditorTableIndex *>(g_task_propagate_pointer(task, nullptr)),
            hick_editor_table_index_close);
        auto *widget = g_weak_ref_get(&request.view);
        if (!widget)
            return;
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (editor) {
            (request.opening ? editor->rich_opening_worker : editor->rich_exact_worker) = false;
            if (editor->tables_enabled || editor->equation_renderer) {
                const bool current = request.math == bool(editor->equation_renderer) &&
                    hick_editor_snapshot_matches(editor->snapshot.get(), request.source.get());
                // Adding a renderer must not downgrade an already exact table index.
                if (current && index && (!request.opening || !editor->rich_index || editor->rich_index_opening)) {
                    editor->rich_index = std::move(index);
                    editor->rich_index_includes_math = request.math;
                    editor->rich_index_opening = request.opening;
                    if (!request.opening && editor->opening_table_rows &&
                        !editor->show_table_preview(editor->opening_table_rows))
                        editor->close_rich_preview();
                }
                if (current && request.opening)
                    editor->rich_needs_opening = false;
                editor->schedule_rich(current && request.opening ? 1 : 90);
            }
        }
        g_object_unref(widget);
    }, nullptr);
    g_task_set_task_data(task, new Request(view, retain_source().release(), bool(equation_renderer), opening),
                         +[](gpointer data) {
        delete static_cast<Request *>(data);
    });
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer data, GCancellable *) {
        const auto &request = *static_cast<Request *>(data);
        auto *index = request.opening ? hick_editor_table_index_opening(request.source.get(), request.math)
                    : request.math ? hick_editor_table_index_with_math(request.source.get())
                                   : hick_editor_table_index(request.source.get());
        g_task_return_pointer(task, index, +[](gpointer result) {
            hick_editor_table_index_close(static_cast<HickEditorTableIndex *>(result));
        });
    });
    g_object_unref(task);
}

std::optional<GdkRectangle> Editor::preview_anchor() const {
    if (parked || whole_selection || installing || grouping || !gtk_widget_get_mapped(GTK_WIDGET(view)))
        return std::nullopt;
    GtkTextIter caret;
    GdkRectangle point, visible;
    gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
    gtk_text_view_get_iter_location(view, &caret, &point);
    gtk_text_view_get_visible_rect(view, &visible);
    point.width = std::max(point.width, 1);
    if (!gdk_rectangle_intersect(&visible, &point, nullptr))
        return std::nullopt;
    gtk_text_view_buffer_to_window_coords(view, GTK_TEXT_WINDOW_WIDGET, point.x, point.y, &point.x, &point.y);
    return point;
}

void Editor::open_preview(GtkWidget *content, const GdkRectangle &anchor, bool equation) {
    close_rich_preview();
    preview_is_equation = equation;
    rich_popover = gtk_popover_new();
    g_object_set_data_full(G_OBJECT(rich_popover), "hick-editor-preview-revision", retain_source().release(),
        +[](gpointer pointer) { hick_editor_release(static_cast<HickEditorSnapshot *>(pointer)); });
    gtk_popover_set_child(GTK_POPOVER(rich_popover), content);
    gtk_widget_set_parent(rich_popover, GTK_WIDGET(view));
    gtk_popover_set_pointing_to(GTK_POPOVER(rich_popover), &anchor);
    gtk_popover_popup(GTK_POPOVER(rich_popover));
}

bool Editor::show_table_preview(std::optional<HickEditorRange> upgrade) {
    if (!tables_enabled || !rich_index || (upgrade && !rich_popover))
        return false;
    const auto anchor = preview_anchor();
    if (!anchor)
        return false;
    size_t line;
    if (hick_editor_line_at(snapshot.get(), selection().caret, &line) != HICK_EDITOR_OK)
        return false;
    size_t first = 0;
    size_t end = hick_editor_table_index_count(rich_index.get());
    HickEditorTableInfo table;
    while (first < end) {
        const auto item = first + (end - first) / 2;
        if (!hick_editor_table_index_info(rich_index.get(), item, &table))
            return false;
        if (table.end_line <= line)
            first = item + 1;
        else
            end = item;
    }
    constexpr size_t max_cells = 64;
    constexpr size_t max_bytes = 8192;
    if (!hick_editor_table_index_info(rich_index.get(), first, &table) ||
        line < table.first_line || line >= table.end_line || table.rows == 0 ||
        table.columns == 0 || table.columns > max_cells / table.rows ||
        (upgrade && (table.first_line != upgrade->start || table.end_line != upgrade->end)))
        return false;

    struct Cell {
        std::string text;
        std::optional<HickEditorRange> range;
    };
    std::vector<Cell> cells;
    size_t remaining = max_bytes;
    const bool editable = gtk_text_view_get_editable(view);
    for (size_t row = 0; row < table.rows; ++row) {
        for (size_t col = 0; col < table.columns; ++col) {
            size_t size;
            const auto *text = hick_editor_table_index_cell(rich_index.get(), first, row, col, &size);
            if (!text || size > remaining || std::memchr(text, '\0', size))
                return false;
            HickEditorRange range;
            const auto exact = editable &&
                hick_editor_table_index_cell_range(rich_index.get(), first, row, col, &range);
            cells.push_back({std::string(reinterpret_cast<const char *>(text), size),
                             exact ? std::optional{range} : std::nullopt});
            remaining -= size;
        }
    }
    auto *grid = GTK_GRID(gtk_grid_new());
    gtk_grid_set_column_spacing(grid, 12);
    gtk_grid_set_row_spacing(grid, 6);
    for (size_t index = 0; index < cells.size(); ++index) {
        const auto &cell = cells[index];
        GtkWidget *widget;
        if (cell.range) {
            widget = gtk_entry_new();
            gtk_editable_set_text(GTK_EDITABLE(widget), cell.text.c_str());
            gtk_editable_set_width_chars(GTK_EDITABLE(widget), 12);
            gtk_editable_set_max_width_chars(GTK_EDITABLE(widget), 24);
            g_object_set_data_full(G_OBJECT(widget), "hick-editor-table-cell",
                new HickEditorRange(*cell.range), +[](gpointer pointer) {
                    delete static_cast<HickEditorRange *>(pointer);
                });
            g_signal_connect(widget, "activate", G_CALLBACK(+[](GtkEntry *entry, gpointer) {
                auto *popover = gtk_widget_get_ancestor(GTK_WIDGET(entry), GTK_TYPE_POPOVER);
                auto *view = popover ? gtk_widget_get_parent(popover) : nullptr;
                auto *editor = view ? static_cast<Editor *>(g_object_get_data(G_OBJECT(view), owner_key)) : nullptr;
                if (!editor || editor->rich_popover != popover || !gtk_widget_get_mapped(popover))
                    return;
                const auto *revision = static_cast<HickEditorSnapshot *>(
                    g_object_get_data(G_OBJECT(popover), "hick-editor-preview-revision"));
                const auto *range = static_cast<HickEditorRange *>(
                    g_object_get_data(G_OBJECT(entry), "hick-editor-table-cell"));
                if (!range || !gtk_text_view_get_editable(editor->view) ||
                    !hick_editor_snapshot_matches(editor->snapshot.get(), revision))
                    return;
                std::string text(gtk_editable_get_text(GTK_EDITABLE(entry)));
                if (text.size() > max_bytes || !hick_editor_markdown_cell_is_literal(bytes(text), text.size())) {
                    gtk_widget_error_bell(view);
                    return;
                }
                if (read(revision, range->start, range->end) == text) {
                    editor->close_rich_preview();
                    return;
                }
                if (!editor->replace_range(revision, range->start, range->end, text))
                    gtk_widget_error_bell(view);
            }), nullptr);
        } else {
            auto *label = GTK_LABEL(gtk_label_new(cell.text.c_str()));
            gtk_label_set_selectable(label, TRUE);
            gtk_label_set_xalign(label, 0);
            gtk_label_set_max_width_chars(label, 24);
            gtk_label_set_ellipsize(label, PANGO_ELLIPSIZE_END);
            widget = GTK_WIDGET(label);
        }
        if (index < table.columns)
            gtk_widget_add_css_class(widget, "heading");
        gtk_grid_attach(grid, widget, index % table.columns, index / table.columns, 1, 1);
    }
    auto *scroll = GTK_SCROLLED_WINDOW(gtk_scrolled_window_new());
    gtk_scrolled_window_set_max_content_width(scroll, 600);
    gtk_scrolled_window_set_max_content_height(scroll, 320);
    gtk_scrolled_window_set_propagate_natural_width(scroll, TRUE);
    gtk_scrolled_window_set_propagate_natural_height(scroll, TRUE);
    gtk_scrolled_window_set_child(scroll, GTK_WIDGET(grid));
    if (upgrade)
        gtk_popover_set_child(GTK_POPOVER(rich_popover), GTK_WIDGET(scroll));
    else
        open_preview(GTK_WIDGET(scroll), *anchor, false);
    if (rich_index_opening)
        opening_table_rows = HickEditorRange{table.first_line, table.end_line};
    else
        opening_table_rows.reset();
    return true;
}
</gtkhost:copy>

## Mount an embedder's equation rendering beside the caret

Look up display equations by authored row and inline formulas by their
exact UTF-16 span. This distinguishes two formulas on one line and
excludes fenced and verbatim source through the same parser the other
hosts use. Pass just the TeX and inline flag to an embedder callback.
The shared source index finds the formula without visiting the other
continuations. The native check opens formulas near both ends of one wrapped
line and checks that moving beyond the final dollar sign opens nothing.
The embedder supplies the typesetting backend. Mount its GTK widget in
the same anchored popover as the table grid. Discard the widget if the
revision or caret changes during the callback.

<gtkhost:copy id="editor-gtk-equations">
bool Editor::set_equation_renderer(EquationRenderer renderer) {
    ++equation_renderer_version;
    equation_renderer = std::move(renderer);
    if (!equation_renderer && !tables_enabled) {
        release_rich();
    } else {
        if (preview_is_equation)
            close_rich_preview();
        schedule_rich();
    }
    return true;
}

bool Editor::show_equation_preview() {
    if (!equation_renderer || !rich_index || !rich_index_includes_math || !preview_anchor())
        return false;
    const auto caret = selection().caret;
    size_t line, size;
    bool inline_math;
    if (hick_editor_line_at(snapshot.get(), caret, &line) != HICK_EDITOR_OK)
        return false;
    const auto *formula = hick_editor_equation_at(rich_index.get(), line, caret, &size, &inline_math);
    if (!formula)
        return false;
    const std::string tex(reinterpret_cast<const char *>(formula), size);
    const auto revision = retain_source();
    const auto version = selection_version;
    const auto renderer_version = equation_renderer_version;
    const auto renderer = equation_renderer;
    const std::unique_ptr<GtkWidget, decltype(&g_object_unref)> keep_alive(
        GTK_WIDGET(g_object_ref(root)), g_object_unref);
    auto *widget = renderer(tex, inline_math);
    if (!widget || gtk_widget_get_parent(widget))
        return false;
    if (g_object_is_floating(widget))
        g_object_ref_sink(widget);
    const std::unique_ptr<GtkWidget, decltype(&g_object_unref)> content(widget, g_object_unref);
    const auto anchor = preview_anchor();
    if (!anchor || version != selection_version || renderer_version != equation_renderer_version ||
        !hick_editor_snapshot_matches(snapshot.get(), revision.get()))
        return false;
    open_preview(content.get(), *anchor, true);
    return true;
}
#else
bool Editor::enable_tables(bool) { return false; }
bool Editor::show_table_preview(std::optional<HickEditorRange>) { return false; }
bool Editor::set_equation_renderer(EquationRenderer) { return false; }
bool Editor::show_equation_preview() { return false; }
void Editor::close_rich_preview() {}
void Editor::release_rich() {}
void Editor::rich_changed() { accessibility_changed(); retire_prose(); }
#endif
</gtkhost:copy>

## Typeset with the local MathJax helper

Build with `HICK_EDITOR_GTK_MARKDOWN=ON` and install
`mathjax-full@3.2.2` beside the generated `mathjax_equation.cjs`
helper so Node can resolve it. The GTK installation needs its SVG loader.
Pass the packaged Node executable and
helper paths to `mathjax_renderer`, then install the returned renderer
with `editor_set_equation_renderer`.

Send the formula on stdin to a local process with fixed arguments. Use
MathJax's base and AMS TeX support and extract its SVG. Nothing in the
formula selects the executable, loads extensions or supplies markup to
GTK. Decode the SVG away from the UI thread and display the result in a
GtkPicture. Cancel the request when its popover goes away or its five
second deadline expires. A failed preview leaves the authored text
available in the editor.

<gtkhost:copy id="editor-gtk-mathjax">
#ifdef HICK_EDITOR_GTK_MARKDOWN
GtkWidget *render_mathjax(const std::string &node, const std::string &helper,
                          std::string_view tex, bool inline_math) {
    struct Render {
        std::string node, helper, tex;
        bool inline_math;
        GWeakRef picture, message;
        guint deadline = 0;

        Render(const std::string &node, const std::string &helper, std::string_view tex,
               bool inline_math, GtkWidget *picture, GtkWidget *message)
            : node(node), helper(helper), tex(tex), inline_math(inline_math) {
            g_weak_ref_init(&this->picture, G_OBJECT(picture));
            g_weak_ref_init(&this->message, G_OBJECT(message));
        }

        ~Render() {
            g_weak_ref_clear(&picture);
            g_weak_ref_clear(&message);
        }
    };

    auto *contents = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    auto *picture = gtk_picture_new();
    gtk_picture_set_alternative_text(GTK_PICTURE(picture), std::string(tex).c_str());
    gtk_box_append(GTK_BOX(contents), picture);
    auto *message = gtk_label_new("Rendering equation…");
    gtk_box_append(GTK_BOX(contents), message);

    auto *cancel = g_cancellable_new();
    g_object_set_data_full(G_OBJECT(contents), "hick-editor-math-request", g_object_ref(cancel), +[](gpointer data) {
        g_cancellable_cancel(G_CANCELLABLE(data));
        g_object_unref(data);
    });
    g_signal_connect_data(contents, "unmap", G_CALLBACK(+[](GtkWidget *, gpointer data) {
        g_cancellable_cancel(G_CANCELLABLE(data));
    }), g_object_ref(cancel), +[](gpointer data, GClosure *) { g_object_unref(data); },
        static_cast<GConnectFlags>(0));

    auto *render = new Render(node, helper, tex, inline_math, picture, message);
    auto *task = g_task_new(nullptr, cancel, +[](GObject *, GAsyncResult *result, gpointer) {
        auto *task = G_TASK(result);
        auto &render = *static_cast<Render *>(g_task_get_task_data(task));
        if (render.deadline)
            g_source_remove(std::exchange(render.deadline, 0));
        const std::unique_ptr<GdkPixbuf, decltype(&g_object_unref)> image(
            static_cast<GdkPixbuf *>(g_task_propagate_pointer(task, nullptr)), g_object_unref);
        auto *picture = g_weak_ref_get(&render.picture);
        auto *message = g_weak_ref_get(&render.message);
        if (picture && message && image) {
            auto *texture = gdk_texture_new_for_pixbuf(image.get());
            gtk_picture_set_paintable(GTK_PICTURE(picture), GDK_PAINTABLE(texture));
            gtk_widget_set_visible(GTK_WIDGET(message), FALSE);
            g_object_unref(texture);
        } else if (message && gtk_widget_get_mapped(GTK_WIDGET(message))) {
            gtk_label_set_text(GTK_LABEL(message), "Equation preview unavailable");
        }
        if (picture)
            g_object_unref(picture);
        if (message)
            g_object_unref(message);
    }, nullptr);
    g_task_set_task_data(task, render, +[](gpointer data) { delete static_cast<Render *>(data); });
    render->deadline = g_timeout_add(5000, +[](gpointer data) -> gboolean {
        auto *task = G_TASK(data);
        static_cast<Render *>(g_task_get_task_data(task))->deadline = 0;
        g_cancellable_cancel(g_task_get_cancellable(task));
        return G_SOURCE_REMOVE;
    }, task);
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer data, GCancellable *cancel) {
        if (g_task_return_error_if_cancelled(task))
            return;
        const auto &render = *static_cast<Render *>(data);
        const auto flags = static_cast<GSubprocessFlags>(
            G_SUBPROCESS_FLAGS_STDIN_PIPE | G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE);
        const std::unique_ptr<GSubprocess, decltype(&g_object_unref)> process(
            g_subprocess_new(flags, nullptr, render.node.c_str(), render.helper.c_str(),
                             render.inline_math ? "inline" : "display", nullptr), g_object_unref);
        GBytes *output = nullptr;
        if (process) {
            const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> input(
                g_bytes_new_static(render.tex.data(), render.tex.size()), g_bytes_unref);
            if (!g_subprocess_communicate(process.get(), input.get(), cancel, &output, nullptr, nullptr)) {
                g_subprocess_force_exit(process.get());
            } else if (output && g_bytes_get_size(output) <= 512 * 1024 &&
                       g_subprocess_get_successful(process.get())) {
                const std::unique_ptr<GInputStream, decltype(&g_object_unref)> stream(
                    g_memory_input_stream_new_from_bytes(output), g_object_unref);
                const std::unique_ptr<GdkPixbuf, decltype(&g_object_unref)> svg(
                    gdk_pixbuf_new_from_stream(stream.get(), cancel, nullptr), g_object_unref);
                if (svg && gdk_pixbuf_get_width(svg.get()) <= 640 &&
                    gdk_pixbuf_get_height(svg.get()) <= 240) {
                    const auto width = gdk_pixbuf_get_width(svg.get());
                    const auto height = gdk_pixbuf_get_height(svg.get());
                    auto *image = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8, width, height);
                    gdk_pixbuf_fill(image, 0xffffffff);
                    gdk_pixbuf_composite(svg.get(), image, 0, 0, width, height,
                                         0, 0, 1, 1, GDK_INTERP_NEAREST, 255);
                    g_bytes_unref(output);
                    g_task_return_pointer(task, image, g_object_unref);
                    return;
                }
            }
        }
        if (output)
            g_bytes_unref(output);
        g_task_return_pointer(task, nullptr, nullptr);
    });
    g_object_unref(task);
    g_object_unref(cancel);
    return contents;
}
#endif
</gtkhost:copy>

<gtkhost:copy id="editor-gtk-mathjax-helper">
const { mathjax } = require("mathjax-full/js/mathjax.js");
const { TeX } = require("mathjax-full/js/input/tex.js");
const { SVG } = require("mathjax-full/js/output/svg.js");
const { liteAdaptor } = require("mathjax-full/js/adaptors/liteAdaptor.js");
const { RegisterHTMLHandler } = require("mathjax-full/js/handlers/html.js");
require("mathjax-full/js/input/tex/ams/AmsConfiguration.js");

async function main() {
    const mode = process.argv[2];
    if (mode !== "inline" && mode !== "display")
        throw new Error("Expected inline or display mode");
    const chunks = [];
    let inputBytes = 0;
    for await (const chunk of process.stdin) {
        inputBytes += chunk.length;
        if (inputBytes > 16384)
            throw new Error("Equation exceeds input limit");
        chunks.push(chunk);
    }
    const formula = Buffer.concat(chunks).toString("utf8");
    const adaptor = liteAdaptor();
    RegisterHTMLHandler(adaptor);
    const tex = new TeX({
        packages: ["base", "ams"],
        maxBuffer: 16384,
        maxMacros: 1000,
        formatError(_jax, error) { throw error; }
    });
    const document = mathjax.document("", { InputJax: tex, OutputJax: new SVG({ fontCache: "none" }) });
    const svg = adaptor.firstChild(document.convert(formula, {
        display: mode === "display", em: 16, ex: 8
    }));
    if (!svg || adaptor.kind(svg) !== "svg")
        throw new Error("MathJax did not return SVG");
    const width = parseFloat(adaptor.getAttribute(svg, "width")) * 8;
    const height = parseFloat(adaptor.getAttribute(svg, "height")) * 8;
    if (!(width > 0 && height > 0 && Number.isFinite(width) && Number.isFinite(height)))
        throw new Error("MathJax returned invalid dimensions");
    const scale = Math.min(1, 640 / width, 240 / height);
    adaptor.setAttribute(svg, "width", String(Math.max(1, Math.round(width * scale))));
    adaptor.setAttribute(svg, "height", String(Math.max(1, Math.round(height * scale))));
    const output = adaptor.outerHTML(svg);
    if (Buffer.byteLength(output) > 512 * 1024)
        throw new Error("Equation exceeds output limit");
    process.stdout.write(output);
}

main().catch(() => { process.exitCode = 1; });
</gtkhost:copy>

## Share GTK source through a Yrs replica

Create an empty replica with a unique actor ID. The embedder exchanges
Yjs update bytes using the state vector and diff methods. A single
authoritative seed avoids duplicate copies of the initial text.
Subscribe to local packets to deliver changes without polling. Send them
after GTK finishes the action and use state vectors to catch up after a
disconnect.

Keep GTK's delete and insert signals inside one local action. Stage the
action in the existing Rust buffer, tracking the contiguous interval it
changed. At the end, send just that interval to Yrs in one transaction.
If any signal is refused, reinstall the previous source projection without
publishing any part of the action. A separate distant edit within the same
GTK group is refused so the intervening CRDT text retains its identity.

Before a remote update or collaborative Undo, capture the cursor,
selection and viewport with Yrs anchors. Resolve them on the new revision
and remount the bounded source window. Return Busy during a native action
or IM preedit so the transport can retry when GTK is ready.

The shared publication helpers below also stage plain native actions in
immutable previews. Their local branch tracks a changed interval without
publishing it until `finish_plain_action` commits against the original revision;
`published_snapshot` keeps source readers on that original during the action.
An empty preview clones the exact draft revision for internal retained readers.
The replica branch continues to publish one Yrs transaction at its own guarded
boundary; source and native selection readers remain busy until either completes.

<gtkhost:copy id="editor-gtk-collaboration">
#ifdef HICK_EDITOR_GTK_COLLABORATION
using Blob = std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)>;

std::optional<std::vector<uint8_t>> replica_bytes(HickEditorBlob *raw) {
    const Blob blob(raw, hick_editor_blob_close);
    if (!blob)
        return std::nullopt;
    const auto length = hick_editor_blob_len(blob.get());
    const auto *data = hick_editor_blob_data(blob.get());
    if (!length)
        return std::vector<uint8_t>{};
    return std::vector<uint8_t>(data, data + length);
}

std::optional<RelativeSelection> Editor::relative_selection(const HickEditorSnapshot* base, Selection selected) const {
    // Keep a replacement's boundaries attached to surviving outer neighbors.
    // References into the deleted candidate/word need not survive Yrs Undo.
    const bool forward = selected.anchor <= selected.caret;
    auto anchor = replica_bytes(hick_editor_replica_anchor(replica.get(), base, selected.anchor,
        selected.anchor == selected.caret || !forward));
    auto caret = replica_bytes(hick_editor_replica_anchor(replica.get(), base, selected.caret, forward));
    if (!anchor || !caret) return std::nullopt;
    return RelativeSelection{std::move(*anchor), std::move(*caret)};
}

bool Editor::is_collaborative() const { return bool(replica); }
bool Editor::replica_idle() const {
    return replica && !draft && !installing && !grouping && !pending && !preediting;
}

bool Editor::history_confirmed(std::span<const uint8_t> update) const {
    return replica_idle() && hick_editor_replica_history_confirmed(replica.get(), update.data(), update.size());
}

std::optional<uint32_t> Editor::actor_id() const {
    return replica ? std::optional{replica_actor} : std::nullopt;
}

bool Editor::open_replica(uint32_t actor) {
    replica.reset(hick_editor_replica_open_with_history(actor));
    if (!replica)
        return false;
    replica_actor = actor;
    snapshot = retain_source();
    return bool(snapshot);
}

bool Editor::on_local_update(LocalReplicaUpdate callback) {
    if (!replica)
        return false;
    local_update = std::move(callback);
    if (!local_update)
        release_updates();
    return true;
}

void Editor::release_updates() {
    if (update_idle)
        g_source_remove(std::exchange(update_idle, 0));
    pending_updates.clear();
}

void Editor::queue_local_update(const HickEditorBlob *blob) {
    const auto length = hick_editor_blob_len(blob);
    if (!local_update || !length)
        return;
    const auto *data = hick_editor_blob_data(blob);
    pending_updates.emplace_back(data, data + length);
    if (update_idle)
        return;
    update_idle = g_idle_add(+[](gpointer data) -> gboolean {
        auto &editor = *static_cast<Editor *>(data);
        const std::unique_ptr<GtkWidget, decltype(&g_object_unref)> keep_alive(
            GTK_WIDGET(g_object_ref(editor.root)), g_object_unref);
        editor.update_idle = 0;
        auto packets = std::exchange(editor.pending_updates, {});
        for (auto &packet : packets) {
            auto send = editor.local_update;
            if (!send)
                break;
            send(std::move(packet));
        }
        return G_SOURCE_REMOVE;
    }, this);
}

std::optional<std::vector<uint8_t>> Editor::state_vector() const {
    return replica && !draft ? replica_bytes(hick_editor_replica_vector(replica.get())) : std::nullopt;
}

std::optional<std::vector<uint8_t>> Editor::update_since(std::span<const uint8_t> vector) const {
    return replica && !draft
        ? replica_bytes(hick_editor_replica_diff(replica.get(), vector.data(), vector.size())) : std::nullopt;
}

ReplicaUpdate Editor::apply_update(std::span<const uint8_t> update) {
    if (!replica)
        return ReplicaUpdate::Refused;
    if (installing || grouping || pending || draft || preediting)
        return ReplicaUpdate::Busy;
    return update_replica([&] {
        const auto result = hick_editor_replica_apply(replica.get(), update.data(), update.size());
        if (result < 0)
            return ReplicaUpdate::Refused;
        return result == 0 ? ReplicaUpdate::Unchanged : ReplicaUpdate::Applied;
    });
}

ReplicaUpdate Editor::update_replica(const std::function<ReplicaUpdate()> &change) {
    const auto previous = selection();
    const bool selected_all = whole_selection;
    const auto [reading, position] = reading_position();
    const auto make_anchor = [&](size_t offset, bool right) {
        return Blob(hick_editor_replica_anchor(replica.get(), snapshot.get(), offset, right), hick_editor_blob_close);
    };
    const bool forward = previous.anchor <= previous.caret;
    const auto anchor = make_anchor(previous.anchor, forward);
    const auto caret = make_anchor(previous.caret, previous.anchor == previous.caret || !forward);
    const auto view_anchor = make_anchor(reading, true);
    const auto result = change();
    if (result != ReplicaUpdate::Applied) {
        if (result == ReplicaUpdate::Unchanged) {
            refresh_peer_carets();
            refresh_peer_highlights();
        }
        return result;
    }
    snapshot = retain_source();
    refresh_peer_carets();
    rich_changed();
    const auto length = hick_editor_utf16_length(snapshot.get());
    const auto resolve = [&](const Blob &mark, size_t fallback) {
        size_t offset = fallback;
        if (mark)
            hick_editor_replica_resolve(replica.get(), hick_editor_blob_data(mark.get()),
                                       hick_editor_blob_len(mark.get()), &offset);
        offset = std::min(offset, length);
        size_t ignored;
        if (offset > 0 && offset < length &&
            (hick_editor_line_at(snapshot.get(), offset, &ignored) != HICK_EDITOR_OK ||
             read(snapshot.get(), offset - 1, offset + 1) == "\r\n"))
            ++offset;
        return offset;
    };
    const Selection retained{resolve(anchor, previous.anchor), resolve(caret, previous.caret)};
    size_t row = 0;
    const auto visible = resolve(view_anchor, reading);
    hick_editor_line_at(snapshot.get(), visible, &row);
    auto relocated = position;
    if (relocated.source_column) relocated.source_column = visible;
    if (!show(row, visible, std::nullopt, selected_all, relocated, retained))
        show(0);
    update_history_actions();
    return result;
}

bool Editor::can_replay_replica(bool backward) const {
    return replica && !draft && !preediting && hick_editor_replica_can_replay_history(replica.get(), backward);
}

void Editor::replay_replica(bool backward) {
    if (!can_replay_replica(backward))
        return;
    const auto result = update_replica([&] {
        const Blob update(hick_editor_replica_replay_history(replica.get(), backward), hick_editor_blob_close);
        if (!update)
            return ReplicaUpdate::Refused;
        queue_local_update(update.get());
        return hick_editor_blob_len(update.get()) ? ReplicaUpdate::Applied : ReplicaUpdate::Unchanged;
    });
    if (result == ReplicaUpdate::Applied) {
        const auto found = composition_selections.find(hick_editor_replica_replayed_history_token(replica.get()));
        if (found != composition_selections.end()) {
            const auto& saved = backward ? found->second.before : found->second.after;
            size_t anchor, caret, row;
            if (hick_editor_replica_resolve(replica.get(), saved.anchor.data(), saved.anchor.size(), &anchor) == HICK_EDITOR_OK
                && hick_editor_replica_resolve(replica.get(), saved.caret.data(), saved.caret.size(), &caret) == HICK_EDITOR_OK
                && hick_editor_line_at(snapshot.get(), caret, &row) == HICK_EDITOR_OK)
                show(row, caret, anchor);
            schedule_presence();
        }
    }
}

void Editor::finish_replica_action(const Checkpoint &before, bool failed) {
    const auto staged = std::exchange(draft, std::nullopt);
    if (!staged) {
        refresh_peer_highlights();
        return;
    }
    bool committed = false;
    if (!failed) {
        const auto replacement = read(snapshot.get(), staged->first, staged->new_end);
        if (replacement)
            committed = replace_source(before.source.get(), staged->first, staged->old_end, *replacement);
    }
    if (!committed) {
        snapshot = retain_source();
        if (!show_checkpoint(before))
            show(0);
    }
    if (committed)
        refresh_peer_highlights();
    rich_changed();
    update_history_actions();
}
#else
bool Editor::is_collaborative() const { return false; }
bool Editor::replica_idle() const { return false; }
bool Editor::history_confirmed(std::span<const uint8_t>) const { return false; }
std::optional<uint32_t> Editor::actor_id() const { return std::nullopt; }
bool Editor::open_replica(uint32_t) { return false; }
bool Editor::on_local_update(LocalReplicaUpdate) { return false; }
void Editor::release_updates() {}
std::optional<std::vector<uint8_t>> Editor::state_vector() const { return std::nullopt; }
std::optional<std::vector<uint8_t>> Editor::update_since(std::span<const uint8_t>) const { return std::nullopt; }
ReplicaUpdate Editor::apply_update(std::span<const uint8_t>) { return ReplicaUpdate::Refused; }
void Editor::finish_replica_action(const Checkpoint &, bool) {}
bool Editor::can_replay_replica(bool) const { return false; }
void Editor::replay_replica(bool) {}
#endif

Snapshot Editor::retain_source() const {
    if (plain_draft)
        // An empty preview retains the exact immutable draft revision.
        return {hick_editor_preview_replace(snapshot.get(), 0, 0, nullptr, 0), hick_editor_release};
#ifdef HICK_EDITOR_GTK_COLLABORATION
    if (replica && !draft)
        return {hick_editor_replica_snapshot(replica.get()), hick_editor_release};
#endif
    return {hick_editor_snapshot(source.get()), hick_editor_release};
}

const HickEditorSnapshot *Editor::published_snapshot() const {
    if (plain_draft && pending) return pending->source.get();
#ifdef HICK_EDITOR_GTK_COLLABORATION
    if (draft && pending)
        return pending->source.get();
#endif
    return snapshot.get();
}

bool Editor::replace_source(const HickEditorSnapshot *base, size_t first, size_t last, std::string_view text) {
#ifdef HICK_EDITOR_GTK_COLLABORATION
    if (replica) {
        const Blob update(hick_editor_replica_replace(replica.get(), base, first, last, bytes(text), text.size()),
                          hick_editor_blob_close);
        if (!update)
            return false;
        snapshot = retain_source();
        queue_local_update(update.get());
        refresh_peer_carets();
        schedule_presence();
        return true;
    }
#endif
    if (hick_editor_replace(source.get(), base, first, last, bytes(text), text.size()) != HICK_EDITOR_OK)
        return false;
    snapshot = retain_source();
    return true;
}

bool Editor::stage_native_edit(size_t first, size_t last, std::string_view text, size_t inserted_units) {
#ifdef HICK_EDITOR_GTK_COLLABORATION
    if (replica) {
        if (draft && (first > draft->new_end || last < draft->first))
            return false;
        if (!draft) {
            const Snapshot base(hick_editor_snapshot(source.get()), hick_editor_release);
            if (hick_editor_restore(source.get(), base.get(), snapshot.get()) != HICK_EDITOR_OK)
                return false;
        }
        const Snapshot base(hick_editor_snapshot(source.get()), hick_editor_release);
        if (hick_editor_replace(source.get(), base.get(), first, last, bytes(text), text.size()) != HICK_EDITOR_OK)
            return false;
        if (draft) {
            const auto new_end = std::max(draft->new_end, last);
            draft->first = std::min(draft->first, first);
            draft->old_end += new_end - draft->new_end;
            draft->new_end = new_end - (last - first) + inserted_units;
        } else {
            draft = Draft{first, last, first + inserted_units};
        }
        snapshot = retain_source();
        return true;
    }
#endif
    if (!grouping) return replace_source(snapshot.get(), first, last, text);
    Snapshot next(hick_editor_preview_replace(snapshot.get(), first, last, bytes(text), text.size()), hick_editor_release);
    if (!next) return false;
    if (plain_draft) {
        const auto through = std::max(plain_draft->new_end, last);
        plain_draft->first = std::min(plain_draft->first, first);
        plain_draft->old_end += through - plain_draft->new_end;
        plain_draft->new_end = through - (last - first) + inserted_units;
    } else plain_draft = Draft{first, last, first + inserted_units};
    snapshot = std::move(next);
    return true;
}
</gtkhost:copy>

## Draw remote carets without changing the text layout

Send local caret changes as Yrs relative positions, separately from
document updates. The GTK idle callback coalesces native mark changes
and sends only the latest position. A relative position received before
its source history stays hidden until it can be resolved.

Resolve peer positions when source history changes, then map only their
visible positions through the bounded GtkTextBuffer. Draw colored carets
in GTK's above-text layer. These marks consume no characters or layout
space, and a departure removes its mark without changing source.
For directed selections, send both Yrs endpoints. Clip the resolved
span to the mounted source window and use a GtkTextTag that changes
only its background color. GTK paints the highlight through its
normal wrapping and bidi layout. The caret remains a separate mark.

<gtkhost:copy id="editor-gtk-presence">
#ifdef HICK_EDITOR_GTK_COLLABORATION
bool Editor::on_local_caret(LocalReplicaUpdate callback) {
    if (!replica)
        return false;
    sent_caret.clear();
    local_caret = std::move(callback);
    schedule_presence();
    return true;
}

bool Editor::on_local_selection(LocalSelectionUpdate callback) {
    if (!replica)
        return false;
    sent_selection.reset();
    local_selection = std::move(callback);
    schedule_presence();
    return true;
}

void Editor::release_presence() {
    if (presence_idle)
        g_source_remove(std::exchange(presence_idle, 0));
    sent_caret.clear();
    sent_selection.reset();
}

void Editor::schedule_presence() {
    if ((!local_caret && !local_selection) || presence_idle || grouping || draft)
        return;
    presence_idle = g_idle_add(+[](gpointer data) -> gboolean {
        auto &editor = *static_cast<Editor *>(data);
        const std::unique_ptr<GtkWidget, decltype(&g_object_unref)> keep_alive(
            GTK_WIDGET(g_object_ref(editor.root)), g_object_unref);
        editor.presence_idle = 0;
        if ((!editor.local_caret && !editor.local_selection) || editor.grouping || editor.draft)
            return G_SOURCE_REMOVE;
        const auto selected = editor.whole_selection
            ? Selection{hick_editor_utf16_length(editor.snapshot.get()), 0} : editor.selection();
        const auto relative = [&](size_t offset, bool right) {
            return replica_bytes(hick_editor_replica_anchor(editor.replica.get(), editor.snapshot.get(), offset, right));
        };
        const auto caret = relative(selected.caret, true);
        if (!caret)
            return G_SOURCE_REMOVE;
        auto publish_caret = editor.local_caret;
        const auto version = editor.selection_version;
        const auto revision = editor.retain_source();
        std::optional<RelativeSelection> range;
        if (editor.local_selection) {
            if (selected.anchor == selected.caret) {
                range = RelativeSelection{*caret, *caret};
            } else {
                const bool forward = selected.anchor < selected.caret;
                auto anchor = relative(selected.anchor, forward);
                auto focus = relative(selected.caret, !forward);
                if (anchor && focus)
                    range = RelativeSelection{std::move(*anchor), std::move(*focus)};
            }
        }
        if (publish_caret && *caret != editor.sent_caret) {
            editor.sent_caret = *caret;
            publish_caret(*caret);
        }
        if (range && range != editor.sent_selection && editor.local_selection &&
            version == editor.selection_version && hick_editor_snapshot_matches(revision.get(), editor.snapshot.get())) {
            editor.sent_selection = range;
            auto publish = editor.local_selection;
            publish(std::move(*range));
        }
        return G_SOURCE_REMOVE;
    }, this);
}

bool Editor::set_peer_caret(uint32_t actor, std::span<const uint8_t> anchor, GdkRGBA color) {
    if (anchor.size() > 1024)
        return false;
    return set_peer_selection(actor, {{}, {anchor.begin(), anchor.end()}}, color);
}

bool Editor::set_peer_selection(uint32_t actor, const RelativeSelection &position, GdkRGBA color) {
    if (!replica || actor == replica_actor)
        return false;
    if (position.caret.empty()) {
        const auto peer = peers.find(actor);
        if (peer != peers.end()) {
            if (peer->second.highlight)
                gtk_text_tag_table_remove(gtk_text_buffer_get_tag_table(buffer), peer->second.highlight);
            peers.erase(peer);
            gtk_widget_queue_draw(GTK_WIDGET(view));
        }
        return true;
    }
    const auto channel = [](float value) { return std::isfinite(value) && value >= 0 && value <= 1; };
    if (position.caret.size() > 1024 || position.anchor.size() > 1024 ||
        (!peers.contains(actor) && peers.size() >= 128) ||
        !channel(color.red) || !channel(color.green) || !channel(color.blue) || !channel(color.alpha))
        return false;
    auto &peer = peers[actor];
    peer.position = position;
    peer.color = color;
    resolve_peer_caret(peer);
    if (!installing && !grouping && !draft)
        refresh_peer_highlight(peer);
    gtk_widget_queue_draw(GTK_WIDGET(view));
    return true;
}

std::optional<size_t> Editor::peer_caret(uint32_t actor) const {
    const auto peer = peers.find(actor);
    return peer == peers.end() ? std::nullopt : peer->second.caret;
}

std::optional<Selection> Editor::peer_selection(uint32_t actor) const {
    const auto peer = peers.find(actor);
    if (peer == peers.end() || !peer->second.anchor || !peer->second.caret)
        return std::nullopt;
    return Selection{*peer->second.anchor, *peer->second.caret};
}

void Editor::resolve_peer_caret(PeerCaret &peer) const {
    const auto resolve = [&](const std::vector<uint8_t> &mark) -> std::optional<size_t> {
        size_t offset;
        if (!mark.empty() &&
            hick_editor_replica_resolve(replica.get(), mark.data(), mark.size(), &offset) == HICK_EDITOR_OK)
            return offset;
        return std::nullopt;
    };
    peer.caret = resolve(peer.position.caret);
    peer.anchor = resolve(peer.position.anchor);
}

void Editor::refresh_peer_highlight(PeerCaret &peer) {
    GtkTextIter start, end;
    if (peer.highlight) {
        gtk_text_buffer_get_bounds(buffer, &start, &end);
        gtk_text_buffer_remove_tag(buffer, peer.highlight, &start, &end);
    }
    if (!peer.caret || !peer.anchor || *peer.caret == *peer.anchor || boundaries.empty())
        return;
    const auto low = std::max(boundaries.front(), std::min(*peer.anchor, *peer.caret));
    const auto high = std::min(boundaries.back(), std::max(*peer.anchor, *peer.caret));
    if (low >= high)
        return;
    const auto first = std::lower_bound(boundaries.begin(), boundaries.end(), low);
    const auto last = std::lower_bound(first, boundaries.end(), high);
    if (first == last)
        return;
    auto tint = peer.color;
    tint.alpha *= 0.25;
    if (!peer.highlight)
        peer.highlight = gtk_text_buffer_create_tag(buffer, nullptr, "background-rgba", &tint, nullptr);
    else
        g_object_set(peer.highlight, "background-rgba", &tint, nullptr);
    gtk_text_buffer_get_iter_at_offset(buffer, &start, static_cast<int>(first - boundaries.begin()));
    gtk_text_buffer_get_iter_at_offset(buffer, &end, static_cast<int>(last - boundaries.begin()));
    gtk_text_buffer_apply_tag(buffer, peer.highlight, &start, &end);
}

void Editor::refresh_peer_highlights() {
    for (auto &entry : peers)
        refresh_peer_highlight(entry.second);
}

void Editor::refresh_peer_carets() {
    if (peers.empty())
        return;
    for (auto &entry : peers)
        resolve_peer_caret(entry.second);
    gtk_widget_queue_draw(GTK_WIDGET(view));
}

void Editor::snapshot_peer_carets(GtkSnapshot *layer) {
    if (peers.empty() || installing || draft || boundaries.empty())
        return;
    GdkRectangle visible;
    gtk_text_view_get_visible_rect(view, &visible);
    for (const auto &[actor, peer] : peers) {
        if (!peer.caret || *peer.caret < boundaries.front() || *peer.caret > boundaries.back())
            continue;
        const auto found = std::lower_bound(boundaries.begin(), boundaries.end(), *peer.caret);
        if (found == boundaries.end())
            continue;
        GtkTextIter iter;
        gtk_text_buffer_get_iter_at_offset(buffer, &iter, static_cast<int>(found - boundaries.begin()));
        GdkRectangle cursor;
        gtk_text_view_get_cursor_locations(view, &iter, &cursor, nullptr);
        cursor.width = 3;
        GdkRectangle clipped;
        if (!gdk_rectangle_intersect(&visible, &cursor, &clipped))
            continue;
        graphene_rect_t rectangle;
        graphene_rect_init(&rectangle, clipped.x, clipped.y, clipped.width, clipped.height);
        gtk_snapshot_append_color(layer, &peer.color, &rectangle);
    }
}
#else
bool Editor::on_local_caret(LocalReplicaUpdate) { return false; }
bool Editor::on_local_selection(LocalSelectionUpdate) { return false; }
bool Editor::set_peer_selection(uint32_t, const RelativeSelection &, GdkRGBA) { return false; }
std::optional<SourceSelection> Editor::peer_selection(uint32_t) const { return std::nullopt; }
bool Editor::set_peer_caret(uint32_t, std::span<const uint8_t>, GdkRGBA) { return false; }
std::optional<size_t> Editor::peer_caret(uint32_t) const { return std::nullopt; }
void Editor::release_presence() {}
void Editor::schedule_presence() {}
void Editor::refresh_peer_highlights() {}
#endif
</gtkhost:copy>

Connect the action boundaries before accepting native edits. GTK finishes
changing the marks before history reads the selection. When a signal is
refused, stop the native mutation and ignore any subsequent mutation in
that action until the original selection and source have been restored.
GtkTextView also updates these actions on general buffer property
notifications. Reapply source history state after the widget's handler. On the
`insert-at-cursor` action, send input that exceeds the window budget through
the guarded source transaction before GTK starts changing its buffer. Keep
the selection anchor relative to the insertion, as GTK does for short input.

GTK's buffer-end movement addresses its mounted buffer, so intercept that one
movement step before the native default runs. Resolve its target in source UTF-16
and reuse guarded window projection to retain an offscreen Shift anchor. Other
movement stays native. Refuse the jump during composition or an unfinished native
edit; read-only views still navigate because this changes no document bytes.

<gtkhost:copy id="editor-gtk-mount">
void Editor::mount_find(GtkOverlay *overlay) {
    find_panel = gtk_frame_new(nullptr);
    gtk_widget_set_name(find_panel, "source-find-panel");
    gtk_widget_add_css_class(find_panel, "background");
    gtk_widget_set_halign(find_panel, GTK_ALIGN_END);
    gtk_widget_set_valign(find_panel, GTK_ALIGN_START);
    gtk_widget_set_margin_top(find_panel, 6);
    gtk_widget_set_margin_end(find_panel, 6);
    auto *layout = GTK_GRID(gtk_grid_new());
    gtk_grid_set_row_spacing(layout, 4);
    gtk_grid_set_column_spacing(layout, 4);
    gtk_widget_set_margin_top(GTK_WIDGET(layout), 6);
    gtk_widget_set_margin_bottom(GTK_WIDGET(layout), 6);
    gtk_widget_set_margin_start(GTK_WIDGET(layout), 6);
    gtk_widget_set_margin_end(GTK_WIDGET(layout), 6);
    gtk_frame_set_child(GTK_FRAME(find_panel), GTK_WIDGET(layout));
    const auto entry = [layout](const char *name, const char *label, int row) {
        auto *field = GTK_ENTRY(gtk_entry_new());
        gtk_widget_set_name(GTK_WIDGET(field), name);
        gtk_entry_set_max_length(field, 1024);
        gtk_editable_set_width_chars(GTK_EDITABLE(field), 16);
        gtk_entry_set_placeholder_text(field, label);
        gtk_accessible_update_property(GTK_ACCESSIBLE(field), GTK_ACCESSIBLE_PROPERTY_LABEL, label, -1);
        gtk_grid_attach(layout, GTK_WIDGET(field), 0, row, 1, 1);
        return field;
    };
    find_query = entry("source-find-query", "Find", 0);
    find_replacement = entry("source-find-replacement", "Replace with", 1);
    const auto button = [layout](const char *label, int column, int row) {
        auto *widget = gtk_button_new_with_label(label);
        gtk_grid_attach(layout, widget, column, row, 1, 1);
        return widget;
    };
    auto *previous = button("Previous", 1, 0);
    auto *next = button("Next", 2, 0);
    auto *close = button("×", 3, 0);
    gtk_accessible_update_property(GTK_ACCESSIBLE(close), GTK_ACCESSIBLE_PROPERTY_LABEL, "Close Find", -1);
    find_case = GTK_CHECK_BUTTON(gtk_check_button_new_with_label("Match case"));
    gtk_widget_set_name(GTK_WIDGET(find_case), "source-find-case");
    gtk_grid_attach(layout, GTK_WIDGET(find_case), 1, 1, 1, 1);
    find_replace = button("Replace", 2, 1);
    find_replace_all = button("Replace all", 3, 1);
    find_status = GTK_LABEL(gtk_label_new(nullptr));
    gtk_widget_set_name(GTK_WIDGET(find_status), "source-find-status");
    gtk_label_set_xalign(find_status, 0);
    gtk_label_set_wrap(find_status, TRUE);
    gtk_grid_attach(layout, GTK_WIDGET(find_status), 0, 2, 4, 1);
    gtk_overlay_add_overlay(overlay, find_panel);
    gtk_overlay_set_measure_overlay(overlay, find_panel, FALSE);
    gtk_widget_set_visible(find_panel, FALSE);

    const auto cancel = +[](GtkWidget *, gpointer data) { static_cast<Editor *>(data)->stop_find(); };
    g_signal_connect(find_query, "changed", G_CALLBACK(cancel), this);
    g_signal_connect(find_case, "toggled", G_CALLBACK(cancel), this);
    g_signal_connect(find_replacement, "changed", G_CALLBACK(+[](GtkEditable *, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (editor.find_job)
            editor.stop_find();
    }), this);
    const auto forward = +[](GtkWidget *, gpointer data) { static_cast<Editor *>(data)->run_find(FindMode::Next); };
    g_signal_connect(find_query, "activate", G_CALLBACK(forward), this);
    g_signal_connect(next, "clicked", G_CALLBACK(forward), this);
    g_signal_connect(previous, "clicked", G_CALLBACK(+[](GtkButton *, gpointer data) {
        static_cast<Editor *>(data)->run_find(FindMode::Previous);
    }), this);
    g_signal_connect(find_replace, "clicked", G_CALLBACK(+[](GtkButton *, gpointer data) {
        static_cast<Editor *>(data)->replace_current_match();
    }), this);
    g_signal_connect(find_replace_all, "clicked", G_CALLBACK(+[](GtkButton *, gpointer data) {
        static_cast<Editor *>(data)->run_find(FindMode::ReplaceAll);
    }), this);
    g_signal_connect(close, "clicked", G_CALLBACK(+[](GtkButton *, gpointer data) {
        static_cast<Editor *>(data)->close_find();
    }), this);

    auto *keys = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(keys, GTK_PHASE_CAPTURE);
    g_signal_connect(keys, "key-pressed", G_CALLBACK(+[](GtkEventControllerKey *, guint key,
        guint, GdkModifierType modifiers, gpointer data) -> gboolean {
        auto &editor = *static_cast<Editor *>(data);
        if (editor.preediting)
            return FALSE;
        const auto state = modifiers & (GDK_CONTROL_MASK | GDK_META_MASK | GDK_SHIFT_MASK | GDK_ALT_MASK);
        const auto primary = state & (GDK_CONTROL_MASK | GDK_META_MASK);
        const auto shift = state & GDK_SHIFT_MASK;
        const auto visible = gtk_widget_get_visible(editor.find_panel);
        if (primary && !shift && !(state & GDK_ALT_MASK) && key == GDK_KEY_f) {
            editor.open_find();
        } else if (visible && state == 0 && key == GDK_KEY_Escape) {
            editor.close_find();
        } else if (!(state & GDK_ALT_MASK) && ((primary && gdk_keyval_to_lower(key) == GDK_KEY_g) ||
                   (!primary && key == GDK_KEY_F3))) {
            if (!visible)
                editor.open_find();
            editor.run_find(shift ? FindMode::Previous : FindMode::Next);
        } else if (visible && state == GDK_SHIFT_MASK && (key == GDK_KEY_Return || key == GDK_KEY_KP_Enter)) {
            auto *root = gtk_widget_get_root(GTK_WIDGET(editor.find_query));
            auto *focus = root ? gtk_root_get_focus(root) : nullptr;
            if (!focus || (focus != GTK_WIDGET(editor.find_query) &&
                !gtk_widget_is_ancestor(focus, GTK_WIDGET(editor.find_query))))
                return FALSE;
            editor.run_find(FindMode::Previous);
        } else {
            return FALSE;
        }
        return TRUE;
    }), this);
    gtk_widget_add_controller(root, keys);
    update_find_actions();
}

void Editor::mount(GtkWidget *root) {
    this->root = root;
    scroller = gtk_scrolled_window_new();
    gtk_widget_set_hexpand(scroller, TRUE);
    gtk_widget_set_vexpand(scroller, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller), GTK_POLICY_AUTOMATIC,
                                   GTK_POLICY_EXTERNAL);
    view = GTK_TEXT_VIEW(g_object_new(history_text_view_get_type(), nullptr));
    attach_ime();
    g_object_set_data(G_OBJECT(view), owner_key, this);
    g_object_ref_sink(view);
    gtk_text_view_set_monospace(view, TRUE);
    gtk_text_view_set_wrap_mode(view, GTK_WRAP_NONE);
    buffer = gtk_text_view_get_buffer(view);
#if GTK_CHECK_VERSION(4, 22, 0)
    // GtkTextView's content notifications use mounted-window offsets. Publish
    // source-coordinate changes after the guarded background diff instead.
    for (const char *signal : {"insert-text", "delete-range"}) {
        const auto id = g_signal_lookup(signal, GTK_TYPE_TEXT_BUFFER);
        g_signal_handlers_block_matched(buffer,
            GSignalMatchType(G_SIGNAL_MATCH_ID | G_SIGNAL_MATCH_DATA), id, 0, nullptr, nullptr, view);
    }
#endif

    g_object_ref(buffer);
    GtkTextIter start;
    gtk_text_buffer_get_start_iter(buffer, &start);
    reveal_mark = gtk_text_buffer_create_mark(buffer, nullptr, &start, TRUE);
    gtk_text_buffer_set_enable_undo(buffer, FALSE);
    update_history_actions();
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroller), GTK_WIDGET(view));
    vertical = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroller));
    g_object_ref(vertical);
    native_horizontal = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(scroller));
    g_object_ref(native_horizontal);
    g_signal_connect_after(native_horizontal, "value-changed", G_CALLBACK(+[](GtkAdjustment *adjustment, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        editor.remember_pointer_reading();
        const auto value = gtk_adjustment_get_value(adjustment);
        const auto before = std::exchange(editor.previous_horizontal, value);
        if (!editor.installing && !editor.positioning) {
            if (editor.horizontal_reference) editor.horizontal_travel += value - before;
            editor.schedule_scroll();
        }
    }), this);

    rows = gtk_adjustment_new(0, 0, 1, 1, 24, 0);
    auto *overlay = GTK_OVERLAY(gtk_overlay_new());
    gtk_overlay_set_child(overlay, scroller);
    auto *body = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_vexpand(body, TRUE);
    gtk_box_append(GTK_BOX(body), GTK_WIDGET(overlay));
    gtk_box_append(GTK_BOX(body), gtk_scrollbar_new(GTK_ORIENTATION_VERTICAL, rows));
    gtk_box_append(GTK_BOX(root), body);
    columns = gtk_adjustment_new(0, 0, 0, 1, 1, 0);
    horizontal_bar = gtk_scrollbar_new(GTK_ORIENTATION_HORIZONTAL, columns);
    gtk_accessible_update_property(GTK_ACCESSIBLE(horizontal_bar), GTK_ACCESSIBLE_PROPERTY_LABEL, "Horizontal source position", -1);
    gtk_widget_set_visible(horizontal_bar, FALSE);
    gtk_box_append(GTK_BOX(root), horizontal_bar);
    g_object_ref(columns);
    g_signal_connect(columns, "value-changed", G_CALLBACK(+[](GtkAdjustment *adjustment, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (!editor.installing) {
            editor.horizontal_reference.reset();
            if (gtk_adjustment_get_value(adjustment) == 0) {
                editor.remember_horizontal_head();
            }
            editor.pan_horizontal(size_t(gtk_adjustment_get_value(adjustment)));
        }
    }), this);
    g_object_ref(rows);
    mount_find(overlay);

    g_signal_connect_after(vertical, "changed", G_CALLBACK(+[](GtkAdjustment *, gpointer data) {
        static_cast<Editor *>(data)->restore_pointer_extent();
    }), this);
    g_signal_connect_after(vertical, "value-changed", G_CALLBACK(+[](GtkAdjustment *, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        editor.remember_pointer_reading();
        if (!editor.installing) {
            editor.close_rich_preview();
            editor.schedule_scroll();
        }
    }), this);
    auto *clicks = gtk_event_controller_legacy_new();
    gtk_event_controller_set_propagation_phase(clicks, GTK_PHASE_CAPTURE);
    g_signal_connect(clicks, "event", G_CALLBACK(+[](GtkEventControllerLegacy *controller, GdkEvent *event,
                                                     gpointer) -> gboolean {
        auto *widget = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(controller));
        auto *editor = widget ? static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key)) : nullptr;
        if (editor) {
            const auto type = gdk_event_get_event_type(event);
            const bool primary = (type == GDK_BUTTON_PRESS || type == GDK_BUTTON_RELEASE)
                && gdk_button_event_get_button(event) == GDK_BUTTON_PRIMARY;
            if (primary && type == GDK_BUTTON_PRESS) {
                editor->clear_pointer_reading();
                editor->primary_selecting = true;
            }
            if (!editor->installing && editor->primary_selecting && (type == GDK_MOTION_NOTIFY
                || type == GDK_BUTTON_PRESS || type == GDK_BUTTON_RELEASE || type == GDK_KEY_PRESS || type == GDK_SCROLL))
                editor->before_pointer_input();
            if ((primary && type == GDK_BUTTON_RELEASE) || type == GDK_GRAB_BROKEN
                || (type == GDK_FOCUS_CHANGE && !gdk_focus_event_get_in(event))) {
                editor->primary_selecting = false;
                editor->clear_pointer_reading();
            }
            if (type == GDK_BUTTON_PRESS || type == GDK_SCROLL || type == GDK_KEY_PRESS || type == GDK_TOUCH_BEGIN)
                editor->cancel_prose_scroll();
        }
        if (editor && editor->parked && gdk_event_get_event_type(event) == GDK_BUTTON_PRESS &&
            gdk_button_event_get_button(event) == GDK_BUTTON_PRIMARY) {
            editor->parked.reset();
            ++editor->selection_version;
        }
        return FALSE;
    }), nullptr);
    gtk_widget_add_controller(GTK_WIDGET(view), clicks);
    g_signal_connect(view, "move-cursor", G_CALLBACK(+[](GtkTextView *view, GtkMovementStep step, int count, gboolean extend, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        editor.cancel_prose_scroll();
        if (step != GTK_MOVEMENT_BUFFER_ENDS || count == 0) return;
        // GTK only knows the mounted slice. Resolve document ends in source units,
        // retaining an offscreen Shift anchor through show()'s guarded projection.
        g_signal_stop_emission_by_name(view, "move-cursor");
        if (editor.installing || editor.preediting || editor.ime_checkpoint || editor.grouping || editor.pending) return;
        const auto length = hick_editor_utf16_length(editor.snapshot.get());
        const auto target = count < 0 ? size_t(0) : length;
        const auto anchor = extend ? (editor.whole_selection ? length : editor.selection().anchor) : target;
        size_t row = 0;
        if (hick_editor_line_at(editor.snapshot.get(), target, &row) != HICK_EDITOR_OK || !editor.show(row, target, anchor))
            gtk_widget_error_bell(GTK_WIDGET(view));
    }), this);
    g_signal_connect(view, "move-viewport", G_CALLBACK(+[](GtkTextView *, GtkScrollStep, int, gpointer data) {
        static_cast<Editor *>(data)->cancel_prose_scroll();
    }), this);

    const auto refresh_actions = +[](GObject *, GParamSpec *, gpointer data) {
        static_cast<Editor *>(data)->update_history_actions();
    };
    g_signal_connect_after(buffer, "notify", G_CALLBACK(refresh_actions), this);
    g_signal_connect_after(view, "notify", G_CALLBACK(+[](GObject *, GParamSpec *property, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (editor.prose_wrap && (g_str_equal(property->name, "left-margin")
            || g_str_equal(property->name, "right-margin") || g_str_equal(property->name, "tabs"))) {
            editor.remember_reading_position();
            editor.wrap_dirty = true;
            editor.schedule_scroll();
        }
    }), this);
    g_signal_connect_after(view, "notify::editable", G_CALLBACK(+[](GObject *, GParamSpec *, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        editor.update_history_actions();
        editor.close_rich_preview();
    }), this);
    g_signal_connect(view, "select-all", G_CALLBACK(+[](GtkTextView *widget, gboolean select, gpointer data) {
        if (select) {
            static_cast<Editor *>(data)->select_all();
            g_signal_stop_emission_by_name(widget, "select-all");
        }
    }), this);
    g_signal_connect(buffer, "mark-set", G_CALLBACK(+[](GtkTextBuffer *native, const GtkTextIter *,
                                                         GtkTextMark *mark, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (!editor.installing && !editor.ime_checkpoint &&
            (mark == gtk_text_buffer_get_insert(native) || mark == gtk_text_buffer_get_selection_bound(native))) {
            ++editor.selection_version;
            if (editor.primary_selecting && editor.parked) {
                GtkTextIter caret; GtkTextIter clipped;
                gtk_text_buffer_get_iter_at_mark(native, &caret, gtk_text_buffer_get_insert(native));
                editor.parked->caret = editor.boundaries.at(gtk_text_iter_get_offset(&caret));
                const auto anchor = std::lower_bound(editor.boundaries.begin(), editor.boundaries.end(), editor.parked->anchor);
                gtk_text_buffer_get_iter_at_offset(native, &clipped,
                    int(std::min(anchor, editor.boundaries.end() - 1) - editor.boundaries.begin()));
                const bool guarded = std::exchange(editor.installing, true);
                gtk_text_buffer_move_mark(native, gtk_text_buffer_get_selection_bound(native), &clipped);
                editor.installing = guarded;
            } else {
                editor.parked.reset();
            }
            editor.close_rich_preview();
            if (editor.whole_selection) {
                GtkTextIter bound; GtkTextIter insert;
                gtk_text_buffer_get_iter_at_mark(native, &bound, gtk_text_buffer_get_selection_bound(native));
                gtk_text_buffer_get_iter_at_mark(native, &insert, gtk_text_buffer_get_insert(native));
                editor.whole_selection = editor.boundaries.at(gtk_text_iter_get_offset(&bound)) == editor.boundaries.back()
                    && editor.boundaries.at(gtk_text_iter_get_offset(&insert)) == editor.boundaries.front();
            }
            editor.schedule_primary();
            editor.schedule_presence();
            editor.update_find_actions();
        }
    }), this);
    g_signal_connect(view, "copy-clipboard", G_CALLBACK(+[](GtkTextView *widget, gpointer data) {
        g_signal_stop_emission_by_name(widget, "copy-clipboard");
        static_cast<Editor *>(data)->clipboard(false);
    }), this);
    g_signal_connect(view, "cut-clipboard", G_CALLBACK(+[](GtkTextView *widget, gpointer data) {
        g_signal_stop_emission_by_name(widget, "cut-clipboard");
        static_cast<Editor *>(data)->clipboard(true);
    }), this);
    g_signal_connect(view, "paste-clipboard", G_CALLBACK(+[](GtkTextView *widget, gpointer data) {
        g_signal_stop_emission_by_name(widget, "paste-clipboard");
        static_cast<Editor *>(data)->paste();
    }), this);
    g_signal_connect(view, "insert-at-cursor", G_CALLBACK(+[](GtkTextView *widget, const char *text, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (text && editor.insert_oversized(text))
            g_signal_stop_emission_by_name(widget, "insert-at-cursor");
    }), this);
    g_signal_connect(view, "preedit-changed", G_CALLBACK(+[](GtkTextView *, const char *text, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (editor.ime_checkpoint) return; // The context lifecycle owns the draft.
        const bool active = text && *text;
        if (editor.preediting == active)
            return;
        editor.preediting = active;
        editor.update_history_actions();
        if (!active)
            editor.schedule_scroll();
    }), this);
    g_signal_connect(buffer, "begin-user-action", G_CALLBACK(+[](GtkTextBuffer *, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (!editor.installing && !editor.ime_checkpoint) {
            editor.grouping = true;
            editor.pending = editor.checkpoint();
        }
    }), this);
    g_signal_connect_after(buffer, "end-user-action", G_CALLBACK(+[](GtkTextBuffer *, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (!editor.installing && !editor.ime_checkpoint && editor.grouping) {
            editor.grouping = false;
            editor.finish_action();
            if (editor.deferred_wrap || editor.deferred_source_row)
                editor.schedule_scroll();
            editor.schedule_presence();
        }
    }), this);
    g_signal_connect_after(buffer, "changed", G_CALLBACK(+[](GtkTextBuffer *, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (!editor.installing && !editor.ime_checkpoint && !editor.grouping)
            editor.finish_action();
    }), this);
    g_signal_connect(rows, "value-changed", G_CALLBACK(+[](GtkAdjustment *adjustment, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (!editor.installing)
            editor.scroll_to_source_row(static_cast<size_t>(gtk_adjustment_get_value(adjustment)));
    }), this);
    g_signal_connect(buffer, "insert-text", G_CALLBACK(+[](GtkTextBuffer *native, GtkTextIter *at,
                                                          gchar *text, gint length, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        const auto offset = gtk_text_iter_get_offset(at);
        if (!editor.installing && !editor.ime_checkpoint && (editor.refused || !editor.replace(offset, offset, {text, static_cast<size_t>(length)}))) {
            editor.refused = editor.grouping;
            g_signal_stop_emission_by_name(native, "insert-text");
        }
    }), this);
    g_signal_connect(buffer, "delete-range", G_CALLBACK(+[](GtkTextBuffer *native, GtkTextIter *first,
                                                           GtkTextIter *end, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (!editor.installing && !editor.ime_checkpoint && (editor.refused ||
            !editor.replace(gtk_text_iter_get_offset(first), gtk_text_iter_get_offset(end), {}))) {
            editor.refused = editor.grouping;
            g_signal_stop_emission_by_name(native, "delete-range");
        }
    }), this);
}

Editor *owner(GtkWidget *widget) {
    return static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
}

GtkWidget *mount_editor(std::unique_ptr<Editor> editor) {
    if (!editor->snapshot)
        return nullptr;
    auto *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    editor->mount(root);
    editor->show(0);
    g_object_set_data_full(G_OBJECT(root), owner_key, editor.release(), +[](gpointer pointer) {
        delete static_cast<Editor *>(pointer);
    });
    return root;
}

}

GtkWidget *create_editor(std::string_view text) {
    return mount_editor(std::make_unique<Editor>(text));
}

GtkWidget *create_collaborative_editor(uint32_t actor) {
    auto editor = std::make_unique<Editor>(std::string_view{});
    return editor->open_replica(actor) ? mount_editor(std::move(editor)) : nullptr;
}

bool editor_on_local_update(GtkWidget *widget, LocalReplicaUpdate callback) {
    return owner(widget)->on_local_update(std::move(callback));
}

bool editor_on_local_caret(GtkWidget *widget, LocalReplicaUpdate callback) {
    return owner(widget)->on_local_caret(std::move(callback));
}

bool editor_on_local_selection(GtkWidget *widget, LocalSelectionUpdate callback) {
    return owner(widget)->on_local_selection(std::move(callback));
}

bool editor_set_peer_selection(GtkWidget *widget, uint32_t actor, const RelativeSelection &selection, GdkRGBA color) {
    return owner(widget)->set_peer_selection(actor, selection, color);
}

std::optional<SourceSelection> editor_peer_selection(GtkWidget *widget, uint32_t actor) {
    return owner(widget)->peer_selection(actor);
}

bool editor_set_peer_caret(GtkWidget *widget, uint32_t actor, std::span<const uint8_t> anchor, GdkRGBA color) {
    return owner(widget)->set_peer_caret(actor, anchor, color);
}

std::optional<size_t> editor_peer_caret(GtkWidget *widget, uint32_t actor) {
    return owner(widget)->peer_caret(actor);
}

std::optional<std::vector<uint8_t>> editor_state_vector(GtkWidget *widget) {
    return owner(widget)->state_vector();
}

std::optional<uint32_t> editor_replica_actor(GtkWidget *widget) {
    return owner(widget)->actor_id();
}

bool editor_replica_idle(GtkWidget *widget) {
    return owner(widget)->replica_idle();
}

bool editor_history_confirmed(GtkWidget *widget, std::span<const uint8_t> update) {
    return owner(widget)->history_confirmed(update);
}

std::optional<std::vector<uint8_t>> editor_update_since(GtkWidget *widget, std::span<const uint8_t> vector) {
    return owner(widget)->update_since(vector);
}

ReplicaUpdate editor_apply_update(GtkWidget *widget, std::span<const uint8_t> update) {
    return owner(widget)->apply_update(update);
}

GtkTextView *editor_text_view(GtkWidget *editor) { return owner(editor)->view; }
GtkAdjustment *editor_source_rows(GtkWidget *editor) { return owner(editor)->rows; }
GtkAdjustment *editor_source_columns(GtkWidget *editor) { return owner(editor)->columns; }
std::optional<SourceSelection> editor_source_selection(GtkWidget *widget) {
    auto &editor = *owner(widget);
    if (editor.grouping || editor.pending || editor.installing) return std::nullopt;
    return editor.selection();
}

std::optional<size_t> editor_source_offset(GtkWidget *widget, int native_scalar_offset) {
    auto &editor = *owner(widget);
    if (editor.grouping || editor.pending || editor.installing || editor.ime_checkpoint || native_scalar_offset < 0
        || size_t(native_scalar_offset) >= editor.boundaries.size()) return std::nullopt;
    return editor.boundaries[size_t(native_scalar_offset)];
}

const HickEditorSnapshot *editor_snapshot(GtkWidget *editor) { return owner(editor)->published_snapshot(); }
void editor_open_find(GtkWidget *editor) { owner(editor)->open_find(); }

bool editor_reveal(GtkWidget *widget, size_t utf16) {
    auto &editor = *owner(widget);
    size_t line;
    return !editor.preediting && hick_editor_line_at(editor.snapshot.get(), utf16, &line) == HICK_EDITOR_OK &&
           editor.show(line, utf16);
}

</gtkhost:copy>

## Prepare classification from an owned immutable source

Capture a separate source handle before starting a worker. The metadata owns that
handle, validated sorted offsets and indexed paragraph extents, so it can outlive
the widget or a later edit. A complete paragraph that fits the native unit budget
keeps its beginning when the reading point is in its middle; larger paragraphs
retain bounded native fallback rather than scanning backward on the UI thread. Validate each offset as a whole physical ending with the shared Rust
paragraph rules; reject a UTF-16 surrogate split, duplicate or the LF half of a
CRLF. Preparation calls no GTK API. The UI admission step only compares retained
revision identity and installs the already owned metadata.

<gtkhost:copy id="editor-gtk-paragraph-api">
void editor_on_document_coordinates(GtkWidget *widget, DocumentCoordinatesReady ready) {
    auto &editor = *owner(widget);
    editor.document_coordinates_ready = std::move(ready);
    if (editor.document_coordinates_ready) editor.prepare_document_coordinates();
}

DocumentCoordinates editor_capture_document_coordinates(GtkWidget *widget) {
    auto &editor = *owner(widget);
    if (editor.grouping || editor.pending || editor.installing || editor.ime_checkpoint || editor.document_coordinates_pending)
        return {nullptr, hick_editor_projection_close};
    const auto *source = editor.published_snapshot();
    if (!editor.document_coordinates || !hick_editor_projection_matches(editor.document_coordinates.get(), source)) {
        editor.document_coordinates = DocumentCoordinates(hick_editor_projection_try_open(source), hick_editor_projection_close);
        if (!editor.document_coordinates) {
            editor.prepare_document_coordinates();
            return {nullptr, hick_editor_projection_close};
        }
    }
    return {hick_editor_projection_try_open(source), hick_editor_projection_close};
}

SharedSource editor_capture_source(GtkWidget *widget) {
    auto &editor = *owner(widget);
    if (editor.grouping || editor.pending || editor.installing) return {};
    return SharedSource(editor.retain_source().release(), hick_editor_release);
}

std::shared_ptr<const ProseEndings> prepare_prose_endings(SharedSource source, std::vector<size_t> starts) {
    if (!source) return {};
    const auto length = hick_editor_utf16_length(source.get());
    size_t previous = 0;
    bool first = true;
    std::vector<ProseEndings::Paragraph> paragraphs;
    for (const auto at : starts) {
        if (at >= length || (!first && at <= previous)) return {};
        const auto head = read(source.get(), at, at + 1);
        if (!head) return {};
        auto ending = *head;
        if (ending == "\r" && at + 1 < length && read(source.get(), at + 1, at + 2) == "\n") ending += '\n';
        if (ending == "\n" && at > 0 && read(source.get(), at - 1, at) == "\r") return {};
        const size_t zero = 0;
        const std::unique_ptr<HickEditorParagraph, decltype(&hick_editor_paragraph_close)> checked(
            hick_editor_paragraph_open(bytes(ending), ending.size(), &zero, 1), hick_editor_paragraph_close);
        if (!checked) return {};
        size_t line = 0, next_line = 0;
        HickEditorRange row{}, next_row{};
        if (hick_editor_line_at(source.get(), at, &line) != HICK_EDITOR_OK
            || hick_editor_line_at(source.get(), at + ending.size(), &next_line) != HICK_EDITOR_OK
            || hick_editor_line_utf16(source.get(), line, &row) != HICK_EDITOR_OK
            || hick_editor_line_utf16(source.get(), next_line, &next_row) != HICK_EDITOR_OK) return {};
        if (!paragraphs.empty() && paragraphs.back().last_line == line) {
            paragraphs.back().end = next_row.end;
            paragraphs.back().last_line = next_line;
        } else paragraphs.push_back({row.start, next_row.end, line, next_line});
        previous = at;
        first = false;
    }
    return std::make_shared<const ProseEndings>(std::move(source), std::move(starts), std::move(paragraphs));
}

bool editor_set_prose_endings(GtkWidget *widget, std::shared_ptr<const ProseEndings> endings) {
    return owner(widget)->set_prose_endings(std::move(endings));
}

</gtkhost:copy>

Keep the original wrap selectors independent: only prose mode folds classified
endings. Switching modes reprojects the same source and native selection.

<gtkhost:copy id="editor-gtk-wrap-api">
void editor_set_native_wrap(GtkWidget *widget, GtkWrapMode mode) {
    owner(widget)->set_native_wrap(mode);
}

void editor_set_code_wrap(GtkWidget *widget, bool enabled) {
    owner(widget)->set_native_wrap(enabled ? GTK_WRAP_WORD_CHAR : GTK_WRAP_NONE, enabled);
}

void editor_set_prose_wrap(GtkWidget *widget, bool enabled) {
    owner(widget)->set_native_wrap(enabled ? GTK_WRAP_WORD_CHAR : GTK_WRAP_NONE, false, enabled);
}

bool editor_enable_table_preview(GtkWidget *widget, bool enabled) {
    return owner(widget)->enable_tables(enabled);
}

bool editor_show_table_preview(GtkWidget *widget) {
    return owner(widget)->show_table_preview();
}

bool editor_set_equation_renderer(GtkWidget *widget, EquationRenderer renderer) {
    return owner(widget)->set_equation_renderer(std::move(renderer));
}

bool editor_show_equation_preview(GtkWidget *widget) {
    return owner(widget)->show_equation_preview();
}

EquationRenderer mathjax_renderer(std::string node, std::string helper) {
#ifdef HICK_EDITOR_GTK_MARKDOWN
    if (!node.empty() && !helper.empty()) {
        return [node = std::move(node), helper = std::move(helper)](std::string_view tex, bool inline_math) {
            return render_mathjax(node, helper, tex, inline_math);
        };
    }
#endif
    return {};
}

}
</gtkhost:copy>

## Join a Hickory room over WebSocket

The room adapter owns one libsoup connection per GTK editor. Join with
an empty collaborative editor and keep it read-only until the server
supplies its initial Yrs state. Transient failures reconnect with a
fresh socket. Once admitted, local edits continue while disconnected.
On reconnect, exchange state vectors and send the offline diff.

Use the same binary Yjs channel and sync messages as the browser and
Qt hosts. Bound queued input and retry sync application after an IM
composition or native action yields. The embedder can suspend and
resume the same room while keeping its local source.

Presence uses the separate Yjs awareness envelope. Keep the existing
`hickoryRustCaret` field for hosts that only display a caret. GTK
also sends the selection's other relative endpoint. Refresh a live
presence lease, ignore old clocks and remove a peer on departure or
lease expiry without writing document state.

On close, freeze new edits, send the latest diff and ask for the full
server history. Rust checks both actor clocks and the delete set. Keep
the draft available if the connection goes away or the server has yet
to confirm it. An embedder can watch the room state and close its tab
or window after it becomes Closed.

<gtkhost:copy id="editor-gtk-room-interface">
#pragma once

#include "rust_editor.hpp"

namespace hick_editor::gtk4 {

enum class RoomState { Connecting, Synced, Offline, Failed, Closing, CloseUnconfirmed, Closed };

// Configure with HICK_EDITOR_GTK_ROOMS. The room owns the local edit subscription.
bool editor_join_room(GtkWidget *editor, std::string endpoint);
std::optional<RoomState> editor_room_state(GtkWidget *editor);
bool editor_on_room_state(GtkWidget *editor, std::function<void(RoomState)> callback);
// False when no room exists or GTK is still editing a native action.
bool editor_request_room_close(GtkWidget *editor);
void editor_suspend_room(GtkWidget *editor);
void editor_resume_room(GtkWidget *editor);

}
</gtkhost:copy>

<gtkhost:copy id="editor-gtk-room-transport">
#include "editor_room.hpp"

#include <json-glib/json-glib.h>
#include <libsoup/soup.h>

#include <deque>
#include <map>
#include <memory>
#include <utility>

namespace hick_editor::gtk4 {
namespace {

constexpr char room_key[] = "hick-editor-room";
constexpr uint32_t sync_one = 0, sync_two = 1, update = 2;
constexpr size_t limit = 16 * 1024 * 1024;
constexpr size_t max_awareness = 128 * 1024;
constexpr size_t max_peers = 128;
constexpr size_t max_anchor = 64;
using Bytes = std::vector<uint8_t>;
using Root = std::unique_ptr<GtkWidget, decltype(&g_object_unref)>;

void write_varint(Bytes &frame, uint32_t number) {
    while (number >= 128) {
        frame.push_back((number & 127) | 128);
        number >>= 7;
    }
    frame.push_back(number);
}

struct Reader {
    std::span<const uint8_t> bytes;

    std::optional<uint32_t> number() {
        uint32_t value = 0;
        for (int shift = 0; shift <= 28 && !bytes.empty(); shift += 7) {
            const auto byte = bytes.front();
            bytes = bytes.subspan(1);
            if (shift == 28 && byte > 15)
                return std::nullopt;
            value |= uint32_t(byte & 127) << shift;
            if (byte < 128)
                return value;
        }
        return std::nullopt;
    }

    std::optional<std::span<const uint8_t>> payload() {
        const auto size = number();
        if (!size || *size > bytes.size())
            return std::nullopt;
        const auto data = bytes.first(*size);
        bytes = bytes.subspan(*size);
        return data;
    }
};

GdkRGBA actor_color(uint32_t actor) {
    constexpr GdkRGBA colors[] = {
        {0.22f, 0.51f, 0.94f, 1}, {0.84f, 0.32f, 0.36f, 1}, {0.10f, 0.64f, 0.40f, 1},
        {0.65f, 0.38f, 0.88f, 1}, {0.90f, 0.52f, 0.10f, 1}, {0.04f, 0.63f, 0.70f, 1},
    };
    return colors[actor % G_N_ELEMENTS(colors)];
}

std::optional<Bytes> read_anchor(JsonObject *object, const char *key) {
    auto *member = json_object_get_member(object, key);
    if (!member)
        return Bytes{};
    if (!JSON_NODE_HOLDS_ARRAY(member))
        return std::nullopt;
    auto *array = json_node_get_array(member);
    const auto count = json_array_get_length(array);
    if (count > max_anchor)
        return std::nullopt;
    Bytes anchor;
    anchor.reserve(count);
    for (guint index = 0; index < count; ++index) {
        auto *byte = json_array_get_element(array, index);
        if (!JSON_NODE_HOLDS_VALUE(byte) || json_node_get_value_type(byte) != G_TYPE_INT64)
            return std::nullopt;
        const auto value = json_node_get_int(byte);
        if (value < 0 || value > 255)
            return std::nullopt;
        anchor.push_back(static_cast<uint8_t>(value));
    }
    return anchor;
}

void write_anchor(std::string &json, const Bytes &anchor) {
    json += '[';
    for (size_t i = 0; i < anchor.size(); ++i) {
        if (i)
            json += ',';
        json += std::to_string(anchor[i]);
    }
    json += ']';
}

class Room final : public std::enable_shared_from_this<Room> {
public:
    explicit Room(GtkWidget *editor, uint32_t actor, std::string endpoint)
        : actor(actor), endpoint(std::move(endpoint)), session(soup_session_new(), g_object_unref) {
        g_weak_ref_init(&root, G_OBJECT(editor));
    }

    ~Room() {
        if (connection)
            g_signal_handlers_disconnect_by_data(connection.get(), this);
        send_presence(true);
        retire(false);
        g_weak_ref_clear(&root);
    }

    void start(GtkWidget *editor) {
        gtk_text_view_set_editable(editor_text_view(editor), FALSE);
        editor_on_local_update(editor, [weak = weak_from_this()](Bytes packet) {
            if (auto room = weak.lock(); room && room->state == RoomState::Synced)
                room->send(update, packet);
        });
        editor_on_local_selection(editor, [weak = weak_from_this()](RelativeSelection selection) {
            if (auto room = weak.lock()) {
                room->local_presence = std::move(selection);
                room->send_presence(false);
            }
        });
        dial();
    }

    void suspend() {
        if (state == RoomState::Closed || state == RoomState::Failed)
            return;
        if (state == RoomState::Closing) {
            close_unconfirmed();
            return;
        }
        suspended = true;
        send_presence(true);
        retire();
        transition(RoomState::Offline);
    }

    void resume() {
        if (state == RoomState::Closing || state == RoomState::Closed)
            return;
        suspended = false;
        dial();
    }

    bool close() {
        if (state == RoomState::Closed || state == RoomState::Closing)
            return true;
        auto widget = editor();
        if (!widget || !editor_replica_idle(widget.get()))
            return false;
        if (!admitted) {
            finish_close();
            return true;
        }
        if (state != RoomState::Synced || !connection) {
            close_unconfirmed();
            return true;
        }
        const auto vector = server_vector ? std::span<const uint8_t>(*server_vector)
                                          : std::span<const uint8_t>{};
        const auto diff = editor_update_since(widget.get(), vector);
        if (!diff) {
            close_unconfirmed();
            return true;
        }
        send_presence(true);
        if (!connection || state != RoomState::Synced) {
            close_unconfirmed();
            return true;
        }
        const auto attempt = generation;
        gtk_text_view_set_editable(editor_text_view(widget.get()), FALSE);
        if (attempt != generation || state != RoomState::Synced) {
            close_unconfirmed();
            return true;
        }
        transition(RoomState::Closing);
        if (state != RoomState::Closing)
            return true;
        deadline = g_timeout_add(8000, +[](gpointer data) -> gboolean {
            auto self = static_cast<Room *>(data)->shared_from_this();
            self->deadline = 0;
            self->close_unconfirmed();
            return G_SOURCE_REMOVE;
        }, this);
        send(sync_two, *diff);
        constexpr uint8_t empty_vector[]{0};
        if (state == RoomState::Closing)
            send(sync_one, empty_vector);
        return true;
    }

    RoomState state = RoomState::Connecting;
    std::function<void(RoomState)> changed;

private:
    struct Message { uint32_t kind; Bytes data; };
    struct Peer { uint32_t clock; gint64 seen; bool displayed; };

    Root editor() { return {GTK_WIDGET(g_weak_ref_get(&root)), g_object_unref}; }

    void transition(RoomState next) {
        if (state != next) {
            state = next;
            if (const auto notify = changed)
                notify(next);
        }
    }

    void finish_close() {
        retire();
        if (auto widget = editor()) {
            gtk_text_view_set_editable(editor_text_view(widget.get()), FALSE);
            editor_on_local_update(widget.get(), {});
            editor_on_local_selection(widget.get(), {});
        }
        transition(RoomState::Closed);
    }

    void close_unconfirmed() {
        suspended = true;
        retire();
        if (auto widget = editor())
            gtk_text_view_set_editable(editor_text_view(widget.get()), admitted);
        transition(RoomState::CloseUnconfirmed);
    }

    void dial() {
        if (suspended || connection || connecting || state == RoomState::Failed ||
            state == RoomState::Closed || state == RoomState::Closing)
            return;
        if (retry)
            g_source_remove(std::exchange(retry, 0));
        const std::unique_ptr<SoupMessage, decltype(&g_object_unref)> message(
            soup_message_new("GET", endpoint.c_str()), g_object_unref);
        if (!message) {
            fail();
            return;
        }
        transition(RoomState::Connecting);
        if (state != RoomState::Connecting || suspended || connection || connecting)
            return;
        replay_offline = admitted;
        soup_message_set_flags(message.get(), SOUP_MESSAGE_NO_REDIRECT);
        connecting.reset(g_cancellable_new());
        const auto attempt = ++generation;
        struct Connect { std::weak_ptr<Room> room; size_t generation; };
        soup_session_websocket_connect_async(session.get(), message.get(), nullptr, nullptr, G_PRIORITY_DEFAULT,
            connecting.get(), +[](GObject *source, GAsyncResult *result, gpointer data) {
                const std::unique_ptr<Connect> request(static_cast<Connect *>(data));
                std::unique_ptr<SoupWebsocketConnection, decltype(&g_object_unref)> socket(
                    soup_session_websocket_connect_finish(SOUP_SESSION(source), result, nullptr), g_object_unref);
                if (auto room = request->room.lock(); room && room->generation == request->generation) {
                    room->connecting.reset();
                    if (socket)
                        room->opened(socket.release());
                    else
                        room->disconnected();
                } else if (socket) {
                    soup_websocket_connection_close(socket.get(), SOUP_WEBSOCKET_CLOSE_GOING_AWAY, nullptr);
                }
            }, new Connect{weak_from_this(), attempt});
        deadline = g_timeout_add(8000, +[](gpointer data) -> gboolean {
            auto self = static_cast<Room *>(data)->shared_from_this();
            self->deadline = 0;
            self->disconnected();
            return G_SOURCE_REMOVE;
        }, this);
    }

    void opened(SoupWebsocketConnection *socket) {
        connection.reset(socket);
        soup_websocket_connection_set_max_incoming_payload_size(socket, limit);
        soup_websocket_connection_set_keepalive_interval(socket, 15);
#if SOUP_CHECK_VERSION(3, 6, 0)
        soup_websocket_connection_set_keepalive_pong_timeout(socket, 5);
#endif
        g_signal_connect(socket, "closed", G_CALLBACK(+[](SoupWebsocketConnection *, gpointer data) {
            static_cast<Room *>(data)->shared_from_this()->disconnected();
        }), this);
        g_signal_connect(socket, "error", G_CALLBACK(+[](SoupWebsocketConnection *, GError *, gpointer data) {
            static_cast<Room *>(data)->shared_from_this()->disconnected();
        }), this);
        g_signal_connect(socket, "message", G_CALLBACK(+[](SoupWebsocketConnection *, gint type, GBytes *frame, gpointer data) {
            if (type == SOUP_WEBSOCKET_DATA_BINARY)
                static_cast<Room *>(data)->shared_from_this()->receive(frame);
        }), this);
        auto widget = editor();
        const auto vector = widget ? editor_state_vector(widget.get()) : std::nullopt;
        if (vector)
            send(sync_one, *vector);
        else
            disconnected();
    }

    void retire(bool clear_presence = true) {
        ++generation;
        for (auto *timer : {&retry, &deadline, &drain_timer, &presence_timer}) {
            if (*timer)
                g_source_remove(std::exchange(*timer, 0));
        }
        if (connecting) {
            g_cancellable_cancel(connecting.get());
            connecting.reset();
        }
        if (auto *socket = connection.get()) {
            g_signal_handlers_disconnect_by_data(socket, this);
            if (soup_websocket_connection_get_state(socket) == SOUP_WEBSOCKET_STATE_OPEN)
                soup_websocket_connection_close(socket, SOUP_WEBSOCKET_CLOSE_GOING_AWAY, nullptr);
            connection.reset();
        }
        pending.clear();
        queued = 0;
        server_vector.reset();
        auto departed = std::exchange(peers, {});
        if (clear_presence) {
            if (auto widget = editor()) {
                for (const auto &entry : departed)
                    editor_set_peer_caret(widget.get(), entry.first, {}, actor_color(entry.first));
            }
        }
    }

    void disconnected() {
        if (state == RoomState::Closing) {
            close_unconfirmed();
            return;
        }
        retire();
        transition(RoomState::Offline);
        if (!suspended && state == RoomState::Offline && !retry) {
            retry = g_timeout_add(1000, +[](gpointer data) -> gboolean {
                auto self = static_cast<Room *>(data)->shared_from_this();
                self->retry = 0;
                self->dial();
                return G_SOURCE_REMOVE;
            }, this);
        }
    }

    void fail() {
        if (state == RoomState::Closing) {
            close_unconfirmed();
            return;
        }
        retire();
        if (auto widget = editor())
            gtk_text_view_set_editable(editor_text_view(widget.get()), FALSE);
        transition(RoomState::Failed);
    }

    void send(uint32_t kind, std::span<const uint8_t> data) {
        if (!connection || soup_websocket_connection_get_state(connection.get()) != SOUP_WEBSOCKET_STATE_OPEN)
            return;
        if (data.size() > limit - 16) {
            fail();
            return;
        }
        Bytes frame{0, 0};
        write_varint(frame, kind);
        write_varint(frame, static_cast<uint32_t>(data.size()));
        frame.insert(frame.end(), data.begin(), data.end());
        soup_websocket_connection_send_binary(connection.get(), frame.data(), frame.size());
    }

    void send_presence(bool departing) {
        if (state != RoomState::Synced || !connection ||
            soup_websocket_connection_get_state(connection.get()) != SOUP_WEBSOCKET_STATE_OPEN ||
            (!departing && local_presence.caret.empty()))
            return;
        std::string json;
        if (departing) {
            json = "null";
        } else {
            json = "{\"hickoryRustCaret\":";
            write_anchor(json, local_presence.caret);
            json += ",\"hickoryRustSelectionAnchor\":";
            write_anchor(json, local_presence.anchor);
            json += '}';
        }
        Bytes payload;
        write_varint(payload, 1);
        write_varint(payload, actor);
        write_varint(payload, ++presence_clock);
        write_varint(payload, static_cast<uint32_t>(json.size()));
        payload.insert(payload.end(), json.begin(), json.end());
        Bytes frame{0, 1};
        write_varint(frame, static_cast<uint32_t>(payload.size()));
        frame.insert(frame.end(), payload.begin(), payload.end());
        last_presence = g_get_monotonic_time();
        soup_websocket_connection_send_binary(connection.get(), frame.data(), frame.size());
    }

    void receive_presence(std::span<const uint8_t> data) {
        if (data.size() > max_awareness)
            return;
        auto widget = editor();
        if (!widget)
            return;
        const auto attempt = generation;
        Reader reader{data};
        const auto count = reader.number();
        if (!count || *count > max_peers * 4)
            return;
        for (uint32_t index = 0; index < *count; ++index) {
            const auto peer = reader.number();
            const auto clock = reader.number();
            const auto json = reader.payload();
            if (!peer || !clock || !json)
                return;
            if (*peer == actor || json->size() > 4096 ||
                (peers.size() >= max_peers && !peers.contains(*peer)))
                continue;
            const std::unique_ptr<JsonParser, decltype(&g_object_unref)> parser(json_parser_new(), g_object_unref);
            if (!json_parser_load_from_data(parser.get(), reinterpret_cast<const char *>(json->data()),
                                            json->size(), nullptr))
                continue;
            auto *node = json_parser_get_root(parser.get());
            if (!node || (!JSON_NODE_HOLDS_NULL(node) && !JSON_NODE_HOLDS_OBJECT(node)))
                continue;
            const bool departing = JSON_NODE_HOLDS_NULL(node);
            const auto previous = peers.find(*peer);
            if (previous != peers.end() &&
                (*clock < previous->second.clock || (*clock == previous->second.clock && !departing)))
                continue;
            if (departing) {
                editor_set_peer_caret(widget.get(), *peer, {}, actor_color(*peer));
            } else {
                auto *object = json_node_get_object(node);
                auto caret = read_anchor(object, "hickoryRustCaret");
                auto anchor = read_anchor(object, "hickoryRustSelectionAnchor");
                if (!caret || !anchor)
                    continue;
                editor_set_peer_selection(widget.get(), *peer, {std::move(*anchor), std::move(*caret)},
                                          actor_color(*peer));
            }
            if (attempt != generation)
                return;
            peers[*peer] = {*clock, g_get_monotonic_time(), !departing};
        }
    }

    void start_presence() {
        if (!presence_timer) {
            presence_timer = g_timeout_add_seconds(1, +[](gpointer data) -> gboolean {
                auto self = static_cast<Room *>(data)->shared_from_this();
                self->refresh_presence();
                return self->presence_timer ? G_SOURCE_CONTINUE : G_SOURCE_REMOVE;
            }, this);
        }
        send_presence(false);
    }

    void refresh_presence() {
        auto widget = editor();
        if (!widget || state != RoomState::Synced)
            return;
        const auto now = g_get_monotonic_time();
        const auto attempt = generation;
        std::vector<uint32_t> expired;
        for (auto peer = peers.begin(); peer != peers.end();) {
            const auto age = now - peer->second.seen;
            if (age >= 30 * G_TIME_SPAN_SECOND && peer->second.displayed) {
                expired.push_back(peer->first);
                peer->second.displayed = false;
            }
            if (age >= 60 * G_TIME_SPAN_SECOND)
                peer = peers.erase(peer);
            else
                ++peer;
        }
        for (const auto peer : expired) {
            editor_set_peer_caret(widget.get(), peer, {}, actor_color(peer));
            if (attempt != generation)
                return;
        }
        if (now - last_presence >= 15 * G_TIME_SPAN_SECOND)
            send_presence(false);
    }

    void receive(GBytes *frame) {
        size_t length;
        const auto *data = static_cast<const uint8_t *>(g_bytes_get_data(frame, &length));
        if (!length || data[0] != 0)
            return;
        Reader reader{{data + 1, length - 1}};
        while (!reader.bytes.empty()) {
            const auto envelope = reader.number();
            if (envelope == 1) {
                if (auto presence = reader.payload()) {
                    if (state != RoomState::Closing)
                        receive_presence(*presence);
                    continue;
                }
                fail();
                return;
            }
            if (envelope && *envelope != 0)
                break;
            const auto kind = envelope ? reader.number() : std::nullopt;
            const auto packet = kind ? reader.payload() : std::nullopt;
            if (!kind || !packet || *kind > update) {
                fail();
                return;
            }
            const auto cost = packet->size() + 16;
            if (cost > limit - queued) {
                disconnected();
                return;
            }
            pending.push_back({*kind, Bytes(packet->begin(), packet->end())});
            queued += cost;
        }
        drain();
    }

    void drain() {
        if (drain_timer)
            return;
        auto widget = editor();
        if (!widget)
            return;
        while (connection && !pending.empty()) {
            auto &message = pending.front();
            if (state == RoomState::Closing) {
                if (message.kind == sync_two) {
                    if (editor_history_confirmed(widget.get(), message.data))
                        finish_close();
                    else
                        close_unconfirmed();
                    return;
                }
                queued -= message.data.size() + 16;
                pending.pop_front();
                continue;
            }
            if (message.kind == sync_one) {
                server_vector = std::move(message.data);
                queued -= server_vector->size() + 16;
                pending.pop_front();
            } else {
                const auto attempt = generation;
                const auto kind = message.kind;
                const auto cost = message.data.size() + 16;
                const auto result = editor_apply_update(widget.get(), message.data);
                if (attempt != generation)
                    return;
                if (result == ReplicaUpdate::Busy) {
                    drain_timer = g_timeout_add(25, +[](gpointer data) -> gboolean {
                        auto self = static_cast<Room *>(data)->shared_from_this();
                        self->drain_timer = 0;
                        self->drain();
                        return G_SOURCE_REMOVE;
                    }, this);
                    return;
                }
                if (result == ReplicaUpdate::Refused) {
                    fail();
                    return;
                }
                queued -= cost;
                pending.pop_front();
                if (kind == sync_two && state == RoomState::Connecting) {
                    if (deadline)
                        g_source_remove(std::exchange(deadline, 0));
                    admitted = true;
                    gtk_text_view_set_editable(editor_text_view(widget.get()), TRUE);
                    transition(RoomState::Synced);
                    if (state == RoomState::Synced)
                        start_presence();
                }
            }
            if (state == RoomState::Synced && replay_offline && server_vector) {
                replay_offline = false;
                const auto diff = editor_update_since(widget.get(), *server_vector);
                if (!diff) {
                    fail();
                    return;
                }
                send(sync_two, *diff);
            }
        }
    }

    GWeakRef root;
    uint32_t actor, presence_clock = 0;
    std::string endpoint;
    std::unique_ptr<SoupSession, decltype(&g_object_unref)> session;
    std::unique_ptr<GCancellable, decltype(&g_object_unref)> connecting{nullptr, g_object_unref};
    std::unique_ptr<SoupWebsocketConnection, decltype(&g_object_unref)> connection{nullptr, g_object_unref};
    size_t generation = 0, queued = 0;
    guint retry = 0, deadline = 0, drain_timer = 0;
    guint presence_timer = 0;
    bool suspended = false, admitted = false, replay_offline = false;
    std::deque<Message> pending;
    std::optional<Bytes> server_vector;
    gint64 last_presence = 0;
    RelativeSelection local_presence;
    std::map<uint32_t, Peer> peers;
};

std::shared_ptr<Room> get_room(GtkWidget *editor) {
    const auto *room = static_cast<const std::shared_ptr<Room> *>(g_object_get_data(G_OBJECT(editor), room_key));
    return room ? *room : nullptr;
}

}

bool editor_join_room(GtkWidget *editor, std::string endpoint) {
    const auto actor = editor_replica_actor(editor);
    if (get_room(editor) || !actor || !editor_state_vector(editor) ||
        hick_editor_utf16_length(editor_snapshot(editor)) != 0)
        return false;
    const std::unique_ptr<GUri, decltype(&g_uri_unref)> uri(g_uri_parse(endpoint.c_str(), G_URI_FLAGS_NONE, nullptr),
                                                           g_uri_unref);
    if (!uri || !g_uri_get_host(uri.get()) || !*g_uri_get_host(uri.get()) || g_uri_get_userinfo(uri.get()) ||
        (g_strcmp0(g_uri_get_scheme(uri.get()), "ws") && g_strcmp0(g_uri_get_scheme(uri.get()), "wss")))
        return false;
    auto room = std::make_shared<Room>(editor, *actor, std::move(endpoint));
    g_object_set_data_full(G_OBJECT(editor), room_key, new std::shared_ptr<Room>(room), +[](gpointer data) {
        delete static_cast<std::shared_ptr<Room> *>(data);
    });
    room->start(editor);
    return true;
}

std::optional<RoomState> editor_room_state(GtkWidget *editor) {
    const auto room = get_room(editor);
    return room ? std::optional{room->state} : std::nullopt;
}

bool editor_on_room_state(GtkWidget *editor, std::function<void(RoomState)> callback) {
    const auto room = get_room(editor);
    if (!room)
        return false;
    room->changed = std::move(callback);
    return true;
}

bool editor_request_room_close(GtkWidget *editor) {
    const auto room = get_room(editor);
    return room && room->close();
}

void editor_suspend_room(GtkWidget *editor) {
    if (const auto room = get_room(editor))
        room->suspend();
}

void editor_resume_room(GtkWidget *editor) {
    if (const auto room = get_room(editor))
        room->resume();
}

}
</gtkhost:copy>

## Build and exercise a mounted widget

Link the host to the Rust C ABI and the installed GTK 4 SDK. Pass the .NET
demo's README to the replay. It opens a window, checks the source offsets
after GTK inserts into CRLF text, and edits the end of a large source
without loading the whole source into GtkTextBuffer. It activates the same
widget actions as the GTK keybindings after moving to another source window.
An undo while the head is mounted must restore the tail caret. A redo must
restore the edit, and a new edit must discard the redo branch.
The clipboard replay reads back authored UTF-8 through GDK. It selects
the entire source, moves to a distant window and checks that clipboard and
Cut both use the full range while keeping the native buffer bounded. Paste
must preserve the transferred bytes, and moving the caret before an
outstanding transfer completes must leave the source untouched.
The scroll replay drives the native pixel adjustment beyond both window
edges. When it returns to the original source row, the original directed
selection must still be there. Cutting while that selection is offscreen
must still transfer and remove its exact source range.
The wrap replay uses GTK's display-line traversal and cursor movement to
check that visual breaks stay inside one authored line.
When Markdown support is enabled, inspect cells in the mounted GTK grid.
Activate a literal entry, reject an attempt to insert table syntax, and
verify the source bytes after a valid Unicode replacement and Undo. A
detached grid must never apply an old source range.
The equation replay supplies a native GTK renderer. Move the caret between
two inline formulas on one Unicode source row, then to a display equation
and into a fence. Only the selected formulas should reach the renderer.
Pass the Node executable and installed MathJax helper after the fixture
path to exercise the actual backend. Verify the rendered texture contains
glyph pixels and invalid TeX produces a recoverable error.
Pass `--room-only ENDPOINT` to exercise two mounted replicas against a
disposable Hickory room containing `one 😀` and `second line` with CRLF.
Pause one connection, edit both replicas and reconnect. Verify both see
the merged source and that local Undo and Redo reach the peer. Check that
the peer selection follows the source and disappears when its actor leaves.
Ask to close while offline and check that the draft remains. Then delete
one character immediately before a native window close request. Keep
the window alive until the server confirms the delete-only change.
The local replay driver also cuts one connection outside the editor.
That run waits for GTK's automatic retries while the other peer stays
online, then restores the connection and checks the persisted bytes.
Run `python3 crates/hick-editor/examples/gtk/verify_room.py HOST REPLAY`
with the built `simple_dev` workspace host and GTK replay executable.
Use `--fault silent` with libsoup 3.6 or newer to blackhole an open socket
and exercise the keepalive timeout. The driver uses a temporary workspace
and a loopback proxy. The other peer talks directly to the same server.
Add `--separate-processes --artifacts NEW_DIRECTORY` to give each mounted actor
an independent GTK event loop and retain its output, process identities,
merged/final PNGs and the synthetic workspace. Refuse an existing artifacts
directory rather than overwriting evidence. The phase markers do not carry
source or presence; only the room carries those updates. The same driver accepts
`--frontend qt --separate-processes` for Qt's matching actor protocol; the native
host owns its input and cursor assertions, while this driver owns faults and
exact workspace persistence.

Use `--whole-composition --artifacts NEW_DIRECTORY` with GTK to verify the
room retry queue through whole-source composition from a virtualized tail.
The driver authors a disposable 1,200-row Unicode/CRLF document and launches
two mapped room views. It waits for actual persisted peer edits before ending
the private IM draft and checks source, presence, native scenes and persisted
actor Undo. This focused mode uses public IM-context signals and one GTK event
loop; the separate-process IBus replay remains a different witness.

<gtkhost:copy id="editor-gtk-room-driver">
import argparse
import asyncio
from contextlib import suppress
import json
import os
import signal
from pathlib import Path
import tempfile
import urllib.request


class RoomProxy:
    def __init__(self, upstream):
        self.upstream = upstream
        self.clients = set()
        self.blocked = False
        self.refused = asyncio.Event()

    async def connect(self, reader, writer):
        if self.blocked:
            writer.close()
            self.refused.set()
            return
        self.clients.add(writer)
        upstream_writer = None
        try:
            headers = await reader.readuntil(b"\r\n\r\n")
            upstream_reader, upstream_writer = await asyncio.open_connection("127.0.0.1", self.upstream)
            # Keep the disposable workspace server's Host check in force.
            host = f"Host: 127.0.0.1:{self.upstream}".encode()
            upstream_writer.write(b"\r\n".join(
                host if line.partition(b":")[0].lower() == b"host" else line
                for line in headers.split(b"\r\n")
            ))
            await upstream_writer.drain()
            tasks = [
                asyncio.create_task(self.forward(reader, upstream_writer)),
                asyncio.create_task(self.forward(upstream_reader, writer)),
            ]
            try:
                await asyncio.wait(tasks, return_when=asyncio.FIRST_COMPLETED)
            finally:
                for task in tasks:
                    task.cancel()
                await asyncio.gather(*tasks, return_exceptions=True)
        except (ConnectionError, asyncio.IncompleteReadError):
            pass
        finally:
            self.clients.discard(writer)
            for stream in (writer, upstream_writer):
                if stream:
                    stream.close()
                    with suppress(ConnectionError):
                        await stream.wait_closed()

    async def forward(self, inbound, outbound):
        while data := await inbound.read(65536):
            if not self.blocked:
                outbound.write(data)
                await outbound.drain()

    def interrupt(self, fault):
        self.blocked = True
        if fault == "disconnect":
            for writer in list(self.clients):
                writer.transport.abort()


async def host_port(process):
    while line := await process.stdout.readline():
        if line.startswith(b"HICKORY_SIMPLE_PORT "):
            return int(line.split()[1])
    raise RuntimeError("The workspace host did not report a port")


def room_entry(port):
    with urllib.request.urlopen(f"http://127.0.0.1:{port}/api/files", timeout=2) as response:
        listing = json.load(response)
    return next((item["doc_id"] for item in listing["tree"] if item["path"] == "room.md"), None)


async def wait_for_room(port):
    while True:
        try:
            if entry := await asyncio.to_thread(room_entry, port):
                return entry
        except OSError:
            pass
        await asyncio.sleep(0.1)


async def wait_for_marker(path, processes):
    while not path.is_file():
        if any(process.returncode is not None for process in processes):
            raise RuntimeError(f"An editor replay process exited before {path.name}")
        await asyncio.sleep(0.025)


async def stop(process):
    if process.returncode is None:
        process.terminate()
        try:
            await asyncio.wait_for(process.wait(), 5)
        except asyncio.TimeoutError:
            process.kill()
            await process.wait()


async def successful_exit(process):
    status = await process.wait()
    if status:
        raise RuntimeError(f"Editor replay process {process.pid} exited with status {status}")
    return status


async def replay(host_path, editor_path, fault, directory, separate_processes=False, frontend="gtk"):
    # A terminated driver must still run the finally blocks that reap native
    # actors and the disposable host; default SIGTERM skips Python cleanup.
    if os.name == "posix":
        asyncio.get_running_loop().add_signal_handler(signal.SIGTERM, asyncio.current_task().cancel)
    (directory / "driver.json").write_text(json.dumps({
        "pid": os.getpid(), "processGroup": os.getpgid(0) if os.name == "posix" else None,
        "session": os.getsid(0) if os.name == "posix" else None,
    }, indent=2) + "\n")
    workspace = directory / "workspace"
    workspace.mkdir()
    document = workspace / "room.md"
    document.write_bytes("one 😀\r\nsecond line\r\n".encode())
    env = {**os.environ, "HICKORY_STATE_DIR": str(directory / "state")}
    host = await asyncio.create_subprocess_exec(
        host_path, "--workspace-host", str(workspace), "0", env=env,
        stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE, start_new_session=True,
    )
    try:
        port = await asyncio.wait_for(host_port(host), 20)
        entry = await asyncio.wait_for(wait_for_room(port), 20)
        route = f"/api/ws?doc=doc:{entry}"
        direct = f"ws://127.0.0.1:{port}{route}"
        proxy = RoomProxy(port)
        server = await asyncio.start_server(proxy.connect, "127.0.0.1", 0)
        async with server:
            proxy_port = server.sockets[0].getsockname()[1]
            peers, logs = [], []
            try:
                proxied = f"ws://127.0.0.1:{proxy_port}{route}"
                commands = ([
                    [editor_path, "--room-process", "first", proxied, str(directory)],
                    [editor_path, "--room-process", "second", direct, str(directory)],
                ] if separate_processes else [[editor_path, "--room-drop-only", direct, proxied, str(directory)]])
                for number, command in enumerate(commands):
                    log = (directory / f"peer-{number}.log").open("wb")
                    logs.append(log)
                    peers.append(await asyncio.create_subprocess_exec(*command, env=env, stdout=log, stderr=log,
                                                                      start_new_session=True))
                await asyncio.wait_for(wait_for_marker(directory / "cut-socket", peers), 18)
                proxy.interrupt(fault)
                await asyncio.wait_for(wait_for_marker(directory / "offline-edits", peers), 35)
                await asyncio.wait_for(proxy.refused.wait(), 5)
                proxy.blocked = False
                statuses = await asyncio.wait_for(asyncio.gather(*(successful_exit(peer) for peer in peers)), 45)
                if any(statuses):
                    raise RuntimeError(f"The GTK room replay failed; inspect peer logs in {directory}")
            finally:
                for peer in peers:
                    await stop(peer)
                for log in logs:
                    log.close()
                (directory / "processes.json").write_text(json.dumps({
                    "frontend": frontend, "separateProcesses": separate_processes, "fault": fault,
                    "commands": [[str(value) for value in command] for command in commands],
                    "processes": [{"pid": peer.pid, "status": peer.returncode} for peer in peers],
                }, indent=2) + "\n")
                for number, peer in enumerate(peers):
                    if peer.returncode:
                        print((directory / f"peer-{number}.log").read_text(errors="replace")[-8192:])
        expected = "Offline one 😀\r\nsecond line\r\n".encode()
        for _ in range(120):
            if document.read_bytes() == expected:
                print(f"Verified {frontend} automatic recovery after {fault} and exact persisted Unicode and CRLF.")
                return
            await asyncio.sleep(0.1)
        raise RuntimeError("The workspace server did not persist the exact merged source")
    finally:
        await stop(host)



async def replay_whole_composition(host_path, editor_path, directory):
    """Exercise the real room's Busy retry queue through a virtualized IM draft."""
    if os.name == "posix":
        asyncio.get_running_loop().add_signal_handler(signal.SIGTERM, asyncio.current_task().cancel)
    workspace = directory / "workspace"
    workspace.mkdir()
    document = workspace / "room.md"
    source = ("row café 🐝 e\u0301 0123456789\r\n" * 1200).encode()
    document.write_bytes(source)
    env = {**os.environ, "HICKORY_STATE_DIR": str(directory / "state")}
    with (directory / "host.log").open("wb") as host_log, (directory / "editor.log").open("wb") as editor_log:
        host = await asyncio.create_subprocess_exec(host_path, "--workspace-host", str(workspace), "0", env=env,
            stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE, stderr=host_log, start_new_session=True)
        editor = None
        try:
            port = await asyncio.wait_for(host_port(host), 20)
            entry = await asyncio.wait_for(wait_for_room(port), 20)
            endpoint = f"ws://127.0.0.1:{port}/api/ws?doc=doc:{entry}"
            command = [str(editor_path), "--whole-composing-room-only", endpoint, str(directory / "native"), str(document)]
            editor = await asyncio.create_subprocess_exec(*command, env=env, stdout=editor_log, stderr=editor_log,
                start_new_session=True)
            await asyncio.wait_for(successful_exit(editor), 90)
            if document.read_bytes() != source:
                raise RuntimeError("Whole-composition actor Undo did not persist the original CRLF source")
            print("Verified live GTK whole-source composition, deferred peer updates and persisted actor-local Undo.")
        finally:
            if editor is not None:
                await stop(editor)
            await stop(host)
            (directory / "processes.json").write_text(json.dumps({
                "host": {"pid": host.pid, "status": host.returncode},
                "editor": None if editor is None else {"pid": editor.pid, "status": editor.returncode},
                "command": command if editor is not None else None,
                "sourceBytes": len(source), "nativeTimeoutSeconds": 90,
            }, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description="Replay native editor room recovery against a local Hickory host.")
    parser.add_argument("host", type=Path)
    parser.add_argument("editor", type=Path)
    parser.add_argument("--fault", choices=("disconnect", "silent"), default="disconnect")
    parser.add_argument("--separate-processes", action="store_true",
                        help="Run one mounted editor per OS process and GTK event loop")
    parser.add_argument("--artifacts", type=Path, help="Retain synthetic workspace, peer logs and captures in a new directory")
    parser.add_argument("--frontend", choices=("gtk", "qt"), default="gtk",
                        help="Select native host for evidence; Qt requires separate processes")
    parser.add_argument("--whole-composition", action="store_true",
                        help="Check whole-source IM commit/cancel and actor Undo through two GTK room views")
    args = parser.parse_args()
    if args.whole_composition:
        if args.frontend != "gtk" or args.separate_processes or args.artifacts is None:
            parser.error("--whole-composition requires GTK and --artifacts, with two views in one process")
        args.artifacts.mkdir()
        asyncio.run(replay_whole_composition(args.host.resolve(), args.editor.resolve(), args.artifacts.resolve()))
        return
    if args.frontend == "qt" and not args.separate_processes:
        parser.error("Qt replay requires --separate-processes")
    if args.artifacts:
        args.artifacts.mkdir()
        asyncio.run(replay(args.host.resolve(), args.editor.resolve(), args.fault,
                           args.artifacts.resolve(), args.separate_processes, args.frontend))
    else:
        with tempfile.TemporaryDirectory(prefix="hickory-gtk-room-") as path:
            asyncio.run(replay(args.host.resolve(), args.editor.resolve(), args.fault,
                               Path(path), args.separate_processes, args.frontend))


if __name__ == "__main__":
    main()
</gtkhost:copy>

<gtkhost:copy id="editor-gtk-cmake">
cmake_minimum_required(VERSION 3.20)
project(hick_editor_gtk LANGUAGES CXX)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK REQUIRED IMPORTED_TARGET gtk4>=4.8)
set(HICK_EDITOR_LIBRARY "" CACHE FILEPATH "Rust editor library built with ffi")
if(NOT EXISTS "${HICK_EDITOR_LIBRARY}")
    message(FATAL_ERROR "Set HICK_EDITOR_LIBRARY to the Rust editor library built with ffi")
endif()

add_library(hick_editor_gtk STATIC rust_editor.cpp)
target_compile_features(hick_editor_gtk PUBLIC cxx_std_20)
target_include_directories(hick_editor_gtk PUBLIC . ../../include)
target_link_libraries(hick_editor_gtk PUBLIC PkgConfig::GTK "${HICK_EDITOR_LIBRARY}")
option(HICK_EDITOR_GTK_MARKDOWN "Enable native table preview with a Markdown-enabled Rust library" OFF)
if(HICK_EDITOR_GTK_MARKDOWN)
    target_compile_definitions(hick_editor_gtk PUBLIC HICK_EDITOR_GTK_MARKDOWN)
endif()
option(HICK_EDITOR_GTK_COLLABORATION "Enable Yrs replicas with a collaboration-enabled Rust library" OFF)
option(HICK_EDITOR_GTK_ROOMS "Enable Hickory WebSocket rooms through libsoup and Yrs" OFF)
if(HICK_EDITOR_GTK_COLLABORATION OR HICK_EDITOR_GTK_ROOMS)
    target_compile_definitions(hick_editor_gtk PUBLIC HICK_EDITOR_GTK_COLLABORATION)
endif()
if(HICK_EDITOR_GTK_ROOMS)
    pkg_check_modules(SOUP REQUIRED IMPORTED_TARGET libsoup-3.0 json-glib-1.0)
    target_sources(hick_editor_gtk PRIVATE editor_room.cpp)
    target_compile_definitions(hick_editor_gtk PUBLIC HICK_EDITOR_GTK_ROOMS)
    target_link_libraries(hick_editor_gtk PUBLIC PkgConfig::SOUP)
endif()

add_executable(hick_editor_gtk_verify verify.cpp)
target_link_libraries(hick_editor_gtk_verify PRIVATE hick_editor_gtk)
</gtkhost:copy>

Run `hick_editor_gtk_verify --composition-only` to replay GTK preedit and
commit signals. Check that history and clipboard commands leave the current
selection alone, the latest layout request waits for the native action, and
one Undo restores the original UTF-8 bytes and selection.

Run `hick_editor_gtk_verify --wrap-only` to switch modes and narrow the view
from a continuation deep in a long line. Check the first visible source
position, the offscreen directed selection and the exact CRLF text. Scroll
across a line that spans multiple native windows, then return to the head
and recover its directed selection.
Run `--code-wrap-only` to check native display lines around a multiline
comment in a 36,000-line region, then recheck after editing its opener.

Run `hick_editor_gtk_verify --find-only PATH_TO_BLAZOR_README` to find exact
and folded matches beyond the visible window and check byte-exact history.
With collaboration enabled, the same replay uses two native GTK replicas to
check that each history command keeps the other editor's insertion.

Run `hick_editor_gtk_verify --opening-markdown-only PATH_TO_BLAZOR_README`
to edit the heading of a table in a large document. The old preview must
close on the edit. The new heading appears first as a read-only label, then
the same popover gains entries after the exact scan and preserves the caret
and viewport. The replay commits a cell and undoes it before opening a
distant equation.

Use the verifier's --native-parity-only option to compare the mounted editor
with a stock GtkTextView. Replay GTK's text action signals for visual
movement, selection, deletion and typing. Compare the directed selection,
caret geometry, native text and viewport pixels after each action. Also read
the Rust source after each step to catch a native edit that appears on screen
without reaching the document. This replay starts at GTK's text actions.
Pass a fresh output directory after `--native-parity-only` to retain each
stock and embedded viewport as PNG, with native text, directed character
offsets and caret/viewport geometry in adjacent GLib key files. GTK offsets
count Unicode scalars here; they are not source UTF-16 coordinates.
The composition replay first checks a stock control's selection across event
processing. On a desktop that cannot retain that baseline selection, report the
native failure before interpreting composition assertions as editor evidence.
These signal replays do not establish physical keyboard delivery to an active
window; a compositor can withhold activation from a test process.
With collaboration enabled, `--replicas-only` checks two mounted replicas,
peer highlights and caret pixels, refused edits, history and a remote emoji
replacement with shared UTF-8 prefix bytes. A native reading mark outside that
replacement must stay in place rather than being reset by a buffer rebuild.

Retain render nodes only when a focused caller explicitly supplies a scene path.
The EOF oracle requests them alongside its PNG: equal integer row/hit geometry
can conceal a fractional glyph-baseline difference. The serialized native scene
preserves fonts, glyphs and transforms for inspection without changing rendering
or enabling extra captures in other witnesses. Printed coordinates can round;
the scene text is not proof of exact float preservation. Record the underlying adjustment
values as doubles beside GTK's integer visible rectangle; do not infer fractional
scroll behavior from those integer coordinates or classify a raster mismatch as
an intentional difference without evidence.

`--wrapped-eof-physical-raster-only CONTEXT NEW_DIRECTORY` keeps the strict EOF
context and RGBA comparison but snapshots the owning window and clips the fixed
parent viewport. A widget-local paintable can normalize away its allocation
transform; that image alone cannot prove the physical effect of a fractional
widget translation. Require the controlled fixture's direct scrolled-window
parent and retain the window-space clip origin. Record `rasterSpace` and
`hitTestSpace` separately: the existing geometry/hit grid stays widget-local and
does not become transformed physical-pointer evidence by changing the capture.
Default callers retain their widget-local images. The production editor layout
is unchanged by this measurement option.

The service observer must wait for an actual native render node after remounts,
not assume that a fixed sleep proves frame readiness. `capture_ready_frame`
retries only an absent scene for at most 500 ms; texture/render/save errors still
fail immediately. It records wait time and attempts. Collect service state after
the successful frame with no intervening event dispatch, so retries cannot pair
an earlier source selection with a later screenshot. This observer wait is not
an editor input-latency measurement.

<gtkhost:copy id="editor-gtk-replay">
#include "rust_editor.hpp"
#include <pango/pangocairo.h>
#ifdef GDK_WINDOWING_X11
#include <gdk/x11/gdkx.h>
#endif

#ifdef HICK_EDITOR_GTK_ROOMS
#include "editor_room.hpp"
#endif

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <future>
#include <iomanip>
#include <sstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <source_location>
#include <utility>
#include <stdexcept>
#include <string>
#include <vector>

using namespace hick_editor::gtk4;

void require(bool passed, const char *message) {
    if (!passed)
        throw std::runtime_error(message);
}

void check_text(GtkWidget *widget, const std::string &expected,
                std::source_location at = std::source_location::current()) {
    if (!hick_editor_snapshot_equal_bytes(editor_snapshot(widget),
            reinterpret_cast<const uint8_t *>(expected.data()), expected.size()))
        throw std::runtime_error("Unexpected source text at replay line " + std::to_string(at.line()));
}

GtkTextBuffer *native(GtkWidget *widget) {
    return gtk_text_view_get_buffer(editor_text_view(widget));
}

std::string clipboard_text(GtkWidget *editor, bool primary = false) {
    struct Transfer {
        GMainLoop *loop;
        gchar *text = nullptr;
    } transfer{g_main_loop_new(nullptr, FALSE)};
    auto *cancel = g_cancellable_new();
    const auto timeout = g_timeout_add(5000, +[](gpointer data) -> gboolean {
        g_cancellable_cancel(G_CANCELLABLE(data));
        return G_SOURCE_CONTINUE;
    }, cancel);
    auto *clipboard = primary ? gtk_widget_get_primary_clipboard(editor) : gtk_widget_get_clipboard(editor);
    gdk_clipboard_read_text_async(clipboard, cancel, +[](GObject *object, GAsyncResult *result, gpointer data) {
        auto &transfer = *static_cast<Transfer *>(data);
        transfer.text = gdk_clipboard_read_text_finish(GDK_CLIPBOARD(object), result, nullptr);
        g_main_loop_quit(transfer.loop);
    }, &transfer);
    g_main_loop_run(transfer.loop);
    g_source_remove(timeout);
    g_main_loop_unref(transfer.loop);
    g_object_unref(cancel);
    require(transfer.text, "Could not read the GTK clipboard");
    std::string value(transfer.text);
    g_free(transfer.text);
    return value;
}

void await_text(GtkWidget *widget, const std::string &expected) {
    const auto until = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
    while (g_get_monotonic_time() < until) {
        if (hick_editor_snapshot_equal_bytes(editor_snapshot(widget),
                reinterpret_cast<const uint8_t *>(expected.data()), expected.size()))
            return;
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(1000);
    }
    check_text(widget, expected);
}

GtkWidget *mount_widget(GtkWindow *window, GtkWidget *editor) {
    require(editor, "Could not open the Rust buffer");
    gtk_window_set_child(window, editor);
    gtk_window_present(window);
    for (int frame = 0; frame < 200 && gtk_widget_get_width(editor) == 0; ++frame) {
        while (g_main_context_iteration(nullptr, FALSE)) {}
        g_usleep(2000);
    }
    require(gtk_widget_get_width(editor) > 0, "GTK did not allocate the mounted editor");
    return editor;
}

GtkWidget *mount(GtkWindow *window, const std::string &source) {
    return mount_widget(window, create_editor(source));
}

void settle_viewport() {
    for (int turn = 0; turn < 16; ++turn) {
        while (g_main_context_iteration(nullptr, FALSE)) {}
        g_usleep(2000);
    }
}

// End a simulated gesture before issuing a new one: deliver the server's
// selection-release notifications while the old selection is still current.
void finish_native_gesture(GtkWidget *widget) {
    gdk_display_sync(gtk_widget_get_display(widget));
    while (g_main_context_iteration(nullptr, FALSE)) {}
}

std::vector<uint8_t> capture_widget(GtkWindow *window, GtkWidget *widget,
                                    const std::filesystem::path &path = {}, bool allow_pending = false,
                                    const std::filesystem::path &scene_path = {}) {
    const auto width = gtk_widget_get_width(widget), height = gtk_widget_get_height(widget);
    const std::unique_ptr<GdkPaintable, decltype(&g_object_unref)> paintable(
        gtk_widget_paintable_new(widget), g_object_unref);
    auto *snapshot = gtk_snapshot_new();
    gdk_paintable_snapshot(paintable.get(), GDK_SNAPSHOT(snapshot), width, height);
    const std::unique_ptr<GskRenderNode, decltype(&gsk_render_node_unref)> scene(
        gtk_snapshot_free_to_node(snapshot), gsk_render_node_unref);
    if (!scene && allow_pending) return {};
    require(bool(scene), "Could not capture the mounted GTK editor");
    if (!scene_path.empty())
        require(gsk_render_node_write_to_file(scene.get(), scene_path.c_str(), nullptr), "Could not retain the GTK render nodes");
    graphene_rect_t bounds;
    graphene_rect_init(&bounds, 0, 0, width, height);
    const std::unique_ptr<GdkTexture, decltype(&g_object_unref)> texture(
        gsk_renderer_render_texture(gtk_native_get_renderer(GTK_NATIVE(window)), scene.get(), &bounds),
        g_object_unref);
    require(bool(texture), "Could not render the GTK editor snapshot");
    if (!path.empty())
        require(gdk_texture_save_to_png(texture.get(), path.c_str()), "Could not save the GTK viewport");
    const auto stride = static_cast<size_t>(gdk_texture_get_width(texture.get())) * 4;
    std::vector<uint8_t> pixels(stride * gdk_texture_get_height(texture.get()));
    gdk_texture_download(texture.get(), pixels.data(), stride);
    return pixels;
}

// Capture the fixed parent viewport from the window scene, retaining child transforms.
std::vector<uint8_t> capture_physical_text_view(GtkWindow *window, GtkTextView *view,
    const std::filesystem::path &path, const std::filesystem::path &scene_path) {
    auto *parent = gtk_widget_get_parent(GTK_WIDGET(view));
    graphene_point_t origin{0, 0}, position{};
    require(GTK_IS_SCROLLED_WINDOW(parent) && gtk_widget_compute_point(parent, GTK_WIDGET(window), &origin, &position),
        "Physical capture needs a direct scrolled-window viewport");
    const auto width = gtk_widget_get_width(GTK_WIDGET(view)), height = gtk_widget_get_height(GTK_WIDGET(view));
    const std::unique_ptr<GdkPaintable, decltype(&g_object_unref)> paintable(gtk_widget_paintable_new(GTK_WIDGET(window)), g_object_unref);
    auto *snapshot = gtk_snapshot_new();
    gdk_paintable_snapshot(paintable.get(), GDK_SNAPSHOT(snapshot), gtk_widget_get_width(GTK_WIDGET(window)), gtk_widget_get_height(GTK_WIDGET(window)));
    const std::unique_ptr<GskRenderNode, decltype(&gsk_render_node_unref)> scene(gtk_snapshot_free_to_node(snapshot), gsk_render_node_unref);
    require(bool(scene), "Could not capture the physical window scene");
    if (!scene_path.empty()) require(gsk_render_node_write_to_file(scene.get(), scene_path.c_str(), nullptr), "Could not retain physical render nodes");
    graphene_rect_t bounds; graphene_rect_init(&bounds, position.x, position.y, width, height);
    const std::unique_ptr<GdkTexture, decltype(&g_object_unref)> texture(
        gsk_renderer_render_texture(gtk_native_get_renderer(GTK_NATIVE(window)), scene.get(), &bounds), g_object_unref);
    require(bool(texture), "Could not render the physical viewport");
    if (!path.empty()) require(gdk_texture_save_to_png(texture.get(), path.c_str()), "Could not save the physical viewport");
    const auto stride = size_t(gdk_texture_get_width(texture.get())) * 4;
    std::vector<uint8_t> pixels(stride * gdk_texture_get_height(texture.get()));
    gdk_texture_download(texture.get(), pixels.data(), stride); return pixels;
}

std::vector<uint8_t> capture_text_view(GtkWindow *window, GtkTextView *view,
                                     const std::filesystem::path &path = {}, const std::filesystem::path &scene_path = {}) {
    return capture_widget(window, GTK_WIDGET(view), path, false, scene_path);
}

std::pair<gint64, int> capture_ready_frame(GtkWindow *window, GtkWidget *widget, const std::filesystem::path &path) {
    const auto began = g_get_monotonic_time();
    const auto deadline = began + 500 * G_TIME_SPAN_MILLISECOND;
    int attempts = 0;
    for (;;) {
        ++attempts;
        if (!capture_widget(window, widget, path, true).empty())
            return {g_get_monotonic_time() - began, attempts};
        require(g_get_monotonic_time() < deadline, "GTK frame remained unavailable for 500 ms");
        while (g_main_context_iteration(nullptr, FALSE)) {}
        g_usleep(1000);
    }
}

// Match the editor's native viewport allocation; the independent stock buffer
// still owns all text behavior, selection, rendering and pointer conventions.
GtkTextView *mount_stock_view(GtkWindow *window, std::string_view text, GtkWrapMode wrap) {
    auto *stock = GTK_TEXT_VIEW(gtk_text_view_new());
    gtk_text_view_set_monospace(stock, TRUE);
    gtk_text_view_set_wrap_mode(stock, wrap);
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(stock), text.data(), text.size());
    auto *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    auto *scroll = gtk_scrolled_window_new();
    gtk_widget_set_hexpand(scroll, TRUE);
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_EXTERNAL);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), GTK_WIDGET(stock));
    gtk_box_append(GTK_BOX(box), scroll);
    gtk_box_append(GTK_BOX(box), gtk_scrollbar_new(GTK_ORIENTATION_VERTICAL, nullptr));
    mount_widget(window, box);
    return stock;
}

void check_native_action_parity(GtkWindow *window, const std::filesystem::path &directory = {}) {
    std::string source = "one café 😀 e\u0301 abc אבג ";
    for (int word = 0; word < 90; ++word)
        source += "wrap ";
    source += "\nsecond line\n";
    struct State {
        std::string text;
        int anchor, caret, x, y, height, viewport_width, viewport_height;
        std::vector<uint8_t> pixels;
    };
    const auto replay = [&](GtkTextView *view, GtkWidget *editor, const char *name) {
        auto *buffer = gtk_text_view_get_buffer(view);
        GtkTextIter start;
        gtk_text_buffer_get_start_iter(buffer, &start);
        gtk_text_buffer_place_cursor(buffer, &start);
        require(gtk_widget_grab_focus(GTK_WIDGET(view)), "Could not focus the GTK comparison view");
        std::vector<State> states;
        const auto capture = [&] {
            settle_viewport();
            GtkTextIter first, last, anchor, caret;
            gtk_text_buffer_get_bounds(buffer, &first, &last);
            gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
            gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
            const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_iter_get_text(&first, &last), g_free);
            GdkRectangle location, viewport;
            gtk_text_view_get_iter_location(view, &caret, &location);
            gtk_text_view_get_visible_rect(view, &viewport);
            const auto stem = std::string(name) + "-" + std::to_string(states.size() + 1);
            const auto path = directory.empty() ? std::filesystem::path{} : directory / (stem + ".png");
            states.push_back({text.get(), gtk_text_iter_get_offset(&anchor), gtk_text_iter_get_offset(&caret),
                location.x - viewport.x, location.y - viewport.y, location.height, viewport.width,
                viewport.height, capture_text_view(window, view, path)});
            if (!directory.empty()) {
                const auto &state = states.back();
                const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
                g_key_file_set_string(receipt.get(), "state", "text", state.text.c_str());
                g_key_file_set_integer(receipt.get(), "state", "anchorScalars", state.anchor);
                g_key_file_set_integer(receipt.get(), "state", "caretScalars", state.caret);
                g_key_file_set_integer(receipt.get(), "state", "caretX", state.x);
                g_key_file_set_integer(receipt.get(), "state", "caretY", state.y);
                g_key_file_set_integer(receipt.get(), "state", "caretHeight", state.height);
                g_key_file_set_integer(receipt.get(), "state", "viewportWidth", state.viewport_width);
                g_key_file_set_integer(receipt.get(), "state", "viewportHeight", state.viewport_height);
                require(g_key_file_save_to_file(receipt.get(), (directory / (stem + ".ini")).c_str(), nullptr),
                        "Could not save the GTK observable state");
            }
            if (editor)
                check_text(editor, states.back().text);
        };
        const auto move = [&](GtkMovementStep step, int count, bool extend) {
            g_signal_emit_by_name(view, "move-cursor", step, count, extend ? TRUE : FALSE);
            capture();
        };
        capture();
        move(GTK_MOVEMENT_VISUAL_POSITIONS, 9, false);
        move(GTK_MOVEMENT_VISUAL_POSITIONS, 1, true);
        g_signal_emit_by_name(view, "backspace");
        capture();
        g_signal_emit_by_name(view, "insert-at-cursor", "🦀");
        capture();
        move(GTK_MOVEMENT_DISPLAY_LINES, 1, false);
        move(GTK_MOVEMENT_DISPLAY_LINE_ENDS, 1, true);
        move(GTK_MOVEMENT_WORDS, -1, true);
        g_signal_emit_by_name(view, "insert-at-cursor", " new ");
        capture();
        return states;
    };

    auto *stock = mount_stock_view(window, source, GTK_WRAP_WORD_CHAR);
    const auto expected = replay(stock, nullptr, "stock");
    auto *editor = mount(window, source);
    editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    const auto actual = replay(editor_text_view(editor), editor, "rust");
    for (size_t step = 0; step < expected.size(); ++step) {
        const auto &a = expected[step], &b = actual[step];
        const auto suffix = " at GTK action step " + std::to_string(step);
        if (a.text != b.text || a.anchor != b.anchor || a.caret != b.caret)
            throw std::runtime_error("Native text or directed selection differed" + suffix);
        if (a.x != b.x || a.y != b.y || a.height != b.height ||
            a.viewport_width != b.viewport_width || a.viewport_height != b.viewport_height)
            throw std::runtime_error("Native caret position or viewport size differed" + suffix);
        if (a.pixels != b.pixels)
            throw std::runtime_error("Native viewport pixels differed" + suffix);
    }
    std::cout << "Matched stock GTK text, selection, caret geometry and pixels for "
              << actual.size() << " action states\n";
}

struct VisibleSpot {
    std::string line;
    int inset;
    bool operator==(const VisibleSpot &) const = default;
};

VisibleSpot visible_spot(GtkTextView *view) {
    GdkRectangle viewport;
    gtk_text_view_get_visible_rect(view, &viewport);
    GtkTextIter first;
    int top;
    gtk_text_view_get_line_at_y(view, &first, viewport.y, &top);
    auto last = first;
    gtk_text_iter_forward_to_line_end(&last);
    auto *line = gtk_text_buffer_get_text(gtk_text_view_get_buffer(view), &first, &last, TRUE);
    VisibleSpot spot{line, viewport.y - top};
    g_free(line);
    return spot;
}

void check_scrolling(GtkWindow *window, bool wrap) {
    std::string source;
    const std::string continuation = wrap ? " " + std::string(110, 'x') : std::string{};
    for (int row = 0; row < 1200; ++row)
        source += "source row " + std::to_string(row) + continuation + '\n';
    auto *editor = mount(window, source);
    if (wrap)
        editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    auto *view = editor_text_view(editor);
    auto *pixels = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
    auto *rows = editor_source_rows(editor);
    auto *buffer = native(editor);
    GtkTextIter anchor, caret;
    gtk_text_buffer_get_iter_at_offset(buffer, &anchor, 9);
    gtk_text_buffer_get_iter_at_offset(buffer, &caret, 3);
    gtk_text_buffer_select_range(buffer, &caret, &anchor);
    settle_viewport();
    g_signal_emit_by_name(view, "move-viewport", GTK_SCROLL_PAGES, 1);
    settle_viewport();
    require(gtk_adjustment_get_value(rows) > 0, "GTK viewport movement did not update the source scrollbar");

    for (int window = 0; window < 4; ++window) {
        const auto previous = gtk_adjustment_get_value(rows);
        gtk_adjustment_set_value(pixels,
            gtk_adjustment_get_upper(pixels) - gtk_adjustment_get_page_size(pixels) - 3);
        const auto before = visible_spot(view);
        settle_viewport();
        require(gtk_adjustment_get_value(rows) > previous, "GTK scrolling stopped at a mounted window edge");
        require(visible_spot(view) == before, "Remount moved the top visible line or its pixel inset");
        require(gtk_text_buffer_get_line_count(buffer) <= 193, "Scrolling overfilled the native buffer");
    }
    const auto far = gtk_adjustment_get_value(rows);
    require(far > 300, "The native viewport stayed within the first source window");
    if (wrap) {
        const auto line = visible_spot(view).line;
        editor_set_native_wrap(editor, GTK_WRAP_NONE);
        settle_viewport();
        require(visible_spot(view).line == line, "Unwrapping moved to another logical source row");
        editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
        settle_viewport();
        require(visible_spot(view).line == line, "Wrapping moved to another logical source row");
    }
    g_signal_emit_by_name(view, "insert-at-cursor", "wrong");
    check_text(editor, source);
    for (int window = 0; window < 2; ++window) {
        const auto previous = gtk_adjustment_get_value(rows);
        gtk_adjustment_set_value(pixels, 0);
        settle_viewport();
        require(gtk_adjustment_get_value(rows) < previous, "GTK scrolling could not move to the preceding window");
    }
    gtk_adjustment_set_value(rows, 0);
    settle_viewport();
    gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
    gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
    require(gtk_text_iter_get_offset(&caret) == 3 && gtk_text_iter_get_offset(&anchor) == 9,
            "Scrolling changed the directed source selection");

    gtk_adjustment_set_value(rows, 800);
    settle_viewport();
    require(!gtk_text_buffer_get_has_selection(buffer), "Expected selection to lie outside the mounted window");
    g_signal_emit_by_name(view, "cut-clipboard");
    require(clipboard_text(editor) == source.substr(3, 6), "Cut ignored the offscreen source selection");
    check_text(editor, source.substr(0, 3) + source.substr(9));
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    check_text(editor, source);
}

// Exercise the GTK preedit signal and the buffer actions used to commit it.
// The signal replay checks the host's edit and layout boundaries.
void check_composition(GtkWindow *window, bool balanced = false) {
    auto *stock = GTK_TEXT_VIEW(gtk_text_view_new());
    auto *stock_buffer = gtk_text_view_get_buffer(stock);
    gtk_text_buffer_set_text(stock_buffer, "!😀head\n", -1);
    mount_widget(window, GTK_WIDGET(stock));
    settle_viewport();
    GtkTextIter stock_anchor, stock_caret;
    gtk_text_buffer_get_iter_at_offset(stock_buffer, &stock_anchor, 1);
    gtk_text_buffer_get_iter_at_offset(stock_buffer, &stock_caret, 2);
    gtk_text_buffer_select_range(stock_buffer, &stock_caret, &stock_anchor);
    settle_viewport();
    require(gtk_text_buffer_get_has_selection(stock_buffer),
            "Stock GTK lost its selection during event processing; check desktop focus and selection ownership");
    const std::string source = "😀head\r\n";
    std::string tail;
    for (int n = 0; n < 900; ++n) tail += "row " + std::to_string(n) + "\r\n";
    auto *editor = mount(window, source + tail);
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    auto *rows = editor_source_rows(editor);
    g_signal_emit_by_name(view, "insert-at-cursor", "!");
    const auto before = "!" + source + tail;
    const auto select_emoji = [&] {
        GtkTextIter first, last;
        gtk_text_buffer_get_iter_at_offset(buffer, &first, 1);
        gtk_text_buffer_get_iter_at_offset(buffer, &last, 2);
        gtk_text_buffer_select_range(buffer, &last, &first);
    };
    select_emoji();
    for (const char *candidate : {"候補", "確認"}) {
        g_signal_emit_by_name(view, "preedit-changed", candidate);
        require(gtk_text_buffer_get_has_selection(buffer), "GTK preedit notification cleared the selection");
        gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
        require(gtk_text_buffer_get_has_selection(buffer), "GTK composition Undo cleared the selection");
        g_signal_emit_by_name(view, "cut-clipboard");
        require(gtk_text_buffer_get_has_selection(buffer), "GTK composition Cut cleared the selection");
        check_text(editor, before);
    }
    if (balanced) editor_set_prose_wrap(editor, true);
    else editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    editor_set_native_wrap(editor, GTK_WRAP_CHAR);
    gtk_adjustment_set_value(rows, 800);
    settle_viewport();
    require(!editor_reveal(editor, 0), "GTK revealed source during native preedit");
    require(gtk_text_view_get_wrap_mode(view) == GTK_WRAP_NONE,
            "GTK rebuilt the composing viewport");
    require(gtk_text_buffer_get_has_selection(buffer), "GTK composing layout changed the selection");
    g_signal_emit_by_name(view, "preedit-changed", "");
    settle_viewport();
    require(gtk_text_view_get_wrap_mode(view) == GTK_WRAP_CHAR && gtk_adjustment_get_value(rows) >= 790,
            "GTK did not apply the latest layout requests after cancel");
    check_text(editor, before);

    require(editor_reveal(editor, 0), "Could not return to the GTK composition selection");
    select_emoji();
    g_signal_emit_by_name(view, "preedit-changed", "候補");
    if (balanced) editor_set_prose_wrap(editor, true);
    else editor_set_native_wrap(editor, GTK_WRAP_WORD);
    // Replay the GtkTextBuffer user action emitted by a committed IM candidate.
    g_signal_emit_by_name(view, "preedit-changed", "");
    require(gtk_text_view_get_wrap_mode(view) == GTK_WRAP_CHAR,
            "GTK changed the wrap mode inside the native input event");
    gtk_text_buffer_begin_user_action(buffer);
    gtk_text_buffer_delete_selection(buffer, TRUE, TRUE);
    gtk_text_buffer_insert_at_cursor(buffer, "仮", -1);
    gtk_text_buffer_end_user_action(buffer);
    settle_viewport();
    require(gtk_text_view_get_wrap_mode(view) == (balanced ? GTK_WRAP_WORD_CHAR : GTK_WRAP_WORD),
            "GTK did not apply the deferred wrap mode after the commit");
    check_text(editor, "!仮head\r\n" + tail);
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "GTK composition Undo was unavailable");
    check_text(editor, before);
    GtkTextIter first, last;
    require(gtk_text_buffer_get_selection_bounds(buffer, &first, &last), "GTK Undo lost its original selection");
    const std::unique_ptr<char, decltype(&g_free)> selected(gtk_text_iter_get_text(&first, &last), g_free);
    require(std::string_view(selected.get()) == "😀", "GTK Undo restored a different source selection");
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.redo", nullptr), "GTK composition Redo was unavailable");
    check_text(editor, "!仮head\r\n" + tail);
    std::cout << "Verified GTK composition signal replay, deferred layout, and exact CRLF commit, Undo and Redo\n";
}

void check_large_input(GtkWindow *window) {
    std::string prefix, payload, authored;
    for (int n = 0; n < 3'000; ++n) {
        prefix += "Authored café 🐝\r\n";
        payload += "large input 😀\n";
        authored += "large input 😀\r\n";
    }
    const auto source = prefix + "TAILsuffix\r\n";
    auto *editor = mount(window, source);
    auto *buffer = native(editor);
    HickEditorRange line{};
    require(hick_editor_line_utf16(editor_snapshot(editor), 3'000, &line) == HICK_EDITOR_OK &&
            editor_reveal(editor, line.start), "Could not reveal the distant GTK input target");
    GtkTextIter anchor;
    gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_insert(buffer));
    auto caret = anchor;
    require(gtk_text_iter_forward_chars(&caret, 4), "Could not select the target tail");
    gtk_text_buffer_select_range(buffer, &caret, &anchor);
    glong largest = 0;
    const auto observer = g_signal_connect(buffer, "insert-text", G_CALLBACK(+[](GtkTextBuffer *, GtkTextIter *,
                                                                                const char *text, int length, gpointer data) {
        auto &largest = *static_cast<glong *>(data);
        largest = std::max(largest, g_utf8_strlen(text, length));
    }), &largest);
    auto *view = editor_text_view(editor);
    g_signal_emit_by_name(view, "insert-at-cursor", payload.c_str());
    g_signal_handler_disconnect(buffer, observer);
    check_text(editor, prefix + "TAIL" + authored + "suffix\r\n");
    require(largest <= 32'768 && gtk_text_buffer_get_char_count(buffer) <= 32'768,
            "The oversized insertion entered the GTK text buffer");
    gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
    auto end = caret;
    gtk_text_iter_forward_to_line_end(&end);
    const std::unique_ptr<char, decltype(&g_free)> suffix(gtk_text_iter_get_text(&caret, &end), g_free);
    require(std::string_view(suffix.get()) == "suffix", "The GTK caret missed the inserted text's end");
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "GTK Undo was unavailable");
    check_text(editor, source);
    require(gtk_text_buffer_get_selection_bounds(buffer, &anchor, &caret), "Undo did not restore the selection");
    const std::unique_ptr<char, decltype(&g_free)> selected(gtk_text_iter_get_text(&anchor, &caret), g_free);
    require(std::string_view(selected.get()) == "TAIL" && editor_text_view(editor) == view,
            "Undo changed the selection or replaced the widget");
    std::cout << "Verified oversized GTK insertion, bounded native text, exact source, and Undo\n";
}

void check_native_wrap(GtkWindow *window) {
    std::string source = "😀 ";
    for (int word = 0; word < 90; ++word)
        source += "wrap ";
    source += "\r\nnext line\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    settle_viewport();
    GtkTextIter first, next;
    gtk_text_buffer_get_start_iter(buffer, &first);
    next = first;
    require(gtk_text_view_forward_display_line(view, &next) && gtk_text_iter_get_line(&next) == 1,
            "The default GTK view should advance by a logical line");
    gtk_text_buffer_get_iter_at_offset(buffer, &next, 3);
    gtk_text_buffer_select_range(buffer, &first, &next);
    editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    settle_viewport();
    gtk_text_buffer_get_iter_at_mark(buffer, &next, gtk_text_buffer_get_selection_bound(buffer));
    require(gtk_text_iter_get_offset(&next) == 3, "Changing wrap mode lost the selection");
    next = first;
    require(gtk_text_view_forward_display_line(view, &next) && gtk_text_iter_get_line(&next) == 0,
            "GTK did not create a wrapped display line within the source line");
    gtk_text_buffer_place_cursor(buffer, &first);
    g_signal_emit_by_name(view, "move-cursor", GTK_MOVEMENT_DISPLAY_LINES, 1, FALSE);
    gtk_text_buffer_get_iter_at_mark(buffer, &next, gtk_text_buffer_get_insert(buffer));
    require(gtk_text_iter_get_line(&next) == 0 && gtk_text_iter_get_offset(&next) > 0,
            "Native cursor movement did not follow the wrapped display line");
    check_text(editor, source);
    require(gtk_text_buffer_get_line_count(buffer) == 3, "Soft wrapping inserted native newlines");
    const auto byte = gtk_text_iter_get_line_index(&next);
    g_signal_emit_by_name(view, "insert-at-cursor", "!");
    auto edited = source;
    edited.insert(byte, "!");
    check_text(editor, edited);
    gtk_text_buffer_get_iter_at_mark(buffer, &next, gtk_text_buffer_get_insert(buffer));
    const auto caret = gtk_text_iter_get_offset(&next);
    editor_set_native_wrap(editor, GTK_WRAP_NONE);
    settle_viewport();
    gtk_text_buffer_get_iter_at_mark(buffer, &next, gtk_text_buffer_get_insert(buffer));
    require(gtk_text_iter_get_offset(&next) == caret, "Toggling wrap lost the caret");
    check_text(editor, edited);
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    check_text(editor, source);
}

void check_wrapped_window_edges(GtkWindow *window) {
    std::string source;
    for (int index = 0; index < 6'000; ++index) {
        source += "word" + std::to_string(100'000 + index) + " ";
        if (index % 128 == 0)
            source += "café 🐝 ";
    }
    source += "tail marker\r\nFollowing row.\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    auto *vertical = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
    editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    settle_viewport();
    GtkTextIter anchor, caret;
    gtk_text_buffer_get_iter_at_offset(buffer, &caret, 3);
    gtk_text_buffer_get_iter_at_offset(buffer, &anchor, 9);
    gtk_text_buffer_select_range(buffer, &caret, &anchor);

    const auto mounted = [&] {
        GtkTextIter first, last;
        gtk_text_buffer_get_bounds(buffer, &first, &last);
        const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_iter_get_text(&first, &last), g_free);
        glong length = 0;
        const std::unique_ptr<gunichar2, decltype(&g_free)> units(
            g_utf8_to_utf16(text.get(), -1, nullptr, &length, nullptr), g_free);
        require(units && length <= 32'768, "A wrapped slice exceeded the GTK UTF-16 buffer limit");
        return std::string(text.get());
    };
    for (int step = 0; step < 12 && !mounted().ends_with("Following row.\n"); ++step) {
        const auto before = mounted();
        gtk_adjustment_set_value(vertical, gtk_adjustment_get_upper(vertical) - gtk_adjustment_get_page_size(vertical));
        settle_viewport();
        const auto after = mounted();
        require(after != before, "GTK scrolling stopped at a clipped wrapped line's bottom edge");
        require(after.find(before.substr(before.size() - 128)) != std::string::npos,
                "A forward wrapped scroll left a gap between native slices");
    }
    require(mounted().ends_with("tail marker\nFollowing row.\n"), "GTK scrolling did not reach the authored tail");
    for (int step = 0; step < 12 && !mounted().starts_with("word100000"); ++step) {
        const auto before = mounted();
        gtk_adjustment_set_value(vertical, 0);
        settle_viewport();
        const auto after = mounted();
        require(after != before, "GTK scrolling stopped at a clipped wrapped line's top edge");
        require(after.find(before.substr(0, 128)) != std::string::npos,
                "A backward wrapped scroll left a gap between native slices");
    }
    require(mounted().starts_with("word100000"), "GTK scrolling did not reach the authored head");
    gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
    gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
    require(gtk_text_iter_get_offset(&caret) == 3 && gtk_text_iter_get_offset(&anchor) == 9,
            "GTK wrapped scrolling lost the parked directed selection");
    check_text(editor, source);
    std::cout << "GTK scrolled both ways across bounded slices of one wrapped line\n";
}

void check_wrap_reading_position(GtkWindow *window, bool balanced = false) {
    std::string source = "😀 ";
    for (int i = 0; i < 900; ++i)
        source += "word" + std::to_string(i) + " ";
    source += "\r\nFollowing row.\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    editor_set_native_wrap(editor, GTK_WRAP_WORD);
    settle_viewport();

    GtkTextIter caret, bound, seek;
    gtk_text_buffer_get_iter_at_offset(buffer, &caret, 3);
    gtk_text_buffer_get_iter_at_offset(buffer, &bound, 9);
    gtk_text_buffer_select_range(buffer, &caret, &bound);
    gtk_text_buffer_get_iter_at_offset(buffer, &seek, 3200);
    GdkRectangle rect;
    gtk_text_view_get_iter_location(view, &seek, &rect);
    auto *vertical = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
    gtk_adjustment_set_value(vertical, rect.y + 3);
    settle_viewport();

    struct ReadingRow { int first, end, inset; };
    const auto top_row = [&] {
        GdkRectangle visible, glyph;
        GtkTextIter start;
        gtk_text_view_get_visible_rect(view, &visible);
        gtk_text_view_get_iter_at_location(view, &start, 0, visible.y);
        if (!gtk_text_view_starts_display_line(view, &start))
            gtk_text_view_backward_display_line_start(view, &start);
        gtk_text_view_get_iter_location(view, &start, &glyph);
        auto end = start;
        gtk_text_view_forward_display_line(view, &end);
        return ReadingRow{gtk_text_iter_get_offset(&start), gtk_text_iter_get_offset(&end), visible.y - glyph.y};
    };
    const auto before_mode = top_row();
    require(before_mode.first > 1000 && before_mode.inset == 3,
            "The GTK fixture did not scroll three pixels into a continuation");
    if (balanced) editor_set_prose_wrap(editor, true);
    else editor_set_native_wrap(editor, GTK_WRAP_CHAR);
    settle_viewport();
    const auto verify_top = [&](ReadingRow before, const char *message) {
        const auto after = top_row();
        if (before.first < after.first || before.first >= after.end)
            std::cerr << "GTK reading position " << before.first << " moved outside [" << after.first
                      << ", " << after.end << ")\n";
        require(before.first >= after.first && before.first < after.end, message);
        require(after.inset == before.inset, "GTK reflow lost the pixel inset within the first row");
    };
    verify_top(before_mode, "GTK wrap mode lost the top source position");
    const auto before_resize = top_row();
    const auto old_width = gtk_widget_get_width(GTK_WIDGET(view));
    gtk_window_set_default_size(window, 360, 216);
    settle_viewport();
    require(gtk_widget_get_width(GTK_WIDGET(view)) < old_width, "The GTK fixture did not resize");
    verify_top(before_resize, "GTK resize lost the top source position");
    gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
    gtk_text_buffer_get_iter_at_mark(buffer, &bound, gtk_text_buffer_get_selection_bound(buffer));
    require(gtk_text_iter_get_offset(&caret) == 3 && gtk_text_iter_get_offset(&bound) == 9,
            "GTK wrap mode changed the offscreen selection");
    check_text(editor, source);
    std::cout << "Verified GTK wrap mode and width preserve the visual reading position and directed selection\n";
}

#ifdef HICK_EDITOR_GTK_MARKDOWN
GtkPopover *table_preview(GtkTextView *view) {
    for (auto *child = gtk_widget_get_first_child(GTK_WIDGET(view)); child;
         child = gtk_widget_get_next_sibling(child)) {
        if (GTK_IS_POPOVER(child))
            return GTK_POPOVER(child);
    }
    return nullptr;
}

std::string_view table_cell_text(GtkWidget *cell) {
    require(cell, "The mounted GTK grid is missing a cell");
    if (GTK_IS_EDITABLE(cell))
        return gtk_editable_get_text(GTK_EDITABLE(cell));
    return gtk_label_get_text(GTK_LABEL(cell));
}

GtkGrid *visible_table_grid(GtkTextView *view) {
    auto *popover = table_preview(view);
    if (!popover || !gtk_widget_get_mapped(GTK_WIDGET(popover)))
        return nullptr;
    auto *scroll = gtk_popover_get_child(popover);
    if (!GTK_IS_SCROLLED_WINDOW(scroll))
        return nullptr;
    auto *child = gtk_scrolled_window_get_child(GTK_SCROLLED_WINDOW(scroll));
    if (GTK_IS_VIEWPORT(child))
        child = gtk_viewport_get_child(GTK_VIEWPORT(child));
    return GTK_IS_GRID(child) ? GTK_GRID(child) : nullptr;
}

GtkGrid *expect_table(GtkWidget *editor, const char *heading, const char *value = "😀") {
    const auto limit = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
    bool opened = false;
    do {
        while (g_main_context_iteration(nullptr, FALSE)) {}
        opened = editor_show_table_preview(editor);
        if (!opened)
            g_usleep(4000);
    } while (!opened && g_get_monotonic_time() < limit);
    require(opened, "GTK table index did not publish a preview");
    auto *grid = visible_table_grid(editor_text_view(editor));
    require(grid, "GTK grid was not mounted in a visible popover");
    require(table_cell_text(gtk_grid_get_child_at(grid, 0, 0)) == heading &&
            table_cell_text(gtk_grid_get_child_at(grid, 1, 1)) == value,
            "Mounted table lost header or Unicode cell text");
    return grid;
}

void check_tables(GtkWindow *window) {
    const std::string source = "| Item | 🧪 Value |\r\n| --- | --- |\r\n| **sample** | 😀 |\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    require(!editor_show_table_preview(editor), "A preview opened before Markdown was enabled");
    require(editor_enable_table_preview(editor, true), "Could not enable Markdown table previews");
    auto *grid = expect_table(editor, "Item");
    auto *open_table = table_preview(view);
    require(editor_set_equation_renderer(editor, [](std::string_view, bool) { return gtk_label_new("math"); }) &&
            table_preview(view) == open_table, "Enabling equations closed the open table");
    require(editor_set_equation_renderer(editor, {}) && table_preview(view) == open_table,
            "Disabling equations closed the open table");
    require(GTK_IS_LABEL(gtk_grid_get_child_at(grid, 0, 1)), "Markup-bearing cell was editable");
    auto *entry = gtk_grid_get_child_at(grid, 1, 1);
    require(GTK_IS_ENTRY(entry), "Literal cell did not mount a GTK entry");
    gtk_editable_set_text(GTK_EDITABLE(entry), "one|two");
    g_signal_emit_by_name(entry, "activate");
    check_text(editor, source);
    require(table_preview(view), "Refusing table syntax closed the entry");
    gtk_editable_set_text(GTK_EDITABLE(entry), "π 42");
    g_signal_emit_by_name(entry, "activate");
    auto changed = source;
    changed.replace(changed.find("😀"), std::string_view("😀").size(), "π 42");
    check_text(editor, changed);
    require(!table_preview(view), "The committed grid stayed open on a stale revision");
    expect_table(editor, "Item", "π 42");
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    grid = expect_table(editor, "Item");
    check_text(editor, source);

    auto *old_popover = table_preview(view);
    auto *old_entry = gtk_grid_get_child_at(grid, 0, 0);
    g_object_ref(old_popover);
    g_object_ref(old_entry);
    GtkTextIter header;
    gtk_text_buffer_get_iter_at_offset(native(editor), &header, 2);
    gtk_text_buffer_insert(native(editor), &header, "New ", 4);
    require(!table_preview(view) && !editor_show_table_preview(editor), "A stale table survived a source edit");
    gtk_editable_set_text(GTK_EDITABLE(old_entry), "Stale");
    g_signal_emit_by_name(old_entry, "activate");
    auto newer = source;
    newer.insert(2, "New ");
    check_text(editor, newer);
    g_object_unref(old_entry);
    g_object_unref(old_popover);
    expect_table(editor, "New Item");
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    expect_table(editor, "Item");
    check_text(editor, source);
    gtk_text_view_set_editable(view, FALSE);
    grid = expect_table(editor, "Item");
    require(GTK_IS_LABEL(gtk_grid_get_child_at(grid, 1, 1)), "Read-only source mounted an editable grid cell");
    require(editor_enable_table_preview(editor, false) && !table_preview(view),
            "Disabling Markdown kept the preview mounted");
}

void expect_equation(GtkWidget *editor) {
    const auto limit = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
    do {
        while (g_main_context_iteration(nullptr, FALSE)) {}
        if (editor_show_equation_preview(editor))
            return;
        g_usleep(4000);
    } while (g_get_monotonic_time() < limit);
    throw std::runtime_error("GTK math index did not publish the equation at the caret");
}

size_t authored_offset(const std::string &source, std::string_view target) {
    const auto byte = source.find(target);
    require(byte != std::string::npos, "The equation fixture is missing its lookup text");
    size_t offset = 0;
    for (const char *at = source.data(); at < source.data() + byte; at = g_utf8_next_char(at))
        offset += g_utf8_get_char(at) > 0xffff ? 2 : 1;
    return offset;
}

void check_equations(GtkWindow *window) {
    const std::string source = "😀 $x^2$ and $y^3$.\r\n\r\n$$\r\nz^4\r\n$$\r\n"
                               "\r\n```txt\r\n$skip$\r\n```\r\n"
                               "\r\n| Item | Value |\r\n| --- | --- |\r\n| sample | 😀 |\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    require(!editor_show_equation_preview(editor), "Opened equation preview without a renderer");
    bool last_inline = false;
    std::string last_tex;
    require(editor_set_equation_renderer(editor, [&](std::string_view tex, bool inline_math) {
        last_inline = inline_math;
        last_tex = tex;
        auto *label = GTK_LABEL(gtk_label_new(nullptr));
        const char *markup = tex == "x^2" ? "x<sup>2</sup>" :
                             tex == "y^3" ? "y<sup>3</sup>" : "z<sup>4</sup>";
        gtk_label_set_markup(label, markup);
        return GTK_WIDGET(label);
    }), "Could not install the GTK equation renderer");
    require(editor_reveal(editor, authored_offset(source, "x^2")), "Could not reveal the first formula");
    expect_equation(editor);
    auto *popover = table_preview(view);
    require(popover && std::string_view(gtk_label_get_label(GTK_LABEL(gtk_popover_get_child(popover)))) ==
                         "x<sup>2</sup>" && last_tex == "x^2" && last_inline,
            "GTK did not mount the renderer for the first inline formula");
    require(editor_reveal(editor, authored_offset(source, "y^3")), "Could not reveal the second formula");
    settle_viewport();
    gtk_widget_activate_action(GTK_WIDGET(view), "rich.preview-equation", nullptr);
    require(last_tex == "y^3" && last_inline && table_preview(view), "GTK selected the wrong inline formula");
    require(editor_reveal(editor, authored_offset(source, "z^4")), "Could not reveal the display formula");
    settle_viewport();
    require(editor_show_equation_preview(editor) && last_tex == "z^4" && !last_inline,
            "GTK did not recognize a display formula");
    require(editor_reveal(editor, authored_offset(source, "$skip$")), "Could not reveal the fence");
    settle_viewport();
    require(!editor_show_equation_preview(editor) && !table_preview(view),
            "GTK treated fenced text as an equation");
    require(editor_enable_table_preview(editor, true), "Could not enable tables alongside equations");
    require(editor_reveal(editor, authored_offset(source, "Item")), "Could not reveal the table");
    expect_table(editor, "Item");
    require(editor_reveal(editor, authored_offset(source, "x^2")), "Could not revisit the first formula");
    require(editor_set_equation_renderer(editor, [editor](std::string_view, bool) {
        editor_reveal(editor, 0);
        return gtk_label_new("old render");
    }), "Could not change the GTK equation renderer");
    require(!editor_show_equation_preview(editor) && !table_preview(view),
            "GTK mounted an equation after the renderer moved the caret");
    check_text(editor, source);
    require(editor_set_equation_renderer(editor, {}), "Could not clear the equation renderer");
}

void check_dense_wrapped_equations(GtkWindow *window) {
    std::string source = "😀 First $early^2$ ";
    for (size_t i = 0; i < 800; ++i)
        source += "$x$ word ";
    source += "then $late^3$ after.\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    size_t requests = 0;
    std::string last_tex;
    require(editor_set_equation_renderer(editor, [&](std::string_view tex, bool inlined) {
        require(inlined, "A wrapped inline equation looked like a display block");
        ++requests;
        last_tex = tex;
        return gtk_label_new(last_tex.c_str());
    }), "Could not register the wrapped equation renderer");
    const auto early = authored_offset(source, "early^2");
    const auto late = authored_offset(source, "late^3");
    require(editor_reveal(editor, early), "Could not reveal the first wrapped formula");
    expect_equation(editor);
    require(last_tex == "early^2" && requests == 1, "GTK chose the wrong first wrapped formula");
    require(editor_reveal(editor, late), "Could not reveal the final wrapped formula");
    settle_viewport();
    require(editor_show_equation_preview(editor) && last_tex == "late^3" && requests == 2,
            "GTK did not open just the formula at the caret on the distant continuation");
    require(editor_reveal(editor, late + std::string_view("late^3$").size()), "Could not leave the formula");
    settle_viewport();
    require(!editor_show_equation_preview(editor) && requests == 2,
            "The first source unit after the formula still opened its preview");
    check_text(editor, source);
    require(editor_set_equation_renderer(editor, {}), "Could not clear the wrapped equation renderer");
}

void check_mathjax(GtkWindow *window, const char *node, const char *helper) {
    const std::string source = "Math $\\frac{a}{b}+\\sqrt{c}$.\n\n$$\n\\unknowncommand\n$$\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    require(editor_set_equation_renderer(editor, mathjax_renderer(node, helper)), "Could not install MathJax");
    require(editor_reveal(editor, authored_offset(source, "\\frac")), "Could not reveal the fraction");
    expect_equation(editor);
    auto *popover = table_preview(view);
    require(popover, "MathJax did not open a GTK popover");
    auto *contents = gtk_popover_get_child(popover);
    auto *picture = GTK_PICTURE(gtk_widget_get_first_child(contents));
    const auto limit = g_get_monotonic_time() + 6 * G_TIME_SPAN_SECOND;
    while (!gtk_picture_get_paintable(picture) && g_get_monotonic_time() < limit) {
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(2000);
    }
    require(GDK_IS_TEXTURE(gtk_picture_get_paintable(picture)), "MathJax did not produce a GTK texture");
    auto *texture = GDK_TEXTURE(gtk_picture_get_paintable(picture));
    const auto width = gdk_texture_get_width(texture);
    const auto height = gdk_texture_get_height(texture);
    require(width > 10 && height > 10 && width <= 640 && height <= 240, "Invalid rendered formula size");
    std::vector<uint8_t> pixels(width * height * 4);
    gdk_texture_download(texture, pixels.data(), width * 4);
    require(std::find_if(pixels.begin(), pixels.end(), [](uint8_t value) { return value < 100; }) != pixels.end(),
            "MathJax texture contained no dark glyph pixels");

    require(editor_reveal(editor, authored_offset(source, "\\unknowncommand")), "Could not reveal invalid TeX");
    expect_equation(editor);
    contents = gtk_popover_get_child(table_preview(view));
    auto *message = GTK_LABEL(gtk_widget_get_last_child(contents));
    const auto error_limit = g_get_monotonic_time() + 6 * G_TIME_SPAN_SECOND;
    while (std::string_view(gtk_label_get_text(message)) == "Rendering equation…" &&
           g_get_monotonic_time() < error_limit) {
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(2000);
    }
    require(std::string_view(gtk_label_get_text(message)) == "Equation preview unavailable",
            "Invalid TeX did not produce a recoverable preview failure");
    check_text(editor, source);
}
#endif

#ifdef HICK_EDITOR_GTK_COLLABORATION
bool peer_highlight_at(GtkTextView *view, int at) {
    GtkTextIter iter;
    gtk_text_buffer_get_iter_at_offset(gtk_text_view_get_buffer(view), &iter, at);
    auto *tags = gtk_text_iter_get_tags(&iter);
    bool styled = false;
    for (auto *item = tags; item; item = item->next) {
        GdkRGBA *color = nullptr;
        g_object_get(item->data, "background-rgba", &color, nullptr);
        styled = styled || (color && color->red == 1 && color->green == 0 &&
                            color->blue == 1 && color->alpha == 0.25);
        if (color)
            gdk_rgba_free(color);
    }
    g_slist_free(tags);
    return styled;
}

bool rendered_peer_color(GtkWindow *window, GtkTextView *view, bool highlight = false) {
    settle_viewport();
    const auto pixels = capture_text_view(window, view);
    for (size_t index = 0; index + 3 < pixels.size(); index += 4) {
        const auto green = pixels[index + 1];
        const bool caret = green < 12 && pixels[index] > 240 && pixels[index + 2] > 240;
        const bool tint = green >= 20 && pixels[index] > green + 30 && pixels[index + 2] > green + 30;
        if (pixels[index + 3] > 240 && (highlight ? tint : caret))
            return true;
    }
    return false;
}

void check_collaboration(GtkWindow *first_window) {
    auto *second_window = GTK_WINDOW(gtk_window_new());
    gtk_window_set_default_size(second_window, 800, 500);
    auto *first = mount_widget(first_window, create_collaborative_editor(31));
    auto *second = mount_widget(second_window, create_collaborative_editor(32));
    const std::string source = "a😀b\r\nsecond\r\n";
    const std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)> seed(
        hick_editor_replica_open(30), hick_editor_replica_close);
    const std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)> empty(
        hick_editor_replica_snapshot(seed.get()), hick_editor_release);
    const std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)> seeded(
        hick_editor_replica_replace(seed.get(), empty.get(), 0, 0,
            reinterpret_cast<const uint8_t *>(source.data()), source.size()), hick_editor_blob_close);
    require(bool(seeded), "The collaborative seed was refused");
    const std::span<const uint8_t> packet(hick_editor_blob_data(seeded.get()), hick_editor_blob_len(seeded.get()));
    require(editor_apply_update(first, packet) == ReplicaUpdate::Applied &&
            editor_apply_update(second, packet) == ReplicaUpdate::Applied, "GTK could not apply the room seed");
    const auto first_base = editor_state_vector(first).value();
    const auto second_base = editor_state_vector(second).value();
    check_text(first, source);
    check_text(second, source);
    std::vector<std::vector<uint8_t>> first_packets, second_packets, first_carets, second_carets;
    std::vector<RelativeSelection> second_selections;
    require(editor_on_local_update(first, [&](auto packet) { first_packets.push_back(std::move(packet)); }) &&
            editor_on_local_update(second, [&](auto packet) { second_packets.push_back(std::move(packet)); }),
            "Could not subscribe to GTK replica updates");
    require(editor_on_local_caret(first, [&](auto anchor) { first_carets.push_back(std::move(anchor)); }) &&
            editor_on_local_caret(second, [&](auto anchor) { second_carets.push_back(std::move(anchor)); }),
            "Could not subscribe to GTK caret updates");
    require(editor_on_local_selection(second, [&](auto range) { second_selections.push_back(std::move(range)); }),
            "Could not subscribe to GTK selection updates");

    require(editor_reveal(first, 0), "Could not reveal the first replica's insertion");
    g_signal_emit_by_name(editor_text_view(first), "insert-at-cursor", "X");
    require(editor_reveal(first, 0), "Could not anchor the caret on the new character");
    require(editor_reveal(second, 12), "Could not reveal the second replica's insertion");
    g_signal_emit_by_name(editor_text_view(second), "insert-at-cursor", "Y");
    require(editor_reveal(second, 1), "Could not reveal the second replica's emoji");
    auto *buffer = native(second);
    GtkTextIter anchor, caret;
    gtk_text_buffer_get_iter_at_offset(buffer, &anchor, 2);
    gtk_text_buffer_get_iter_at_offset(buffer, &caret, 1);
    gtk_text_buffer_select_range(buffer, &caret, &anchor);
    require(first_packets.empty() && second_packets.empty(), "A replica callback re-entered the native edit");
    settle_viewport();
    require(first_packets.size() == 1 && second_packets.size() == 1,
            "Each native edit must emit one local packet");
    require(first_carets.size() == 1 && second_carets.size() == 1,
            "Native movement did not coalesce into the latest caret update");
    require(second_selections.size() == 1, "Native marks did not coalesce into one directed selection");
    const GdkRGBA magenta{1, 0, 1, 1};
    require(editor_set_peer_caret(second, 31, first_carets.front(), magenta) &&
            !editor_peer_caret(second, 31), "A caret became visible before its source history arrived");
    require(!rendered_peer_color(second_window, editor_text_view(second)), "GTK painted an unresolved caret");
    require(editor_set_peer_caret(first, 32, second_carets.front(), magenta) &&
            editor_peer_caret(first, 32) == 2, "A peer caret did not follow the prepended character");
    require(editor_set_peer_selection(first, 32, second_selections.front(), magenta),
            "GTK refused the peer selection");
    const auto selected = editor_peer_selection(first, 32);
    auto *first_view = editor_text_view(first);
    require(selected && selected->anchor == 4 && selected->caret == 2 &&
            peer_highlight_at(first_view, 2) && !peer_highlight_at(first_view, 1) && !peer_highlight_at(first_view, 3),
            "GTK did not highlight just the reversed Unicode selection");
    const auto &from_first = first_packets.front();
    const auto &from_second = second_packets.front();
    require(editor_update_since(first, second_base).has_value() && editor_update_since(second, first_base).has_value(),
            "A reconnect diff was unavailable");
    gtk_text_buffer_begin_user_action(buffer);
    require(editor_apply_update(second, from_first) == ReplicaUpdate::Busy, "GTK applied a packet inside a user action");
    gtk_text_buffer_end_user_action(buffer);
    require(editor_apply_update(second, from_first) == ReplicaUpdate::Applied &&
            editor_apply_update(first, from_second) == ReplicaUpdate::Applied, "GTK replicas did not exchange edits");
    const std::string converged = "Xa😀b\r\nsecondY\r\n";
    check_text(first, converged);
    check_text(second, converged);
    require(editor_peer_caret(second, 31) == 0 && rendered_peer_color(second_window, editor_text_view(second)),
            "GTK did not draw the peer caret when its source history arrived");
    require(editor_set_peer_caret(second, 31, {}, magenta) && !editor_peer_caret(second, 31) &&
            !rendered_peer_color(second_window, editor_text_view(second)), "A departed actor's caret stayed visible");
    gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
    gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
    require(gtk_text_iter_get_offset(&caret) == 2 && gtk_text_iter_get_offset(&anchor) == 3,
            "A remote insertion moved the reversed selection off its original emoji");

    const auto before_refused = editor_update_since(second, {}).value();
    gtk_text_buffer_begin_user_action(buffer);
    gtk_text_buffer_delete_selection(buffer, TRUE, TRUE);
    const std::string oversized(32769, 'x');
    gtk_text_buffer_insert_at_cursor(buffer, oversized.data(), oversized.size());
    gtk_text_buffer_end_user_action(buffer);
    check_text(second, converged);
    require(editor_update_since(second, {}).value() == before_refused,
            "A refused native action published a partial CRDT transaction");

    const auto before_undo = editor_state_vector(second).value();
    gtk_widget_activate_action(GTK_WIDGET(editor_text_view(first)), "text.undo", nullptr);
    require(editor_apply_update(second, editor_update_since(first, before_undo).value()) == ReplicaUpdate::Applied,
            "The peer did not receive collaborative undo");
    check_text(first, "a😀b\r\nsecondY\r\n");
    check_text(second, "a😀b\r\nsecondY\r\n");
    require(editor_peer_caret(first, 32) == 1, "Undo did not keep a remote caret on the original text");
    require(peer_highlight_at(first_view, 1) && !peer_highlight_at(first_view, 2),
            "Undo did not keep the remote highlight on the original text");
    gtk_text_buffer_get_iter_at_offset(buffer, &anchor, 2);
    gtk_text_buffer_get_iter_at_offset(buffer, &caret, 1);
    gtk_text_buffer_select_range(buffer, &caret, &anchor);
    gtk_text_buffer_begin_user_action(buffer);
    gtk_text_buffer_delete_selection(buffer, TRUE, TRUE);
    check_text(second, "a😀b\r\nsecondY\r\n");
    gtk_text_buffer_insert_at_cursor(buffer, "ψ", -1);
    gtk_text_buffer_end_user_action(buffer);
    check_text(second, "aψb\r\nsecondY\r\n");
    settle_viewport();
    require(second_packets.size() == 2 && editor_apply_update(first, second_packets.back()) == ReplicaUpdate::Applied,
            "A grouped selection replacement did not emit one packet");
    check_text(first, "aψb\r\nsecondY\r\n");
    gtk_widget_activate_action(GTK_WIDGET(editor_text_view(second)), "text.undo", nullptr);
    settle_viewport();
    require(second_packets.size() == 3 && editor_apply_update(first, second_packets.back()) == ReplicaUpdate::Applied,
            "Grouped collaborative undo was not delivered");
    check_text(first, "a😀b\r\nsecondY\r\n");
    check_text(second, "a😀b\r\nsecondY\r\n");
    require(editor_reveal(second, 1), "Could not return the peer caret to the first line");
    settle_viewport();
    require(editor_set_peer_caret(first, 32, second_carets.back(), magenta) &&
            editor_peer_caret(first, 32) == 1, "The updated remote caret did not resolve");
    std::string tail;
    for (int row = 0; row < 1100; ++row)
        tail += "tail\n";
    require(editor_reveal(first, hick_editor_utf16_length(editor_snapshot(first))), "Could not reveal the room tail");
    g_signal_emit_by_name(editor_text_view(first), "insert-at-cursor", tail.c_str());
    check_text(first, "a😀b\r\nsecondY\r\n" + tail);
    gtk_window_present(first_window);
    gtk_adjustment_set_value(editor_source_rows(first), 1000);
    require(editor_peer_caret(first, 32) == 1 && !rendered_peer_color(first_window, editor_text_view(first)),
            "An offscreen peer caret leaked into the current source window");
    gtk_adjustment_set_value(editor_source_rows(first), 0);
    require(rendered_peer_color(first_window, editor_text_view(first)),
            "The peer caret did not reappear when its source window returned");
    const auto tail_update = editor_update_since(first, editor_state_vector(second).value()).value();
    require(editor_apply_update(second, tail_update) == ReplicaUpdate::Applied, "Could not share the expanded room");
    g_signal_emit_by_name(editor_text_view(second), "select-all", TRUE);
    settle_viewport();
    require(editor_set_peer_selection(first, 32, second_selections.back(), magenta),
            "GTK refused a cross-window selection");
    gtk_adjustment_set_value(editor_source_rows(first), 1000);
    settle_viewport();
    require(peer_highlight_at(first_view, 1), "The portion of the remote selection in the tail was not highlighted");
    require(rendered_peer_color(first_window, first_view, true), "GTK painted no pixels for the peer selection");
    require(editor_set_peer_caret(first, 32, {}, magenta) && !peer_highlight_at(first_view, 1),
            "A departing peer's selection highlight stayed in the buffer");
    require(!rendered_peer_color(first_window, first_view, true), "A departed actor's tint remained visible");
    check_text(first, "a😀b\r\nsecondY\r\n" + tail);
    editor_on_local_update(first, {});
    editor_on_local_update(second, {});
    editor_on_local_caret(first, {});
    editor_on_local_caret(second, {});
    editor_on_local_selection(second, {});
    require(editor_reveal(first, 4) && editor_reveal(second, 1), "Could not reveal the Unicode replacement");
    GtkTextIter reading, emoji, after_emoji;
    gtk_text_buffer_get_iter_at_offset(native(first), &reading, 3);
    auto *reading_mark = gtk_text_buffer_create_mark(native(first), nullptr, &reading, TRUE);
    gtk_text_buffer_get_iter_at_offset(native(second), &emoji, 1);
    gtk_text_buffer_get_iter_at_offset(native(second), &after_emoji, 2);
    gtk_text_buffer_select_range(native(second), &after_emoji, &emoji);
    gtk_text_buffer_begin_user_action(native(second));
    gtk_text_buffer_delete_selection(native(second), TRUE, TRUE);
    gtk_text_buffer_insert_at_cursor(native(second), "😃", -1);
    gtk_text_buffer_end_user_action(native(second));
    const auto replacement = editor_update_since(second, editor_state_vector(first).value()).value();
    require(editor_apply_update(first, replacement) == ReplicaUpdate::Applied, "Could not merge the remote emoji");
    check_text(first, "a😃b\r\nsecondY\r\n" + tail);
    check_text(second, "a😃b\r\nsecondY\r\n" + tail);
    gtk_text_buffer_get_iter_at_mark(native(first), &reading, reading_mark);
    require(gtk_text_iter_get_offset(&reading) == 3, "A remote emoji replacement discarded an unchanged native mark");
    gtk_window_destroy(second_window);
    std::cout << "GTK replicas retained native marks through a scalar-safe remote emoji replacement\n";
}
#endif

#ifdef HICK_EDITOR_GTK_ROOMS
void await_peer_selection(GtkWidget *editor, uint32_t actor, std::optional<SourceSelection> expected,
                          std::source_location at = std::source_location::current()) {
    const auto limit = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
    while (g_get_monotonic_time() < limit) {
        const auto actual = editor_peer_selection(editor, actor);
        if (expected ? actual && actual->anchor == expected->anchor && actual->caret == expected->caret
                     : !editor_peer_caret(editor, actor))
            return;
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(2000);
    }
    const auto actual = editor_peer_selection(editor, actor);
    std::cerr << "Actor " << actor << " selection: expected ";
    if (expected) std::cerr << expected->anchor << ':' << expected->caret;
    else std::cerr << "absent";
    std::cerr << ", got ";
    if (actual) std::cerr << actual->anchor << ':' << actual->caret;
    else std::cerr << "absent";
    throw std::runtime_error("; remote room selection timed out at replay line " + std::to_string(at.line()));
}

void select_emoji(GtkWidget *editor, int at) {
    auto *buffer = native(editor);
    GtkTextIter anchor, caret;
    gtk_text_buffer_get_iter_at_offset(buffer, &anchor, at + 1);
    gtk_text_buffer_get_iter_at_offset(buffer, &caret, at);
    gtk_text_buffer_select_range(buffer, &caret, &anchor);
}

void await_room(GtkWidget *first, GtkWidget *second) {
    const auto limit = g_get_monotonic_time() + 12 * G_TIME_SPAN_SECOND;
    while (g_get_monotonic_time() < limit) {
        const auto a = editor_room_state(first), b = editor_room_state(second);
        if (a == RoomState::Synced && b == RoomState::Synced)
            return;
        require(a != RoomState::Failed && b != RoomState::Failed, "The WebSocket room rejected a replica");
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(2000);
    }
    throw std::runtime_error("GTK room did not synchronize before the deadline");
}

void room_marker(const std::filesystem::path &directory, const char *name) {
    std::ofstream marker(directory / name);
    require(bool(marker), "Could not signal the room replay driver");
}

void await_offline(GtkWidget *editor) {
    const auto limit = g_get_monotonic_time() + 30 * G_TIME_SPAN_SECOND;
    while (g_get_monotonic_time() < limit) {
        const auto state = editor_room_state(editor);
        if (state == RoomState::Offline)
            return;
        require(state != RoomState::Failed, "Unexpected terminal failure during WebSocket recovery");
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(2000);
    }
    throw std::runtime_error("GTK did not detect the interrupted WebSocket");
}

void check_live_room(const char *endpoint, const char *proxied = nullptr,
                     const std::filesystem::path &markers = {}) {
    auto *a_window = GTK_WINDOW(gtk_window_new());
    auto *b_window = GTK_WINDOW(gtk_window_new());
    gtk_window_set_default_size(a_window, 800, 500);
    gtk_window_set_default_size(b_window, 800, 500);
    auto *first = mount_widget(a_window, create_collaborative_editor(10001));
    auto *second = mount_widget(b_window, create_collaborative_editor(10002));
    require(editor_join_room(first, proxied ? proxied : endpoint) && editor_join_room(second, endpoint),
            "Could not join the GTK WebSocket room");
    require(!gtk_text_view_get_editable(editor_text_view(first)), "GTK permitted an edit before room admission");
    await_room(first, second);
    const std::string source = "one 😀\r\nsecond line\r\n";
    check_text(first, source);
    check_text(second, source);
    select_emoji(first, 4);
    await_peer_selection(second, 10001, SourceSelection{6, 4});
    if (proxied) {
        room_marker(markers, "cut-socket");
        await_offline(first);
    } else {
        editor_suspend_room(first);
        await_peer_selection(second, 10001, std::nullopt);
    }
    require(editor_room_state(first) == RoomState::Offline &&
            gtk_text_view_get_editable(editor_text_view(first)), "An admitted replica could not edit offline");
    require(editor_reveal(first, 0), "Could not reveal the offline insertion");
    g_signal_emit_by_name(editor_text_view(first), "insert-at-cursor", "Offline ");
    finish_native_gesture(first);
    select_emoji(first, 12);
    require(gtk_text_buffer_get_has_selection(native(first)), "The offline emoji selection was not installed");
    GtkTextIter tracked;
    gtk_text_buffer_get_iter_at_mark(native(first), &tracked, gtk_text_buffer_get_insert(native(first)));
    auto *reading_mark = gtk_text_buffer_create_mark(native(first), nullptr, &tracked, TRUE);
    const auto reading_offset = [&] {
        GtkTextIter at;
        gtk_text_buffer_get_iter_at_mark(native(first), &at, reading_mark);
        return gtk_text_iter_get_offset(&at);
    };
    gtk_text_buffer_begin_user_action(native(first));
    require(!editor_request_room_close(first), "Room close interrupted a native edit group");
    gtk_text_buffer_end_user_action(native(first));
    require(gtk_text_buffer_get_has_selection(native(first)), "An empty offline user action cleared the selection");
    if (!proxied) {
        require(editor_request_room_close(first) && editor_room_state(first) == RoomState::CloseUnconfirmed &&
                gtk_text_view_get_editable(editor_text_view(first)), "An offline close lost its editable draft");
    }
    const auto end = hick_editor_utf16_length(editor_snapshot(second)) - 2;
    require(editor_reveal(second, end), "Could not reveal the online insertion");
    g_signal_emit_by_name(editor_text_view(second), "insert-at-cursor", "!");
    check_text(first, "Offline " + source);
    check_text(second, "one 😀\r\nsecond line!\r\n");
    require(gtk_text_buffer_get_has_selection(native(first)), "The online edit immediately cleared the offline selection");
    settle_viewport();
    require(gtk_text_buffer_get_has_selection(native(first)), "The offline selection vanished while processing the online edit");
    if (proxied)
        room_marker(markers, "offline-edits");
    else
        editor_resume_room(first);
    await_room(first, second);
    require(gtk_text_buffer_get_has_selection(native(first)), "Reconnect cleared the local emoji selection");
    const std::string merged = "Offline one 😀\r\nsecond line!\r\n";
    await_text(first, merged);
    require(reading_offset() == 12, "A remote suffix edit discarded an unchanged native reading mark");
    await_text(second, merged);
    await_peer_selection(second, 10001, SourceSelection{14, 12});
    gtk_widget_activate_action(GTK_WIDGET(editor_text_view(first)), "text.undo", nullptr);
    await_text(first, "one 😀\r\nsecond line!\r\n");
    require(reading_offset() == 4, "Local Undo did not translate the native reading mark");
    await_text(second, "one 😀\r\nsecond line!\r\n");
    await_peer_selection(second, 10001, SourceSelection{6, 4});
    gtk_widget_activate_action(GTK_WIDGET(editor_text_view(first)), "text.redo", nullptr);
    await_text(first, merged);
    require(reading_offset() == 12, "Local Redo did not translate the native reading mark");
    await_text(second, merged);
    await_peer_selection(second, 10001, SourceSelection{14, 12});

    const auto history_before_delete = editor_update_since(second, {}).value();
    const auto final_end = hick_editor_utf16_length(editor_snapshot(first)) - 2;
    require(editor_reveal(first, final_end), "Could not reveal the final deletion");
    auto *buffer = native(first);
    GtkTextIter bang, after;
    gtk_text_buffer_get_iter_at_mark(buffer, &after, gtk_text_buffer_get_insert(buffer));
    bang = after;
    require(gtk_text_iter_backward_char(&bang) && gtk_text_iter_get_char(&bang) == '!',
            "The final edit was not a delete-only edit");
    gtk_text_buffer_delete(buffer, &bang, &after);
    const std::string final_source = "Offline one 😀\r\nsecond line\r\n";
    check_text(first, final_source);
    require(!editor_history_confirmed(first, history_before_delete),
            "A full response without the final delete set confirmed the room");
    bool closed = false, unconfirmed = false;
    require(editor_on_room_state(first, [&](RoomState state) {
        if (state == RoomState::Closed) {
            closed = true;
            gtk_window_destroy(a_window);
        }
        unconfirmed |= state == RoomState::CloseUnconfirmed;
    }), "Could not watch the room close");
    g_signal_connect(a_window, "close-request", G_CALLBACK(+[](GtkWindow *, gpointer data) -> gboolean {
        editor_request_room_close(GTK_WIDGET(data));
        return TRUE;
    }), first);
    gtk_window_close(a_window);
    require(!closed && editor_room_state(first) == RoomState::Closing &&
            !gtk_text_view_get_editable(editor_text_view(first)), "GTK did not await server confirmation before closing");
    GtkTextIter start;
    gtk_text_buffer_get_start_iter(buffer, &start);
    gtk_text_buffer_insert(buffer, &start, "too late", -1);
    check_text(first, final_source);
    const auto close_limit = g_get_monotonic_time() + 9 * G_TIME_SPAN_SECOND;
    while (!closed && !unconfirmed && g_get_monotonic_time() < close_limit) {
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(2000);
    }
    require(closed && !unconfirmed, "The server did not confirm the final delete-only edit");
    await_text(second, final_source);
    await_peer_selection(second, 10001, std::nullopt);
    gtk_window_destroy(b_window);
    std::cout << "GTK replicas merged offline edits, synchronized presence and confirmed the final deletion\n";
}
#endif

GtkWidget *find_widget(GtkWidget *parent, std::string_view name) {
    if (gtk_widget_get_name(parent) == name)
        return parent;
    for (auto *child = gtk_widget_get_first_child(parent); child; child = gtk_widget_get_next_sibling(child)) {
        if (auto *match = find_widget(child, name))
            return match;
    }
    return nullptr;
}

GtkWidget *find_button(GtkWidget *panel, std::string_view label) {
    for (auto *child = gtk_widget_get_first_child(gtk_frame_get_child(GTK_FRAME(panel)));
         child; child = gtk_widget_get_next_sibling(child)) {
        if (GTK_IS_BUTTON(child) && gtk_button_get_label(GTK_BUTTON(child)) == label)
            return child;
    }
    throw std::runtime_error("GTK Find button is missing");
}

template <typename Condition>
void await_find(Condition ready, const char *failure) {
    const auto deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
    while (!ready() && g_get_monotonic_time() < deadline) {
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(1000);
    }
    require(ready(), failure);
}

void check_find(GtkWindow *window, const char *fixture) {
    std::ifstream input(fixture, std::ios::binary);
    require(bool(input), "Could not open the .NET search fixture");
    const std::string blazor(std::istreambuf_iterator<char>{input}, {});
    const std::string prefix(65'534, 'x');
    const std::string marker = "🐝𐐀Marker", folded = "🐝𐐨marker", replacement = "\uFEFFé replaced";
    std::string middle = "\r\n";
    for (int index = 0; index < 128; ++index)
        middle += blazor;
    const auto source = prefix + marker + middle + folded + "\r\naaa\r\n";
    const auto changed = prefix + replacement + middle + replacement + "\r\naaa\r\n";
    auto *editor = mount_widget(window, create_editor(source));
    auto *view = GTK_WIDGET(editor_text_view(editor));
    const auto width = gtk_widget_get_width(view), height = gtk_widget_get_height(view);
    require(gtk_widget_activate_action(view, "search.find", nullptr), "GTK Find action is missing");
    auto *panel = find_widget(editor, "source-find-panel");
    require(panel && gtk_widget_get_visible(panel), "GTK Find did not open its overlay");
    while (g_main_context_iteration(nullptr, FALSE)) {}
    require(gtk_widget_get_width(view) == width && gtk_widget_get_height(view) == height,
        "Opening Find moved or resized the GTK editor");
    auto *query = GTK_EDITABLE(find_widget(panel, "source-find-query"));
    auto *text = GTK_EDITABLE(find_widget(panel, "source-find-replacement"));
    auto *exact = GTK_CHECK_BUTTON(find_widget(panel, "source-find-case"));
    auto *status = GTK_LABEL(find_widget(panel, "source-find-status"));
    auto *replace = find_button(panel, "Replace");
    auto *replace_all = find_button(panel, "Replace all");
    auto *previous = find_button(panel, "Previous");
    const auto status_is = [status](std::string_view label) { return gtk_label_get_text(status) == label; };
    const auto selected = [&]() {
        GtkTextIter start, end;
        if (!gtk_text_buffer_get_selection_bounds(native(editor), &start, &end))
            return std::string();
        const std::unique_ptr<gchar, decltype(&g_free)> value(
            gtk_text_buffer_get_text(native(editor), &start, &end, TRUE), g_free);
        return std::string(value.get());
    };
    gtk_editable_set_text(query, marker.c_str());
    gtk_check_button_set_active(exact, TRUE);
    g_signal_emit_by_name(query, "activate");
    await_find([&] { return selected() == marker; }, "Exact GTK Find missed the scan boundary");
    require(gtk_text_buffer_get_char_count(native(editor)) <= 32'768, "Find expanded the native window");
    gtk_check_button_set_active(exact, FALSE);
    g_signal_emit_by_name(query, "activate");
    await_find([&] { return selected() == folded; }, "Case-insensitive GTK Find missed the distant supplementary match");
    g_signal_emit_by_name(previous, "clicked");
    await_find([&] { return selected() == marker; }, "Previous did not return to the first match");
    g_signal_emit_by_name(previous, "clicked");
    await_find([&] { return selected() == folded; }, "Previous did not wrap");

    gtk_editable_set_text(text, replacement.c_str());
    gtk_text_view_set_editable(editor_text_view(editor), FALSE);
    require(!gtk_widget_get_sensitive(replace) && !gtk_widget_get_sensitive(replace_all),
        "GTK enabled replacement on read-only source");
    gtk_text_view_set_editable(editor_text_view(editor), TRUE);
    g_signal_emit_by_name(replace, "clicked");
    require(status_is("Replaced match."), "GTK could not replace one match");
    require(gtk_widget_activate_action(view, "text.undo", nullptr), "GTK could not undo a single replacement");
    check_text(editor, source);
    require(selected() == folded, "Undo did not restore the original matched selection");

    g_signal_emit_by_name(replace_all, "clicked");
    await_find([&] { return status_is("Replaced 2 matches."); }, "GTK did not replace both matches");
    check_text(editor, changed);
    require(gtk_widget_activate_action(view, "text.undo", nullptr), "GTK could not undo Replace All");
    check_text(editor, source);
    require(selected() == folded, "Undo of Replace All did not restore selection");
    require(gtk_widget_activate_action(view, "text.redo", nullptr), "GTK could not redo Replace All");
    check_text(editor, changed);

    gtk_editable_set_text(query, replacement.c_str());
    g_signal_emit_by_name(replace_all, "clicked");
    require(gtk_widget_activate_action(view, "text.undo", nullptr), "Could not change source during a GTK search");
    await_find([&] { return status_is("Source or selection changed. Find again."); }, "GTK accepted a stale batch");
    check_text(editor, source);

    gtk_editable_set_text(query, "aa");
    gtk_editable_set_text(text, "!");
    require(editor_reveal(editor, hick_editor_utf16_length(editor_snapshot(editor))), "Could not reach the overlapping tail");
    g_signal_emit_by_name(previous, "clicked");
    await_find([&] { return selected() == "aa"; }, "Previous missed the overlapping tail");
    g_signal_emit_by_name(replace, "clicked");
    check_text(editor, source.substr(0, source.size() - 4) + "!\r\n");
    g_signal_emit_by_name(find_button(panel, "×"), "clicked");
    await_find([&] { return !gtk_widget_get_visible(panel) && gtk_root_get_focus(GTK_ROOT(window)) == view; },
        "Closing Find did not return focus to the native editor");

    const std::string dense(10'001, 'a');
    auto *dense_editor = mount_widget(window, create_editor(dense));
    editor_open_find(dense_editor);
    panel = find_widget(dense_editor, "source-find-panel");
    gtk_editable_set_text(GTK_EDITABLE(find_widget(panel, "source-find-query")), "a");
    status = GTK_LABEL(find_widget(panel, "source-find-status"));
    g_signal_emit_by_name(find_button(panel, "Replace all"), "clicked");
    await_find([&] { return std::string_view(gtk_label_get_text(status)).starts_with("Too many"); },
        "GTK did not refuse a batch above the match limit");
    check_text(dense_editor, dense);
    std::cout << "GTK searched " << source.size()
        << " bytes, restored exact source and selection with one Undo, and rejected stale and excessive batches\n";
}

#ifdef HICK_EDITOR_GTK_COLLABORATION
void check_replica_find(GtkWindow *window) {
    auto *other = GTK_WINDOW(gtk_window_new());
    gtk_window_set_default_size(other, 680, 400);
    auto *local = mount_widget(window, create_collaborative_editor(81));
    auto *peer = mount_widget(other, create_collaborative_editor(82));
    const std::string seed_text = "mark mid mark";
    const std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)> seed(
        hick_editor_replica_open(83), hick_editor_replica_close);
    const std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)> empty(
        hick_editor_replica_snapshot(seed.get()), hick_editor_release);
    const std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)> seeded(
        hick_editor_replica_replace(seed.get(), empty.get(), 0, 0,
            reinterpret_cast<const uint8_t *>(seed_text.data()), seed_text.size()), hick_editor_blob_close);
    require(bool(seeded), "Could not create the seed for GTK Replace All");
    const std::span<const uint8_t> seed_packet(hick_editor_blob_data(seeded.get()), hick_editor_blob_len(seeded.get()));
    require(editor_apply_update(local, seed_packet) == ReplicaUpdate::Applied &&
        editor_apply_update(peer, seed_packet) == ReplicaUpdate::Applied, "Could not seed both GTK replicas");
    std::vector<std::vector<uint8_t>> local_packets, peer_packets;
    require(editor_on_local_update(local, [&](auto packet) { local_packets.push_back(std::move(packet)); }) &&
        editor_on_local_update(peer, [&](auto packet) { peer_packets.push_back(std::move(packet)); }),
        "Could not watch GTK search transactions");
    editor_open_find(local);
    auto *panel = find_widget(local, "source-find-panel");
    gtk_editable_set_text(GTK_EDITABLE(find_widget(panel, "source-find-query")), "mark");
    gtk_editable_set_text(GTK_EDITABLE(find_widget(panel, "source-find-replacement")), "\uFEFFé");
    g_signal_emit_by_name(find_button(panel, "Replace all"), "clicked");
    await_find([&] { return local_packets.size() == 1; }, "GTK Replace All did not emit one packet");
    require(editor_apply_update(peer, local_packets[0]) == ReplicaUpdate::Applied, "Peer rejected GTK Replace All");
    check_text(peer, "\uFEFFé mid \uFEFFé");
    require(editor_reveal(peer, 4), "Could not place the peer edit between matches");
    g_signal_emit_by_name(editor_text_view(peer), "insert-at-cursor", "!");
    await_find([&] { return peer_packets.size() == 1; }, "GTK peer did not emit its edit");
    require(editor_apply_update(local, peer_packets[0]) == ReplicaUpdate::Applied, "GTK search pane refused the peer edit");
    const auto replay = [&](const char *action, size_t packets, const char *expected) {
        require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(local)), action, nullptr),
            "GTK could not replay the batch in its native view");
        await_find([&] { return local_packets.size() == packets; }, "GTK history did not emit one packet");
        require(editor_apply_update(peer, local_packets.back()) == ReplicaUpdate::Applied,
            "Peer refused a GTK history packet");
        check_text(peer, expected);
        check_text(local, expected);
    };
    replay("text.undo", 2, "mark m!id mark");
    replay("text.redo", 3, "\uFEFFé m!id \uFEFFé");
    require(editor_on_local_update(local, {}) && editor_on_local_update(peer, {}),
        "Could not close the GTK test subscriptions");
    gtk_window_destroy(other);
    std::cout << "Two GTK replicas preserved a peer edit across one-step Replace All, Undo and Redo\n";
}
#endif

void check_code_wrap(GtkWindow *window) {
    std::string prefix = "/*\r\n";
    for (int row = 0; row < 36'000; ++row)
        prefix += "quoted, text.\r\n";
    std::string marker;
    for (int piece = 0; piece < 18; ++piece)
        marker += "alpha, beta ";
    marker += "🐝tail";
    const auto source = prefix + marker + "\r\n*/\r\n" + marker;
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *buffer = gtk_text_view_get_buffer(view);
    const auto wrapped = [&](bool protected_row) {
        GtkTextIter start, inside_first, inside_end, outside_first, outside_end;
        gtk_text_buffer_get_start_iter(buffer, &start);
        if (!gtk_text_iter_forward_search(&start, marker.c_str(), GTK_TEXT_SEARCH_TEXT_ONLY,
                                          &inside_first, &inside_end, nullptr) ||
            !gtk_text_iter_forward_search(&inside_end, marker.c_str(), GTK_TEXT_SEARCH_TEXT_ONLY,
                                          &outside_first, &outside_end, nullptr))
            return false;
        const auto split = [&](GtkTextIter a, GtkTextIter b) {
            gtk_text_iter_backward_char(&b);
            GdkRectangle first, last;
            gtk_text_view_get_iter_location(view, &a, &first);
            gtk_text_view_get_iter_location(view, &b, &last);
            return first.y != last.y;
        };
        auto *tags = gtk_text_iter_get_tags(&inside_first);
        const bool indexed = tags != nullptr;
        g_slist_free(tags);
        return indexed && split(outside_first, outside_end) && (split(inside_first, inside_end) != protected_row);
    };
    const auto await_layout = [&](bool protected_row) {
        const auto deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
        while (g_get_monotonic_time() < deadline) {
            if (wrapped(protected_row))
                return;
            if (!g_main_context_iteration(nullptr, FALSE))
                g_usleep(1000);
        }
        require(false, "GTK did not protect the multiline lexical run");
    };
    editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    require(editor_reveal(editor, prefix.size() + 5), "Could not reveal the tail of the multiline comment");
    settle_viewport();
    editor_set_code_wrap(editor, true);
    await_layout(true);
    check_text(editor, source);
    require(editor_reveal(editor, 0), "Could not reveal the comment opener");
    GtkTextIter first, end;
    gtk_text_buffer_get_iter_at_offset(buffer, &first, 0);
    gtk_text_buffer_get_iter_at_offset(buffer, &end, 2);
    gtk_text_buffer_select_range(buffer, &end, &first);
    gtk_text_buffer_begin_user_action(buffer);
    require(gtk_text_buffer_delete_selection(buffer, TRUE, TRUE), "Could not delete the original opener");
    g_signal_emit_by_name(view, "insert-at-cursor", "ok");
    gtk_text_buffer_end_user_action(buffer);
    require(editor_reveal(editor, prefix.size() + 5), "Could not return to the edited code");
    await_layout(false);
    check_text(editor, "ok" + source.substr(2));
    std::cout << "GTK kept multiline code runs intact with native wrapping and exact CRLF across a distant edit\n";
}

</gtkhost:copy>

## Compare actual pointer gestures and native hover

The text-action replay does not prove mouse delivery. Use `--pointer-only
NEW_DIRECTORY` on an owned X11 display to compare stock GtkTextView with the
embedded editor. A shared reference container gives both text views the same
allocation; GTK still supplies the stock control's input and rendering behavior.
External X11 motion/button events drive hover, click, forward/backward drag,
wrapped drag and Shift-click. The separate `--pointer-word-only NEW_DIRECTORY`
profile additionally requires double-click word selection and refuses when the
stock control fails that baseline. Observe the native
surface's I-beam cursor and count server-backed events reaching the view.
Viewport PNGs contain native text/selection/caret rendering, not the OS cursor
bitmap; cursor identity is retained separately.
Keep GTK's main loop live while the external dispatcher runs, including inside
a click command's press/release sequence. Preliminary synchronous and
asynchronous trials both failed the stock word-selection assertion. Short
spacing between the two presses alone did not establish an independent gesture. Retain the native double-click interval
and raw button timestamps alongside the strict optional assertion. A
bounded asynchronous wait reaps the child before its stack callback data expires.
Before the independent word gesture, let the preceding click sequence expire
using GTK's configured timeout. Without that boundary this host reports two
single clicks after the earlier gesture at another position; the word assertion
must remain strict. Keep the timeout bounded so unusual settings refuse rather
than holding this focused witness open indefinitely.
Do not use `mousemove --sync`: xdotool waits for a motion that never arrives
when a requested position already matches the pointer. Drain GTK after dispatch.

Use Unicode, bidi text and authored CRLF. Independently walk authored UTF-8 to
map native scalar offsets into source UTF-16, including the second-line word
past a CRLF and supplementary character. The source must remain byte-exact
through every pointer gesture. Compare directed ranges, geometry and viewport
pixels with stock, while retaining all screenshots and observable state.
These are native-wrap X11 checks, not rich-preview, touch, Wayland or giant-window
selection acceptance. Remove the observer controller before its stack data dies.

Large pointer fixtures share an independently built authored UTF-8/UTF-16 and
native-scalar index. Accept only valid paired CRLF fixtures, reject surrogate or
half-CRLF selection endpoints, and compare stock clipboard bytes with the
fixture's displayed bytes while retaining Hickory's authored endings. This oracle
does not call the production projection or Rust source-position conversion.

The shared fixture index also accepts explicitly declared soft-ending source
offsets. Only those CRLF pairs become one displayed space; other endings stay
native newlines. Keep a separate native UTF-8 byte index so stock clipboard and
mounted-text expectations come from that independently projected display. Hickory
clipboard expectations still use authored bytes. The index does not ask the
editor which endings to fold or derive its expected source ranges from the host.

<gtkhost:copy id="editor-gtk-pointer-replay">
struct PointerText {
    std::string source, display;
    std::vector<size_t> bytes{0}, native_source{0}, native_bytes{0}, folded;
    explicit PointerText(std::string authored, std::vector<size_t> soft = {})
        : source(std::move(authored)), folded(std::move(soft)) {
        require(source.find('\0') == std::string::npos && g_utf8_validate(source.data(), source.size(), nullptr),
            "Pointer fixtures require valid UTF-8 without NUL");
        display.reserve(source.size());
        size_t units = 0;
        bool join = false;
        for (const char *at = source.c_str(); *at;) {
            const auto scalar = g_utf8_get_char(at);
            const auto *next = g_utf8_next_char(at);
            if (scalar > 0xffff) bytes.push_back(SIZE_MAX);
            units += scalar > 0xffff ? 2 : 1;
            bytes.push_back(size_t(next - source.c_str()));
            if (scalar == '\r') {
                require(*next == '\n', "Pointer fixtures require paired authored CRLF");
                join = std::binary_search(folded.begin(), folded.end(), units - 1);
            } else {
                if (scalar == '\n' && join) display += ' ';
                else display.append(at, next - at);
                join = false;
                native_source.push_back(units);
                native_bytes.push_back(display.size());
            }
            at = next;
        }
    }
    std::string selected_bytes(SourceSelection selected, bool stock = false) const {
        const auto [a, c] = std::minmax(selected.anchor, selected.caret);
        require(c < bytes.size() && bytes[a] != SIZE_MAX && bytes[c] != SIZE_MAX
            && std::binary_search(native_source.begin(), native_source.end(), a)
            && std::binary_search(native_source.begin(), native_source.end(), c),
            "Pointer source range split a scalar or CRLF");
        if (stock) {
            const auto first = std::lower_bound(native_source.begin(), native_source.end(), a) - native_source.begin();
            const auto last = std::lower_bound(native_source.begin(), native_source.end(), c) - native_source.begin();
            return display.substr(native_bytes[first], native_bytes[last] - native_bytes[first]);
        }
        return source.substr(bytes[a], bytes[c] - bytes[a]);
    }
};

#ifdef GDK_WINDOWING_X11
void dispatch_pointer(std::vector<std::string> arguments, std::function<void()> observe = {}, int seconds = 5) {
    arguments.insert(arguments.begin(), "xdotool");
    std::vector<char *> argv;
    for (auto &argument : arguments) argv.push_back(argument.data());
    argv.push_back(nullptr);
    const std::unique_ptr<GSubprocess, decltype(&g_object_unref)> process(
        g_subprocess_newv(const_cast<const gchar * const *>(argv.data()), G_SUBPROCESS_FLAGS_NONE, nullptr), g_object_unref);
    require(bool(process), "Could not launch X11 pointer dispatch");
    struct Completion { bool done = false, waited = false; } completion;
    g_subprocess_wait_async(process.get(), nullptr, +[](GObject *object, GAsyncResult *result, gpointer data) {
        auto &completion = *static_cast<Completion *>(data);
        completion.waited = g_subprocess_wait_finish(G_SUBPROCESS(object), result, nullptr);
        completion.done = true;
    }, &completion);
    const auto deadline = g_get_monotonic_time() + seconds * G_TIME_SPAN_SECOND;
    bool timed_out = false;
    std::exception_ptr observer_error;
    while (!completion.done) {
        if (!timed_out && g_get_monotonic_time() >= deadline) {
            timed_out = true; g_subprocess_force_exit(process.get());
        }
        while (g_main_context_iteration(nullptr, FALSE)) {}
        if (observe && !observer_error) {
            try { observe(); }
            catch (...) { observer_error = std::current_exception(); g_subprocess_force_exit(process.get()); }
        }
        if (!completion.done) g_usleep(1000);
    }
    if (observer_error) std::rethrow_exception(observer_error);
    require(!timed_out && completion.waited && g_subprocess_get_successful(process.get()), "X11 pointer dispatch failed");
    settle_viewport();
}
#endif

void check_pointer_parity(GtkWindow *window, const std::filesystem::path &directory, bool include_word) {
#ifdef GDK_WINDOWING_X11
    require(GDK_IS_X11_DISPLAY(gdk_display_get_default()), "Run GTK pointer parity on an owned X11 display");
    std::string source = "one café 🐝 e\u0301 abc אבג ";
    for (int word = 0; word < 90; ++word) source += "wrap ";
    source += "\r\nsecond line\r\n";
    auto display = source;
    for (size_t at = 0; (at = display.find("\r\n", at)) != std::string::npos;) display.erase(at, 1);
    // Native GTK offsets count scalars and one displayed newline. Independently
    // walk the authored UTF-8 to verify the host's UTF-16/CRLF source mapping.
    const auto source_offset = [&](int scalar) {
        auto *at = source.c_str(); size_t units = 0;
        for (int index = 0; index < scalar; ++index) {
            require(*at, "Pointer selection exceeded authored text");
            if (at[0] == '\r' && at[1] == '\n') { at += 2; units += 2; }
            else { units += g_utf8_get_char(at) > 0xffff ? 2 : 1; at = g_utf8_next_char(at); }
        }
        return units;
    };
    struct State {
        std::string text, cursor;
        int anchor, caret, x, y, width, height;
        std::vector<uint8_t> pixels;
    };
    const auto replay = [&](GtkTextView *view, GtkWidget *editor, const char *profile) {
        auto *buffer = gtk_text_view_get_buffer(view);
        gint double_click_time = 0;
        g_object_get(gtk_settings_get_default(), "gtk-double-click-time", &double_click_time, nullptr);
        require(double_click_time > 0 && double_click_time <= 2000, "Native double click interval is outside the focused witness wait bound");
        auto *surface = gtk_native_get_surface(GTK_NATIVE(window));
        auto *pointer = gdk_seat_get_pointer(gdk_display_get_default_seat(gdk_surface_get_display(surface)));
        require(pointer, "The GTK pointer replay has no native pointer device");
        const auto xid = std::to_string(gdk_x11_surface_get_xid(surface));
        struct Counts { int motion = 0, press = 0; std::string buttons; } counts;
        auto *controller = gtk_event_controller_legacy_new();
        gtk_event_controller_set_propagation_phase(controller, GTK_PHASE_CAPTURE);
        g_signal_connect(controller, "event", G_CALLBACK(+[](GtkEventControllerLegacy *, GdkEvent *event, gpointer data) -> gboolean {
            auto &counts = *static_cast<Counts *>(data);
            if (gdk_event_get_surface(event)) {
                if (gdk_event_get_event_type(event) == GDK_MOTION_NOTIFY) ++counts.motion;
                if (gdk_event_get_event_type(event) == GDK_BUTTON_PRESS) ++counts.press;
                if (gdk_event_get_event_type(event) == GDK_BUTTON_PRESS || gdk_event_get_event_type(event) == GDK_BUTTON_RELEASE)
                    counts.buttons += std::to_string(int(gdk_event_get_event_type(event))) + ":" + std::to_string(gdk_event_get_time(event)) + ",";
            }
            return FALSE;
        }), &counts);
        gtk_widget_add_controller(GTK_WIDGET(view), controller);
        const auto remove = [view](GtkEventController *controller) { gtk_widget_remove_controller(GTK_WIDGET(view), controller); };
        const std::unique_ptr<GtkEventController, decltype(remove)> observation(controller, remove);
        const auto send = [&](std::vector<std::string> arguments) { dispatch_pointer(std::move(arguments)); };
        const auto move = [&](int scalar) {
            GtkTextIter iter; GdkRectangle cursor;
            gtk_text_buffer_get_iter_at_offset(buffer, &iter, scalar);
            gtk_text_view_get_cursor_locations(view, &iter, &cursor, nullptr);
            int x, y;
            gtk_text_view_buffer_to_window_coords(view, GTK_TEXT_WINDOW_WIDGET, cursor.x, cursor.y + cursor.height / 2, &x, &y);
            const graphene_point_t zero{0, 0}; graphene_point_t origin;
            require(gtk_widget_compute_point(GTK_WIDGET(view), GTK_WIDGET(window), &zero, &origin), "Could not map the GTK pointer target");
            send({"mousemove", "--window", xid, std::to_string(int(origin.x) + x), std::to_string(int(origin.y) + y)});
        };
        const auto click = [&](int scalar) { move(scalar); send({"click", "1"}); finish_native_gesture(GTK_WIDGET(view)); };
        std::vector<State> states;
        const auto capture = [&](const char *label) {
            settle_viewport();
            GtkTextIter first, last, anchor, caret; GdkRectangle location, visible;
            gtk_text_buffer_get_bounds(buffer, &first, &last);
            gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
            gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
            const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_buffer_get_text(buffer, &first, &last, TRUE), g_free);
            auto *cursor = gdk_surface_get_device_cursor(surface, pointer);
            if (!cursor) cursor = gdk_surface_get_cursor(surface);
            const auto *name = cursor ? gdk_cursor_get_name(cursor) : nullptr;
            gtk_text_view_get_cursor_locations(view, &caret, &location, nullptr);
            gtk_text_view_get_visible_rect(view, &visible);
            const auto stem = std::string(profile) + "-" + label;
            State state{text.get(), name ? name : "<default>", gtk_text_iter_get_offset(&anchor), gtk_text_iter_get_offset(&caret),
                location.x - visible.x, location.y - visible.y, visible.width, visible.height,
                capture_text_view(window, view, directory / (stem + ".png"))};
            require(state.text == display, "Pointer input changed native text");
            require(state.cursor == "text", "Native text hover did not expose an I-beam cursor");
            if (editor) {
                check_text(editor, source);
                const auto selected = editor_source_selection(editor);
                require(selected && selected->anchor == source_offset(state.anchor) && selected->caret == source_offset(state.caret),
                    "Pointer selection did not map to exact authored UTF-16 positions");
            }
            const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
            g_key_file_set_string(receipt.get(), "pointer", "nativeText", state.text.c_str());
            g_key_file_set_string(receipt.get(), "pointer", "cursor", state.cursor.c_str());
            g_key_file_set_integer(receipt.get(), "pointer", "anchorScalars", state.anchor);
            g_key_file_set_integer(receipt.get(), "pointer", "caretScalars", state.caret);
            g_key_file_set_int64(receipt.get(), "pointer", "expectedSourceAnchorUtf16", source_offset(state.anchor));
            g_key_file_set_int64(receipt.get(), "pointer", "expectedSourceCaretUtf16", source_offset(state.caret));
            g_key_file_set_integer(receipt.get(), "pointer", "doubleClickTimeMs", double_click_time);
            g_key_file_set_integer(receipt.get(), "pointer", "nativeMotionEvents", counts.motion);
            g_key_file_set_integer(receipt.get(), "pointer", "nativeButtonPresses", counts.press);
            g_key_file_set_string(receipt.get(), "pointer", "buttonTimeline", counts.buttons.c_str());
            require(g_key_file_save_to_file(receipt.get(), (directory / (stem + ".ini")).c_str(), nullptr), "Could not retain native pointer state");
            states.push_back(std::move(state));
        };
        send({"windowfocus", "--sync", xid});
        click(0); // Normalize the stock buffer's initial insertion mark through real input.
        move(5); capture("hover");
        click(5); capture("click");
        const auto drag = [&](int from, int to, const char *name) {
            click(0); move(from); send({"mousedown", "1"}); move(to); send({"mouseup", "1"});
            finish_native_gesture(GTK_WIDGET(view)); capture(name);
        };
        drag(4, 8, "forward");
        require(states.back().anchor == 4 && states.back().caret == 8, "Forward pointer drag missed cafe");
        drag(8, 4, "backward");
        require(states.back().anchor == 8 && states.back().caret == 4, "Backward pointer drag lost its direction");
        GtkTextIter head, continuation; GdkRectangle a, b;
        gtk_text_buffer_get_iter_at_offset(buffer, &head, 4); gtk_text_buffer_get_iter_at_offset(buffer, &continuation, 82);
        gtk_text_view_get_cursor_locations(view, &head, &a, nullptr); gtk_text_view_get_cursor_locations(view, &continuation, &b, nullptr);
        require(b.y > a.y, "The pointer fixture did not cross a visual wrap");
        drag(4, 82, "wrapped");
        move(0); send({"keydown", "Shift_L"}); send({"click", "1"}); send({"keyup", "Shift_L"});
        finish_native_gesture(GTK_WIDGET(view)); capture("shift");
        if (include_word) {
            const auto second = int(g_utf8_pointer_to_offset(display.c_str(), display.c_str() + display.find("second")));
            move(second + 2);
            // End the earlier gesture before testing an independent double click.
            const auto next_gesture = g_get_monotonic_time() + (double_click_time + 20) * G_TIME_SPAN_MILLISECOND;
            while (g_get_monotonic_time() < next_gesture) {
                while (g_main_context_iteration(nullptr, FALSE)) {}
                g_usleep(1000);
            }
            // The main loop stays live throughout the external two-click sequence.
            send({"mousedown", "1", "sleep", "0.05", "mouseup", "1", "sleep", "0.10",
                "mousedown", "1", "sleep", "0.05", "mouseup", "1", "sleep", "0.10"});
            finish_native_gesture(GTK_WIDGET(view)); capture("word");
            require(std::min(states.back().anchor, states.back().caret) == second && std::max(states.back().anchor, states.back().caret) == second + 6,
                "Double click did not select the second-line word");
        }
        require(counts.motion > 0 && counts.press >= 7, "Native pointer events did not reach the GTK view");
        return states;
    };
    auto *stock = mount_stock_view(window, display, GTK_WRAP_WORD_CHAR);
    const auto baseline = replay(stock, nullptr, "stock");
    auto *editor = mount(window, source); editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    const auto embedded = replay(editor_text_view(editor), editor, "rust");
    require(baseline.size() == embedded.size(), "GTK pointer state count differed");
    for (size_t at = 0; at < baseline.size(); ++at) {
        const auto &a = baseline[at], &b = embedded[at];
        require(a.text == b.text && a.anchor == b.anchor && a.caret == b.caret && a.cursor == b.cursor,
            "GTK stock/embedded pointer text, direction or hover cursor differed");
        require(a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height && a.pixels == b.pixels,
            "GTK stock/embedded pointer geometry or pixels differed");
    }
    std::cout << "Matched " << baseline.size() << " real GTK X11 pointer/hover states with exact CRLF source mapping and native pixels\n";
#else
    throw std::runtime_error("The real pointer witness requires GTK's X11 backend");
#endif
}

</gtkhost:copy>

## Keep a held drag anchored across source slices

The small stock comparison never remounts text. `--pointer-window-only
NEW_DIRECTORY` uses an oversized unwrapped Unicode row and actual repeated X11
motion while holding the primary button. A stationary pointer only moves stock
GTK toward its current caret; repeated motion exercises continued selection.
Place the owned window inside the private display so negative window-relative
coordinates remain on screen. Run both stock and Hickory forward, then start a
fresh backward drag in the panned viewport and return to the source head. Sample directed source selection,
mounted boundaries and native marks throughout, retaining CSV and native PNGs.
Both directions must keep their original source anchor; Hickory must cross a
bounded slice and clip its visible highlight to the full source range.

This fixture checks behavior rather than equal scrolling speed: stock shapes the
whole row and Hickory mounts a bounded window, so elapsed dispatch can end at
different source carets. Each final selected range is checked independently by
Copy against an authored UTF-16-to-byte index. Real Ctrl+C/Ctrl+X/Ctrl+Z input
then proves that the final parked range edits the intended source and restores
exact bytes. Finish GTK's native selection-release delivery before starting Undo;
immediate same-turn action calls can reproduce stock's recorded PRIMARY race.
The source includes an emoji, combining mark and CRLF; reject a surrogate-interior
endpoint. This is X11 mouse/native-wrap coverage, not touch or Wayland acceptance.
The dispatcher keeps GTK live, bounds the child lifetime and drains its completion
before propagating an observer assertion failure.

After the gestures and Cut/Undo, pan both views to source UTF-16 1000 and require
the same first visible source glyph with unchanged selection and bytes. Retain
native context rounding flags, viewport sizes and glyph/caret geometry alongside
the PNG. This removes elapsed drag speed from the rendering comparison.
`--pointer-window-rounded-only NEW_DIRECTORY` configures both native Pango text
contexts to round glyph positions and requires exact RGBA in the common viewport
region. The ordinary profile retains native defaults. A zero-rise tag invalidates
layout equally in both cases; neither configuration inserts or replaces source.
The application host does not change GTK's font policy. Fractional glyph advances
can give a bounded paragraph a different subpixel phase after its earlier prefix
is unmounted, even at the same visible source glyph. The full text view and the
bounded view also have different heights because of Hickory's source scrollbar;
the rounded comparison does not claim identical scrollbar or whole-widget pixels.

<gtkhost:copy id="editor-gtk-pointer-window-replay">
void check_pointer_windows(GtkWindow *window, const std::filesystem::path &directory, bool rounded = false) {
#ifdef GDK_WINDOWING_X11
    require(GDK_IS_X11_DISPLAY(gdk_display_get_default()), "Run pointer-window replay on an owned X11 display");
    std::string source = "café 🐝 e\u0301 ";
    for (int i = 0; i < 5000; ++i) source += "0123456789 ";
    source += "\r\n";
    const PointerText fixture(source);
    const auto &display = fixture.display;
    const auto &bytes = fixture.bytes;
    const auto &native_source = fixture.native_source;
    const auto units = native_source.back();
    const auto selected_bytes = [&](SourceSelection selected) { return fixture.selected_bytes(selected); };
    std::vector<uint8_t> stock_reading_pixels;
    int stock_reading_width = 0, stock_reading_height = 0;
    const auto replay = [&](GtkTextView *view, GtkWidget *editor, const char *profile) {
        auto *buffer = gtk_text_view_get_buffer(view);
        if (rounded) {
            pango_context_set_round_glyph_positions(gtk_text_view_get_ltr_context(view), TRUE);
            pango_context_set_round_glyph_positions(gtk_text_view_get_rtl_context(view), TRUE);
        }
        // Invalidate native layout equally in both profiles without changing text or font.
        GtkTextIter first, last; gtk_text_buffer_get_bounds(buffer, &first, &last);
        auto *refresh = gtk_text_buffer_create_tag(buffer, nullptr, "rise", 0, nullptr);
        gtk_text_buffer_apply_tag(buffer, refresh, &first, &last);
        settle_viewport();
        const auto xid = std::to_string(gdk_x11_surface_get_xid(gtk_native_get_surface(GTK_NATIVE(window))));
        const auto width = gtk_widget_get_width(GTK_WIDGET(view));
        // Leave physical display space on both sides for native edge dragging.
        dispatch_pointer({"windowmove", xid, "200", "120"});
        const auto selected = [&] {
            if (editor) {
                const auto range = editor_source_selection(editor);
                require(bool(range), "Source selection unavailable outside native dispatch");
                return *range;
            }
            GtkTextIter a, c;
            gtk_text_buffer_get_iter_at_mark(buffer, &a, gtk_text_buffer_get_selection_bound(buffer));
            gtk_text_buffer_get_iter_at_mark(buffer, &c, gtk_text_buffer_get_insert(buffer));
            return SourceSelection{native_source.at(gtk_text_iter_get_offset(&a)), native_source.at(gtk_text_iter_get_offset(&c))};
        };
        for (bool backward : {false, true}) {
            const auto stem = std::string(profile) + (backward ? "-backward" : "-forward");
            dispatch_pointer({"windowfocus", "--sync", xid, "mousemove", "--window", xid,
                std::to_string(backward ? width - 16 : 0), "8", "click", "1", "sleep", "0.5", "mousedown", "1", "sleep", "0.08"});
            const auto start = selected();
            require(start.anchor == start.caret && (backward ? start.anchor > 512 : start.anchor == 0),
                "Pointer-window gesture did not start at an independent source caret");
            const auto initial_head = editor ? editor_source_offset(editor, 0).value() : 0;
            GtkTextIter end; gtk_text_buffer_get_end_iter(buffer, &end);
            const auto initial_tail = editor ? editor_source_offset(editor, gtk_text_iter_get_offset(&end)).value() : units;
            size_t maximum = start.caret, minimum = start.caret, maximum_head = initial_head, minimum_head = initial_head;
            std::ofstream csv(directory / (stem + ".csv"));
            require(bool(csv), "Could not retain pointer-window samples");
            csv << "us,sourceAnchor,sourceCaret,sliceHead,sliceTail,nativeAnchor,nativeCaret\n";
            const auto began = g_get_monotonic_time();
            auto next_sample = began;
            const auto observe = [&] {
                const auto now = g_get_monotonic_time();
                if (now < next_sample) return;
                next_sample = now + 20 * G_TIME_SPAN_MILLISECOND;
                const auto range = selected();
                require(range.anchor == start.anchor, "Held pointer drag lost its source anchor across a rebase");
                maximum = std::max(maximum, range.caret); minimum = std::min(minimum, range.caret);
                GtkTextIter a, c, end;
                gtk_text_buffer_get_iter_at_mark(buffer, &a, gtk_text_buffer_get_selection_bound(buffer));
                gtk_text_buffer_get_iter_at_mark(buffer, &c, gtk_text_buffer_get_insert(buffer));
                gtk_text_buffer_get_end_iter(buffer, &end);
                const auto head = editor ? editor_source_offset(editor, 0).value() : 0;
                const auto tail = editor ? editor_source_offset(editor, gtk_text_iter_get_offset(&end)).value() : units;
                maximum_head = std::max(maximum_head, head); minimum_head = std::min(minimum_head, head);
                if (editor) {
                    require(editor_source_offset(editor, gtk_text_iter_get_offset(&a)).value() == std::clamp(range.anchor, head, tail)
                        && editor_source_offset(editor, gtk_text_iter_get_offset(&c)).value() == range.caret,
                        "Native pointer highlight does not clip the full directed source range");
                }
                csv << now - began << ',' << range.anchor << ',' << range.caret << ',' << head << ',' << tail << ','
                    << gtk_text_iter_get_offset(&a) << ',' << gtk_text_iter_get_offset(&c) << '\n';
            };
            std::vector<std::string> motion;
            for (int step = 0; step < (backward ? 120 : 80); ++step) {
                const auto batch = std::vector<std::string>{"mousemove", "--window", xid, "--",
                    std::to_string((backward ? -100 : width + 100) + step % 2), "8", "sleep", "0.05"};
                motion.insert(motion.end(), batch.begin(), batch.end());
            }
            motion.insert(motion.end(), {"mouseup", "1", "sleep", "0.2"});
            dispatch_pointer(std::move(motion), observe, 8);
            observe();
            const auto final = selected();
            require(final.anchor == start.anchor && (backward ? final.caret == 0 : maximum > 768),
                "Native pointer motion did not extend the directed source selection");
            if (editor) {
                require(backward ? minimum_head < initial_head : maximum_head > initial_head && maximum > initial_tail,
                    "Held pointer did not cross a mounted source boundary");
                check_text(editor, source);
            }
            capture_text_view(window, view, directory / (stem + ".png"));
            dispatch_pointer({"key", "ctrl+c"});
            require(clipboard_text(GTK_WIDGET(view)) == selected_bytes(final), "Pointer Copy used a clipped native range");
            if (editor && backward) {
                auto removed = source;
                const auto [a, c] = std::minmax(final.anchor, final.caret);
                removed.erase(bytes[a], bytes[c] - bytes[a]);
                dispatch_pointer({"key", "ctrl+x"});
                finish_native_gesture(GTK_WIDGET(view));
                check_text(editor, removed);
                require(clipboard_text(GTK_WIDGET(view)) == selected_bytes(final), "Pointer Cut copied a clipped native range");
                dispatch_pointer({"key", "ctrl+z"});
                finish_native_gesture(GTK_WIDGET(view));
                check_text(editor, source);
                const auto restored = editor_source_selection(editor);
                require(restored && restored->anchor == final.anchor && restored->caret == final.caret,
                    "Undo did not restore the full directed pointer selection");
                settle_viewport();
                capture_text_view(window, view, directory / (stem + "-undo.png"));
            }
        }
        // Compare a fixed source origin after input; elapsed drag speed is not this oracle.
        const auto before_pan = selected();
        if (editor) {
            gtk_adjustment_set_value(editor_source_columns(editor), 1000);
        } else {
            const auto scalar = std::lower_bound(native_source.begin(), native_source.end(), size_t(1000));
            GtkTextIter origin; GdkRectangle glyph;
            gtk_text_buffer_get_iter_at_offset(buffer, &origin, int(scalar - native_source.begin()));
            gtk_text_view_get_iter_location(view, &origin, &glyph);
            gtk_adjustment_set_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)), glyph.x);
        }
        finish_native_gesture(GTK_WIDGET(view));
        settle_viewport();
        require(selected().anchor == before_pan.anchor && selected().caret == before_pan.caret,
            "Reading-origin comparison changed directed source selection");
        if (editor) check_text(editor, source);
        const auto pixels = capture_text_view(window, view, directory / (std::string(profile) + "-reading.png"));
        GdkRectangle visible, glyph, cursor; GtkTextIter first_reading, caret;
        gtk_text_view_get_visible_rect(view, &visible);
        gtk_text_view_get_iter_at_location(view, &first_reading, visible.x, visible.y);
        gtk_text_view_get_iter_location(view, &first_reading, &glyph);
        gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
        gtk_text_view_get_cursor_locations(view, &caret, &cursor, nullptr);
        const auto reading = editor ? editor_source_offset(editor, gtk_text_iter_get_offset(&first_reading)).value()
            : native_source.at(gtk_text_iter_get_offset(&first_reading));
        require(reading == 1000, "Fixed reading origin did not reveal its requested source glyph");
        const bool ltr_round = pango_context_get_round_glyph_positions(gtk_text_view_get_ltr_context(view));
        const bool rtl_round = pango_context_get_round_glyph_positions(gtk_text_view_get_rtl_context(view));
        require(!rounded || (ltr_round && rtl_round), "Native context discarded rounded glyph positions");
        const auto height = gtk_widget_get_height(GTK_WIDGET(view));
        const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> state(g_key_file_new(), g_key_file_unref);
        g_key_file_set_integer(state.get(), "reading", "sourceUtf16", reading);
        g_key_file_set_double(state.get(), "reading", "nativeHorizontal", gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view))));
        g_key_file_set_integer(state.get(), "reading", "glyphInsetX", glyph.x - visible.x);
        g_key_file_set_integer(state.get(), "reading", "caretX", cursor.x - visible.x);
        g_key_file_set_integer(state.get(), "reading", "width", width);
        g_key_file_set_integer(state.get(), "reading", "height", height);
        g_key_file_set_boolean(state.get(), "reading", "ltrRoundGlyphs", ltr_round);
        g_key_file_set_boolean(state.get(), "reading", "rtlRoundGlyphs", rtl_round);
        require(g_key_file_save_to_file(state.get(), (directory / (std::string(profile) + "-reading.ini")).c_str(), nullptr),
            "Could not retain native reading geometry");
        if (!editor) {
            stock_reading_pixels = pixels; stock_reading_width = width; stock_reading_height = height;
        } else if (rounded) {
            require(width == stock_reading_width, "Rounded native reading viewport widths differ");
            const auto shared_bytes = size_t(width) * 4 * std::min(height, stock_reading_height);
            require(std::equal(pixels.begin(), pixels.begin() + shared_bytes, stock_reading_pixels.begin()),
                "Rounded native reading glyph pixels differ in the common viewport region");
        }
    };
    auto *stock = mount_stock_view(window, display, GTK_WRAP_NONE);
    replay(stock, nullptr, "stock");
    auto *editor = mount(window, source);
    replay(editor_text_view(editor), editor, "rust");
    std::cout << "Preserved real GTK forward/backward pointer anchors across source windows, Copy and Cut/Undo\n";
#else
    throw std::runtime_error("The pointer-window witness requires GTK's X11 backend");
#endif
}
</gtkhost:copy>

## Extend native vertical selection across row and partial-line windows

Use `--pointer-vertical-only NEW_DIRECTORY` on an owned X11 display. Compare
stock and Hickory using real repeated vertical motion in unwrapped rows, wrapped
rows, and one wrapped line longer than the mounted budget. The focused
`--pointer-wrapped-line-only NEW_DIRECTORY` selects just the partial-line case.
`--pointer-vertical-fast-only NEW_DIRECTORY` and
`--pointer-wrapped-line-fast-only NEW_DIRECTORY` request 10 ms motion intervals
with five times as many steps, keeping each directional motion period at four
or six seconds. Retain the requested interval and sent-step count separately
from delivered native marks: GTK/X11 may coalesce motion. The same source-direction,
byte, mapping and history assertions apply at both cadences.
Inset the native window so both outside-edge targets remain on the display.
Every fixture contains Unicode and authored CRLF; unique row/token labels let an
independent byte index identify the actual mounted source text.

A stable anchor alone is insufficient: a stale pixel adjustment can briefly
select the far tail of a replacement slice, then reverse when the viewport is
restored. Check direction at every native mark notification that exposes a valid
source selection, not only at sampled frames. Keep callback checks non-throwing;
assert their recorded result after native dispatch. Retain timed CSV samples,
source/mounted bounds and PNGs, and require the visible highlight to clip the
full directed source range. Validate native text and scalar/source mappings
against the fixture index independently of the production projection.

Finish each direction through real Ctrl+C; stock returns native LF while Hickory
returns authored CRLF. After returning Hickory to the head, exercise real
Cut/Undo and require exact bytes and the full directed range back. End native ownership
delivery between actions. Each view's final range is checked independently.
Native event coalescing and layout cost can produce different travel under the
same timed motion. The assertions cover directed source progress and native
mapping. Touch, Wayland, screen readers, giant-file latency and wrapping modes
outside the scoped profiles remain separate acceptance work.

The `--pointer-code-fast-only NEW_DIRECTORY` profile uses the same strict
source-direction and native mapping oracle with syntax-aware wrapping enabled.
Its 800 CRLF rows include Unicode and a quoted string that crosses a greedy
native line break. Before motion, require that stock GTK splits that string and
Hickory keeps it on one display row, then capture both. This proves the wrapping
policy is active rather than merely requested. The different row arrangement is
intentional; compare source anchors, direction, mounted bytes and Copy/Cut/Undo,
not identical scroll distance or pixels. The profile exposed an opposite-direction
endpoint during a source-window rebase in the earlier adapter.
The source-bound extent correction above addresses that regression; keep the
strict assertion and the earlier failure captures. Passing the stock reference
alone does not establish Hickory's behavior. This profile does not cover prose
projection, rich children, horizontal dragging or resizing during the gesture.

The `--pointer-prose-fast-only NEW_DIRECTORY` profile declares 240 two-line
paragraphs with Unicode and CRLF, folds the first ending of each paragraph, and
attaches that source-bound classification before input. GLib independently counts
each authored block's UTF-16 units for those declarations. Require the first
projected space to map over both CRLF units, and require a different native first
row break under balancing than in stock greedy layout. Retain initial geometry
and screenshots as proof that projection and balancing are active. Stock receives
the independently projected display, while Hickory receives authored bytes and
the declared classification. Their clipboard byte expectations remain distinct.

Use a narrow 150-pixel window and request motion 200 pixels outside each edge;
place its top at 300 on the owned 900-pixel display so both targets remain inside
the display. This travels beyond a mounted source window within the same four/six
second motion periods. The first 100-pixel-distance probe did not cross that
boundary and is not rebase evidence. Keep the same strict source-direction,
anchor, native-text and clipboard/history assertions with the fixture's declared
projection; byte-normalizing away the projection would conceal a mapping error.
Classification is already attached here: this is not evidence of parsing or
classification arriving during a held gesture, richer preview tools, touch,
Wayland or resize/font changes while dragging.

### Observe admission and application during a held gesture

`editor_set_prose_endings` admits matching metadata and queues projection. Its
true return is not a native-render completion receipt. Keep testing literal
mounted text until a declared ending actually becomes a projected space; the
native scalar/source mapping remains independently checkable in either state.
The first unpaused probe incorrectly expected immediate projected bytes and is
retained as a driver error, not a component failure.

For `--pointer-prose-late-only NEW_DIRECTORY`, start a worker after real native
marks have extended the forward drag. Deliver its result during a one-second
replay pause after 150 motions, with button 1 still held. Observe native motion
counts in a separate passive controller, so no new pointer input can explain a
selection change between admission and visible application. Query the surface's
pointer mask; the device modifier property did not establish button state in
the initial driver. The pause is part of the requested input sequence, not an
event discarded by the editor. Motion resumes afterward under the same strict
source-direction, mapping and clipboard/history assertions.

At application, require the exact directed source selection, native view/buffer
identity and captured source revision to survive. Prove the projected CRLF bounds
and compare actual rows of a complete paragraph with native greedy Pango rows at
the same width/font. Retain both row arrays, timing/admission/application phases,
button/motion evidence, and literal/arrival screenshots. Text application and a
rendered scene are separate phases too: observe a subsequent native after-paint,
then capture a non-empty cached scene. A pending paintable is not an accepted
screenshot. Retain a separate paint receipt; do not force a frame or block input
while waiting for it. Hold the observed native
objects alive and remove the passive controller before its stack owner expires;
the worker captures immutable source, never GTK objects. This is small-fixture
admission/application evidence, not a parsing-throughput benchmark or live IME.

The `--pointer-prose-continuous-only NEW_DIRECTORY` companion omits that pause
and admits the ready worker immediately. Require actual native motions between
admission and application. Those motions may legitimately advance the caret, so
preserve its anchor while retaining the replay's per-mark direction checks.
Record the pause request accurately in each progress receipt. Both profiles
still require the same source revision, mapping and later painted scene.

<gtkhost:copy id="editor-gtk-prose-arrival-replay">
class PointerProseArrival {
public:
    PointerProseArrival(GtkWindow *window, GtkTextView *view, GtkWidget *editor, const PointerText &fixture,
                        std::filesystem::path prefix, bool enabled, bool continuous)
        : window_(window), view_(view), editor_(editor), fixture_(fixture), prefix_(std::move(prefix)), enabled_(enabled && editor), continuous_(continuous) {
        if (!enabled_) return;
        buffer_ = gtk_text_view_get_buffer(view_);
        source_ = editor_capture_source(editor_);
        require(bool(source_), "Could not capture the source before deferred prose input");
        clock_ = gtk_widget_get_frame_clock(GTK_WIDGET(view_));
        require(clock_, "Deferred prose has no native frame clock");
        g_object_ref(view_); g_object_ref(buffer_); g_object_ref(clock_);
        paint_handler_ = g_signal_connect_after(clock_, "after-paint", G_CALLBACK(+[](GdkFrameClock *, gpointer data) {
            ++static_cast<PointerProseArrival *>(data)->paints_;
        }), this);
        motion_ = gtk_event_controller_legacy_new();
        gtk_event_controller_set_propagation_phase(motion_, GTK_PHASE_CAPTURE);
        g_signal_connect(motion_, "event", G_CALLBACK(+[](GtkEventControllerLegacy *, GdkEvent *event, gpointer data) -> gboolean {
            if (gdk_event_get_event_type(event) == GDK_MOTION_NOTIFY) {
                auto &arrival = *static_cast<PointerProseArrival *>(data);
                arrival.last_motion_ = g_get_monotonic_time(); ++arrival.motions_;
            }
            return FALSE;
        }), this);
        gtk_widget_add_controller(GTK_WIDGET(view_), motion_);
    }
    ~PointerProseArrival() {
        if (motion_) gtk_widget_remove_controller(GTK_WIDGET(view_), motion_);
        if (enabled_) {
            g_signal_handler_disconnect(clock_, paint_handler_);
            g_object_unref(clock_); g_object_unref(buffer_); g_object_unref(view_);
        }
    }
    PointerProseArrival(const PointerProseArrival &) = delete;
    bool ready() const { return !enabled_ || rendered_; }
    bool projected() const { return !enabled_ || applied_; }
    void capture_literal() const {
        if (!enabled_) return;
        GtkTextIter iter;
        gtk_text_buffer_get_iter_at_offset(buffer_, &iter, int(fixture_.folded.front()));
        require(gtk_text_iter_get_char(&iter) == '\n', "Deferred prose did not begin with readable literal source");
        check_text(editor_, fixture_.source);
        capture_text_view(window_, view_, prefix_.string() + "-literal.png");
    }
    void observe(gint64 now, gint64 began, size_t marks) {
        if (!enabled_) return;
        require(editor_text_view(editor_) == view_ && gtk_text_view_get_buffer(view_) == buffer_, "Deferred metadata replaced a native editor surface");
        if (applied_) { capture_after_paint(began); return; }
        if (now - began <= G_TIME_SPAN_SECOND) return;
        if (!started_) {
            require(marks > 0, "No native drag preceded the classification worker");
            started_ = now - began; launch_marks_ = marks;
            work_ = std::async(std::launch::async, [source = source_, starts = fixture_.folded] {
                return prepare_prose_endings(source, starts);
            });
        }
        if (!submitted_ && work_.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
            if (!ready_observed_) ready_observed_ = now - began;
            if (continuous_ || now - last_motion_ > 120 * G_TIME_SPAN_MILLISECOND) {
                require(button_held(), "Deferred prose missed the held native quiet interval");
                before_ = editor_source_selection(editor_);
                submission_motions_ = motions_;
                auto endings = work_.get();
                require(before_ && bool(endings) && editor_set_prose_endings(editor_, std::move(endings)),
                    "Could not admit worker metadata during a held gesture");
                submitted_ = now - began; submission_marks_ = marks;
            }
        }
        if (!submitted_) return;
        const auto head = editor_source_offset(editor_, 0).value();
        GtkTextIter last;
        gtk_text_buffer_get_end_iter(buffer_, &last);
        const auto tail = editor_source_offset(editor_, gtk_text_iter_get_offset(&last)).value();
        const auto ending = std::lower_bound(fixture_.folded.begin(), fixture_.folded.end(), head);
        require(ending != fixture_.folded.end() && *ending + 2 <= tail, "No complete declared ending in the arrival window");
        const auto base = std::lower_bound(fixture_.native_source.begin(), fixture_.native_source.end(), head);
        const auto join = std::lower_bound(fixture_.native_source.begin(), fixture_.native_source.end(), *ending) - base;
        GtkTextIter iter;
        gtk_text_buffer_get_iter_at_offset(buffer_, &iter, int(join));
        const auto scalar = gtk_text_iter_get_char(&iter);
        require(scalar == '\n' || scalar == ' ', "Unexpected native soft-ending character");
        if (scalar == '\n') return; // Admission queues projection; it is not a completion receipt.
        const auto after = editor_source_selection(editor_);
        require(button_held(), "Projection arrived after button release");
        require(continuous_ ? motions_ > submission_motions_ : motions_ == submission_motions_,
            "Projection missed the requested motion or quiet interval");
        require(after && before_->anchor == after->anchor && (continuous_ || before_->caret == after->caret),
            "Applied paragraph metadata changed the directed source selection");
        require(editor_text_view(editor_) == view_ && gtk_text_view_get_buffer(view_) == buffer_
            && hick_editor_snapshot_matches(source_.get(), editor_snapshot(editor_)), "Metadata replaced the editor or source revision");
        require(editor_source_offset(editor_, int(join)).value() == *ending
            && editor_source_offset(editor_, int(join + 1)).value() == *ending + 2, "Arrived space lost its authored CRLF bounds");
        const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> result(g_key_file_new(), g_key_file_unref);
        require(prove_balancing(head, tail, result.get()), "Arrived prose never differed from native greedy layout");
        const auto number = [&](const char *key, gint64 value) { g_key_file_set_int64(result.get(), "arrival", key, value); };
        number("workerLaunchedUs", started_); number("workerReadyObservedUs", ready_observed_);
        number("admittedUs", submitted_); number("appliedUs", now - began);
        number("marksAtLaunch", launch_marks_); number("marksAtAdmission", submission_marks_); number("marksAtApplication", marks);
        number("motionsAtAdmission", submission_motions_); number("motionsAtApplication", motions_);
        number("sourceAnchorBefore", before_->anchor); number("sourceCaretBefore", before_->caret);
        number("sourceAnchorAfter", after->anchor); number("sourceCaretAfter", after->caret);
        number("sourceHead", head); number("sourceTail", tail); number("projectedEndingSource", *ending);
        for (const auto *key : {"button1Held", "editorIdentityPreserved", "bufferIdentityPreserved", "sourceRevisionPreserved"})
            g_key_file_set_boolean(result.get(), "arrival", key, TRUE);
        require(g_key_file_save_to_file(result.get(), (prefix_.string() + "-arrival.ini").c_str(), nullptr), "Could not retain metadata arrival proof");
        applied_ = true;
        applied_at_ = now - began;
        application_paints_ = paints_;
    }
private:
    void capture_after_paint(gint64 began) {
        if (rendered_ || paints_ <= application_paints_ || !button_held()) return;
        const auto pixels = capture_widget(window_, GTK_WIDGET(view_), prefix_.string() + "-arrival.png", true);
        if (pixels.empty()) return;
        const auto range = editor_source_selection(editor_);
        require(range && hick_editor_snapshot_matches(source_.get(), editor_snapshot(editor_)), "Arrival paint changed source revision");
        const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> result(g_key_file_new(), g_key_file_unref);
        g_key_file_set_int64(result.get(), "render", "projectionAppliedUs", applied_at_);
        g_key_file_set_int64(result.get(), "render", "captureCompletedUs", g_get_monotonic_time() - began);
        g_key_file_set_int64(result.get(), "render", "paintsAtApplication", application_paints_);
        g_key_file_set_int64(result.get(), "render", "paintsAtCapture", paints_);
        g_key_file_set_int64(result.get(), "render", "sourceAnchorAtCapture", range->anchor);
        g_key_file_set_int64(result.get(), "render", "sourceCaretAtCapture", range->caret);
        g_key_file_set_boolean(result.get(), "render", "button1Held", TRUE);
        require(g_key_file_save_to_file(result.get(), (prefix_.string() + "-render.ini").c_str(), nullptr), "Could not retain arrival paint proof");
        rendered_ = true;
    }
    bool button_held() const {
        auto *pointer = gdk_seat_get_pointer(gdk_display_get_default_seat(gdk_display_get_default()));
        GdkModifierType mask = GdkModifierType(0); double x = 0, y = 0;
        gdk_surface_get_device_position(gtk_native_get_surface(GTK_NATIVE(window_)), pointer, &x, &y, &mask);
        return (mask & GDK_BUTTON1_MASK) != 0;
    }
    bool prove_balancing(size_t head, size_t tail, GKeyFile *result) const {
        const auto base = std::lower_bound(fixture_.native_source.begin(), fixture_.native_source.end(), head);
        require(base != fixture_.native_source.end() && *base == head, "Arrival window starts outside the authored scalar index");
        int checked = 0;
        for (size_t i = 0; i < fixture_.folded.size(); ++i) {
            const auto begin = fixture_.folded[i] - fixture_.folded.front();
            const auto next = i + 1 < fixture_.folded.size() ? fixture_.folded[i + 1] - fixture_.folded.front() : fixture_.native_source.back();
            if (begin < head || next > tail) continue;
            const auto first = int(std::lower_bound(fixture_.native_source.begin(), fixture_.native_source.end(), begin) - base);
            const auto last = int(std::lower_bound(fixture_.native_source.begin(), fixture_.native_source.end(), next - 4) - base);
            GtkTextIter start, end;
            gtk_text_buffer_get_iter_at_offset(buffer_, &start, first);
            gtk_text_buffer_get_iter_at_offset(buffer_, &end, last);
            require(gtk_text_iter_starts_line(&start) && gtk_text_iter_ends_line(&end), "Arrived paragraph has incorrect native hard boundaries");
            const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_buffer_get_text(buffer_, &start, &end, TRUE), g_free);
            const std::unique_ptr<PangoLayout, decltype(&g_object_unref)> greedy(gtk_widget_create_pango_layout(GTK_WIDGET(view_), text.get()), g_object_unref);
            GdkRectangle visible; gtk_text_view_get_visible_rect(view_, &visible);
            pango_layout_set_width(greedy.get(), (visible.width - gtk_text_view_get_left_margin(view_) - gtk_text_view_get_right_margin(view_)) * PANGO_SCALE);
            pango_layout_set_wrap(greedy.get(), PANGO_WRAP_WORD_CHAR);
            std::vector<int> greedy_starts, actual_starts{0};
            for (int row = 0; row < pango_layout_get_line_count(greedy.get()); ++row)
                greedy_starts.push_back(int(g_utf8_strlen(text.get(), pango_layout_line_get_start_index(pango_layout_get_line_readonly(greedy.get(), row)))));
            auto row = start;
            while (gtk_text_view_forward_display_line(view_, &row) && gtk_text_iter_get_line(&row) == gtk_text_iter_get_line(&start)
                && gtk_text_iter_compare(&row, &end) < 0) actual_starts.push_back(gtk_text_iter_get_offset(&row) - first);
            if (actual_starts != greedy_starts) {
                g_key_file_set_int64(result, "layout", "paragraphSourceStart", begin);
                g_key_file_set_integer_list(result, "layout", "nativeBalancedStarts", actual_starts.data(), actual_starts.size());
                g_key_file_set_integer_list(result, "layout", "nativeGreedyStarts", greedy_starts.data(), greedy_starts.size());
                return true;
            }
            if (++checked == 4) break;
        }
        return false;
    }
    GtkWindow *window_; GtkTextView *view_; GtkWidget *editor_; GtkTextBuffer *buffer_ = nullptr;
    const PointerText &fixture_; std::filesystem::path prefix_; bool enabled_, continuous_, applied_ = false;
    SharedSource source_; GtkEventController *motion_ = nullptr;
    GdkFrameClock *clock_ = nullptr; gulong paint_handler_ = 0;
    size_t paints_ = 0, application_paints_ = 0; gint64 applied_at_ = 0; bool rendered_ = false;
    gint64 last_motion_ = 0, started_ = 0, ready_observed_ = 0, submitted_ = 0;
    size_t motions_ = 0, submission_motions_ = 0, launch_marks_ = 0, submission_marks_ = 0;
    std::optional<SourceSelection> before_;
    std::future<std::shared_ptr<const ProseEndings>> work_;
};

</gtkhost:copy>

Whole-document keyboard movement must use authored source bounds even when GTK
mounts only a slice. Replay actual Ctrl+Home/End with and without Shift against
stock controls, including an offscreen anchor and read-only navigation. Check
exact source selection and Copy bytes after each jump; retain native screenshots
and raw endpoint receipts for multiline and wrapped oversized-line fixtures.

A whole-document composition must replace the logical selection even when GTK
mounts only a tail slice. Use actual Ctrl+End/Select All input and GTK's public IM
context signals to test commit, cancel and permission revocation. Record source
UTF-16 endpoints and retain native scenes; commit must produce only the candidate,
with one composition Undo/Redo restoring the complete authored bytes and selection.
This is a native signal-level test, not an operating-system IME-service witness.

<gtkhost:copy id="editor-gtk-whole-selection-ime">
void check_whole_selection_ime(GtkWindow *window, const std::filesystem::path &directory) {
#ifdef GDK_WINDOWING_X11
    for (bool wide : {false, true}) for (const std::string action : {"commit", "cancel", "deny"}) {
        std::string source;
        for (int row = 0; row < 1200; ++row) source += "row café 🐝 e\u0301 0123456789" + std::string(wide ? " " : "\r\n");
        const PointerText fixture(source);
        auto *editor = mount(window, source); auto *view = editor_text_view(editor);
        editor_set_native_wrap(editor, wide ? GTK_WRAP_WORD_CHAR : GTK_WRAP_NONE); settle_viewport();
        GtkIMContext *context = nullptr;
        const std::unique_ptr<GListModel, decltype(&g_object_unref)> controllers(gtk_widget_observe_controllers(GTK_WIDGET(view)), g_object_unref);
        for (guint n = 0; n < g_list_model_get_n_items(controllers.get()); ++n) {
            const std::unique_ptr<GObject, decltype(&g_object_unref)> item(G_OBJECT(g_list_model_get_item(controllers.get(), n)), g_object_unref);
            if (GTK_IS_EVENT_CONTROLLER_KEY(item.get())) context = gtk_event_controller_key_get_im_context(GTK_EVENT_CONTROLLER_KEY(item.get()));
            if (context) break;
        }
        require(context, "Whole-selection replay has no native IM context");
        const auto xid = std::to_string(gdk_x11_surface_get_xid(gtk_native_get_surface(GTK_NATIVE(window))));
        dispatch_pointer({"windowfocus", "--sync", xid, "key", "ctrl+End", "key", "ctrl+a", "sleep", "0.15"});
        const auto stem = std::string(wide ? "wide-" : "rows-") + action;
        std::ofstream receipt(directory / (stem + ".csv")); receipt << "phase,sourceUnits,anchor,caret\n";
        const auto record = [&](const char *phase) {
            const auto selected = editor_source_selection(editor);
            require(bool(selected), "Whole-selection source range remained busy");
            receipt << phase << ',' << hick_editor_utf16_length(editor_snapshot(editor)) << ',' << selected->anchor << ',' << selected->caret << std::endl;
            return *selected;
        };
        record("before");
        g_signal_emit_by_name(context, "preedit-start"); check_text(editor, source);
        if (action == "cancel") g_signal_emit_by_name(context, "preedit-end");
        else {
            if (action == "deny") gtk_text_view_set_editable(view, FALSE);
            g_signal_emit_by_name(context, "commit", "候補🐝");
        }
        settle_viewport(); record("after");
        capture_text_view(window, view, directory / (stem + ".png"));
        if (action == "commit") {
            check_text(editor, "候補🐝");
            auto range = record("committed"); require(range.anchor == 4 && range.caret == 4, "IME whole replacement caret is not source UTF-16");
            require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Whole-selection IME Undo unavailable");
            settle_viewport(); check_text(editor, source);
            range = record("undo"); require(range.anchor == fixture.native_source.back() && range.caret == 0, "IME Undo lost the logical whole-source selection");
            require(gtk_widget_activate_action(GTK_WIDGET(view), "text.redo", nullptr), "Whole-selection IME Redo unavailable");
            settle_viewport(); check_text(editor, "候補🐝"); record("redo");
        } else {
            check_text(editor, source);
            const auto range = record("restored");
            require(range.anchor == fixture.native_source.back() && range.caret == 0, "IME cancel or denied commit lost whole-source selection");
        }
    }
#else
    throw std::runtime_error("Whole-selection IME replay requires owned X11");
#endif
}

</gtkhost:copy>

<gtkhost:copy id="editor-gtk-buffer-ends-replay">
void check_buffer_ends(GtkWindow *window, const std::filesystem::path &directory) {
#ifdef GDK_WINDOWING_X11
    require(GDK_IS_X11_DISPLAY(gdk_display_get_default()), "Buffer-end replay requires owned X11");
    for (bool wide : {false, true}) {
        std::string source;
        for (int row = 0; row < 1200; ++row) source += "row café 🐝 e\u0301 0123456789" + std::string(wide ? " " : "\r\n");
        const PointerText fixture(source);
        const auto replay = [&](GtkTextView *view, GtkWidget *editor, const char *profile) {
            settle_viewport();
            const auto xid = std::to_string(gdk_x11_surface_get_xid(gtk_native_get_surface(GTK_NATIVE(window))));
            dispatch_pointer({"windowfocus", "--sync", xid});
            const auto stem = std::string(wide ? "wide-" : "rows-") + profile;
            std::ofstream receipt(directory / (stem + ".csv"));
            receipt << "key,anchor,caret,readOnly\n";
            const auto selected = [&]() {
                if (editor) return editor_source_selection(editor).value();
                auto *buffer = gtk_text_view_get_buffer(view); GtkTextIter a, c;
                gtk_text_buffer_get_iter_at_mark(buffer, &a, gtk_text_buffer_get_selection_bound(buffer));
                gtk_text_buffer_get_iter_at_mark(buffer, &c, gtk_text_buffer_get_insert(buffer));
                return SourceSelection{fixture.native_source.at(gtk_text_iter_get_offset(&a)), fixture.native_source.at(gtk_text_iter_get_offset(&c))};
            };
            const auto key = [&](const char *name, size_t anchor, size_t caret) {
                dispatch_pointer({"key", name, "sleep", "0.15"}); settle_viewport();
                const auto range = selected();
                receipt << name << ',' << range.anchor << ',' << range.caret << ',' << !gtk_text_view_get_editable(view) << std::endl;
                require(range.anchor == anchor && range.caret == caret, "Buffer-end navigation stopped at a mounted boundary or lost its source anchor");
                if (editor) check_text(editor, source);
            };
            const auto end = fixture.native_source.back();
            for (bool read_only : {false, true}) {
                gtk_text_view_set_editable(view, !read_only);
                key("ctrl+End", end, end);
                capture_text_view(window, view, directory / (stem + (read_only ? "-readonly-end.png" : "-end.png")));
                key("ctrl+shift+Home", end, 0);
                key("ctrl+shift+End", end, end);
                key("ctrl+Home", 0, 0);
                for (int n = 0; n < 4; ++n) dispatch_pointer({"key", "Right"});
                key("ctrl+shift+End", 4, end);
                dispatch_pointer({"key", "ctrl+c"});
                require(clipboard_text(GTK_WIDGET(view)) == fixture.selected_bytes({4, end}, !editor), "Buffer-end selection Copy lost authored source bytes");
                key("ctrl+shift+Home", 4, 0);
                key("ctrl+a", end, 0);
                key("ctrl+shift+Home", end, 0);
                key("ctrl+shift+End", end, end);
                key("ctrl+shift+Home", end, 0);
                capture_text_view(window, view, directory / (stem + (read_only ? "-readonly-home.png" : "-home.png")));
                key("ctrl+Home", 0, 0);
            }
        };
        replay(mount_stock_view(window, fixture.display, wide ? GTK_WRAP_WORD_CHAR : GTK_WRAP_NONE), nullptr, "stock");
        auto *editor = mount(window, source);
        editor_set_native_wrap(editor, wide ? GTK_WRAP_WORD_CHAR : GTK_WRAP_NONE);
        replay(editor_text_view(editor), editor, "rust");
    }
#else
    throw std::runtime_error("Buffer-end replay requires GTK X11");
#endif
}

</gtkhost:copy>

The `--pointer-word-backward-only NEW_DIRECTORY` companion starts at whole-source
EOF and selects a word above the trailing empty row. End the preceding click's
multi-click interval, then hold the second click and drag upward. Word selection
can move the native bound rather than insert mark, so measure extension from
ordered range endpoints while checking raw native/source mark mapping separately.
Cut/Undo must restore the raw directed source selection too. Cover multiline and
wrapped multiline windows here; the stock oversized-line reach-zero failure and
forward word autoscrolling remain separate diagnostics, never silently accepted.

Use `--pointer-word-oversized-backward-only NEW_DIRECTORY` for the separate
103,903-unit single-line fixture. The stock control needs more than the original
six-second gesture to cross its entire wrapped paragraph. Give both controls
3,000 motions at 10 ms and a 400-pixel upward target, with the window at y=500 so
that target remains on the X11 screen. Keep a bounded 38-second dispatch per drag.
This checks traversal and source integrity; nearby starting word offsets may
differ because mounted and whole-paragraph native wrapping need separate visual
comparison. Do not infer matching layout from successful range/mapping assertions.

Capture EOF geometry before selection to distinguish native row layout from drag
handling. The short `--wrapped-eof-geometry-only NEW_DIRECTORY` diagnostic records
actual source row starts and compares them with whole-text and mounted-suffix
Pango shaping. Use GtkTextView's native LTR context and reserve its one cursor
pixel; an uncorrected whole-widget width did not reproduce stock GTK. Require
the stock reference and mounted-suffix reference to match their native controls.
Record whole-source parity as a boolean, not a requirement that today's known
difference persist. This model is scoped to the plain GTK 4.22 fixture, not a
production strategy that shapes an unbounded document on the UI thread.

A base-direction or whitespace-point match cannot establish source hit parity:
explicit overrides can reverse interior glyph positions while leaving that one
point unchanged. Sample twelve interior coordinates across three visible rows
in both actual native controls. Keep their source coordinates beside whole-line
and mounted-slice Pango row references. The strict context profile writes all
three comparison results before failing if any differs; the original geometry
profile remains diagnostic. This exposes a known implementation gap rather than
turning a valid reference model into a claim of stock parity.
A source-anchored probe can additionally take its viewport coordinates from the
stock character rectangle and query both controls there. A closing bracket may
still differ after row starts and all twelve regular points agree. Retain the
requested source boundary separately from the actual native hit: at a bidi
boundary the stock hit need not equal the character used to choose coordinates.
Also enumerate native prefix positions that share one source boundary and record
each glyph's width. Zero source width does not imply zero native advance: a
transparent synthetic bracket can repair the closing hit while consuming pixels
at the mounted head. Require every prefix width to be zero in this strict native
paragraph profile. A production adapter with no inferred prefix has no extra
advance to check. The measurements remain distinct from semantic hit parity.
Record exact downloaded texture equality and differing pixel count separately.
The default context mode leaves these values diagnostic; its exit status does
not establish rendering acceptance. Strict raster mode additionally requires
zero differing decoded pixels. A matching row/hit/prefix result cannot excuse
an unexplained wrapped-frame difference, even if the later typed frame matches
stock. Keep both original PNGs and select strict raster mode for a rendering claim.

<gtkhost:copy id="editor-gtk-wrapped-eof-geometry">
void capture_wrapped_eof_geometry(GtkWindow *window, GtkTextView *view, GtkWidget *editor,
                                  const PointerText &fixture, const std::filesystem::path &prefix, std::optional<size_t> source_probe = {}, std::optional<size_t> overflow_transition = {}, bool transition_before_head = false, bool physical_raster = false) {
    settle_viewport();
    auto *buffer = gtk_text_view_get_buffer(view); GtkTextIter first, last;
    gtk_text_buffer_get_bounds(buffer, &first, &last);
    const auto source = [&](const GtkTextIter &iter) {
        const auto n = gtk_text_iter_get_offset(&iter);
        return editor ? editor_source_offset(editor, n).value() : fixture.native_source.at(n);
    };
    const auto head = source(first), tail = source(last);
    require(tail == fixture.native_source.back(), "EOF geometry did not mount the source tail");
    if (overflow_transition) require(*overflow_transition < tail
        && (editor && transition_before_head ? *overflow_transition < head : head < *overflow_transition),
        "Overflow transition is not on the declared side of the mounted head");
    const auto base = std::lower_bound(fixture.native_source.begin(), fixture.native_source.end(), head);
    require(base != fixture.native_source.end() && *base == head, "EOF geometry starts outside a source scalar");
    std::vector<int> native;
    auto row = first;
    for (;;) {
        const auto offset = int(source(row));
        if (native.empty() || native.back() != offset) native.push_back(offset);
        if (!gtk_text_view_forward_display_line(view, &row)) {
            if (gtk_text_iter_starts_line(&row) && native.back() != int(source(row))) native.push_back(int(source(row)));
            break;
        }
    }
    if (native.size() > 12) native.erase(native.begin(), native.end() - 12);
    GdkRectangle visible; gtk_text_view_get_visible_rect(view, &visible);
    // GTK 4.22 reserves one horizontal pixel for the cursor before shaping text.
    const auto width = visible.width - 1 - gtk_text_view_get_left_margin(view) - gtk_text_view_get_right_margin(view);
    require(width > 0, "EOF geometry has no usable native text width");
    const auto shape = [&](size_t begin) {
        const auto text = fixture.display.substr(fixture.native_bytes.at(begin));
        const std::unique_ptr<PangoLayout, decltype(&g_object_unref)> layout(pango_layout_new(gtk_text_view_get_ltr_context(view)), g_object_unref);
        pango_layout_set_text(layout.get(), text.c_str(), text.size());
        pango_layout_set_width(layout.get(), width * PANGO_SCALE);
        pango_layout_set_wrap(layout.get(), PANGO_WRAP_WORD_CHAR);
        std::vector<int> starts;
        const auto count = pango_layout_get_line_count(layout.get());
        for (int n = std::max(0, count - 12); n < count; ++n) {
            const auto *line = pango_layout_get_line_readonly(layout.get(), n);
            const auto scalar = begin + g_utf8_pointer_to_offset(text.c_str(), text.c_str() + line->start_index);
            starts.push_back(int(fixture.native_source.at(scalar)));
        }
        return starts;
    };
    auto full = shape(0), slice = shape(size_t(base - fixture.native_source.begin()));
    require(native == slice && (editor || native == full), "EOF Pango reference did not reproduce the native control");
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> result(g_key_file_new(), g_key_file_unref);
    const auto number = [&](const char *key, gint64 value) { g_key_file_set_int64(result.get(), "geometry", key, value); };
    auto *vertical = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
    g_key_file_set_double(result.get(), "geometry", "verticalValue", gtk_adjustment_get_value(vertical));
    g_key_file_set_double(result.get(), "geometry", "verticalUpper", gtk_adjustment_get_upper(vertical));
    g_key_file_set_double(result.get(), "geometry", "verticalPage", gtk_adjustment_get_page_size(vertical));
    if (overflow_transition) {
        number("overflowTransitionSource", *overflow_transition);
        g_key_file_set_boolean(result.get(), "geometry", "overflowTransitionBeforeHead", *overflow_transition < head);
    }
    number("sourceHead", head); number("sourceTail", tail); number("viewportX", visible.x); number("viewportY", visible.y);
    number("viewportWidth", visible.width); number("viewportHeight", visible.height); number("shapingWidth", width);
    GtkTextIter point;
    gtk_text_view_get_iter_at_location(view, &point, visible.x + 20, visible.y + gtk_widget_get_height(GTK_WIDGET(view)) - 48);
    number("pointerSource", source(point));
    gtk_text_buffer_get_iter_at_mark(buffer, &point, gtk_text_buffer_get_insert(buffer));
    GdkRectangle caret; gtk_text_view_get_iter_location(view, &point, &caret);
    number("caretSource", source(point)); number("caretX", caret.x); number("caretY", caret.y); number("caretHeight", caret.height);
    g_key_file_set_integer_list(result.get(), "geometry", "nativeSourceRows", native.data(), native.size());
    g_key_file_set_integer_list(result.get(), "geometry", "wholeSourceRows", full.data(), full.size());
    g_key_file_set_integer_list(result.get(), "geometry", "sliceSourceRows", slice.data(), slice.size());
    g_key_file_set_boolean(result.get(), "geometry", "nativeMatchesWhole", native == full);
    g_key_file_set_boolean(result.get(), "geometry", "nativeMatchesSlice", native == slice);
    std::vector<int> hit_grid;
    for (int y : {40, 104, 168}) for (int x : {64, 200, 400, 520}) {
        require(x < visible.width && y < visible.height, "EOF hit grid exceeds the native viewport");
        GtkTextIter hit; gtk_text_view_get_iter_at_location(view, &hit, visible.x + x, visible.y + y);
        hit_grid.push_back(int(source(hit)));
    }
    g_key_file_set_integer_list(result.get(), "geometry", "sourceHitGrid", hit_grid.data(), hit_grid.size());
    if (source_probe) {
        int x = 0, y = 0;
        if (!editor) {
            const auto at = std::lower_bound(fixture.native_source.begin(), fixture.native_source.end(), *source_probe);
            require(at != fixture.native_source.end() && *at == *source_probe, "Context probe is not a source boundary");
            GtkTextIter probe; gtk_text_buffer_get_iter_at_offset(buffer, &probe, int(at - fixture.native_source.begin()));
            GdkRectangle glyph; gtk_text_view_get_iter_location(view, &probe, &glyph);
            x = glyph.x - visible.x + std::max(0, glyph.width / 2); y = glyph.y - visible.y + glyph.height / 2;
        } else {
            const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> stock(g_key_file_new(), g_key_file_unref);
            require(g_key_file_load_from_file(stock.get(), (prefix.parent_path() / "eof-stock.ini").c_str(), G_KEY_FILE_NONE, nullptr), "Could not load stock context-probe coordinates");
            x = g_key_file_get_integer(stock.get(), "geometry", "contextHitX", nullptr);
            y = g_key_file_get_integer(stock.get(), "geometry", "contextHitY", nullptr);
        }
        require(x >= 0 && x < visible.width && y >= 0 && y < visible.height, "Context probe lies outside native viewport");
        GtkTextIter hit; gtk_text_view_get_iter_at_location(view, &hit, visible.x + x, visible.y + y);
        number("contextProbeTarget", *source_probe); number("contextHitX", x); number("contextHitY", y); number("contextHitSource", source(hit));
    }
    if (editor) {
        size_t count = 0;
        while (count < size_t(gtk_text_buffer_get_char_count(buffer)) && editor_source_offset(editor, int(count + 1)) == std::optional<size_t>(head)) ++count;
        number("inferredPrefixUnits", count);
        std::vector<int> widths;
        for (size_t n = 0; n < count; ++n) {
            GtkTextIter at; gtk_text_buffer_get_iter_at_offset(buffer, &at, int(n));
            GdkRectangle glyph; gtk_text_view_get_iter_location(view, &at, &glyph); widths.push_back(glyph.width);
        }
        if (!widths.empty()) g_key_file_set_integer_list(result.get(), "geometry", "inferredPrefixWidths", widths.data(), widths.size());
    }
    g_key_file_set_string(result.get(), "geometry", "rasterSpace", physical_raster ? "window-parent-viewport" : "widget-local");
    g_key_file_set_string(result.get(), "geometry", "hitTestSpace", "native-widget-local");
    if (physical_raster) {
        graphene_point_t origin{0, 0}, position{};
        require(gtk_widget_compute_point(gtk_widget_get_parent(GTK_WIDGET(view)), GTK_WIDGET(window), &origin, &position),
            "Could not map the physical viewport origin");
        g_key_file_set_double(result.get(), "geometry", "captureWindowX", position.x);
        g_key_file_set_double(result.get(), "geometry", "captureWindowY", position.y);
    }
    require(g_key_file_save_to_file(result.get(), (prefix.string() + ".ini").c_str(), nullptr), "Could not retain EOF geometry");
    if (physical_raster) capture_physical_text_view(window, view, prefix.string() + ".png", prefix.string() + ".node");
    else capture_text_view(window, view, prefix.string() + ".png", prefix.string() + ".node");
    if (editor) {
        check_text(editor, fixture.source);
        require(editor_source_offset(editor, 0).value() == head, "EOF geometry changed its source window");
    }
}


void require_wrapped_eof_context(const std::filesystem::path &directory, std::string_view context, bool raster_required = false) {
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> stock(g_key_file_new(), g_key_file_unref), rust(g_key_file_new(), g_key_file_unref);
    require(g_key_file_load_from_file(stock.get(), (directory / "eof-stock.ini").c_str(), G_KEY_FILE_NONE, nullptr)
        && g_key_file_load_from_file(rust.get(), (directory / "eof-rust.ini").c_str(), G_KEY_FILE_NONE, nullptr), "Could not load native EOF context receipts");
    const bool rows = g_key_file_get_boolean(rust.get(), "geometry", "nativeMatchesWhole", nullptr);
    const bool point = g_key_file_get_int64(stock.get(), "geometry", "pointerSource", nullptr)
        == g_key_file_get_int64(rust.get(), "geometry", "pointerSource", nullptr);
    gsize stock_count = 0, rust_count = 0;
    const std::unique_ptr<gint, decltype(&g_free)> a(g_key_file_get_integer_list(stock.get(), "geometry", "sourceHitGrid", &stock_count, nullptr), g_free),
        b(g_key_file_get_integer_list(rust.get(), "geometry", "sourceHitGrid", &rust_count, nullptr), g_free);
    require(a && b && stock_count == 12 && rust_count == 12, "Native EOF context has no complete hit grid");
    const bool grid = std::equal(a.get(), a.get() + stock_count, b.get());
    const bool context_probe = !g_key_file_has_key(stock.get(), "geometry", "contextHitSource", nullptr)
        || (g_key_file_has_key(rust.get(), "geometry", "contextHitSource", nullptr)
            && g_key_file_get_int64(stock.get(), "geometry", "contextHitSource", nullptr) == g_key_file_get_int64(rust.get(), "geometry", "contextHitSource", nullptr));
    const std::unique_ptr<GdkTexture, decltype(&g_object_unref)> stock_frame(
        gdk_texture_new_from_filename((directory / "eof-stock.png").c_str(), nullptr), g_object_unref), rust_frame(
        gdk_texture_new_from_filename((directory / "eof-rust.png").c_str(), nullptr), g_object_unref);
    require(stock_frame && rust_frame, "Could not load native context frames");
    const bool same_size = gdk_texture_get_width(stock_frame.get()) == gdk_texture_get_width(rust_frame.get())
        && gdk_texture_get_height(stock_frame.get()) == gdk_texture_get_height(rust_frame.get());
    gint64 raster_difference = -1;
    if (same_size) {
        const auto stride = size_t(gdk_texture_get_width(stock_frame.get())) * 4;
        std::vector<uint8_t> a_pixels(stride * gdk_texture_get_height(stock_frame.get())), b_pixels(a_pixels.size());
        gdk_texture_download(stock_frame.get(), a_pixels.data(), stride); gdk_texture_download(rust_frame.get(), b_pixels.data(), stride);
        raster_difference = 0;
        for (size_t pixel = 0; pixel < a_pixels.size(); pixel += 4)
            if (!std::equal(a_pixels.begin() + pixel, a_pixels.begin() + pixel + 4, b_pixels.begin() + pixel)) ++raster_difference;
    }
    const auto prefix_count = g_key_file_get_int64(rust.get(), "geometry", "inferredPrefixUnits", nullptr);
    gsize width_count = 0;
    const std::unique_ptr<gint, decltype(&g_free)> widths(g_key_file_get_integer_list(rust.get(), "geometry", "inferredPrefixWidths", &width_count, nullptr), g_free);
    const bool prefix_zero = !prefix_count || (widths && width_count == size_t(prefix_count)
        && std::all_of(widths.get(), widths.get() + width_count, [](int width) { return width == 0; }));
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> comparison(g_key_file_new(), g_key_file_unref);
    g_key_file_set_string(comparison.get(), "comparison", "context", std::string(context).c_str());
    g_key_file_set_boolean(comparison.get(), "comparison", "wholeRowsMatch", rows);
    g_key_file_set_boolean(comparison.get(), "comparison", "pointerMatches", point);
    g_key_file_set_boolean(comparison.get(), "comparison", "hitGridMatches", grid);
    g_key_file_set_boolean(comparison.get(), "comparison", "contextProbeMatches", context_probe);
    g_key_file_set_boolean(comparison.get(), "comparison", "prefixZeroAdvance", prefix_zero);
    g_key_file_set_boolean(comparison.get(), "comparison", "rasterRequired", raster_required);
    g_key_file_set_boolean(comparison.get(), "comparison", "rasterDimensionsMatch", same_size);
    g_key_file_set_boolean(comparison.get(), "comparison", "rasterMatches", same_size && raster_difference == 0);
    g_key_file_set_int64(comparison.get(), "comparison", "rasterDifferentPixels", raster_difference);
    require(g_key_file_save_to_file(comparison.get(), (directory / "comparison.ini").c_str(), nullptr), "Could not retain native EOF context comparison");
    require(rows && point && grid && context_probe && prefix_zero, "Native EOF paragraph context differs from stock; inspect comparison.ini and endpoint receipts");
    require(!raster_required || (same_size && raster_difference == 0), "Native EOF viewport raster differs from stock; inspect comparison.ini and native scenes");
}

</gtkhost:copy>

The focused EOF context cases retain authored Arabic, override, nesting, PDF
and isolate controls before the mounted tail. Add nested/terminated isolates and
FSI with LTR, RTL and nested-isolate first-strong candidates. The nested candidate
must not choose the surrounding FSI's direction. A 128-override prefix exercises
native depth overflow. Add `overflow-pop` to put seventy PDFs after the mounted
head and compare a stock-anchored footer hit afterwards. Add
`overflow-isolate-pop` to put overflowing isolates before the head, then interleave
PDIs and PDFs in the mounted suffix. `overflow-neutral-isolate-pop` does the same
under neutral embeddings at the other maximum-level parity. PDFs inside an overflow isolate must not
consume the enclosing overflow embeddings. Record the source transition and
require it to lie inside the mounted window: merely rendering an unclosed
overflow prefix cannot establish that its ignored counts survive a later pop.
`overflow-unwind` exhausts the valid and ignored scopes with extra PDFs;
`overflow-budget` supplies 2,000 initiators to exercise a probe's bounded
metadata refusal. Keep the latter's source/readability receipt separate from
native rendering acceptance; a safe refusal is not stock parity.
`overflow-isolate-post` extends the final suffix so the mounted head lies after
the transition. It tests reconstructed past state rather than delegating the
terminators to the mounted GTK buffer. A matching EOF frame with the transition
still mounted cannot establish that independent property. Likewise, retain
selective omission results even when they pass; do not invent isolate-counter
coverage from a fixture that cannot distinguish that omission.
A separate Arabic-prefix paragraph contains only numbers
and punctuation afterwards: correct row breaks do not prove its weak bidi types
or interior hit positions match. Keep all of these as stock comparisons, rather
than claiming a full bidi algorithm from one reconstructed control stack.
Contrast Latin preceding the numbers with Latin hidden inside an isolate; only
the former supplies their strong predecessor. A padded numeric case lets a
controlled cache probe exercise admission without head movement at the checked
font/width. The bracket fixture keeps its opener outside the mounted tail and
adds a stock-coordinate closing-bracket probe, so a fixed grid cannot hide the
remaining paired-bracket dependency. Extend it with three paired delimiters,
a Unicode delimiter, and a pair already closed before the mounted head followed
by an unmatched closing bracket. Those cases distinguish source-derived replay
from injecting one assumed opener. The numeric-content fixture puts European
numbers inside a pair, then enough neutral punctuation to move every digit
before the mounted head. Its closing-bracket probe checks context that survives
row equality but disappears when replay preserves only strong letters and
brackets. Keep its whole-source stock reference and strict raster comparison.
`implicit-bracket-preceding-number` puts an Arabic-Indic digit between a Latin
strong character and the opening bracket, with Latin contents afterwards. The
digit precedes the mounted head together with the opener. This independently
checks numeric context before a pair: a replay that begins preserving numeric
types only after the first bracket can pass numeric contents while missing this
closing-bracket hit and frame. Row equality alone still cannot establish parity.
`--wrapped-eof-context-only CASE
NEW_DIRECTORY` requires stock row and pointer parity for one named case. Current
bounded-tail rendering can fail these requirements; retain its nonzero receipt
and captures. Do not weaken a case to the slice's own rendering or use a passing
whitespace coordinate to excuse a different interior hit grid.

The ordinary vertical gesture fixture independently checks every mounted body
byte and native caret against authored source. A row-cache probe may prepend
source-collapsed direction markers. Accept only LRM/RLM/ALM at a nonzero source
head, keep both native selection marks outside that prefix, and subtract its
scalar count when independently indexing the authored caret. Do not skip any
body bytes or admit arbitrary source-collapsed text to make gestures pass.

Use `--wrapped-eof-raster-only CASE NEW_DIRECTORY` when claiming native rendering
parity. It retains the same context and zero-advance assertions, then also
requires equal viewport dimensions and zero differing decoded RGBA pixels.
Record `rasterRequired` with the comparison before either assertion can fail.
The context-only command keeps raster data diagnostic, so its passing exit is
not rendering acceptance. This separate strict command prevents a cache with
correct hit positions but wrong fractional baselines from passing a rendering
claim. Both modes preserve all captures, including expected production failures;
neither may substitute the sliced paragraph as its stock reference.

<gtkhost:copy id="editor-gtk-pointer-vertical-replay">
void check_pointer_vertical(GtkWindow *window, const std::filesystem::path &directory, bool partial_only, bool fast = false, bool code = false, bool prose = false, bool late = false, bool continuous = false, bool word = false, bool geometry_only = false, std::string_view layout_context = {}, bool raster_required = false, bool physical_raster = false) {
#ifdef GDK_WINDOWING_X11
    require(GDK_IS_X11_DISPLAY(gdk_display_get_default()), "Run vertical pointer replay on an owned X11 display");
    std::string rows;
    for (int row = 0; row < 800; ++row) {
        rows += "row " + std::to_string(row) + " café 🐝 e\u0301 ";
        if (code) rows += "prefix prefix \"alpha, beta gamma delta epsilon zeta eta theta\" ";
        for (int n = 0; n < 5; ++n) rows += "0123456789 ";
        rows += "\r\n";
    }
    std::string line = "café 🐝 e\u0301 ";
    for (int n = 0; n < 5000; ++n) line += "token" + std::to_string(n) + " 0123456789 ";
    line += "\r\n";
    if (layout_context == "rtl") line = "مرحبا " + line;
    else if (layout_context == "override") line = "\u202e" + line;
    else if (layout_context == "override-pop") line = "\u202ehidden\u202c" + line;
    else if (layout_context == "override-nested") line = "\u202eouter\u202dinner\u202c" + line;
    else if (layout_context == "override-rtl") line = "مرحبا \u202e" + line;
    else if (layout_context == "override-isolate") line = "\u202eouter\u2066" + line;
    else if (layout_context == "isolate-rtl") line = "مرحبا \u2066" + line;
    else if (layout_context == "isolate-nested") line = "\u202eouter\u2066inner\u2067" + line;
    else if (layout_context == "isolate-pop") line = "\u202eouter\u2066inner\u2069" + line;
    else if (layout_context == "fsi-ltr") line = "\u202eouter\u2068" + line;
    else if (layout_context == "fsi-rtl") line = "\u202eouter\u2068אב " + line;
    else if (layout_context == "fsi-skip") line = "\u202eouter\u2068\u2067אב\u2069" + line;
    else if (layout_context == "overflow" || layout_context == "overflow-pop" || layout_context == "overflow-isolate-pop"
        || layout_context == "overflow-unwind" || layout_context == "overflow-budget" || layout_context == "overflow-neutral-isolate-pop"
        || layout_context == "overflow-isolate-post") {
        const bool isolated = layout_context == "overflow-isolate-pop" || layout_context == "overflow-neutral-isolate-pop" || layout_context == "overflow-isolate-post";
        const bool neutral = layout_context == "overflow-neutral-isolate-pop";
        std::string controls = neutral ? "\u202e" : "";
        for (int n = 0; n < (layout_context == "overflow-budget" ? 2000 : 128); ++n) controls += neutral ? "\u202a" : "\u202e";
        if (isolated) controls += "\u2067\u2066\u2067\u2066";
        line = controls + line;
        if (layout_context != "overflow" && layout_context != "overflow-budget") {
            line.resize(line.size() - 2); line += "before-overflow-pop ";
            if (isolated) line += "\u2069\u2069\u2069";
            for (int n = 0; n < (layout_context == "overflow-unwind" ? 140 : 70); ++n) line += "\u202c";
            if (isolated) {
                line += "\u2069";
                for (int n = 0; n < 60; ++n) line += "\u202c";
            }
            for (int n = 0; n < (layout_context == "overflow-isolate-post" ? 4000 : 40); ++n) line += "tail alpha beta 0123456789 ";
            line += "after-overflow אב 12-34\r\n";
        }
    }
    else require(layout_context.empty() || layout_context == "ltr" || layout_context == "implicit-digits" || layout_context == "implicit-aligned"
        || layout_context == "implicit-isolate" || layout_context == "implicit-latin" || layout_context == "implicit-bracket" || layout_context == "implicit-bracket-nested" || layout_context == "implicit-bracket-unicode" || layout_context == "implicit-bracket-closed" || layout_context == "implicit-bracket-numbers" || layout_context == "implicit-bracket-preceding-number", "Unknown EOF paragraph context");
    if (layout_context == "implicit-digits") {
        line = "مرحبا "; for (int n = 0; n < 5000; ++n) line += "12-34 56,78 /90 "; line += "\r\n";
    }
    if (layout_context == "implicit-aligned") {
        line = "مرحبا "; for (int n = 0; n < 5000; ++n) line += "12-34 56,78 /90 "; line += std::string(62, 'q') + "\r\n";
    }
    if (layout_context == "implicit-isolate") {
        line = "مرحبا \u2066Latin\u2069 "; for (int n = 0; n < 5000; ++n) line += "12-34 56,78 /90 "; line += "\r\n";
    }
    if (layout_context == "implicit-latin") {
        line = "مرحبا Latin "; for (int n = 0; n < 5000; ++n) line += "12-34 56,78 /90 "; line += "\r\n";
    }
    if (layout_context == "implicit-bracket") {
        line = "مرحبا A("; for (int n = 0; n < 3000; ++n) line += "alpha beta gamma delta epsilon "; line += ") אב\r\n";
    }
    if (layout_context == "implicit-bracket-nested" || layout_context == "implicit-bracket-unicode" || layout_context == "implicit-bracket-closed") {
        line = layout_context == "implicit-bracket-nested" ? "مرحبا A([⟦" : layout_context == "implicit-bracket-unicode" ? "مرحبا A⟦" : "مرحبا A(early) ";
        for (int n = 0; n < 3000; ++n) line += "alpha beta gamma delta epsilon ";
        line += layout_context == "implicit-bracket-nested" ? "⟧]) אב\r\n" : layout_context == "implicit-bracket-unicode" ? "⟧ אב\r\n" : ") אב\r\n";
    }
    if (layout_context == "implicit-bracket-numbers") {
        line = "A אב(";
        for (int n = 0; n < 5000; ++n) line += "12-34 /56 78,90 ";
        for (int n = 0; n < 20000; ++n) line += ". ";
        line += ") Latin\r\n";
    }
    if (layout_context == "implicit-bracket-preceding-number") {
        line = "مرحبا A ١(";
        for (int n = 0; n < 3000; ++n) line += "alpha beta gamma delta epsilon ";
        line += ") אב\r\n";
    }
    std::vector<size_t> soft;
    if (prose) {
        rows.clear();
        const std::string words = "aaaaa bbbbb ccc ddd eeeee ggggggg hhhh iiiii ";
        std::string half;
        for (int n = 0; n < 4; ++n) half += words;
        size_t units = 0;
        for (int paragraph = 0; paragraph < 240; ++paragraph) {
            soft.push_back(units + half.size()); // The first half is ASCII.
            const auto block = half + "\r\n" + half + "para" + std::to_string(paragraph) + " café 🐝 e\u0301\r\n\r\n";
            glong length = 0;
            const std::unique_ptr<gunichar2, decltype(&g_free)> utf16(
                g_utf8_to_utf16(block.data(), block.size(), nullptr, &length, nullptr), g_free);
            require(bool(utf16), "Could not index authored prose fixture units");
            units += size_t(length);
            rows += block;
        }
    }
    const PointerText multiline(std::move(rows), std::move(soft)), oversized(std::move(line));
    struct Case { const char *name; const PointerText *text; GtkWrapMode wrap; };
    const std::vector<Case> cases = prose ? std::vector<Case>{{late ? "prose-late" : "prose", &multiline, GTK_WRAP_WORD_CHAR}}
        : code ? std::vector<Case>{{"code", &multiline, GTK_WRAP_WORD_CHAR}}
        : partial_only ? std::vector<Case>{{"partial", &oversized, GTK_WRAP_WORD_CHAR}}
        : std::vector<Case>{{"rows", &multiline, GTK_WRAP_NONE}, {"wrapped", &multiline, GTK_WRAP_WORD_CHAR},
                            {"partial", &oversized, GTK_WRAP_WORD_CHAR}};
    for (const auto &test : cases) {
        if (word && !partial_only && std::string_view(test.name) == "partial") continue;
        const auto &fixture = *test.text;
        std::optional<PointerText> literal;
        if (late) literal.emplace(fixture.source);
        int stock_break = -1;
        const auto replay = [&](GtkTextView *view, GtkWidget *editor, const char *profile) {
            auto *buffer = gtk_text_view_get_buffer(view);
            PointerProseArrival arrival(window, view, editor, fixture, directory / (std::string(test.name) + "-" + profile), late, continuous);
            settle_viewport();
            arrival.capture_literal();
            if (code) {
                const auto protected_string = [&] {
                    GtkTextIter first, begin, end;
                    gtk_text_buffer_get_start_iter(buffer, &first);
                    require(gtk_text_iter_forward_search(&first, "\"alpha, beta gamma delta epsilon zeta eta theta\"",
                        GTK_TEXT_SEARCH_TEXT_ONLY, &begin, &end, nullptr), "Code pointer fixture lost its quoted run");
                    gtk_text_iter_backward_char(&end);
                    GdkRectangle a, c;
                    gtk_text_view_get_iter_location(view, &begin, &a);
                    gtk_text_view_get_iter_location(view, &end, &c);
                    return a.y == c.y;
                };
                if (editor) {
                    const auto deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
                    while (!protected_string() && g_get_monotonic_time() < deadline) {
                        if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
                    }
                }
                require(protected_string() == bool(editor),
                    "Code pointer fixture did not distinguish protected strings from native greedy wrapping");
                capture_text_view(window, view, directory / (std::string(test.name) + "-" + profile + "-initial.png"));
            }
            if (prose && (!late || !editor)) {
                const auto folded = std::lower_bound(fixture.native_source.begin(), fixture.native_source.end(), fixture.folded.front());
                require(folded != fixture.native_source.end() && *folded == fixture.folded.front(), "Prose fixture split its first declared ending");
                const auto join = int(folded - fixture.native_source.begin());
                GtkTextIter iter;
                gtk_text_buffer_get_iter_at_offset(buffer, &iter, join);
                require(gtk_text_iter_get_char(&iter) == ' ', "Projected prose did not fold its declared CRLF to a space");
                if (editor) require(editor_source_offset(editor, join).value() == fixture.folded.front()
                    && editor_source_offset(editor, join + 1).value() == fixture.folded.front() + 2,
                    "Projected space did not retain its independent CRLF source bounds");
                gtk_text_buffer_get_start_iter(buffer, &iter);
                require(gtk_text_view_forward_display_line(view, &iter), "Projected prose has no wrapped native row");
                const auto first_break = gtk_text_iter_get_offset(&iter);
                if (!editor) stock_break = first_break;
                else require(first_break != stock_break, "Balanced prose did not differ from greedy native row layout");
                const auto stem = std::string(test.name) + "-" + profile + "-initial";
                const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> result(g_key_file_new(), g_key_file_unref);
                g_key_file_set_integer(result.get(), "layout", "firstDisplayBreak", first_break);
                g_key_file_set_integer(result.get(), "layout", "declaredSoftEndings", fixture.folded.size());
                g_key_file_set_integer(result.get(), "layout", "viewportWidth", gtk_widget_get_width(GTK_WIDGET(view)));
                require(g_key_file_save_to_file(result.get(), (directory / (stem + ".ini")).c_str(), nullptr), "Could not retain prose layout proof");
                capture_text_view(window, view, directory / (stem + ".png"));
            }
            const auto xid = std::to_string(gdk_x11_surface_get_xid(gtk_native_get_surface(GTK_NATIVE(window))));
            dispatch_pointer({"windowmove", xid, "200", word && partial_only ? "500" : prose ? "300" : "120"});
            const auto height = gtk_widget_get_height(GTK_WIDGET(view));
            bool word_backward = false;
            const auto directed = [&](SourceSelection range) {
                if (!word) return range;
                const auto [a, c] = std::minmax(range.anchor, range.caret);
                return word_backward ? SourceSelection{c, a} : SourceSelection{a, c};
            };
            const auto selected = [&]() -> std::optional<SourceSelection> {
                if (editor) { const auto range = editor_source_selection(editor); return range ? std::optional<SourceSelection>(directed(*range)) : std::nullopt; }
                GtkTextIter a, c;
                gtk_text_buffer_get_iter_at_mark(buffer, &a, gtk_text_buffer_get_selection_bound(buffer));
                gtk_text_buffer_get_iter_at_mark(buffer, &c, gtk_text_buffer_get_insert(buffer));
                return directed(SourceSelection{fixture.native_source.at(gtk_text_iter_get_offset(&a)),
                                       fixture.native_source.at(gtk_text_iter_get_offset(&c))});
            };
            struct Progress {
                bool active = false, backward = false, lost = false, reversed = false;
                SourceSelection start{};
                size_t previous = 0, checks = 0, marks = 0;
                void note(SourceSelection range, bool native = false) {
                    if (!active) return;
                    lost |= range.anchor != start.anchor;
                    reversed |= backward ? range.caret > previous : range.caret < previous;
                    previous = range.caret; ++checks; if (native) ++marks;
                }
            } progress;
            std::function<void()> note = [&] { if (const auto range = selected()) progress.note(*range, true); };
            const auto handler = g_signal_connect_after(buffer, "mark-set", G_CALLBACK(+[](GtkTextBuffer *, const GtkTextIter *,
                                                                                          GtkTextMark *, gpointer data) {
                (*static_cast<std::function<void()> *>(data))();
            }), &note);
            const auto disconnect = [handler](GtkTextBuffer *buffer) { g_signal_handler_disconnect(buffer, handler); };
            const std::unique_ptr<GtkTextBuffer, decltype(disconnect)> observation(buffer, disconnect);
            if (word) {
                dispatch_pointer({"windowfocus", "--sync", xid, "key", "ctrl+End", "sleep", "0.5"});
                const auto end = selected();
                require(end && end->anchor == fixture.native_source.back() && end->caret == end->anchor, "Word drag did not begin at whole-source EOF");
                if (geometry_only) {
                    std::optional<size_t> source_probe, overflow_transition;
                    if (layout_context.starts_with("implicit-bracket")) {
                        const auto close = layout_context == "implicit-bracket-unicode" ? fixture.display.rfind("⟧") : fixture.display.rfind(')'); require(close != std::string::npos, "Bracket fixture has no closing bracket");
                        source_probe = fixture.native_source.at(size_t(g_utf8_pointer_to_offset(fixture.display.c_str(), fixture.display.c_str() + close)));
                    }
                    if (layout_context == "implicit-bracket-numbers") {
                        const std::string last_numbers = "12-34 /56 78,90 ";
                        const auto digits = fixture.display.rfind(last_numbers);
                        require(digits != std::string::npos, "Numeric bracket fixture lost its digits");
                        overflow_transition = fixture.native_source.at(size_t(g_utf8_pointer_to_offset(fixture.display.c_str(), fixture.display.c_str() + digits + last_numbers.size())));
                    }
                    if (layout_context == "overflow-pop" || layout_context == "overflow-isolate-pop" || layout_context == "overflow-unwind" || layout_context == "overflow-neutral-isolate-pop" || layout_context == "overflow-isolate-post") {
                        const auto footer = fixture.display.rfind("after-overflow");
                        const std::string marker = "before-overflow-pop ";
                        const auto before = fixture.display.rfind(marker);
                        require(footer != std::string::npos && before != std::string::npos, "Overflow fixture markers are absent");
                        source_probe = fixture.native_source.at(size_t(g_utf8_pointer_to_offset(fixture.display.c_str(), fixture.display.c_str() + footer)));
                        overflow_transition = fixture.native_source.at(size_t(g_utf8_pointer_to_offset(fixture.display.c_str(), fixture.display.c_str() + before + marker.size())));
                    }
                    capture_wrapped_eof_geometry(window, view, editor, fixture, directory / (std::string("eof-") + profile), source_probe, overflow_transition, layout_context == "overflow-isolate-post" || layout_context == "implicit-bracket-numbers", physical_raster);
                    if (editor && !layout_context.empty()) require_wrapped_eof_context(directory, layout_context, raster_required);
                    return;
                }
            }
            for (bool backward : {false, true}) {
                if (word && !backward) continue;
                word_backward = backward;
                const auto stem = std::string(test.name) + "-" + profile + (backward ? "-backward" : "-forward");
                if (word) {
                    gint interval = 0; g_object_get(gtk_settings_get_default(), "gtk-double-click-time", &interval, nullptr);
                    require(interval > 0 && interval <= 2000, "Word gesture interval is outside the witness bound");
                    dispatch_pointer({"windowfocus", "--sync", xid, "mousemove", "--window", xid, "20",
                        std::to_string(height - 48), "click", "1", "sleep", std::to_string((interval + 20) / 1000.0),
                        "mousedown", "1", "sleep", "0.05", "mouseup", "1", "sleep", "0.10", "mousedown", "1", "sleep", "0.08"});
                } else {
                    dispatch_pointer({"windowfocus", "--sync", xid, "mousemove", "--window", xid, "0",
                        std::to_string(backward ? height - 16 : 8), "click", "1", "sleep", "0.5", "mousedown", "1", "sleep", "0.08"});
                }
                const auto start = selected();
                require(start && (word ? start->anchor != start->caret : start->anchor == start->caret) && (backward ? start->anchor > 0 : start->anchor == 0),
                    "Vertical gesture did not start at an independent source caret");
                progress = Progress{}; progress.active = true; progress.backward = backward;
                progress.start = *start; progress.previous = start->caret;
                const auto head_before = editor ? editor_source_offset(editor, 0).value() : 0;
                GtkTextIter end; gtk_text_buffer_get_end_iter(buffer, &end);
                const auto tail_before = editor ? editor_source_offset(editor, gtk_text_iter_get_offset(&end)).value() : fixture.native_source.back();
                size_t maximum = start->caret, minimum = start->caret, max_head = head_before, min_head = head_before;
                std::ofstream csv(directory / (stem + ".csv"));
                require(bool(csv), "Could not retain vertical pointer samples");
                csv << "us,sourceAnchor,sourceCaret,sliceHead,sliceTail,nativeAnchor,nativeCaret,viewportY\n";
                const auto began = g_get_monotonic_time(); auto next_sample = began;
                const auto observe = [&] {
                    const auto now = g_get_monotonic_time();
                    if (now < next_sample) return;
                    next_sample = now + 20 * G_TIME_SPAN_MILLISECOND;
                    if (!backward) arrival.observe(now, began, progress.marks);
                    const auto range = selected(); require(bool(range), "Vertical source selection unavailable outside native dispatch");
                    progress.note(*range);
                    maximum = std::max(maximum, range->caret); minimum = std::min(minimum, range->caret);
                    GtkTextIter a, c, last; GdkRectangle visible;
                    gtk_text_buffer_get_iter_at_mark(buffer, &a, gtk_text_buffer_get_selection_bound(buffer));
                    gtk_text_buffer_get_iter_at_mark(buffer, &c, gtk_text_buffer_get_insert(buffer));
                    gtk_text_buffer_get_end_iter(buffer, &last);
                    gtk_text_view_get_visible_rect(view, &visible);
                    const auto head = editor ? editor_source_offset(editor, 0).value() : 0;
                    const auto tail = editor ? editor_source_offset(editor, gtk_text_iter_get_offset(&last)).value() : fixture.native_source.back();
                    max_head = std::max(max_head, head); min_head = std::min(min_head, head);
                    if (editor) {
                        const auto raw = editor_source_selection(editor).value();
                        require(editor_source_offset(editor, gtk_text_iter_get_offset(&a)).value() == std::clamp(raw.anchor, head, tail)
                            && editor_source_offset(editor, gtk_text_iter_get_offset(&c)).value() == std::clamp(raw.caret, head, tail),
                            "Vertical native highlight does not clip the full directed source range");
                        GtkTextIter first; gtk_text_buffer_get_start_iter(buffer, &first);
                        int context_chars = 0;
                        while (gtk_text_iter_compare(&first, &last) < 0
                            && editor_source_offset(editor, context_chars + 1).value() == head) {
                            const auto character = gtk_text_iter_get_char(&first);
                            require(head > 0 && (character == 0x200e || character == 0x200f || character == 0x061c),
                                "Vertical fixture contains unexpected source-collapsed metadata");
                            gtk_text_iter_forward_char(&first); ++context_chars;
                        }
                        require(gtk_text_iter_get_offset(&a) >= context_chars && gtk_text_iter_get_offset(&c) >= context_chars,
                            "Vertical native selection entered its context metadata");
                        const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_buffer_get_text(buffer, &first, &last, TRUE), g_free);
                        require(text && text.get() == (arrival.projected() ? fixture : *literal).selected_bytes({head, tail}, true), "Vertical window text does not match authored source");
                        const auto native_head = std::lower_bound(fixture.native_source.begin(), fixture.native_source.end(), head);
                        require(native_head != fixture.native_source.end() && *native_head == head,
                            "Vertical window starts inside a source scalar or CRLF");
                        const auto native_caret = size_t(native_head - fixture.native_source.begin()) + gtk_text_iter_get_offset(&c) - context_chars;
                        require(native_caret < fixture.native_source.size() && fixture.native_source[native_caret] == editor_source_selection(editor)->caret,
                            "Vertical caret does not map independently to authored UTF-16");
                    }
                    csv << now - began << ',' << range->anchor << ',' << range->caret << ',' << head << ',' << tail << ','
                        << gtk_text_iter_get_offset(&a) << ',' << gtk_text_iter_get_offset(&c) << ',' << visible.y << '\n';
                };
                std::vector<std::string> motion;
                const auto steps = word && partial_only ? 3000 : (backward ? 120 : 80) * (fast ? 5 : 1);
                for (int step = 0; step < steps; ++step) {
                    if (late && !continuous && !backward && step == 150) motion.insert(motion.end(), {"sleep", "1"});
                    const auto batch = std::vector<std::string>{"mousemove", "--window", xid, "--", word ? "20" : "0",
                        std::to_string((backward ? (word && partial_only ? -400 : prose ? -200 : -100) : height + (prose ? 200 : 100)) + step % 2), "sleep", fast ? "0.01" : "0.05"};
                    motion.insert(motion.end(), batch.begin(), batch.end());
                }
                motion.insert(motion.end(), {"mouseup", "1", "sleep", "0.2"});
                dispatch_pointer(std::move(motion), observe, word && partial_only ? 38 : 8); observe(); progress.active = false;
                const auto final = selected();
                require(arrival.ready(), "Deferred metadata did not apply during the held forward gesture");
                const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> result(g_key_file_new(), g_key_file_unref);
                g_key_file_set_boolean(result.get(), "progress", "anchorLost", progress.lost);
                g_key_file_set_boolean(result.get(), "progress", "reversed", progress.reversed);
                g_key_file_set_int64(result.get(), "progress", "nativeMarks", progress.marks);
                g_key_file_set_int64(result.get(), "progress", "totalChecks", progress.checks);
                g_key_file_set_integer(result.get(), "progress", "requestedMotionIntervalMs", fast ? 10 : 50);
                g_key_file_set_integer(result.get(), "progress", "sentMotionSteps", steps);
                g_key_file_set_integer(result.get(), "progress", "requestedOutsideDistancePixels", word && partial_only ? 400 : prose ? 200 : 100);
                g_key_file_set_integer(result.get(), "progress", "requestedPauseMs", late && !continuous && !backward ? 1000 : 0);
                g_key_file_set_integer(result.get(), "progress", "requestedPauseAfterSteps", late && !continuous && !backward ? 150 : -1);
                require(g_key_file_save_to_file(result.get(), (directory / (stem + ".ini")).c_str(), nullptr),
                    "Could not retain vertical pointer progress result");
                require(final && !progress.lost && final->anchor == start->anchor, "Vertical pointer lost its original source anchor");
                require(!progress.reversed, "Vertical pointer reversed directed source progress across a rebase");
                require(progress.marks > 0, "Vertical pointer delivered no native mark notifications");
                require(backward ? final->caret == 0 && minimum == 0 : maximum > start->caret,
                    "Vertical pointer did not extend to its required source destination");
                if (editor) {
                    require(backward ? min_head == 0 && head_before > 0 : max_head > head_before && maximum > tail_before,
                        "Vertical pointer did not traverse a mounted source boundary");
                    check_text(editor, fixture.source);
                }
                capture_text_view(window, view, directory / (stem + ".png"));
                dispatch_pointer({"key", "ctrl+c"});
                require(clipboard_text(GTK_WIDGET(view)) == fixture.selected_bytes(*final, !editor),
                    "Vertical Copy did not preserve the selected source bytes or native stock endings");
                if (editor && backward) {
                    const auto raw_final = editor_source_selection(editor).value();
                    auto removed = fixture.source;
                    const auto [a, c] = std::minmax(final->anchor, final->caret);
                    removed.erase(fixture.bytes[a], fixture.bytes[c] - fixture.bytes[a]);
                    dispatch_pointer({"key", "ctrl+x"}); finish_native_gesture(GTK_WIDGET(view));
                    check_text(editor, removed);
                    require(clipboard_text(GTK_WIDGET(view)) == fixture.selected_bytes(*final), "Vertical Cut copied a clipped native range");
                    dispatch_pointer({"key", "ctrl+z"}); finish_native_gesture(GTK_WIDGET(view));
                    check_text(editor, fixture.source);
                    const auto raw_restored = editor_source_selection(editor).value();
                    require(raw_restored.anchor == raw_final.anchor && raw_restored.caret == raw_final.caret, "Cut/Undo lost raw source selection direction");
                    const auto restored = selected();
                    require(restored && restored->anchor == final->anchor && restored->caret == final->caret,
                        "Vertical Cut/Undo did not restore the directed source range");
                    settle_viewport(); capture_text_view(window, view, directory / (stem + "-undo.png"));
                }
                std::cout << stem << " anchor=" << final->anchor << " caret=" << final->caret << " marks=" << progress.marks << " checks=" << progress.checks
                    << " sliceHeads=" << min_head << ".." << max_head << '\n';
            }
        };
        auto *stock = mount_stock_view(window, fixture.display, test.wrap);
        replay(stock, nullptr, "stock");
        auto *editor = mount(window, fixture.source); editor_set_native_wrap(editor, test.wrap);
        if (code) editor_set_code_wrap(editor, true);
        if (prose) {
            editor_set_prose_wrap(editor, true);
            if (!late) {
                auto endings = prepare_prose_endings(editor_capture_source(editor), fixture.folded);
                require(bool(endings) && editor_set_prose_endings(editor, std::move(endings)), "Could not attach declared pointer paragraphs");
            }
        }
        replay(editor_text_view(editor), editor, "rust");
    }
    if (geometry_only) std::cout << "Captured native EOF rows and whole/slice shaping references\n";
    else if (word) std::cout << "Preserved backward GTK word ranges, raw source direction and Copy/Cut/Undo across source windows\n";
    else std::cout << "Preserved real GTK vertical source direction, native mapping and Copy/Cut/Undo across row and partial-line windows\n";
#else
    throw std::runtime_error("The vertical pointer witness requires GTK's X11 backend");
#endif
}
</gtkhost:copy>

## Measure input while a large rich index is still pending

Use the actual Blazor fixture and 128 copies between a small opening table and
a distant equation. The opening index must expose a read-only table first. Edit
its heading before exact ranges are ready: the old preview must retire immediately,
and the same native source editor must reach a paint with the new text. Time
native buffer dispatch and the next after-paint separately; expected-source
construction, complete source reads and PNG writing stay outside that clock.
This is native buffer input, not physical keyboard or hardware presentation timing.

Once the current read-only preview reopens, run a five-millisecond GTK heartbeat
only while waiting for its exact index to upgrade that same popover. Retain raw
gaps and the wait duration instead of inferring responsiveness from the opening
index's fast result. The heartbeat includes main-thread upgrade work and scheduler
load, but excludes fixture source checking and screenshots. It does not isolate
worker CPU time. Keep exact source, caret and reading-row assertions through the
upgrade, editable-cell action/Undo and the distant equation. The equation renderer
here is a native label; actual MathJax loading has its separate focused replay.

Pass a new output directory after `--opening-markdown-only FILE` to retain input
and exact-table PNGs with the measurement receipt and source hash. Wait for the
exact grid's native snapshot after stopping the heartbeat; creating a widget is
not proof that its rendering subtree is available.
The existing command without a directory still runs its source/preview assertions.

The input witness now opens/closes a complete native user action while the
opening table is still read-only. Its intermediate source revision must remain
unpublished. On exact-range arrival, compare the same editor, popover, directed
selection and native first-visible glyph/source/pixel inset, not just the scroll
rail. `--opening-markdown-mathjax FIXTURE NEW_DIRECTORY NODE HELPER` also requires
an actual distant equation texture after a table edit and Undo. Check the TeX
mapping, an adjacent native edit/Undo, explicit RGBA opaque dark pixels and
size bounds, then retain its PNG;
a label or transparent texture cannot count as rendered mathematics. The default
opening mode remains a labelled range probe and records that distinction.

`--opening-markdown-x11 FIXTURE NEW_DIRECTORY NODE HELPER` adds a real `z`
keystroke after that atomic insertion, while the new rich revision is pending.
A passive capture-phase key controller counts delivery on the existing source
view; wait for the committed UTF-16 length, then compare exact source bytes.
Record external dispatch/commit time separately, including xdotool process and
X11 focus work. Also retain capture-phase event-delivery-to-source-commit and
event-delivery-to-paint times so launcher delay is not confused with handler
work; these still exclude pre-delivery device/OS latency. A missing backend or key is a failure, not a skipped success.
The ordinary opening and MathJax modes remain usable without this X11 gate.

<gtkhost:copy id="editor-gtk-rich-opening-replay">
#ifdef HICK_EDITOR_GTK_MARKDOWN
void check_opening_rich(GtkWindow *window, const char *fixture, const std::filesystem::path &directory = {},
                        const char *node = nullptr, const char *helper = nullptr, bool native_keys = false) {
    std::ifstream input(fixture, std::ios::binary);
    require(bool(input), "The Blazor Markdown fixture is required");
    const std::string demo((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    std::string source = "😀 Lead $a^2$.\r\n\r\n| Item | Value |\r\n| --- | --- |\r\n| sample | 23 |\r\n\r\n";
    for (int copy = 0; copy < 128; ++copy)
        source += demo;
    source += "\r\n\r\nTail $t^2$.\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    require(editor_reveal(editor, authored_offset(source, "Item")), "Could not reach the opening table");
    const bool real_math = node && helper;
    const EquationRenderer renderer = real_math ? mathjax_renderer(node, helper) : EquationRenderer([](std::string_view formula, bool) {
        return gtk_label_new(std::string(formula).c_str());
    });
    require(editor_set_equation_renderer(editor, renderer), "Could not enable equations");
    const auto start = g_get_monotonic_time();
    require(editor_enable_table_preview(editor, true), "Could not enable tables");
    auto *opening = expect_table(editor, "Item", "23");
    require(GTK_IS_LABEL(gtk_grid_get_child_at(opening, 1, 1)),
            "The opening table did not mount before editable ranges");
    const auto first_ms = (g_get_monotonic_time() - start) / 1000;

    require(editor_reveal(editor, authored_offset(source, "Item")), "Could not reach the heading to edit it");
    GtkTextIter heading;
    gtk_text_buffer_get_iter_at_mark(native(editor), &heading, gtk_text_buffer_get_insert(native(editor)));
    const auto input_revision = editor_capture_source(editor);
    require(bool(input_revision), "Could not retain rich input revision");
    const auto edited_at = g_get_monotonic_time();
    gtk_text_buffer_begin_user_action(native(editor));
    gtk_text_buffer_insert(native(editor), &heading, "New ", 4);
    require(hick_editor_snapshot_matches(input_revision.get(), editor_snapshot(editor)), "Pending rich input published an intermediate revision");
    gtk_text_buffer_end_user_action(native(editor));
    const auto dispatch_ms = (g_get_monotonic_time() - edited_at) / 1000.0;
    require(!table_preview(view) && !editor_show_table_preview(editor),
            "A table from an obsolete snapshot survived typing");
    double keyboard_dispatch_ms = 0, key_delivery_commit_ms = 0;
    gint64 key_delivered_at = 0;
    int keyboard_events = 0;
    if (native_keys) {
#ifdef GDK_WINDOWING_X11
        require(GDK_IS_X11_DISPLAY(gdk_display_get_default()), "Rich key routing witness requires X11");
        struct KeyWitness {
            GtkWidget *view;
            GtkEventController *controller = gtk_event_controller_key_new();
            int count = 0;
            gint64 delivered_at = 0;
            explicit KeyWitness(GtkWidget *view) : view(view) {
                gtk_event_controller_set_propagation_phase(controller, GTK_PHASE_CAPTURE);
                g_signal_connect(controller, "key-pressed", G_CALLBACK(+[](GtkEventControllerKey *, guint key, guint, GdkModifierType, gpointer data) -> gboolean {
                    if (key == GDK_KEY_z) {
                        auto &self = *static_cast<KeyWitness *>(data);
                        ++self.count;
                        if (!self.delivered_at) self.delivered_at = g_get_monotonic_time();
                    }
                    return FALSE;
                }), this);
                gtk_widget_add_controller(view, controller);
            }
            ~KeyWitness() { gtk_widget_remove_controller(view, controller); }
        } witness(GTK_WIDGET(view));
        const auto dispatch = [](std::vector<std::string> arguments) {
            std::vector<char *> argv;
            for (auto &arg : arguments) argv.push_back(arg.data());
            argv.push_back(nullptr); gint status = 0;
            return g_spawn_sync(nullptr, argv.data(), nullptr, G_SPAWN_SEARCH_PATH, nullptr, nullptr,
                                nullptr, nullptr, &status, nullptr) && g_spawn_check_wait_status(status, nullptr);
        };
        require(gtk_widget_grab_focus(GTK_WIDGET(view)), "Could not focus source while rich ranges were pending");
        const auto window_id = gdk_x11_surface_get_xid(gtk_native_get_surface(GTK_NATIVE(window)));
        const auto target_length = hick_editor_utf16_length(editor_snapshot(editor)) + 1;
        const auto keyboard_start = g_get_monotonic_time();
        require(dispatch({"xdotool", "windowfocus", "--sync", std::to_string(window_id)})
            && dispatch({"xdotool", "key", "--clearmodifiers", "z"}), "Could not deliver rich-pending X11 key");
        const auto deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
        while (hick_editor_utf16_length(editor_snapshot(editor)) != target_length && g_get_monotonic_time() < deadline) {
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
        }
        keyboard_dispatch_ms = (g_get_monotonic_time() - keyboard_start) / 1000.0;
        keyboard_events = witness.count;
        require(keyboard_events > 0 && hick_editor_utf16_length(editor_snapshot(editor)) == target_length,
                "The pending-rich source editor did not receive and commit its actual X11 key");
        key_delivered_at = witness.delivered_at;
        key_delivery_commit_ms = (g_get_monotonic_time() - key_delivered_at) / 1000.0;
#else
        throw std::runtime_error("Rich key routing witness requires the X11 backend");
#endif
    }
    auto *clock = gtk_widget_get_frame_clock(GTK_WIDGET(view));
    require(clock, "The staged opening editor has no frame clock");
    bool painted = false;
    const auto handler = g_signal_connect(clock, "after-paint", G_CALLBACK(+[](GdkFrameClock *, gpointer data) {
        *static_cast<bool *>(data) = true;
    }), &painted);
    gtk_widget_queue_draw(GTK_WIDGET(view));
    gdk_frame_clock_request_phase(clock, GDK_FRAME_CLOCK_PHASE_AFTER_PAINT);
    const auto paint_deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
    while (!painted && g_get_monotonic_time() < paint_deadline) {
        while (g_main_context_iteration(nullptr, FALSE)) {}
        if (!painted) g_usleep(1000);
    }
    g_signal_handler_disconnect(clock, handler);
    require(painted, "Input did not reach a GTK paint while rich ranges were pending");
    const auto input_paint_ms = (g_get_monotonic_time() - edited_at) / 1000.0;
    const auto key_delivery_paint_ms = key_delivered_at ? (g_get_monotonic_time() - key_delivered_at) / 1000.0 : 0;
    // Expected-source construction and full-source checks are outside the input clock.
    source.insert(source.find("Item"), native_keys ? "New z" : "New ");
    check_text(editor, source);
    if (!directory.empty()) capture_text_view(window, view, directory / "input-painted.png");
    const char *edited_heading = native_keys ? "New zItem" : "New Item";
    require(editor_reveal(editor, authored_offset(source, edited_heading)), "Could not reach the current table");
    opening = expect_table(editor, edited_heading, "23");
    const auto reopened_ms = (g_get_monotonic_time() - edited_at) / 1000;
    require(GTK_IS_LABEL(gtk_grid_get_child_at(opening, 1, 1)), "A stale result upgraded the current table");
    auto *popover = table_preview(view);
    g_object_ref(popover);
    GtkTextIter caret;
    gtk_text_buffer_get_iter_at_mark(native(editor), &caret, gtk_text_buffer_get_insert(native(editor)));
    const auto position = gtk_text_iter_get_offset(&caret);
    const auto top = gtk_adjustment_get_value(editor_source_rows(editor));
    const auto source_selection = editor_source_selection(editor);
    require(source_selection.has_value(), "The staged opening source selection is unavailable");
    const auto reading_mark = [&] {
        GdkRectangle visible, glyph; GtkTextIter first;
        gtk_text_view_get_visible_rect(view, &visible);
        gtk_text_view_get_iter_at_location(view, &first, visible.x, visible.y);
        gtk_text_view_get_iter_location(view, &first, &glyph);
        const auto at = editor_source_offset(editor, gtk_text_iter_get_offset(&first));
        require(bool(at), "Could not map rich-opening reading glyph");
        return std::pair{*at, std::pair{visible.x - glyph.x, visible.y - glyph.y}};
    };
    const auto before_reading = reading_mark();
    // Sample only the asynchronous upgrade wait, excluding fixture source reads and PNG writes.
    struct Heartbeat {
        gint64 last = g_get_monotonic_time();
        std::vector<double> gaps;
        guint timer = 0;
        Heartbeat() {
            timer = g_timeout_add(5, +[](gpointer data) -> gboolean {
                auto &heartbeat = *static_cast<Heartbeat *>(data);
                const auto now = g_get_monotonic_time();
                heartbeat.gaps.push_back((now - heartbeat.last) / 1000.0);
                heartbeat.last = now;
                return G_SOURCE_CONTINUE;
            }, this);
        }
        void stop() { if (timer) g_source_remove(std::exchange(timer, 0)); }
        ~Heartbeat() { stop(); }
    } heartbeat;
    const auto upgrade_start = g_get_monotonic_time();
    GtkWidget *entry = nullptr;
    const auto limit = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    while (g_get_monotonic_time() < limit) {
        if (auto *grid = visible_table_grid(view); grid && GTK_IS_ENTRY(gtk_grid_get_child_at(grid, 1, 1))) {
            entry = gtk_grid_get_child_at(grid, 1, 1);
            break;
        }
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(1000);
    }
    heartbeat.stop();
    const auto upgrade_wait_ms = (g_get_monotonic_time() - upgrade_start) / 1000.0;
    const auto exact_ms = (g_get_monotonic_time() - start) / 1000;
    require(entry && table_preview(view) == popover, "The exact reading did not upgrade the same popover");
    require(editor_text_view(editor) == view, "Rich readiness replaced the native source editor");
    if (!directory.empty()) {
        settle_viewport();
        capture_widget(window, gtk_widget_get_parent(entry), directory / "exact-table.png");
    }
    g_object_unref(popover);
    gtk_text_buffer_get_iter_at_mark(native(editor), &caret, gtk_text_buffer_get_insert(native(editor)));
    require(gtk_text_iter_get_offset(&caret) == position &&
            gtk_adjustment_get_value(editor_source_rows(editor)) == top,
            "Staged previews moved the native caret or viewport");
    const auto exact_selection = editor_source_selection(editor);
    require(exact_selection && exact_selection->anchor == source_selection->anchor
            && exact_selection->caret == source_selection->caret,
            "The exact index moved the directed source selection");
    require(reading_mark() == before_reading, "The exact index moved the native reading glyph or pixel inset");
    gtk_editable_set_text(GTK_EDITABLE(entry), "29");
    g_signal_emit_by_name(entry, "activate");
    auto changed = source;
    changed.replace(changed.find("23 |"), 2, "29");
    check_text(editor, changed);
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    check_text(editor, source);
    require(editor_reveal(editor, authored_offset(source, "Tail $t^2$.") + 7), "Could not reach the final equation");
    expect_equation(editor);
    int equation_width = 0, equation_height = 0;
    size_t equation_dark_pixels = 0;
    if (real_math) {
#if GTK_CHECK_VERSION(4, 10, 0)
        auto *contents = gtk_popover_get_child(table_preview(view));
        auto *picture = GTK_PICTURE(gtk_widget_get_first_child(contents));
        require(GTK_IS_PICTURE(picture), "The full reading did not mount a MathJax picture");
        const auto *alternative = gtk_picture_get_alternative_text(picture);
        require(alternative && std::string_view(alternative) == "t^2", "The full reading mapped the wrong MathJax equation");
        const auto deadline = g_get_monotonic_time() + 6 * G_TIME_SPAN_SECOND;
        while (!gtk_picture_get_paintable(picture) && g_get_monotonic_time() < deadline) {
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
        }
        require(GDK_IS_TEXTURE(gtk_picture_get_paintable(picture)), "Pending MathJax did not produce an actual equation texture");
        auto *texture = GDK_TEXTURE(gtk_picture_get_paintable(picture));
        equation_width = gdk_texture_get_width(texture); equation_height = gdk_texture_get_height(texture);
        require(equation_width > 10 && equation_height > 10 && equation_width <= 640 && equation_height <= 240,
                "Rich opening equation texture has invalid bounds");
        const std::unique_ptr<GdkTextureDownloader, decltype(&gdk_texture_downloader_free)> download(
            gdk_texture_downloader_new(texture), gdk_texture_downloader_free);
        gdk_texture_downloader_set_format(download.get(), GDK_MEMORY_R8G8B8A8);
        std::vector<uint8_t> pixels(equation_width * equation_height * 4);
        gdk_texture_downloader_download_into(download.get(), pixels.data(), equation_width * 4);
        for (size_t index = 0; index < pixels.size(); index += 4)
            if (pixels[index + 3] > 128 && pixels[index] < 100 && pixels[index + 1] < 100 && pixels[index + 2] < 100)
                ++equation_dark_pixels;
        require(equation_dark_pixels > 5, "MathJax texture contains no opaque dark formula glyphs");
        if (!directory.empty()) require(gdk_texture_save_to_png(texture, (directory / "equation-texture.png").c_str()), "Could not retain actual equation texture");
        check_text(editor, source);
#else
        throw std::runtime_error("MathJax pixel witness requires GTK 4.10 headers");
#endif
    } else require(std::string_view(gtk_label_get_text(GTK_LABEL(gtk_popover_get_child(table_preview(view))))) == "t^2",
                   "The full reading lost the distant equation");
    require(editor_reveal(editor, authored_offset(source, "Tail $t^2$.") + 10), "Could not reach text beside the rendered equation");
    require(!editor_show_equation_preview(editor), "The source position after the equation still mapped inside it");
    gtk_text_buffer_begin_user_action(native(editor));
    g_signal_emit_by_name(view, "insert-at-cursor", "!");
    gtk_text_buffer_end_user_action(native(editor));
    auto adjacent = source; adjacent.insert(adjacent.find("Tail $t^2$.") + 10, "!");
    check_text(editor, adjacent);
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Adjacent equation edit Undo was unavailable");
    check_text(editor, source);
    if (!directory.empty()) {
        const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
        const auto number = [&](const char *key, double value) { g_key_file_set_double(receipt.get(), "opening", key, value); };
        g_key_file_set_string(receipt.get(), "opening", "equationRenderer", real_math ? "mathjax" : "label-range-probe");
        number("equationWidth", equation_width); number("equationHeight", equation_height); number("equationOpaqueDarkPixels", equation_dark_pixels);
        g_key_file_set_boolean(receipt.get(), "opening", "atomicInputRevision", TRUE);
        g_key_file_set_boolean(receipt.get(), "opening", "nativeX11KeyboardInput", native_keys);
        g_key_file_set_boolean(receipt.get(), "opening", "nativeReadingPreserved", TRUE);
        g_key_file_set_boolean(receipt.get(), "opening", "adjacentEquationEditUndo", TRUE);
        number("sourceBytes", source.size()); number("openingMs", first_ms); number("reopenedMs", reopened_ms);
        number("exactMs", exact_ms); number("inputDispatchMs", dispatch_ms); number("x11KeyDispatchMs", keyboard_dispatch_ms); number("x11KeyEvents", keyboard_events); number("keyDeliveryCommitMs", key_delivery_commit_ms); number("keyDeliveryPaintMs", key_delivery_paint_ms); number("inputPaintMs", input_paint_ms);
        number("upgradeWaitMs", upgrade_wait_ms); number("heartbeatCount", heartbeat.gaps.size());
        if (!heartbeat.gaps.empty()) {
            g_key_file_set_double_list(receipt.get(), "opening", "heartbeatGapsMs", heartbeat.gaps.data(), heartbeat.gaps.size());
            number("heartbeatMaximumMs", *std::max_element(heartbeat.gaps.begin(), heartbeat.gaps.end()));
        }
        const std::unique_ptr<gchar, decltype(&g_free)> hash(g_compute_checksum_for_data(G_CHECKSUM_SHA256,
            reinterpret_cast<const guchar *>(source.data()), source.size()), g_free);
        g_key_file_set_string(receipt.get(), "opening", "sourceSha256", hash.get());
        g_key_file_set_string(receipt.get(), "opening", "nativeControl", std::to_string(reinterpret_cast<uintptr_t>(view)).c_str());
        g_key_file_set_boolean(receipt.get(), "opening", "openingReadOnly", TRUE);
        g_key_file_set_boolean(receipt.get(), "opening", "sourceAndSelectionPreserved", TRUE);
        require(g_key_file_save_to_file(receipt.get(), (directory / "opening.ini").c_str(), nullptr),
                "Could not retain the staged GTK opening measurements");
    }
    std::cout << source.size() << " bytes: opened a read-only table at " << first_ms
              << " ms, reopened the edited heading in " << reopened_ms
              << " ms, then upgraded the same popover at " << exact_ms << " ms\n";
}
#endif

</gtkhost:copy>

## Mount readable source without Markdown or Yrs

Build the Rust library with `--no-default-features --features ffi` in a separate
Cargo target directory and configure GTK with Markdown, collaboration and rooms
all OFF. The library path must name that plain artifact; compiling a plain C++
host against the full library would not prove the optional dependency boundary.
Run `--plain-only` on that configuration. It must retain native input, exact
Unicode/CRLF source, Undo and Copy while unsupported rich/replica APIs refuse
without moving selection, changing revision or making the editor read-only.
The focused mode explicitly refuses feature-enabled builds rather than passing
by skipping those assertions.

`--plain-atomic-actions NEW_DIRECTORY` also runs in feature-enabled builds with
a plain editor. Observe the original source between native deletion and
insertion, then require one exact astral replacement receipt and single-step
Undo/Redo. A refused signal or revoked editability at commit must keep the
original source revision and directed selection. Disjoint edits share a bounded
envelope; a deliberately distant two-window action uses atomic rope restore,
returns no invented receipt and still undoes in one step. Retain captures and a
terminal receipt so success is tied to these explicit cases.

Exercise overlapping and disjoint draft mutations too: a deterministic 48-action
corpus mixes astral and combining insertions with deletion across CRLF and LF. Calculate
native-scalar boundaries directly from an independent UTF-8 string, combining
only authored CRLF pairs, then update that string beside each native operation.
No draft operation may publish source. The final receipt must reconstruct the
entire expected string from the original; one Undo and Redo must recover both
exact versions. This checks the draft-envelope algorithm across changing offsets,
not just a fixed delete/insert example.

`--document-coordinates-only` requests the new capability cold, edits before
GTK can admit the old completion, then checks off-screen source rows across
200,000 Unicode CRLF lines. It rejects a CRLF interior and capture during a
native action, preserves directed selection, and retains an old index across a
second edit while requiring a fresh result for the new source. Its subscriber
check requests eight times before an edit, then requires one current notification
on the GTK context, no synchronous registration callback, and no notification
after unsubscribe. A subscriber closes its own editor; wait for the root's weak
reference to clear and require its independently retained index to stay valid.
This does not claim native accessibility events, layout geometry or close before
a worker completion.

<gtkhost:copy id="editor-gtk-plain-replay">
#if !defined(HICK_EDITOR_GTK_MARKDOWN) && !defined(HICK_EDITOR_GTK_COLLABORATION)
void check_plain_editor(GtkWindow *window) {
    const std::string source = "one 😀\r\nsecond café e\u0301\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    const auto revision = editor_capture_source(editor);
    require(bool(revision), "Could not capture plain source revision");
    const auto selection = editor_source_selection(editor);
    bool called = false;
    require(!create_collaborative_editor(123), "Plain host created a Yrs replica");
    require(!editor_enable_table_preview(editor, true) && !editor_show_table_preview(editor),
            "Plain host enabled unavailable Markdown tables");
    require(!editor_set_equation_renderer(editor, [&](std::string_view, bool) {
        called = true; return gtk_label_new("unavailable");
    }) && !editor_show_equation_preview(editor) && !mathjax_renderer("node", "helper"),
            "Plain host enabled unavailable equations");
    require(!editor_on_local_update(editor, [&](auto) { called = true; }) &&
            !editor_on_local_caret(editor, [&](auto) { called = true; }) &&
            !editor_state_vector(editor) && !editor_update_since(editor, {}) &&
            !editor_replica_actor(editor) && editor_apply_update(editor, {}) == ReplicaUpdate::Refused,
            "Plain host exposed unavailable replica state");
    const auto after = editor_source_selection(editor);
    require(!called && selection && after && selection->anchor == after->anchor && selection->caret == after->caret &&
            hick_editor_snapshot_matches(revision.get(), editor_snapshot(editor)) && gtk_text_view_get_editable(view),
            "Unavailable capability disturbed readable editable source");
    check_text(editor, source);
    g_signal_emit_by_name(view, "insert-at-cursor", "ok");
    check_text(editor, "ok" + source);
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Plain native Undo was unavailable");
    check_text(editor, source);
    g_signal_emit_by_name(view, "select-all", TRUE);
    g_signal_emit_by_name(view, "copy-clipboard");
    require(clipboard_text(editor) == source, "Plain source Copy lost Unicode or CRLF");
    std::cout << "Plain GTK host refused unavailable capabilities and retained native input, Undo and exact source Copy\n";
}
#endif

void check_document_coordinates(GtkWindow *window) {
    std::string source;
    for (int row = 0; row < 200000; ++row) source += "α🐝\r\n";
    auto *editor = mount(window, source);
    const auto old = editor_capture_source(editor);
    require(!editor_capture_document_coordinates(editor), "Cold document coordinates blocked until ready");
    // Do not pump GTK between the cold request and edit: the old worker's
    // completion cannot attach until the published source has changed.
    g_signal_emit_by_name(editor_text_view(editor), "insert-at-cursor", "Z");
    const auto current = editor_capture_source(editor);
    require(!hick_editor_snapshot_matches(old.get(), current.get()), "Coordinate race did not change source");
    const auto selection = editor_source_selection(editor).value();
    DocumentCoordinates coordinates(nullptr, hick_editor_projection_close);
    const auto deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    do {
        coordinates = editor_capture_document_coordinates(editor);
        if (!coordinates) { while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000); }
    } while (!coordinates && g_get_monotonic_time() < deadline);
    require(coordinates && hick_editor_projection_matches(coordinates.get(), current.get())
        && !hick_editor_projection_matches(coordinates.get(), old.get()), "Stale document coordinates attached to edited source");
    require(hick_editor_projection_length(coordinates.get()) == 600001, "Whole-source coordinate length used the mounted window");
    for (size_t row : {size_t(0), size_t(99999), size_t(199999)}) {
        size_t mapped = 0;
        require(hick_editor_projection_to_utf16(coordinates.get(), 1 + row * 3, &mapped) == HICK_EDITOR_OK && mapped == 1 + row * 5,
                "Offscreen document scalar mapped to the wrong source row");
        require(hick_editor_projection_from_utf16(coordinates.get(), 1 + row * 5, &mapped) == HICK_EDITOR_OK && mapped == 1 + row * 3,
                "Offscreen source row mapped to the wrong document scalar");
    }
    size_t mapped = 71;
    require(hick_editor_projection_from_utf16(coordinates.get(), 5, &mapped) == HICK_EDITOR_INVALID && mapped == 71,
            "CRLF interior acquired a document coordinate");
    const auto after = editor_source_selection(editor).value();
    require(selection.anchor == after.anchor && selection.caret == after.caret, "Coordinate admission moved source selection");
    check_text(editor, "Z" + source);
    gtk_text_buffer_begin_user_action(native(editor));
    require(!editor_capture_document_coordinates(editor), "Unfinished native action exposed document coordinates");
    gtk_text_buffer_end_user_action(native(editor));
    g_signal_emit_by_name(editor_text_view(editor), "insert-at-cursor", "!");
    const auto latest = editor_capture_source(editor);
    DocumentCoordinates refreshed(nullptr, hick_editor_projection_close);
    const auto refresh_deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    do {
        refreshed = editor_capture_document_coordinates(editor);
        if (!refreshed) { while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000); }
    } while (!refreshed && g_get_monotonic_time() < refresh_deadline);
    require(refreshed && hick_editor_projection_matches(refreshed.get(), latest.get())
        && !hick_editor_projection_matches(coordinates.get(), latest.get())
        && hick_editor_projection_matches(coordinates.get(), current.get()), "Retained coordinates crossed source revisions");
    require(hick_editor_projection_length(coordinates.get()) == 600001
        && hick_editor_projection_length(refreshed.get()) == 600002, "Retained coordinate lifetime lost its source");
    check_text(editor, "Z!" + source);
    std::cout << "Verified worker-prepared whole-document coordinates, busy capture, retained lifetime and stale-source rejection across 200000 Unicode CRLF rows\n";
}

void check_document_coordinate_notifications(GtkWindow *window) {
    std::string source;
    for (int row = 0; row < 200000; ++row) source += "α🐝\r\n";
    auto *editor = mount(window, source);
    bool registering = true;
    unsigned notifications = 0;
    editor_on_document_coordinates(editor, [&] {
        require(!registering && g_main_context_is_owner(g_main_context_default()), "Coordinate notification escaped GTK admission");
        auto index = editor_capture_document_coordinates(editor);
        require(index && hick_editor_projection_matches(index.get(), editor_snapshot(editor)), "Coordinate subscriber received an obsolete source");
        ++notifications;
    });
    registering = false;
    require(notifications == 0, "Coordinate registration invoked its subscriber synchronously");
    for (int n = 0; n < 8; ++n) editor_capture_document_coordinates(editor);
    // A completion cannot run on GTK before this edit; stale work must not notify.
    g_signal_emit_by_name(editor_text_view(editor), "insert-at-cursor", "Z");
    const auto deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    while (!notifications && g_get_monotonic_time() < deadline) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    require(notifications == 1, "Coalesced coordinate requests did not notify exactly once for current source");
    editor_on_document_coordinates(editor, {});
    g_signal_emit_by_name(editor_text_view(editor), "insert-at-cursor", "!");
    const auto unsubscribed_deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    DocumentCoordinates after(nullptr, hick_editor_projection_close);
    do {
        while (g_main_context_iteration(nullptr, FALSE)) {}
        after = editor_capture_document_coordinates(editor);
        if (!after) g_usleep(1000);
    } while (!after && g_get_monotonic_time() < unsubscribed_deadline);
    require(after && notifications == 1, "Unsubscribed coordinate observer received a completion");
    check_text(editor, "Z!" + source);

    editor = mount(window, "α🐝\r\n");
    GWeakRef root; g_weak_ref_init(&root, G_OBJECT(editor));
    bool closed = false;
    DocumentCoordinates retained(nullptr, hick_editor_projection_close);
    editor_on_document_coordinates(editor, [&] {
        retained = editor_capture_document_coordinates(editor);
        require(bool(retained), "Closing coordinate subscriber received no index");
        gtk_window_set_child(window, nullptr);
        closed = true;
    });
    const auto close_deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    while (!closed && g_get_monotonic_time() < close_deadline) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    const auto alive = [&] {
        auto *value = g_weak_ref_get(&root);
        if (value) g_object_unref(value);
        return value != nullptr;
    };
    const auto release_deadline = g_get_monotonic_time() + 2 * G_TIME_SPAN_SECOND;
    while (alive() && g_get_monotonic_time() < release_deadline) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    const bool released = !alive();
    g_weak_ref_clear(&root);
    require(closed && released && retained && hick_editor_projection_length(retained.get()) == 3,
            "Coordinate callback could not safely release its editor and retain the index");
    std::cout << "Verified GTK coordinate readiness notification, request coalescing, unsubscribe and close from subscriber\n";
}

void check_plain_atomic_actions(GtkWindow *window, const std::filesystem::path &directory) {
    require(std::filesystem::create_directory(directory), "Supply a new atomic-action directory");
    const std::string original = "A🐝\r\nB";
    auto *editor = mount(window, original); auto *view = editor_text_view(editor); auto *buffer = native(editor);
    const auto before = editor_capture_source(editor);
    GtkTextIter first, last;
    gtk_text_buffer_get_iter_at_offset(buffer, &first, 1); gtk_text_buffer_get_iter_at_offset(buffer, &last, 2);
    gtk_text_buffer_select_range(buffer, &first, &last);
    gtk_text_buffer_begin_user_action(buffer);
    gtk_text_buffer_delete_selection(buffer, TRUE, TRUE);
    require(hick_editor_snapshot_matches(before.get(), editor_snapshot(editor)) && !editor_capture_source(editor),
        "Selection deletion escaped its pending native action");
    gtk_text_buffer_insert_at_cursor(buffer, "👝", -1);
    require(hick_editor_snapshot_matches(before.get(), editor_snapshot(editor)), "Selection insertion published before commit");
    gtk_text_buffer_end_user_action(buffer);
    check_text(editor, "A👝\r\nB");
    HickEditorRange removed{}, inserted{};
    require(hick_editor_snapshot_change(editor_snapshot(editor), before.get(), &removed, &inserted) == HICK_EDITOR_OK
        && removed.start == 1 && removed.end == 5 && inserted.start == 1 && inserted.end == 5,
        "Grouped selected replacement did not publish one exact source receipt");
    capture_ready_frame(window, GTK_WIDGET(view), directory / "replacement.png");
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Grouped replacement Undo unavailable");
    check_text(editor, original);
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.redo", nullptr), "Grouped replacement Redo unavailable");
    check_text(editor, "A👝\r\nB");
    for (int refusal : {0, 1, 2}) {
        editor = mount(window, original); view = editor_text_view(editor); buffer = native(editor);
        const auto source = editor_capture_source(editor); const auto selected = editor_source_selection(editor).value();
        gtk_text_buffer_begin_user_action(buffer);
        gtk_text_buffer_get_iter_at_offset(buffer, &first, 1); gtk_text_buffer_get_iter_at_offset(buffer, &last, 2);
        gtk_text_buffer_delete(buffer, &first, &last);
        if (refusal < 2) gtk_text_view_set_editable(view, FALSE);
        if (refusal == 1) g_signal_emit_by_name(view, "insert-at-cursor", "x");
        if (refusal == 2) {
            const std::string oversized(32769, 'x');
            gtk_text_buffer_insert_at_cursor(buffer, oversized.data(), oversized.size());
        }
        gtk_text_buffer_end_user_action(buffer);
        check_text(editor, original);
        const auto after = editor_source_selection(editor).value();
        require(hick_editor_snapshot_matches(source.get(), editor_snapshot(editor)) && selected.anchor == after.anchor
            && selected.caret == after.caret && bool(gtk_text_view_get_editable(view)) == (refusal == 2),
            "Refused native action changed published revision, selection or editability");
        capture_ready_frame(window, GTK_WIDGET(view), directory / (refusal == 0 ? "refused-commit.png" : refusal == 1 ? "refused-signal.png" : "refused-oversize.png"));
    }
    editor = mount(window, "abcdef\r\n"); buffer = native(editor);
    const auto disjoint = editor_capture_source(editor);
    gtk_text_buffer_begin_user_action(buffer);
    gtk_text_buffer_get_start_iter(buffer, &first); gtk_text_buffer_insert(buffer, &first, "X", 1);
    gtk_text_buffer_get_end_iter(buffer, &last); gtk_text_buffer_insert(buffer, &last, "Y", 1);
    check_text(editor, "abcdef\r\n");
    gtk_text_buffer_end_user_action(buffer);
    check_text(editor, "Xabcdef\r\nY");
    require(hick_editor_snapshot_change(editor_snapshot(editor), disjoint.get(), &removed, &inserted) == HICK_EDITOR_OK
        && removed.start == 0 && removed.end == 8 && inserted.start == 0 && inserted.end == 10,
        "Disjoint native edits lost their common source envelope");
    std::string large;
    for (int row = 0; row < 1200; ++row) large += std::string(70, 'a') + "\r\n";
    editor = mount(window, large); buffer = native(editor);
    const auto wide = editor_capture_source(editor);
    gtk_text_buffer_begin_user_action(buffer);
    gtk_text_buffer_get_start_iter(buffer, &first); gtk_text_buffer_insert(buffer, &first, "X", 1);
    require(editor_reveal(editor, hick_editor_utf16_length(wide.get()) + 1), "Could not reveal wide action tail");
    g_signal_emit_by_name(editor_text_view(editor), "insert-at-cursor", "Y");
    check_text(editor, large);
    gtk_text_buffer_end_user_action(buffer);
    check_text(editor, "X" + large + "Y");
    removed = {71,72}; inserted = {81,82};
    require(hick_editor_snapshot_change(editor_snapshot(editor), wide.get(), &removed, &inserted) == HICK_EDITOR_INVALID
        && removed.start == 71 && removed.end == 72 && inserted.start == 81 && inserted.end == 82,
        "Wide atomic restore invented a replacement receipt");
    require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(editor)), "text.undo", nullptr), "Wide action Undo unavailable");
    check_text(editor, large);
    capture_ready_frame(window, GTK_WIDGET(editor_text_view(editor)), directory / "wide-undo.png");
    uint32_t random = 0x6849636b;
    const auto next = [&]() { random = random * 1664525u + 1013904223u; return random; };
    const std::vector<std::string> insertions = {"x", "🐝", "e\u0301", "αβ"};
    std::ofstream corpus(directory / "mixed.csv");
    corpus << "action,operations,beforeBytes,afterBytes,removedStart,removedEnd,insertedStart,insertedEnd\n";
    for (unsigned action = 0; action < 48; ++action) {
        const std::string initial = "α🐝e\u0301\r\nsecond\r\nthird\nlast";
        editor = mount(window, initial); buffer = native(editor);
        const auto retained = editor_capture_source(editor);
        auto expected = initial;
        gtk_text_buffer_begin_user_action(buffer);
        for (unsigned operation = 0; operation < 7; ++operation) {
            // GTK projects each CRLF pair to one scalar. Derive offsets without
            // using the adapter's boundary vector or the Rust coordinate API.
            std::vector<size_t> offsets{0};
            for (size_t at = 0; at < expected.size();) {
                if (expected[at] == '\r' && at + 1 < expected.size() && expected[at + 1] == '\n') at += 2;
                else at = size_t(g_utf8_next_char(expected.data() + at) - expected.data());
                offsets.push_back(at);
            }
            const auto length = offsets.size() - 1;
            auto from = size_t(next()) % (length + 1), to = size_t(next()) % (length + 1);
            if (from > to) std::swap(from, to);
            if (operation % 3 == 0) to = from;
            const auto replacement = operation == 6 ? std::string("#") : insertions[next() % insertions.size()];
            gtk_text_buffer_get_iter_at_offset(buffer, &first, int(from));
            gtk_text_buffer_get_iter_at_offset(buffer, &last, int(to));
            gtk_text_buffer_delete(buffer, &first, &last);
            gtk_text_buffer_insert(buffer, &first, replacement.data(), replacement.size());
            expected.replace(offsets[from], offsets[to] - offsets[from], replacement);
            require(hick_editor_snapshot_matches(retained.get(), editor_snapshot(editor)),
                    "Mixed native draft published source before its action ended");
        }
        gtk_text_buffer_end_user_action(buffer);
        check_text(editor, expected);
        require(hick_editor_snapshot_change(editor_snapshot(editor), retained.get(), &removed, &inserted) == HICK_EDITOR_OK,
                "Mixed native action lost its direct receipt");
        require(removed.start <= removed.end && removed.end <= initial.size()
            && inserted.start <= inserted.end && inserted.end <= expected.size()
            && removed.start == inserted.start
            && initial.substr(0, removed.start) + expected.substr(inserted.start, inserted.end - inserted.start)
                + initial.substr(removed.end) == expected,
                "Mixed native receipt did not reconstruct the exact source");
        require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(editor)), "text.undo", nullptr), "Mixed action Undo unavailable");
        check_text(editor, initial);
        require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(editor)), "text.redo", nullptr), "Mixed action Redo unavailable");
        check_text(editor, expected);
        corpus << action << ",7," << initial.size() << ',' << expected.size() << ',' << removed.start << ',' << removed.end
            << ',' << inserted.start << ',' << inserted.end << '\n';
    }
    require(bool(corpus), "Could not retain mixed-action corpus receipt");
    capture_ready_frame(window, GTK_WIDGET(editor_text_view(editor)), directory / "mixed-redo.png");
    std::ofstream receipt(directory / "atomic.txt");
    receipt << "selectionReplacement=1\nmidActionSourceStable=1\nrefusedSignal=1\nrefusedOversize=1\nrefusedCommit=1\ndisjointEnvelope=1\nwideRestore=1\nwideUndo=1\nmixedActions=48\nmixedOperations=336\n";
    require(bool(receipt), "Could not retain atomic-action receipt");
}

</gtkhost:copy>

## Recover two independent GTK editor processes

The room driver also accepts `--separate-processes`: each actor mounts one
editor in its own OS process and GTK context. Files synchronize replay phases,
not document data. Both actors exchange source and presence only through the
real room. The offline actor retains its emoji selection/reading mark, undoes
and redoes only its prefix, then waits for final delete confirmation before
closing. The observer must see each phase and peer selection before permitting
the next command. Persist merged/final views and per-process output when the
driver receives `--artifacts NEW_DIRECTORY`.

Wait for GTK's paint frame before taking each capture: receiving the new source
and presence does not prove that the native snapshot is ready. A close request's
boolean says it was accepted; require the separate `Closing` state and then
`Closed` confirmation rather than treating acceptance as completed persistence.

<gtkhost:copy id="editor-gtk-room-process-replay">
#ifdef HICK_EDITOR_GTK_ROOMS
// Markers coordinate replay phases only; document and presence cross the real
// WebSocket server. Keep pumping this process's own GTK context while waiting.
void await_room_marker(const std::filesystem::path &directory, const char *name) {
    const auto limit = g_get_monotonic_time() + 40 * G_TIME_SPAN_SECOND;
    while (g_get_monotonic_time() < limit) {
        if (std::filesystem::is_regular_file(directory / name)) return;
        if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(2000);
    }
    throw std::runtime_error(std::string("Timed out waiting for peer process phase: ") + name);
}

void check_room_process(bool first, const char *endpoint, const std::filesystem::path &markers) {
    auto *window = GTK_WINDOW(gtk_window_new());
    gtk_window_set_default_size(window, 800, 500);
    auto *editor = mount_widget(window, create_collaborative_editor(first ? 10001 : 10002));
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    require(editor_join_room(editor, endpoint), "Independent GTK process could not join room");
    require(!gtk_text_view_get_editable(view), "Independent GTK process edited before admission");
    await_room(editor, editor);
    const std::string initial = "one 😀\r\nsecond line\r\n";
    const std::string merged = "Offline one 😀\r\nsecond line!\r\n";
    const std::string undone = "one 😀\r\nsecond line!\r\n";
    const std::string final_source = "Offline one 😀\r\nsecond line\r\n";
    await_text(editor, initial);
    if (first) {
        select_emoji(editor, 4);
        await_room_marker(markers, "second-ready");
        room_marker(markers, "cut-socket");
        await_offline(editor);
        require(gtk_text_view_get_editable(view), "Disconnected process lost its editable draft");
        require(editor_reveal(editor, 0), "Could not reveal independent offline insertion");
        g_signal_emit_by_name(view, "insert-at-cursor", "Offline ");
        finish_native_gesture(editor);
        select_emoji(editor, 12);
        check_text(editor, "Offline " + initial);
        GtkTextIter reading;
        gtk_text_buffer_get_iter_at_mark(buffer, &reading, gtk_text_buffer_get_insert(buffer));
        auto *mark = gtk_text_buffer_create_mark(buffer, nullptr, &reading, TRUE);
        const auto mark_offset = [&] {
            GtkTextIter at;
            gtk_text_buffer_get_iter_at_mark(buffer, &at, mark);
            return gtk_text_iter_get_offset(&at);
        };
        room_marker(markers, "offline-selected");
        await_room_marker(markers, "online-edited");
        require(gtk_text_buffer_get_has_selection(buffer), "Other process cleared the offline selection");
        room_marker(markers, "offline-edits");
        await_text(editor, merged);
        await_room(editor, editor);
        const auto retained = editor_source_selection(editor);
        require(retained && retained->anchor == 14 && retained->caret == 12 && mark_offset() == 12,
                "Independent reconnect changed source selection or native reading mark");
        await_room_marker(markers, "merge-observed");
        settle_viewport();
        capture_text_view(window, view, markers / "first-merged.png");
        gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
        await_text(editor, undone);
        require(mark_offset() == 4, "Independent local Undo lost the native reading mark");
        room_marker(markers, "undone");
        await_room_marker(markers, "undo-observed");
        gtk_widget_activate_action(GTK_WIDGET(view), "text.redo", nullptr);
        await_text(editor, merged);
        require(mark_offset() == 12, "Independent local Redo lost the native reading mark");
        room_marker(markers, "redone");
        await_room_marker(markers, "redo-observed");
        const auto end = hick_editor_utf16_length(editor_snapshot(editor)) - 2;
        require(editor_reveal(editor, end), "Could not reveal independent final deletion");
        GtkTextIter bang, after;
        gtk_text_buffer_get_iter_at_mark(buffer, &after, gtk_text_buffer_get_insert(buffer));
        bang = after;
        require(gtk_text_iter_backward_char(&bang) && gtk_text_iter_get_char(&bang) == '!',
                "Independent final edit was not a delete-only edit");
        gtk_text_buffer_delete(buffer, &bang, &after);
        check_text(editor, final_source);
        require(editor_request_room_close(editor) && editor_room_state(editor) == RoomState::Closing,
                "Independent process did not enter confirmation wait after accepting close");
        require(!gtk_text_view_get_editable(view), "Independent closing process remained editable");
        const auto limit = g_get_monotonic_time() + 12 * G_TIME_SPAN_SECOND;
        while (editor_room_state(editor) == RoomState::Closing && g_get_monotonic_time() < limit) {
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(2000);
        }
        require(editor_room_state(editor) == RoomState::Closed, "Independent final deletion was not confirmed");
        room_marker(markers, "first-closed");
    } else {
        await_peer_selection(editor, 10001, SourceSelection{6, 4});
        room_marker(markers, "second-ready");
        await_room_marker(markers, "offline-selected");
        require(editor_reveal(editor, hick_editor_utf16_length(editor_snapshot(editor)) - 2),
                "Could not reveal independent online insertion");
        g_signal_emit_by_name(view, "insert-at-cursor", "!");
        await_text(editor, undone);
        room_marker(markers, "online-edited");
        await_text(editor, merged);
        await_peer_selection(editor, 10001, SourceSelection{14, 12});
        settle_viewport();
        capture_text_view(window, view, markers / "second-merged.png");
        room_marker(markers, "merge-observed");
        await_room_marker(markers, "undone");
        await_text(editor, undone);
        await_peer_selection(editor, 10001, SourceSelection{6, 4});
        room_marker(markers, "undo-observed");
        await_room_marker(markers, "redone");
        await_text(editor, merged);
        await_peer_selection(editor, 10001, SourceSelection{14, 12});
        room_marker(markers, "redo-observed");
        await_room_marker(markers, "first-closed");
        await_text(editor, final_source);
        await_peer_selection(editor, 10001, std::nullopt);
        settle_viewport();
        capture_text_view(window, view, markers / "second-final.png");
        require(editor_request_room_close(editor), "Converged independent observer refused close");
        const auto limit = g_get_monotonic_time() + 12 * G_TIME_SPAN_SECOND;
        while (editor_room_state(editor) == RoomState::Closing && g_get_monotonic_time() < limit) {
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(2000);
        }
        require(editor_room_state(editor) == RoomState::Closed, "Independent observer closed before confirmation");
    }
    gtk_window_destroy(window);
    std::cout << "Independent GTK process " << (first ? 10001 : 10002)
              << " verified real-room edits, presence, local history and confirmed source\n";
}

#endif

</gtkhost:copy>

## Separate native selection ownership from replica recovery

The live-room replay collapses a selection, types a prefix and immediately
selects another range through GTK actions. X11 PRIMARY release and reacquisition
can share one millisecond timestamp. GTK rejects only older release events, so
a pending equal-time release can detach the newer selection even in a stock
control. End that simulated gesture with a display round-trip and event dispatch
before creating the next selection. This belongs in the replay; changing native
clipboard handling would change the embedded control's platform behavior.

Run `--primary-only NEW_DIRECTORY` to compare stock and embedded controls.
Thirty same-turn sequences per control record the observed race without
requiring it to occur. Thirty sequences with the native event boundary must
retain the exact directed emoji selection, source text and Copy value. Persist
the final states and images. The boundary does not reselect after a failure or
change the live-room selection assertions; it delivers the preceding gesture's
pending notifications before the next gesture starts.

Run `--primary-export-only NEW_DIRECTORY` independently to check a different
boundary: PRIMARY must export the logical selection, not the mounted native
slice. Real Ctrl+End/Ctrl+A input selects many-line and oversized Unicode sources
in both stock and embedded controls, editable and read-only. Stock exports its
normalized native LF text; Hickory must retain authored CRLF bytes. Read PRIMARY
through GDK without issuing Copy, retain actual/expected bytes and source ranges,
and verify the ordinary clipboard sentinel stays unchanged. Capture every case
before failing the aggregate export assertion so a first mismatch cannot hide
other profiles. Each profile runs in its own GTK process so its teardown and
foreign ownership cannot interfere with a later stock control. Then transfer ownership to another provider: the selection must
collapse at its caret and pending publication must not reclaim PRIMARY. Deliver
selection-release events between navigation and Select All, just as the existing
native gesture replay does; otherwise stock GTK can lose the new selection to
a preceding gesture's delayed notification. Tear down
the editor and read its retained old provider to establish immutable snapshot
lifetime. A separate GTK process requests each selection over X11 and retains
its bytes while the owner services native events. Embedded editable controls
also replace the selection with real typing and two Undo steps, observing the
stock deletion/insertion transaction boundary; read-only controls must
refuse the same input. These cover cross-process text transfer, not middle-click
paste placement in an independent application's editor.

<gtkhost:copy id="editor-gtk-primary-replay">
bool read_primary_process(const std::filesystem::path &destination, const std::string &profile = {}) {
    const auto executable = std::filesystem::absolute(g_get_prgname()).string();
    const std::unique_ptr<GSubprocess, decltype(&g_object_unref)> child(
        g_subprocess_new(G_SUBPROCESS_FLAGS_NONE, nullptr, executable.c_str(), profile.empty() ? "--primary-reader" : "--primary-export-case", destination.c_str(), profile.empty() ? nullptr : profile.c_str(), nullptr), g_object_unref);
    require(bool(child), "Could not launch independent PRIMARY reader");
    struct Completion { bool done = false, waited = false; } completion;
    g_subprocess_wait_async(child.get(), nullptr, +[](GObject *object, GAsyncResult *result, gpointer data) {
        auto &completion = *static_cast<Completion *>(data);
        completion.waited = g_subprocess_wait_finish(G_SUBPROCESS(object), result, nullptr); completion.done = true;
    }, &completion);
    const auto deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    bool timed_out = false;
    while (!completion.done) {
        if (!timed_out && g_get_monotonic_time() >= deadline) { timed_out = true; g_subprocess_force_exit(child.get()); }
        while (g_main_context_iteration(nullptr, FALSE)) {}
        if (!completion.done) g_usleep(1000);
    }
    const bool success = !timed_out && completion.waited && g_subprocess_get_successful(child.get());
    require(!profile.empty() || success, "Independent PRIMARY reader failed");
    return success;
}

void check_primary_export(GtkWindow *window, const std::filesystem::path &directory, std::string_view profile) {
#ifdef GDK_WINDOWING_X11
    require(GDK_IS_X11_DISPLAY(gdk_display_get_default()), "PRIMARY export replay requires owned X11");
    bool exports_match = true, found = false;
    for (bool wide : {false, true}) for (bool embedded : {false, true}) for (bool read_only : {false, true}) {
        const auto stem = std::string(wide ? "wide-" : "rows-") + (embedded ? "embedded" : "stock") + (read_only ? "-readonly" : "-editable");
        if (profile != stem) continue;
        found = true;
        std::string source;
        for (int row = 0; row < 1200; ++row) source += "row café 🐝 e\u0301 0123456789" + std::string(wide ? " " : "\r\n");
        const auto expected = embedded ? source : PointerText(source).display;
        GtkWidget *editor = nullptr;
        GtkTextView *view;
        if (embedded) { editor = mount(window, source); view = editor_text_view(editor); }
        else {
            view = GTK_TEXT_VIEW(gtk_text_view_new());
            const auto normalized = PointerText(source).display;
            gtk_text_buffer_set_text(gtk_text_view_get_buffer(view), normalized.data(), int(normalized.size()));
            gtk_text_buffer_set_enable_undo(gtk_text_view_get_buffer(view), TRUE);
            gtk_window_set_child(window, GTK_WIDGET(view)); gtk_window_present(window);
        }
        if (embedded) editor_set_native_wrap(editor, wide ? GTK_WRAP_WORD_CHAR : GTK_WRAP_NONE);
        else gtk_text_view_set_wrap_mode(view, wide ? GTK_WRAP_WORD_CHAR : GTK_WRAP_NONE);
        gtk_text_view_set_editable(view, !read_only); settle_viewport();
        const std::string sentinel = "ordinary clipboard remains separate 🐝";
        gdk_clipboard_set_text(gtk_widget_get_clipboard(GTK_WIDGET(view)), sentinel.c_str());
        const auto xid = std::to_string(gdk_x11_surface_get_xid(gtk_native_get_surface(GTK_NATIVE(window))));
        dispatch_pointer({"windowfocus", "--sync", xid, "key", "ctrl+End"});
        finish_native_gesture(GTK_WIDGET(view));
        dispatch_pointer({"key", "ctrl+a", "sleep", "0.15"});
        settle_viewport();
        const auto actual = clipboard_text(GTK_WIDGET(view), true);
        std::ofstream(directory / (stem + "-actual.txt"), std::ios::binary) << actual;
        std::ofstream(directory / (stem + "-expected.txt"), std::ios::binary) << expected;
        read_primary_process(directory / (stem + "-external.txt"));
        std::ifstream input(directory / (stem + "-external.txt"), std::ios::binary);
        const std::string external((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        require(external == actual, "Independent PRIMARY reader differs from the local native provider");
        std::ofstream receipt(directory / (stem + ".ini"));
        receipt << "externalMatches=1\n";
        receipt << "expectedBytes=" << expected.size() << "\nactualBytes=" << actual.size()
                << "\nexact=" << (actual == expected) << '\n';
        if (embedded) {
            const auto selected = editor_source_selection(editor);
            require(bool(selected), "PRIMARY source selection unavailable");
            receipt << "anchor=" << selected->anchor << "\ncaret=" << selected->caret << '\n';
            require(selected->anchor == hick_editor_utf16_length(editor_snapshot(editor)) && selected->caret == 0,
                    "PRIMARY fixture did not select the logical whole source");
            check_text(editor, source);
        } else {
            auto *buffer = gtk_text_view_get_buffer(view); GtkTextIter anchor, caret;
            gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
            gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
            receipt << "anchor=" << gtk_text_iter_get_offset(&anchor) << "\ncaret=" << gtk_text_iter_get_offset(&caret) << '\n';
            require(gtk_text_iter_get_offset(&anchor) == gtk_text_buffer_get_char_count(buffer) && gtk_text_iter_get_offset(&caret) == 0,
                    "Stock PRIMARY fixture did not select the native whole source");
        }
        require(clipboard_text(GTK_WIDGET(view)) == sentinel, "PRIMARY selection changed the ordinary clipboard");
        capture_text_view(window, view, directory / (stem + ".png"));
        exports_match = exports_match && actual == expected;
        auto *primary = gtk_widget_get_primary_clipboard(GTK_WIDGET(view));
        const std::unique_ptr<GdkContentProvider, decltype(&g_object_unref)> retained(
            GDK_CONTENT_PROVIDER(g_object_ref(gdk_clipboard_get_content(primary))), g_object_unref);
        const auto expect_text = [&](const std::string &text) {
            if (embedded) check_text(editor, text);
            else {
                auto *buffer = gtk_text_view_get_buffer(view); GtkTextIter first, last;
                gtk_text_buffer_get_bounds(buffer, &first, &last);
                const std::unique_ptr<char, decltype(&g_free)> value(gtk_text_buffer_get_text(buffer, &first, &last, TRUE), g_free);
                require(text == value.get(), "Stock PRIMARY source-change history differs");
            }
        };
        dispatch_pointer({"key", "x", "sleep", "0.15"}); settle_viewport();
        expect_text(read_only ? expected : "x");
        if (!read_only) {
            require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "PRIMARY insertion Undo unavailable");
            settle_viewport(); expect_text("");
            require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "PRIMARY selection-deletion Undo unavailable");
            settle_viewport(); expect_text(expected);
            receipt << "historyStates=x,empty,original\n";
        }
        require(clipboard_text(GTK_WIDGET(view), true) == expected, "PRIMARY did not follow the restored source selection");
        receipt << "sourcePermissionAndHistory=1\n";
        gdk_clipboard_set_text(primary, "foreign PRIMARY owner"); finish_native_gesture(GTK_WIDGET(view)); settle_viewport();
        require(clipboard_text(GTK_WIDGET(view), true) == "foreign PRIMARY owner", "Editor reclaimed PRIMARY after ownership loss");
        if (embedded) {
            const auto collapsed = editor_source_selection(editor);
            require(collapsed && collapsed->anchor == 0 && collapsed->caret == 0, "PRIMARY ownership loss did not collapse at the logical caret");
            check_text(editor, source);
        } else require(!gtk_text_buffer_get_has_selection(gtk_text_view_get_buffer(view)), "Stock PRIMARY ownership loss retained selection");
        receipt << "ownershipLostWithoutReclaim=1\n";
        gtk_window_set_child(window, nullptr); finish_native_gesture(GTK_WIDGET(window)); settle_viewport();
        if (embedded) {
            GValue value = G_VALUE_INIT; g_value_init(&value, G_TYPE_STRING);
            const bool read = gdk_content_provider_get_value(retained.get(), &value, nullptr);
            const bool exact = read && g_value_get_string(&value) && expected == g_value_get_string(&value);
            g_value_unset(&value);
            require(exact, "Retained source provider changed after ownership loss or widget teardown");
            receipt << "retainedSnapshotAfterTeardown=1\n";
        }
        gdk_clipboard_set_content(gtk_widget_get_primary_clipboard(GTK_WIDGET(window)), nullptr);
        finish_native_gesture(GTK_WIDGET(window)); settle_viewport();
    }
    require(found, "Unknown PRIMARY export profile");
    require(exports_match, "PRIMARY exports only part of the logical source; inspect per-profile actual and expected bytes");
#else
    throw std::runtime_error("PRIMARY export replay requires owned X11");
#endif
}

void check_primary_gestures(GtkWindow *window, const std::filesystem::path &directory) {
    const std::string source = "one 😀\r\nsecond line\r\n";
    for (const bool embedded : {false, true}) {
        for (const bool boundary : {false, true}) {
            int lost = 0;
            for (int trial = 0; trial < 30; ++trial) {
                GtkWidget *editor = nullptr;
                GtkTextView *view;
                if (embedded) {
                    editor = mount(window, source);
                    view = editor_text_view(editor);
                } else {
                    view = GTK_TEXT_VIEW(gtk_text_view_new());
                    gtk_text_buffer_set_text(gtk_text_view_get_buffer(view), "one 😀\nsecond line\n", -1);
                    gtk_window_set_child(window, GTK_WIDGET(view));
                    gtk_window_present(window);
                }
                settle_viewport();
                auto *buffer = gtk_text_view_get_buffer(view);
                const auto select = [&](int at) {
                    GtkTextIter anchor, caret;
                    gtk_text_buffer_get_iter_at_offset(buffer, &anchor, at + 1);
                    gtk_text_buffer_get_iter_at_offset(buffer, &caret, at);
                    gtk_text_buffer_select_range(buffer, &caret, &anchor);
                };
                select(4);
                settle_viewport();
                if (embedded) require(editor_reveal(editor, 0), "Could not reveal PRIMARY fixture head");
                else {
                    GtkTextIter head;
                    gtk_text_buffer_get_start_iter(buffer, &head);
                    gtk_text_buffer_place_cursor(buffer, &head);
                }
                g_signal_emit_by_name(view, "insert-at-cursor", "Offline ");
                if (boundary) finish_native_gesture(GTK_WIDGET(view));
                select(12);
                settle_viewport();
                if (!gtk_text_buffer_get_has_selection(buffer)) ++lost;
                if (embedded) check_text(editor, "Offline " + source);
                GtkTextIter head, tail;
                gtk_text_buffer_get_bounds(buffer, &head, &tail);
                const std::unique_ptr<char, decltype(&g_free)> displayed(
                    gtk_text_buffer_get_text(buffer, &head, &tail, TRUE), g_free);
                require(std::string_view(displayed.get()) == "Offline one 😀\nsecond line\n",
                        "PRIMARY replay changed native text");
                if (boundary) {
                    GtkTextIter caret, anchor;
                    gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
                    gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
                    require(gtk_text_iter_get_offset(&caret) == 12 && gtk_text_iter_get_offset(&anchor) == 13,
                            "Native event boundary lost the directed emoji selection");
                    g_signal_emit_by_name(view, "copy-clipboard");
                    require(clipboard_text(GTK_WIDGET(view)) == "😀", "Native event boundary changed Copy");
                }
                if (trial == 29 && boundary)
                    capture_text_view(window, view, directory / (embedded ? "embedded.png" : "stock.png"));
            }
            std::ofstream record(directory / (std::string(embedded ? "embedded" : "stock")
                + (boundary ? "-boundary.txt" : "-same-turn.txt")));
            require(bool(record), "Could not record PRIMARY gesture observations");
            record << "trials=30\nlostSelections=" << lost << '\n';
            if (boundary) record << "caret=12\nanchor=13\ncopy=😀\n";
            std::cout << (embedded ? "Embedded" : "Stock") << " PRIMARY "
                      << (boundary ? "with event boundary" : "same turn") << ": " << lost << "/30 lost\n";
            require(!boundary || lost == 0, "Native PRIMARY selection did not survive the event boundary");
        }
    }
}

</gtkhost:copy>

## Observe balanced prose in the native text view

Compare actual display-row starts and glyph extents before and after balancing.
The fixed paragraph contains unequal words; an improvement must change the
native rows, retain their count and strictly reduce squared unused width before
the final row. This checks the rendered choice rather than recomputing expected
breaks with the same balancer. Retain both PNGs and row measurements, check a
backwards selection, then edit and Undo without changing source line endings or
adding native newlines. Copy mixed Arabic, Hebrew, CJK, emoji and combining
text back to exact authored CRLF. Change the native monospace setting and require
new measured rows, then restore it and require the original rows. Then reuse the reading-position and composition
scenarios with balanced prose selected: a source mark and pixel inset must survive
resize, and native preedit must defer layout changes through cancellation and
commit. With Yrs enabled, run two mounted, actually wrapped prose views through
concurrent prefix/tail edits, a resolved and rendered peer caret, native mark
preservation and each actor's local Undo. Probe several narrow widths because
the font comes from the host theme rather than a hard-coded character cell.

<gtkhost:copy id="editor-gtk-prose-replay">
void check_balanced_prose(GtkWindow *window, const std::filesystem::path &directory) {
    const std::string words = "aaaaa bbbbb ccc ddd eeeee ggggggg hhhh iiiii ";
    std::string source;
    for (int i = 0; i < 8; ++i) source += words;
    source += "\r\nUnicode café 🐝 e\u0301 אבג العربية 中文かな\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    struct Rows { std::vector<int> starts, widths; double cost = 0; };
    const auto rows = [&] {
        Rows result;
        GdkRectangle visible;
        gtk_text_view_get_visible_rect(view, &visible);
        const auto room = visible.width - gtk_text_view_get_left_margin(view) - gtk_text_view_get_right_margin(view);
        GtkTextIter start;
        gtk_text_buffer_get_start_iter(buffer, &start);
        while (gtk_text_iter_get_line(&start) == 0) {
            auto end = start;
            gtk_text_view_forward_display_line_end(view, &end);
            auto last = end;
            while (gtk_text_iter_compare(&last, &start) > 0) {
                auto prior = last;
                gtk_text_iter_backward_char(&prior);
                if (!g_unichar_isspace(gtk_text_iter_get_char(&prior))) break;
                last = prior;
            }
            auto glyph = last;
            if (gtk_text_iter_compare(&glyph, &start) > 0) gtk_text_iter_backward_char(&glyph);
            GdkRectangle left, right;
            gtk_text_view_get_iter_location(view, &start, &left);
            gtk_text_view_get_iter_location(view, &glyph, &right);
            result.starts.push_back(gtk_text_iter_get_offset(&start));
            result.widths.push_back(right.x + right.width - left.x);
            auto next = start;
            if (!gtk_text_view_forward_display_line(view, &next) || gtk_text_iter_equal(&next, &start) || gtk_text_iter_get_line(&next) != 0) break;
            start = next;
        }
        for (size_t i = 0; i + 1 < result.widths.size(); ++i) {
            const auto slack = double(room - result.widths[i]);
            result.cost += slack * slack;
        }
        return result;
    };
    const auto save = [&](const char *kind, int width, Rows observed) {
        const auto stem = std::string(kind) + "-" + std::to_string(width);
        capture_text_view(window, view, directory / (stem + ".png"));
        const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
        g_key_file_set_double(receipt.get(), "rows", "squaredSlackExcludingLast", observed.cost);
        g_key_file_set_integer_list(receipt.get(), "rows", "nativeStarts", observed.starts.data(), observed.starts.size());
        g_key_file_set_integer_list(receipt.get(), "rows", "nativeWidths", observed.widths.data(), observed.widths.size());
        require(g_key_file_save_to_file(receipt.get(), (directory / (stem + ".ini")).c_str(), nullptr), "Could not retain GTK prose rows");
    };
    bool improved = false;
    for (int width : {130, 150, 170, 190, 210, 230, 250}) {
        editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
        gtk_window_set_default_size(window, width, 700);
        settle_viewport();
        const auto greedy = rows();
        save("greedy", width, greedy);
        GtkTextIter anchor, caret;
        gtk_text_buffer_get_iter_at_offset(buffer, &anchor, 20);
        gtk_text_buffer_get_iter_at_offset(buffer, &caret, 4);
        gtk_text_buffer_select_range(buffer, &caret, &anchor);
        editor_set_prose_wrap(editor, true);
        settle_viewport();
        check_text(editor, source);
        require(gtk_text_buffer_get_line_count(buffer) == 3, "Balanced prose inserted native newlines");
        gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
        gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
        require(gtk_text_iter_get_offset(&anchor) == 20 && gtk_text_iter_get_offset(&caret) == 4,
                "Balanced prose changed the directed selection");
        const auto balanced = rows();
        save("balanced", width, balanced);
        if (balanced.cost < greedy.cost && balanced.starts != greedy.starts && balanced.starts.size() == greedy.starts.size()) {
            improved = true;
            std::cout << "GTK prose at " << width << " pixels reduced native squared slack from " << greedy.cost
                      << " to " << balanced.cost << " across " << balanced.starts.size() << " rows\n";
            break;
        }
    }
    require(improved, "GTK prose never improved actual native row raggedness over greedy wrapping");
    const auto mono_rows = rows().starts;
    gtk_text_view_set_monospace(view, FALSE);
    settle_viewport();
    require(rows().starts != mono_rows, "GTK prose kept stale rows after a native font change");
    save("proportional-font", gtk_widget_get_width(GTK_WIDGET(view)), rows());
    gtk_text_view_set_monospace(view, TRUE);
    settle_viewport();
    require(rows().starts == mono_rows, "GTK prose did not restore measured rows after restoring its native font");
    check_text(editor, source);
    GtkTextIter visual;
    gtk_text_buffer_get_start_iter(buffer, &visual);
    do {
        require(g_unichar_combining_class(gtk_text_iter_get_char(&visual)) == 0,
                "GTK prose started a visual row inside a combining grapheme");
    } while (gtk_text_view_forward_display_line(view, &visual));
    g_signal_emit_by_name(view, "select-all", TRUE);
    g_signal_emit_by_name(view, "copy-clipboard");
    require(clipboard_text(editor) == source, "Balanced prose Copy changed Unicode or CRLF source");
    GtkTextIter point;
    gtk_text_buffer_get_iter_at_offset(buffer, &point, 3);
    gtk_text_buffer_place_cursor(buffer, &point);
    g_signal_emit_by_name(view, "insert-at-cursor", "!");
    settle_viewport();
    auto changed = source; changed.insert(3, "!");
    check_text(editor, changed);
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Could not Undo a balanced prose edit");
    settle_viewport();
    check_text(editor, source);
    editor_set_prose_wrap(editor, false);
    settle_viewport();
    check_text(editor, source);
}

</gtkhost:copy>

Two mounted views must start from one shared replica history. Hold each actor's
edit independently, then exchange updates and verify convergence and local Undo.
The reading witness is a GtkTextMark created from a fresh iterator after the
local edit: an iterator itself cannot survive a later text mutation. Balancing
and remote refresh must preserve that unchanged native mark. Resolve the peer's
relative caret and require real rendered peer-color pixels in the wrapped view.

A room must retain a packet when the adapter reports Busy during native
composition. Exercise two mapped editors through public IM-context signals:
a peer appends while the first editor owns a private selection draft, the first
commits or cancels, then the retained packet is retried twice. Exact source
convergence and separate actor Undo prove that retry neither loses the peer edit
nor turns the composition into the peer actor's history. Resolve the peer caret
after merge and each Undo/Redo, and restore the composition actor's selection.
Redo each actor separately and deliver its packet before undoing it again; exact
peer source must follow each transition without reviving the other actor's edit. Capture
the draft and converged scenes. These signal-level checks do not simulate a network room or
an operating-system IME service.

The live-room variant selects all 32,400 source units from a mounted tail.
Wait until the disposable workspace persists a peer suffix, then keep the
private draft unchanged through several room retry intervals. Commit or cancel
must converge automatically through the WebSocket room, with peer presence and
persisted bytes following both actor Undo operations. Use distinct actors on
each join so a fresh editor never reuses an actor's existing Yrs history.

<gtkhost:copy id="editor-gtk-prose-replicas">
#ifdef HICK_EDITOR_GTK_COLLABORATION
void check_balanced_prose_replicas(GtkWindow *window) {
    auto *other = GTK_WINDOW(gtk_window_new());
    gtk_window_set_default_size(other, 360, 216);
    auto *first = mount_widget(window, create_collaborative_editor(301));
    auto *second = mount_widget(other, create_collaborative_editor(302));
    std::string source;
    for (int i = 0; i < 100; ++i) source += "aa bb cc dddd eeeeee ";
    source += "\r\n";
    const std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)> seed(hick_editor_replica_open(303), hick_editor_replica_close);
    const std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)> initial(hick_editor_replica_snapshot(seed.get()), hick_editor_release);
    const std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)> packet(
        hick_editor_replica_replace(seed.get(), initial.get(), 0, 0,
            reinterpret_cast<const uint8_t *>(source.data()), source.size()), hick_editor_blob_close);
    require(bool(packet), "Could not seed the balanced prose replicas");
    const std::span<const uint8_t> bytes(hick_editor_blob_data(packet.get()), hick_editor_blob_len(packet.get()));
    require(editor_apply_update(first, bytes) == ReplicaUpdate::Applied && editor_apply_update(second, bytes) == ReplicaUpdate::Applied,
            "Could not join the balanced prose source history");
    editor_set_prose_wrap(first, true);
    editor_set_prose_wrap(second, true);
    settle_viewport();
    GtkTextIter start, next;
    gtk_text_buffer_get_start_iter(native(first), &start); next = start;
    require(gtk_text_view_forward_display_line(editor_text_view(first), &next) && gtk_text_iter_get_line(&next) == 0,
            "The prose replica did not render a real continuation");
    const auto first_base = editor_state_vector(first).value(), second_base = editor_state_vector(second).value();
    require(editor_reveal(first, 0) && editor_reveal(second, hick_editor_utf16_length(editor_snapshot(second))),
            "Could not position the concurrent prose edits");
    g_signal_emit_by_name(editor_text_view(first), "insert-at-cursor", "O");
    g_signal_emit_by_name(editor_text_view(second), "insert-at-cursor", "N");
    std::vector<uint8_t> caret;
    require(editor_on_local_caret(second, [&](auto anchor) { caret = std::move(anchor); }) && editor_reveal(second, 20),
            "Could not observe a wrapped prose peer caret");
    settle_viewport();
    require(editor_set_peer_caret(first, 302, caret, GdkRGBA{1, 0, 1, 1}) && editor_peer_caret(first, 302) == 21,
            "The wrapped prose peer caret did not follow the concurrent prefix");
    GtkTextIter reading_point;
    gtk_text_buffer_get_iter_at_offset(native(first), &reading_point, 20);
    auto *mark = gtk_text_buffer_create_mark(native(first), nullptr, &reading_point, TRUE);
    require(mark != nullptr, "Could not place the native prose reading mark");
    GtkTextIter before;
    gtk_text_buffer_get_iter_at_mark(native(first), &before, mark);
    const auto reading = gtk_text_iter_get_offset(&before);
    require(editor_apply_update(first, editor_update_since(second, first_base).value()) == ReplicaUpdate::Applied &&
            editor_apply_update(second, editor_update_since(first, second_base).value()) == ReplicaUpdate::Applied,
            "Could not merge balanced prose edits");
    settle_viewport();
    check_text(first, "O" + source + "N"); check_text(second, "O" + source + "N");
    GtkTextIter after;
    gtk_text_buffer_get_iter_at_mark(native(first), &after, mark);
    require(gtk_text_iter_get_offset(&after) == reading, "Prose refresh discarded an unchanged native reading mark");
    gtk_text_buffer_delete_mark(native(first), mark);
    gtk_window_present(window);
    require(rendered_peer_color(window, editor_text_view(first)), "The balanced prose peer caret painted no native pixels");
    require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(first)), "text.undo", nullptr), "Balanced prose local Undo failed");
    check_text(first, source + "N");
    require(editor_apply_update(second, editor_update_since(first, editor_state_vector(second).value()).value()) == ReplicaUpdate::Applied,
            "Could not deliver actor-local prose Undo");
    check_text(second, source + "N");
    require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(second)), "text.undo", nullptr), "The other prose actor lost its local Undo");
    check_text(second, source);
    require(editor_apply_update(first, editor_update_since(second, editor_state_vector(first).value()).value()) == ReplicaUpdate::Applied,
            "Could not converge the second prose Undo");
    check_text(first, source);
    editor_on_local_caret(second, {});
    gtk_window_destroy(other);
    std::cout << "Two balanced GTK prose views preserved a peer caret, native mark and actor-local Undo through concurrent edits\n";
}

void check_composing_replicas(GtkWindow *window, const std::filesystem::path &directory) {
    // A valid source mutation may precede the native paint frame. Capture only
    // an actual render node, with a bounded wait rather than a fixed sleep.
    const auto capture = [](GtkWindow *host, GtkTextView *view, const std::filesystem::path &path) {
        gtk_window_present(host);
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        do {
            gtk_widget_queue_draw(GTK_WIDGET(view)); settle_viewport();
            if (!capture_widget(host, GTK_WIDGET(view), path, true).empty()) return;
        } while (std::chrono::steady_clock::now() < deadline);
        throw std::runtime_error("Composing replica produced no native frame for " + path.string());
    };
    for (bool commit : {false, true}) {
        auto *other = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(other, 560, 216);
        auto *first = mount_widget(window, create_collaborative_editor(401));
        auto *second = mount_widget(other, create_collaborative_editor(402));
        const std::string source = "aa café 🐝\r\nsecond row\r\n";
        const std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)> seed(hick_editor_replica_open(403), hick_editor_replica_close);
        const std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)> base(hick_editor_replica_snapshot(seed.get()), hick_editor_release);
        const std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)> packet(hick_editor_replica_replace(seed.get(), base.get(), 0, 0,
            reinterpret_cast<const uint8_t *>(source.data()), source.size()), hick_editor_blob_close);
        require(bool(packet), "Could not seed composing replicas");
        const std::span<const uint8_t> bytes(hick_editor_blob_data(packet.get()), hick_editor_blob_len(packet.get()));
        require(editor_apply_update(first, bytes) == ReplicaUpdate::Applied && editor_apply_update(second, bytes) == ReplicaUpdate::Applied,
                "Could not join composing replicas");
        auto *view = editor_text_view(first); GtkIMContext *context = nullptr;
        const std::unique_ptr<GListModel, decltype(&g_object_unref)> controllers(gtk_widget_observe_controllers(GTK_WIDGET(view)), g_object_unref);
        for (guint n = 0; n < g_list_model_get_n_items(controllers.get()); ++n) {
            const std::unique_ptr<GObject, decltype(&g_object_unref)> item(G_OBJECT(g_list_model_get_item(controllers.get(), n)), g_object_unref);
            if (GTK_IS_EVENT_CONTROLLER_KEY(item.get())) context = gtk_event_controller_key_get_im_context(GTK_EVENT_CONTROLLER_KEY(item.get()));
            if (context) break;
        }
        require(context, "Composing replica has no native IM context");
        settle_viewport();
        GtkTextIter start; GtkTextIter end;
        gtk_text_buffer_get_iter_at_offset(native(first), &start, 0); gtk_text_buffer_get_iter_at_offset(native(first), &end, 2);
        gtk_text_buffer_select_range(native(first), &end, &start); finish_native_gesture(GTK_WIDGET(view));
        const auto selected = editor_source_selection(first);
        require(selected && selected->anchor == 0 && selected->caret == 2, "Could not select composing replica source");
        g_signal_emit_by_name(context, "preedit-start");
        gtk_text_buffer_delete_selection(native(first), TRUE, TRUE);
        const auto vector = editor_state_vector(first).value();
        std::vector<uint8_t> peer_caret;
        require(editor_on_local_caret(second, [&](auto position) { peer_caret = std::move(position); }), "Could not observe composing peer caret");
        require(editor_reveal(second, hick_editor_utf16_length(editor_snapshot(second))), "Could not place peer suffix");
        g_signal_emit_by_name(editor_text_view(second), "insert-at-cursor", "REMOTE");
        settle_viewport();
        const auto deferred = editor_update_since(second, vector).value();
        require(editor_apply_update(first, deferred) == ReplicaUpdate::Busy, "Peer packet changed a composing native draft");
        check_text(first, source); check_text(second, source + "REMOTE");
        const auto stem = std::string(commit ? "commit" : "cancel");
        std::ofstream receipt(directory / (stem + ".csv")); receipt << "phase,firstUnits,secondUnits\n";
        const auto record = [&](const char *phase) { receipt << phase << ',' << hick_editor_utf16_length(editor_snapshot(first)) << ','
            << hick_editor_utf16_length(editor_snapshot(second)) << std::endl; };
        record("deferred"); capture(window, view, directory / (stem + "-draft.png"));
        if (commit) g_signal_emit_by_name(context, "commit", "候補🐝"); else g_signal_emit_by_name(context, "preedit-end");
        settle_viewport();
        const auto local = commit ? std::string("候補🐝") + source.substr(2) : source;
        check_text(first, local);
        require(editor_apply_update(first, deferred) == ReplicaUpdate::Applied, "Retained peer packet failed after composition");
        require(editor_apply_update(first, deferred) == ReplicaUpdate::Unchanged, "Retried peer packet was not idempotent");
        require(editor_apply_update(second, editor_update_since(first, editor_state_vector(second).value()).value()) == (commit ? ReplicaUpdate::Applied : ReplicaUpdate::Unchanged),
                "Could not publish composition to peer");
        settle_viewport(); check_text(first, local + "REMOTE"); check_text(second, local + "REMOTE"); record("converged");
        require(!peer_caret.empty() && editor_set_peer_caret(first, 402, peer_caret, GdkRGBA{1, 0, 1, 1})
            && editor_peer_caret(first, 402) == hick_editor_utf16_length(editor_snapshot(first)),
            "Peer caret failed to resolve after deferred composition merge");
        capture(window, view, directory / (stem + "-converged.png"));
        gtk_window_present(other); settle_viewport();
        capture(other, editor_text_view(second), directory / (stem + "-peer.png"));
        gtk_window_present(window); settle_viewport();
        if (commit) {
            require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Composition local Undo unavailable");
            settle_viewport(); check_text(first, source + "REMOTE");
            const auto restored = editor_source_selection(first);
            require(restored && restored->anchor == 0 && restored->caret == 2,
                    "Composition actor Undo lost its original source selection");
            require(editor_peer_caret(first, 402) == hick_editor_utf16_length(editor_snapshot(first)),
                    "Composition actor Undo displaced the peer suffix caret");
            require(editor_apply_update(second, editor_update_since(first, editor_state_vector(second).value()).value()) == ReplicaUpdate::Applied,
                    "Could not deliver composition actor Undo");
            check_text(second, source + "REMOTE"); record("local-undo");
            require(gtk_widget_activate_action(GTK_WIDGET(view), "text.redo", nullptr), "Composition local Redo unavailable");
            settle_viewport(); check_text(first, local + "REMOTE");
            require(editor_apply_update(second, editor_update_since(first, editor_state_vector(second).value()).value()) == ReplicaUpdate::Applied,
                    "Could not deliver composition actor Redo");
            check_text(second, local + "REMOTE"); record("local-redo");
            require(editor_peer_caret(first, 402) == hick_editor_utf16_length(editor_snapshot(first)),
                    "Composition actor Redo displaced the peer suffix caret");
            capture(window, view, directory / "commit-local-redo.png");
            require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Composition repeated Undo unavailable");
            settle_viewport(); check_text(first, source + "REMOTE");
            require(editor_apply_update(second, editor_update_since(first, editor_state_vector(second).value()).value()) == ReplicaUpdate::Applied,
                    "Could not deliver repeated composition actor Undo");
            check_text(second, source + "REMOTE");
        }
        require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(second)), "text.undo", nullptr), "Peer suffix Undo unavailable");
        settle_viewport(); check_text(second, source);
        require(editor_apply_update(first, editor_update_since(second, editor_state_vector(first).value()).value()) == ReplicaUpdate::Applied,
                "Could not deliver suffix actor Undo");
        check_text(first, source); record("peer-undo");
        require(editor_peer_caret(first, 402) == hick_editor_utf16_length(editor_snapshot(first)),
                "Peer caret failed to follow suffix actor Undo");
        require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(second)), "text.redo", nullptr), "Peer suffix Redo unavailable");
        settle_viewport(); check_text(second, source + "REMOTE");
        require(editor_apply_update(first, editor_update_since(second, editor_state_vector(first).value()).value()) == ReplicaUpdate::Applied,
                "Could not deliver suffix actor Redo");
        check_text(first, source + "REMOTE"); record("peer-redo");
        require(editor_peer_caret(first, 402) == hick_editor_utf16_length(editor_snapshot(first)),
                "Peer caret failed to follow suffix actor Redo");
        capture(window, view, directory / (stem + "-peer-redo.png"));
        require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(second)), "text.undo", nullptr), "Peer repeated Undo unavailable");
        settle_viewport(); check_text(second, source);
        require(editor_apply_update(first, editor_update_since(second, editor_state_vector(first).value()).value()) == ReplicaUpdate::Applied,
                "Could not deliver repeated suffix actor Undo");
        check_text(first, source); record("restored");
        editor_on_local_caret(second, {});
        gtk_window_destroy(other);
    }
    std::cout << "Verified two GTK replicas defer and retry peer packets through IM commit/cancel and actor-local Undo/Redo\n";
}

#ifdef HICK_EDITOR_GTK_ROOMS
void check_whole_composing_room(const char *endpoint, const std::filesystem::path &directory,
                                const std::filesystem::path &document) {
#ifdef GDK_WINDOWING_X11
    std::string source;
    for (int n = 0; n < 1200; ++n) source += "row café 🐝 e\u0301 0123456789\r\n";
    const auto persisted = [&](const std::string &expected) {
        const auto deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
        do {
            std::ifstream file(document, std::ios::binary);
            if (std::string(std::istreambuf_iterator<char>(file), {}) == expected) return;
            while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(2000);
        } while (g_get_monotonic_time() < deadline);
        throw std::runtime_error("Live composition room did not persist expected source");
    };
    for (bool commit : {false, true}) {
        const uint32_t actor = commit ? 421 : 411;
        auto *window = GTK_WINDOW(gtk_window_new()); auto *other = GTK_WINDOW(gtk_window_new());
        gtk_window_set_default_size(window, 560, 216); gtk_window_set_default_size(other, 560, 216);
        auto *first = mount_widget(window, create_collaborative_editor(actor));
        auto *second = mount_widget(other, create_collaborative_editor(actor + 1));
        require(editor_join_room(first, endpoint) && editor_join_room(second, endpoint), "Could not join whole-composition room");
        await_room(first, second); await_text(first, source); await_text(second, source);
        auto *view = editor_text_view(first); GtkIMContext *context = nullptr;
        const std::unique_ptr<GListModel, decltype(&g_object_unref)> controllers(gtk_widget_observe_controllers(GTK_WIDGET(view)), g_object_unref);
        for (guint n = 0; n < g_list_model_get_n_items(controllers.get()); ++n) {
            const std::unique_ptr<GObject, decltype(&g_object_unref)> item(G_OBJECT(g_list_model_get_item(controllers.get(), n)), g_object_unref);
            if (GTK_IS_EVENT_CONTROLLER_KEY(item.get())) context = gtk_event_controller_key_get_im_context(GTK_EVENT_CONTROLLER_KEY(item.get()));
            if (context) break;
        }
        require(context, "Whole-composition room has no native IM context");
        const auto xid = std::to_string(gdk_x11_surface_get_xid(gtk_native_get_surface(GTK_NATIVE(window))));
        dispatch_pointer({"windowfocus", "--sync", xid, "key", "ctrl+End", "key", "ctrl+a", "sleep", "0.15"});
        const auto selected = editor_source_selection(first);
        require(selected && selected->anchor == 32400 && selected->caret == 0 && editor_source_offset(first, 0).value_or(0) > 0,
                "Room replay did not select whole source through a virtualized tail");
        await_peer_selection(second, actor, *selected);
        g_signal_emit_by_name(context, "preedit-start"); gtk_text_buffer_delete_selection(native(first), TRUE, TRUE);
        require(editor_reveal(second, hick_editor_utf16_length(editor_snapshot(second))), "Could not reveal live peer suffix");
        g_signal_emit_by_name(editor_text_view(second), "insert-at-cursor", "REMOTE");
        await_text(second, source + "REMOTE"); persisted(source + "REMOTE");
        // The server has accepted the peer mutation. Give the room multiple
        // 25ms drain turns while the native draft remains authoritative.
        for (int turn = 0; turn < 5; ++turn) {
            settle_viewport(); check_text(first, source);
            const auto range = editor_source_selection(first);
            require(range && range->anchor == 32400 && range->caret == 0, "Live peer traffic changed private whole-source selection");
        }
        const auto stem = std::string(commit ? "commit" : "cancel");
        std::ofstream receipt(directory / (stem + ".csv")); receipt << "phase,firstUnits,secondUnits,anchor,caret\n";
        const auto record = [&](const char *phase) {
            const auto range = editor_source_selection(first); require(bool(range), "Live room selection stayed busy");
            receipt << phase << ',' << hick_editor_utf16_length(editor_snapshot(first)) << ',' << hick_editor_utf16_length(editor_snapshot(second))
                << ',' << range->anchor << ',' << range->caret << std::endl;
        };
        record("deferred");
        if (commit) g_signal_emit_by_name(context, "commit", "候補🐝"); else g_signal_emit_by_name(context, "preedit-end");
        const auto merged = commit ? std::string("候補🐝REMOTE") : source + "REMOTE";
        await_text(first, merged); await_text(second, merged); persisted(merged); record("converged");
        const auto range = editor_source_selection(first); require(bool(range), "Converged whole selection unavailable");
        for (int turn = 0; turn < 5; ++turn) {
            settle_viewport(); record("presence-wait");
            const auto stable = editor_source_selection(first);
            require(stable && stable->anchor == range->anchor && stable->caret == range->caret,
                    "Native refresh asynchronously changed the converged source selection");
        }
        await_peer_selection(second, actor, *range);
        gtk_window_present(window); settle_viewport();
        const auto paint_deadline = g_get_monotonic_time() + 2 * G_TIME_SPAN_SECOND;
        while (capture_widget(window, GTK_WIDGET(view), directory / (stem + "-merged.png"), true).empty()) {
            require(g_get_monotonic_time() < paint_deadline, "Live composition produced no native render node");
            gtk_widget_queue_draw(GTK_WIDGET(view)); settle_viewport();
        }
        if (commit) {
            require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Whole-composition actor Undo unavailable");
            await_text(first, source + "REMOTE"); await_text(second, source + "REMOTE"); persisted(source + "REMOTE"); record("local-undo");
            const auto restored = editor_source_selection(first); require(bool(restored), "Whole-composition Undo selection unavailable");
            await_peer_selection(second, actor, *restored);
        }
        require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(second)), "text.undo", nullptr), "Live suffix actor Undo unavailable");
        await_text(first, source); await_text(second, source); persisted(source); record("peer-undo");
        gtk_window_destroy(other); gtk_window_destroy(window);
    }
    std::cout << "Verified live GTK room defers whole-source composition, converges and persists both actor Undo operations\n";
#else
    throw std::runtime_error("Whole-composition room replay requires X11");
#endif
}
#endif

#endif

</gtkhost:copy>

## Drive source-mapped paragraph attachment and retirement

Delay a real worker preparation behind a test gate and edit immediately in the
existing native view. Reject that delayed result, including after Undo restores
equal bytes. Then attach current classification, copy a folded space as the
whole source CRLF, insert beside it, delete it and Undo exact source. Explicit
preedit/action boundaries refuse attachment without moving text. Query source
coordinates through the host mapping: native offsets can change when a bounded
window moves, and parked offscreen selection endpoints are not clipped source
positions. Read-only source
still admits display capabilities. An owned source remains preparable after its
view closes, but its metadata cannot attach to another identical document.
Keep both native/source strings and GTK captures for inspection. A 128-line
paragraph then attaches from a deep reading position: retain its full bounded
context, top source position, three-pixel inset and offscreen directed selection
through folding, resize and clearing the classification. Navigate after the
new native paragraph exists but before the deferred pixel correction; the new
navigation must win. With Yrs enabled, repeat the reading scenario while a
second mounted actor appends source. Retirement of old classification and
attachment of the new one must retain the same reading source, inset and
offscreen selection.

<gtkhost:copy id="editor-gtk-paragraph-replay">
void check_prose_paragraphs(GtkWindow *window, const std::filesystem::path &directory) {
    const std::string source = "One café 🐝 e\u0301\r\nsecond words\nthird words.\r\n\r\n```text\r\ncode\r\n```\r\n";
    const std::string folded = "One café 🐝 e\u0301 second words third words.\n\n```text\ncode\n```\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    editor_set_prose_wrap(editor, true);
    settle_viewport();
    const auto native_text = [&] {
        GtkTextIter first, last;
        gtk_text_buffer_get_bounds(buffer, &first, &last);
        const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_iter_get_text(&first, &last), g_free);
        return std::string(text.get());
    };
    const auto literal = native_text();
    const auto source_lines = gtk_text_buffer_get_line_count(buffer);
    const auto endings = [&](SharedSource base) {
        HickEditorRange first{}, second{};
        require(hick_editor_line_utf16(base.get(), 0, &first) == HICK_EDITOR_OK &&
                hick_editor_line_utf16(base.get(), 1, &second) == HICK_EDITOR_OK, "Could not read paragraph ending bounds");
        return std::vector<size_t>{first.end - 2, second.end - 1};
    };
    const auto finish = [&](auto &future) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (future.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) {
            require(std::chrono::steady_clock::now() < deadline, "Paragraph preparation did not finish");
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
        }
        return future.get();
    };
    auto captured = editor_capture_source(editor);
    require(bool(captured), "Could not retain a source for paragraph preparation");
    const auto starts = endings(captured);
    const auto first_break_byte = source.find("\r\n");
    const auto split_emoji = size_t(g_utf8_strlen(source.data(), source.find("🐝"))) + 1;
    require(!prepare_prose_endings(captured, {starts[0], starts[0]}) &&
            !prepare_prose_endings(captured, {starts[1], starts[0]}) &&
            !prepare_prose_endings(captured, {starts[0] + 1}) &&
            !prepare_prose_endings(captured, {split_emoji}) && !prepare_prose_endings(captured, {0}),
            "Paragraph preparation admitted duplicate, unsorted, partial-CRLF, surrogate or non-ending offsets");
    std::promise<void> gate;
    auto held = gate.get_future().share();
    auto pending = std::async(std::launch::async, [captured, starts, held] {
        held.wait();
        return prepare_prose_endings(captured, starts);
    });
    g_signal_emit_by_name(view, "insert-at-cursor", "O");
    check_text(editor, "O" + source);
    gate.set_value();
    auto old = finish(pending);
    require(bool(old) && !editor_set_prose_endings(editor, old), "A delayed old paragraph classification was admitted");
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Could not Undo the edit made during preparation");
    settle_viewport();
    check_text(editor, source);
    require(!editor_set_prose_endings(editor, old), "Undo revived old paragraph classification by equal bytes");
    const auto prepare_current = [&] {
        const auto current = editor_capture_source(editor);
        auto future = std::async(std::launch::async, [current, &endings] { return prepare_prose_endings(current, endings(current)); });
        return finish(future);
    };
    auto current = prepare_current();
    require(bool(current) && editor_set_prose_endings(editor, current), "Could not attach current paragraph classification");
    settle_viewport();
    require(native_text() == folded && gtk_text_buffer_get_line_count(buffer) == source_lines - 2,
            "GTK did not fold only the classified source endings");
    check_text(editor, source);
    require(!editor_set_prose_endings(editor, {}) && native_text() == folded,
            "A failed preparation changed the current paragraph view");
    capture_text_view(window, view, directory / "folded.png");
    const auto folded_space = int(g_utf8_strlen(source.data(), first_break_byte));
    GtkTextIter first, last;
    gtk_text_buffer_get_iter_at_offset(buffer, &first, folded_space);
    last = first; gtk_text_iter_forward_char(&last);
    gtk_text_buffer_select_range(buffer, &last, &first);
    const auto selected_ending = editor_source_selection(editor).value();
    require(selected_ending.anchor == starts[0] && selected_ending.caret == starts[0] + 2 &&
            editor_source_offset(editor, folded_space) == starts[0] && editor_source_offset(editor, folded_space + 1) == starts[0] + 2,
            "Native paragraph selection did not map to the whole source CRLF");
    g_signal_emit_by_name(view, "copy-clipboard");
    require(clipboard_text(editor) == "\r\n", "Copy of one folded native space did not return the whole source CRLF");
    gtk_text_buffer_place_cursor(buffer, &last);
    g_signal_emit_by_name(view, "insert-at-cursor", "X");
    auto inserted = source; inserted.insert(first_break_byte + 2, "X");
    check_text(editor, inserted);
    settle_viewport();
    require(gtk_text_buffer_get_line_count(buffer) == source_lines && native_text().find("\nXsecond") != std::string::npos,
            "An edit kept stale soft-ending presentation");
    require(!editor_set_prose_endings(editor, current), "An old paragraph model survived an edit");
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    settle_viewport(); check_text(editor, source);
    require(!editor_set_prose_endings(editor, current), "Undo re-admitted retired paragraph metadata");
    current = prepare_current();
    require(editor_set_prose_endings(editor, current), "Could not reclassify restored paragraph source");
    settle_viewport();
    gtk_text_buffer_get_iter_at_offset(buffer, &first, folded_space);
    last = first; gtk_text_iter_forward_char(&last);
    gtk_text_buffer_select_range(buffer, &last, &first);
    g_signal_emit_by_name(view, "backspace");
    auto joined = source; joined.erase(first_break_byte, 2);
    check_text(editor, joined);
    settle_viewport();
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    settle_viewport(); check_text(editor, source);
    current = prepare_current();
    require(editor_set_prose_endings(editor, current), "Could not reapply paragraph classification after native deletion Undo");
    settle_viewport();
    const auto unchanged = editor_capture_source(editor);
    editor_set_prose_wrap(editor, false);
    settle_viewport(); require(native_text() == literal, "Turning prose off did not restore literal source endings");
    editor_set_prose_wrap(editor, true);
    settle_viewport(); require(native_text() == folded, "Turning prose on lost current paragraph classification");
    require(hick_editor_snapshot_matches(unchanged.get(), editor_snapshot(editor)), "A projection toggle changed source revision or history");
    g_signal_emit_by_name(view, "preedit-changed", "候補");
    require(!editor_set_prose_endings(editor, current), "Paragraph layout changed during native preedit");
    settle_viewport(); require(native_text() == folded, "Preedit changed the folded paragraph");
    g_signal_emit_by_name(view, "preedit-changed", "");
    settle_viewport();
    gtk_text_buffer_begin_user_action(buffer);
    require(!editor_capture_source(editor) && !editor_set_prose_endings(editor, current)
            && !editor_source_selection(editor) && !editor_source_offset(editor, 0),
            "Paragraph admission or mapping exposed an active native edit");
    gtk_text_buffer_end_user_action(buffer);
    settle_viewport();
    gtk_text_view_set_editable(view, FALSE);
    require(editor_set_prose_endings(editor, prepare_prose_endings(unchanged, {})), "Read-only source could not clear presentation with current metadata");
    settle_viewport(); require(native_text() == literal, "An empty classification did not clear folding");
    require(editor_set_prose_endings(editor, current), "Read-only source could not attach paragraph presentation");
    settle_viewport(); require(native_text() == folded, "Read-only paragraph presentation did not arrive");
    check_text(editor, source);
    capture_text_view(window, view, directory / "readonly-folded.png");
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
    g_key_file_set_string(receipt.get(), "paragraph", "source", source.c_str());
    g_key_file_set_string(receipt.get(), "paragraph", "nativeText", native_text().c_str());
    g_key_file_set_int64(receipt.get(), "paragraph", "sourceUtf16", hick_editor_utf16_length(editor_snapshot(editor)));
    g_key_file_set_integer(receipt.get(), "paragraph", "literalNativeLines", source_lines);
    g_key_file_set_integer(receipt.get(), "paragraph", "foldedNativeLines", gtk_text_buffer_get_line_count(buffer));
    require(g_key_file_save_to_file(receipt.get(), (directory / "paragraph.ini").c_str(), nullptr), "Could not retain paragraph source/native evidence");
    require(!editor_source_offset(editor, -1) && !editor_source_offset(editor, gtk_text_buffer_get_char_count(buffer) + 1),
            "Paragraph mapping accepted an out-of-window native offset");
    auto owned_after_close = editor_capture_source(editor);
    auto *other = mount(window, source);
    auto late = prepare_prose_endings(owned_after_close, starts);
    require(bool(late) && !editor_set_prose_endings(other, late), "A classification crossed document identity after its original view closed");
    editor = mount(window, "x\ry");
    view = editor_text_view(editor);
    buffer = native(editor);
    auto lone_source = editor_capture_source(editor);
    auto lone = prepare_prose_endings(lone_source, {1});
    require(bool(lone), "Paragraph preparation refused a whole lone CR ending");
    editor_set_prose_wrap(editor, true);
    require(editor_set_prose_endings(editor, lone), "Could not attach a soft lone CR");
    settle_viewport();
    require(native_text() == "x y", "A soft lone CR did not become one mapped native space");
    check_text(editor, "x\ry");
    std::cout << "GTK folded mixed source endings into a native paragraph, kept exact CRLF editing/Copy/Undo, and refused stale or busy metadata\n";
}

void check_paragraph_reading(GtkWindow *window, const std::filesystem::path &directory, bool collaborative = false) {
    std::string source;
    for (int row = 0; row < 128; ++row)
        source += "row " + std::to_string(row) + " café 🐝 aa bb cc dddd eeeeee together as one paragraph\r\n";
    GtkWidget *editor = nullptr;
#ifdef HICK_EDITOR_GTK_COLLABORATION
    GtkWindow *peer_window = nullptr;
    GtkWidget *peer = nullptr;
    if (collaborative) {
        peer_window = GTK_WINDOW(gtk_window_new());
        gtk_window_set_default_size(peer_window, 300, 216);
        editor = mount_widget(window, create_collaborative_editor(401));
        peer = mount_widget(peer_window, create_collaborative_editor(402));
        const std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)> seed(hick_editor_replica_open(403), hick_editor_replica_close);
        const std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)> empty(hick_editor_replica_snapshot(seed.get()), hick_editor_release);
        const std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)> packet(
            hick_editor_replica_replace(seed.get(), empty.get(), 0, 0, reinterpret_cast<const uint8_t *>(source.data()), source.size()), hick_editor_blob_close);
        require(bool(packet), "Could not seed the collaborative source paragraph");
        const std::span<const uint8_t> bytes(hick_editor_blob_data(packet.get()), hick_editor_blob_len(packet.get()));
        require(editor_apply_update(editor, bytes) == ReplicaUpdate::Applied && editor_apply_update(peer, bytes) == ReplicaUpdate::Applied,
                "Could not mount two paragraph peers from shared history");
        require(editor_reveal(editor, 0), "Could not position the paragraph peer at its source head");
    } else
#endif
        editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    editor_set_prose_wrap(editor, true);
    settle_viewport();
    auto captured = editor_capture_source(editor);
    std::vector<size_t> endings;
    for (size_t row = 0; row < 127; ++row) {
        HickEditorRange line{};
        require(hick_editor_line_utf16(captured.get(), row, &line) == HICK_EDITOR_OK, "Could not classify the long paragraph");
        endings.push_back(line.end - 2);
    }
    auto future = std::async(std::launch::async, [captured, endings] { return prepare_prose_endings(captured, endings); });
    const auto prepared_by = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (future.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) {
        require(std::chrono::steady_clock::now() < prepared_by, "Long paragraph preparation did not finish");
        if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
    }
    auto metadata = future.get();
    require(bool(metadata), "Could not prepare the long source paragraph");
    GtkTextIter caret, anchor, seek;
    gtk_text_buffer_get_iter_at_offset(buffer, &caret, 3);
    gtk_text_buffer_get_iter_at_offset(buffer, &anchor, 10);
    gtk_text_buffer_select_range(buffer, &caret, &anchor);
    gtk_text_buffer_get_iter_at_line(buffer, &seek, 64);
    GdkRectangle glyph;
    gtk_text_view_get_iter_location(view, &seek, &glyph);
    gtk_adjustment_set_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view)), glyph.y + 3);
    settle_viewport();
    const auto selected = editor_source_selection(editor).value();
    struct Spot { size_t first, end; int inset; };
    const auto spot = [&] {
        GdkRectangle visible, glyph;
        GtkTextIter first;
        gtk_text_view_get_visible_rect(view, &visible);
        gtk_text_view_get_iter_at_location(view, &first, 0, visible.y);
        if (!gtk_text_view_starts_display_line(view, &first)) gtk_text_view_backward_display_line_start(view, &first);
        gtk_text_view_get_iter_location(view, &first, &glyph);
        auto next = first; gtk_text_view_forward_display_line(view, &next);
        return Spot{editor_source_offset(editor, gtk_text_iter_get_offset(&first)).value(),
                    editor_source_offset(editor, gtk_text_iter_get_offset(&next)).value(), visible.y - glyph.y};
    };
    const auto check = [&](Spot before) {
        const auto after = spot();
        if (!(before.first >= after.first && before.first < after.end && before.inset == after.inset))
            std::cerr << "Paragraph source " << before.first << " inset " << before.inset << " moved to [" << after.first << ", " << after.end << ") inset " << after.inset << "\n";
        require(before.first >= after.first && before.first < after.end && before.inset == after.inset,
                "Paragraph projection/reflow moved the reading source or pixel inset");
        const auto after_selection = editor_source_selection(editor).value();
        require(after_selection.anchor == selected.anchor && after_selection.caret == selected.caret,
                "Paragraph projection/reflow lost the offscreen directed source selection");
        check_text(editor, source);
    };
    const auto before = spot();
    require(before.first > 3000 && before.inset == 3, "The paragraph fixture did not reach a deep display row");
    require(editor_set_prose_endings(editor, metadata), "Could not attach the long paragraph from its middle");
    settle_viewport();
    check(before);
    require(gtk_text_buffer_get_line_count(buffer) == 2 && gtk_text_buffer_get_char_count(buffer) < 24576,
            "The bounded paragraph did not retain its full context when folding from the middle");
#ifdef HICK_EDITOR_GTK_COLLABORATION
    if (peer) {
        const auto before_remote = spot();
        const auto vector = editor_state_vector(editor).value();
        require(editor_reveal(peer, hick_editor_utf16_length(editor_snapshot(peer))), "Could not position a remote paragraph edit");
        g_signal_emit_by_name(editor_text_view(peer), "insert-at-cursor", "N");
        settle_viewport();
        require(editor_apply_update(editor, editor_update_since(peer, vector).value()) == ReplicaUpdate::Applied,
                "Could not deliver the remote paragraph edit");
        source += "N";
        settle_viewport();
        check(before_remote);
        require(!editor_set_prose_endings(editor, metadata) && gtk_text_buffer_get_line_count(buffer) > 2,
                "A remote edit retained stale paragraph classification");
        captured = editor_capture_source(editor);
        auto refresh = std::async(std::launch::async, [captured, endings] { return prepare_prose_endings(captured, endings); });
        while (refresh.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready)
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
        metadata = refresh.get();
        const auto before_refresh = spot();
        require(editor_set_prose_endings(editor, metadata), "Could not attach new paragraph classification after a remote edit");
        settle_viewport(); check(before_refresh);
    }
#endif
    capture_text_view(window, view, directory / "middle-folded.png");
    const auto prior_width = gtk_widget_get_width(GTK_WIDGET(view));
    const auto before_resize = spot();
    gtk_window_set_default_size(window, 220, 216);
    settle_viewport();
    require(gtk_widget_get_width(GTK_WIDGET(view)) < prior_width, "The paragraph fixture did not resize");
    check(before_resize);
    capture_text_view(window, view, directory / "middle-resized.png");
    const auto before_clear = spot();
    require(editor_set_prose_endings(editor, prepare_prose_endings(captured, {})), "Could not clear current paragraph presentation");
    settle_viewport(); check(before_clear);
    size_t first_source_row = 0;
    require(hick_editor_line_at(captured.get(), editor_source_offset(editor, 0).value(), &first_source_row) == HICK_EDITOR_OK &&
            gtk_text_buffer_get_line_count(buffer) == int(hick_editor_line_count(captured.get()) - first_source_row),
            "Clearing paragraph presentation did not restore the bounded source endings");
    require(editor_set_prose_endings(editor, metadata), "Could not stage paragraph reattachment before navigation");
    const auto folded_by = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (gtk_text_buffer_get_line_count(buffer) != 2) {
        require(std::chrono::steady_clock::now() < folded_by, "Paragraph reattachment did not run");
        if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
    }
    require(editor_reveal(editor, 0), "Could not navigate while paragraph scroll validation was pending");
    settle_viewport();
    require(editor_source_selection(editor)->caret == 0 && spot().first == 0,
            "A deferred paragraph scroll correction overrode newer source navigation");
#ifdef HICK_EDITOR_GTK_COLLABORATION
    if (peer_window) gtk_window_destroy(peer_window);
#endif
    std::cout << "GTK folded a 128-line paragraph from its middle and retained source reading position, pixel inset and offscreen selection across resize/clear\n";
}

</gtkhost:copy>

## Keep rich actions bound to source through paragraph reflow

For a maintainer changing the interaction between paragraph projection and rich
capabilities, run `--rich-prose-only NEW_DIRECTORY`. Classify two soft CRLF
endings while leaving the table's structural rows hard. Copy inline Markdown
syntax through source mappings; open an equation on the continuation and an
editable table after it. Neither native character offsets nor folded logical
row numbers are source positions.

Retain a table entry across an adjacent prose edit and reject its stale action.
Then attach current paragraph metadata, edit the current table and Undo exact
source. Editing beside the equation must retire its preview and publish current
formula text after reclassification. Resize with a directed source selection,
and keep read-only tables as labels. These checks exercise syntax identity,
source mappings and native preview controls; a label renderer is not equation
typesetting, and source Markdown syntax is not styled inline output. Persist
the actual popover surfaces separately from the source viewport.
Supply `NODE HELPER` after the capture directory to run the local MathJax
adapter too. Type while its first result is pending, retire that surface and
require the current formula's actual texture. The canceled surface must remain
empty. Keep input independent of that worker's rendering completion.

<gtkhost:copy id="editor-gtk-rich-prose-replay">
#ifdef HICK_EDITOR_GTK_MARKDOWN
void check_rich_prose(GtkWindow *window, const std::filesystem::path &directory,
                      const char *node = nullptr, const char *helper = nullptr) {
    const std::string original = "😀 Lead **bold** `code` [link](https://example.test)\r\n"
        "continues with $x^2$ and more prose words.\r\n\r\n"
        "| Item | Value |\r\n| --- | --- |\r\n| **sample** | 😀 |\r\n\r\n"
        "Tail $t^2$ beside code.\r\nsoft tail words.\r\n";
    auto source = original;
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    editor_set_prose_wrap(editor, true);
    const auto attach = [&] {
        auto retained = editor_capture_source(editor);
        require(bool(retained), "Could not capture rich paragraph source");
        const std::vector<size_t> starts{authored_offset(source, "continues") - 2,
                                        authored_offset(source, "soft tail") - 2};
        auto prepared = std::async(std::launch::async, [retained, starts] {
            return prepare_prose_endings(retained, starts);
        });
        const auto limit = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
        while (prepared.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) {
            require(g_get_monotonic_time() < limit, "Rich paragraph preparation did not finish");
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
        }
        require(editor_set_prose_endings(editor, prepared.get()), "Current rich paragraph metadata was refused");
        settle_viewport();
        require(gtk_text_buffer_get_line_count(buffer) == 8, "Rich paragraph folding changed structural table rows");
        check_text(editor, source);
    };
    const auto native_at = [&](size_t offset) {
        for (int at = 0; at <= gtk_text_buffer_get_char_count(buffer); ++at)
            if (editor_source_offset(editor, at) == std::optional{offset}) return at;
        throw std::runtime_error("Rich source position was not represented by a native boundary");
    };
    const auto select = [&](size_t anchor, size_t caret) {
        GtkTextIter a, c;
        gtk_text_buffer_get_iter_at_offset(buffer, &a, native_at(anchor));
        gtk_text_buffer_get_iter_at_offset(buffer, &c, native_at(caret));
        gtk_text_buffer_select_range(buffer, &c, &a);
        const auto mapped = editor_source_selection(editor);
        require(mapped && mapped->anchor == anchor && mapped->caret == caret, "Rich selection lost source coordinates");
    };
    const auto editable_table = [&] {
        require(editor_reveal(editor, authored_offset(source, "Item")), "Could not reveal projected table");
        expect_table(editor, "Item");
        const auto limit = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
        while (g_get_monotonic_time() < limit) {
            auto *grid = visible_table_grid(view);
            if (grid && GTK_IS_ENTRY(gtk_grid_get_child_at(grid, 1, 1))) return grid;
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
        }
        throw std::runtime_error("Projected table never acquired exact editable source ranges");
    };
    attach();
    const auto code = authored_offset(source, "`code`");
    select(code + 6, code);
    g_signal_emit_by_name(view, "copy-clipboard");
    require(clipboard_text(editor) == "`code`", "Projected inline syntax Copy changed source");
    std::string formula;
    bool inlined = false;
    require(editor_set_equation_renderer(editor, [&](std::string_view tex, bool inline_math) {
        formula = tex; inlined = inline_math;
        return gtk_label_new(formula.c_str());
    }) && editor_enable_table_preview(editor, true), "Could not enable rich projected capabilities");
    require(editor_reveal(editor, authored_offset(source, "x^2")), "Could not reveal folded-continuation equation");
    expect_equation(editor);
    require(formula == "x^2" && inlined, "Continuation equation used projected rather than source coordinates");
    settle_viewport();
    capture_widget(window, GTK_WIDGET(table_preview(view)), directory / "equation.png");
    auto *grid = editable_table();
    settle_viewport();
    capture_widget(window, GTK_WIDGET(table_preview(view)), directory / "table.png");
    auto *stale = GTK_EDITABLE(g_object_ref(gtk_grid_get_child_at(grid, 0, 0)));
    require(editor_reveal(editor, authored_offset(source, "Lead")), "Could not reveal adjacent prose");
    g_signal_emit_by_name(view, "insert-at-cursor", "X");
    source.insert(source.find("Lead"), "X");
    require(!table_preview(view), "Adjacent prose edit retained a stale rich preview");
    gtk_editable_set_text(stale, "Stale");
    g_signal_emit_by_name(stale, "activate");
    g_object_unref(stale);
    check_text(editor, source);
    attach();
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Adjacent prose Undo was unavailable");
    source = original;
    check_text(editor, source);
    attach();
    grid = editable_table();
    auto *entry = GTK_EDITABLE(gtk_grid_get_child_at(grid, 1, 1));
    gtk_editable_set_text(entry, "π 42");
    g_signal_emit_by_name(entry, "activate");
    source.replace(source.find("| 😀 |") + 2, std::string_view("😀").size(), "π 42");
    check_text(editor, source);
    attach();
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Projected table Undo was unavailable");
    source = original;
    check_text(editor, source);
    attach();
    require(editor_reveal(editor, authored_offset(source, "x^2")), "Could not revisit projected equation");
    expect_equation(editor);
    g_signal_emit_by_name(view, "insert-at-cursor", "q");
    source.insert(source.find("x^2"), "q");
    require(!table_preview(view), "Equation preview survived an adjacent source edit");
    check_text(editor, source);
    attach();
    expect_equation(editor);
    require(formula == "qx^2" && inlined, "Equation renderer retained stale source after paragraph reflow");
    const auto at = authored_offset(source, "qx^2");
    select(at + 4, at);
    gtk_window_set_default_size(window, 220, 280);
    settle_viewport();
    const auto mapped = editor_source_selection(editor);
    require(mapped && mapped->anchor == at + 4 && mapped->caret == at, "Rich reflow moved the source selection");
    g_signal_emit_by_name(view, "copy-clipboard");
    require(clipboard_text(editor) == "qx^2", "Rich reflow Copy changed selected formula source");
    capture_text_view(window, view, directory / "source-resized.png");
    if (node && helper) {
        require(editor_set_equation_renderer(editor, mathjax_renderer(node, helper)), "Could not attach real projected MathJax renderer");
        require(editor_reveal(editor, authored_offset(source, "qx^2")), "Could not reveal projected MathJax source");
        expect_equation(editor);
        auto *contents = gtk_popover_get_child(table_preview(view));
        auto *old_picture = GTK_PICTURE(g_object_ref(gtk_widget_get_first_child(contents)));
        require(!gtk_picture_get_paintable(old_picture), "Async MathJax unexpectedly completed before dispatch");
        g_signal_emit_by_name(view, "insert-at-cursor", "z");
        source.insert(source.find("qx^2"), "z");
        require(!table_preview(view), "Pending MathJax preview blocked or survived adjacent input");
        check_text(editor, source);
        attach();
        expect_equation(editor);
        contents = gtk_popover_get_child(table_preview(view));
        auto *picture = GTK_PICTURE(gtk_widget_get_first_child(contents));
        require(std::string_view(gtk_picture_get_alternative_text(picture)) == "zqx^2",
                "Current MathJax request used stale source after input");
        const auto limit = g_get_monotonic_time() + 6 * G_TIME_SPAN_SECOND;
        while (!gtk_picture_get_paintable(picture) && g_get_monotonic_time() < limit) {
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(2000);
        }
        require(GDK_IS_TEXTURE(gtk_picture_get_paintable(picture)), "Projected MathJax did not publish a texture");
        auto *texture = GDK_TEXTURE(gtk_picture_get_paintable(picture));
        require(gdk_texture_get_width(texture) > 10 && gdk_texture_get_height(texture) > 10 &&
                gdk_texture_get_width(texture) <= 640 && gdk_texture_get_height(texture) <= 240,
                "Projected MathJax produced invalid texture bounds");
        require(gdk_texture_save_to_png(texture, (directory / "mathjax-texture.png").c_str()),
                "Could not retain projected MathJax texture");
        require(!gtk_picture_get_paintable(old_picture), "Canceled MathJax populated an obsolete surface");
        g_object_unref(old_picture);
        settle_viewport();
        capture_widget(window, GTK_WIDGET(table_preview(view)), directory / "mathjax-popover.png");
        check_text(editor, source);
    }
    gtk_text_view_set_editable(view, FALSE);
    require(editor_reveal(editor, authored_offset(source, "Item")), "Could not reveal read-only projected table");
    grid = expect_table(editor, "Item");
    require(GTK_IS_LABEL(gtk_grid_get_child_at(grid, 1, 1)), "Read-only projected source exposed an editable table cell");
    check_text(editor, source);
    std::ofstream retained_source(directory / "source.md", std::ios::binary);
    retained_source.write(source.data(), source.size());
    require(bool(retained_source), "Could not retain final rich paragraph source");
    std::ofstream receipt(directory / "state.txt");
    receipt << "softEndings=2\nnativeLogicalLines=8\nsourceExact=true\nreadOnly=true\nmathjax="
            << (node && helper ? "rendered-after-adjacent-input" : "not-run") << '\n';
    require(bool(receipt), "Could not retain rich paragraph state");
    std::cout << "GTK rich previews retained source mappings through folded prose, adjacent edits, Undo and resize\n";
}
#endif

</gtkhost:copy>

## Query and move selection through GTK accessibility

Use the native `GtkAccessibleText` interface to compare text, caret and ranges
with a stock GtkTextView. On GTK 4.22 its selection setters let assistive clients
move through Unicode text; typing at the resulting selection must reach exact
Rust source, including the authored CRLF that GTK displays as LF. GTK
`insert-at-cursor` itself inserts without deleting selected text, so explicitly
Backspace the selected range before insertion, as native key handling does. Retain each
query state and viewport so a passing action sequence is inspectable. This is an
in-process native accessibility-interface witness, not an AT-SPI transport,
screen-reader acceptance, or whole-source accessibility proof for virtual windows.
The fixture requires 4.22; older supported GTK builds still compile and explicitly
refuse this new replay instead of treating a skipped interface as success.

After the stock comparison, place the accessible caret in a long unwrapped row
and insert at it with reading origins of zero and 80 pixels. Undo/Redo must
restore exact CRLF source without snapping the reading origin to that caret.
These assertions cover both the externally observed left-edge jump and a panned
reader whose visible context must remain in place. Keep captures of both final
viewports alongside the accessible state comparison.
Also start an edit at the scrolled right edge, then perform Undo/Redo/Undo.
The before-edit caret is visible, so every restored caret must stay within the
native visible rectangle. The initial signal insertion explicitly requests the
same native reveal that a keyboard action performs; subsequent history actions
must provide their own minimal reveal. These checks disable GTK animation; the
separate real-key investigation observes the default animated scroller settling.

`--accessibility-attributes-only` compares native default attributes and explicit
attribute runs after mounting an oversized Unicode paragraph behind a CRLF
header. Apply the same bold tag to the last twenty native characters before
the four-character tail, spanning authored astral/combining content. Query the
document head, both sides of normalized CRLF, two styled tail positions and EOF.
Sort attributes by name/value/range because native hash iteration is unordered;
compare exact projected scalar ranges, not source UTF-16 or mounted offsets.
Require stock to expose the styled probes, retain all values and ranges, and
keep source, directed selection and native scroll unchanged.

The tag is an explicit native-control fixture. It checks projection of an
observed mounted style and exclusion of rendering-only prefix attributes;
it does not establish persistence of parsed rich styles outside the mounted
window. A model used for offscreen attributes must eventually retain actual
source formatting. Passing an unstyled offscreen head cannot prove that work.
Never query past the interface's advertised text length; a skipped request is a
failure, not a replacement for whole-source attributes.

`--accessibility-window-only` checks the native accessible-text interface after
revealing the end of an oversized wrapped Unicode paragraph. A stock control
must expose the full normalized text and document caret offset; setting its
accessible caret to zero must reach the actual document head. Retain the same
three comparisons for Hickory, alongside its mounted source head and count of
source-collapsed rendering scalars. Exact source bytes must survive the action.
Small mounted fixtures cannot establish these whole-document coordinates, and
zero visual advance does not establish that assistive text omits metadata.
Retain failed whole-window receipts even when rendering and small accessibility
checks pass; do not accept the mounted slice as the accessible document.
Also query a word near document EOF through `get_contents_at` and compare both
its text and returned document offsets with stock GTK. A prototype that fixes
full text and caret methods while inheriting mounted-buffer word lookup must
still fail this gate. A passing direct text read is not whole-interface parity. Never request a word
beyond the count the interface actually advertised: record a missing whole-source
range as a failure without sending an invalid offset to native Pango.

The same window gate explicitly scrolls stock GTK to its tail and repeats the
embedded reveal after background row layout settles. Setting the stock caret
alone does not scroll its view. Compare nine widget-point hit tests and the
bounds of their source characters, plus document head, midpoint and a tail
character. Query only ranges inside the advertised document. Offscreen source
bounds must agree too; refusing them cannot establish whole-source geometry.
Retain actual and expected rectangles in `*-geometry.txt`, with screenshots,
and verify queries preserve source bytes, directed selection and scroll.
This fixture establishes one wrapped Unicode paragraph at one font/scale; it
does not establish multi-paragraph styles or external assistive notifications.

`--eof-alignment-only` uses that mixed-paragraph fixture but compares native
mounted glyph geometry directly after the EOF reveal. Require exact rectangles,
a visible glyph, correct mapping to the authored UTF-16 position, unchanged
source and an EOF selection. This isolates scroll alignment from source-backed
accessible interfaces so the shipping adapter can verify this small fix without
claiming whole-document accessibility is already implemented.

`--accessibility-multiline-only` runs the same whole-source geometry gate with
CRLF every seven mixed Latin/Hebrew/Japanese chunks. This keeps the native
buffer windowed while forcing offscreen rectangles across independent paragraph
layouts. Preserve exact comparisons: correct hit offsets alone cannot establish
geometry, and a one-pixel visible displacement remains an observed difference.
The stock control lays out all its paragraphs; an unparented model whose previous
paragraph heights remain unmeasured cannot supply authoritative global bounds.

`--accessibility-granularity-only` compares all five granularities at ten source
positions in a large mixed Unicode paragraph with CRLF context on both sides.
Include combining positions, an astral character, punctuation, Hebrew/Japanese,
line boundaries and EOF. Compare text and both returned offsets with stock, and
keep source bytes, selection and native scroll adjustments unchanged. Record
query durations separately from the correctness comparison; these are query
costs rather than editor input-latency measurements. This tests source queries separately
from the editor's mounted line layout; no getter may remount the visible editor
to answer a read-only request.
The companion `--accessibility-boundary-corpus-only` checks every scalar position
in a compact corpus covering punctuation, combining and joined emoji/flags,
Arabic/Hebrew/CJK/Thai, CRLF, Unicode separators, empty lines and EOF. Keep all
five granularities and the same source/selection/reading checks, so a faster
boundary implementation cannot pass by sampling only the oversized Latin case.

The `--accessibility-separator-rows-only DIRECTORY` and
`--accessibility-separator-rows-unwrapped-only DIRECTORY` companions compare LINE
on an oversized paragraph containing repeated and adjacent U+2028/U+2029 breaks.
Query every scalar in leading, middle and tail spans, including separator and
empty-row boundaries. Retain stock text/ranges, immutable source/selection and
scroll checks, then exercise the same style/source/composition/lifetime guards.
After native weak roots expire, the separator profiles pump GTK until the
external driver observes the final row-task release and atomically creates
`DIRECTORY/release-observed`, with a ten-second bound. A fixed sleep alone does
not prove cleanup of this slower separator fixture.
These profiles establish accessible row ranges, not native pixel or hit-test
parity.
The `--accessibility-separator-logical-only DIRECTORY` companion compares all four
logical granularities at the same spans, with an additional leading U+2029 to
exercise an empty first partition. Its edit/Undo, split/join, language-reversion
and retained-byte checks use the same oversized source-line payload. A semantic
paragraph can be short within that payload: require an oversized owning source
line and retain the returned partition bytes across native teardown; do not
require the result to cross the very paragraph delimiter being tested.

`--accessibility-cursor-gaps-only DIRECTORY` checks the four logical granularities
on an oversized line of 64 runs, each containing 128 ASCII letters and a
grapheme with 1,025 combining marks. Its density retains the bitmap while its
combining spans require jumping over empty blocks. The companion
`--accessibility-cursor-sparse-only DIRECTORY` omits the ASCII padding to exercise
the sparse representation.
Probe within empty cursor-bit blocks, on both sides of 64-bit boundaries, at
grapheme endings and EOF. Keep the existing stock range/text comparison and
edit/language/lifetime guards; a compact representation must preserve outcomes.

The optional `--accessibility-index-lifecycle DIRECTORY current|stale|closed|detached`
replay targets a prototype that implements a worker barrier. It fails if that
worker is absent; the shipping adapter does not gain a capability by compiling
this command. Pause the actual coordinate worker before it builds, then keep its
source current, edit again, or destroy the editor. Release it only after those
conditions hold. Require an exact-current attached source for acceptance, stale
rejection after another edit, and an expired native-view weak reference before
close-pending completion. A retained detached native view must reject the
callback after its editor owner is gone, then expire when the host releases it.
Source, directed selection and a nonzero off-caret reading position must survive
callbacks; keep before/after captures and write failing receipts before refusal.
This is a focused admission/lifetime witness, not notification-order or input-
latency acceptance. The barrier and admission-source tag belong only to the
private prototype; do not add them to product UI or silently skip this gate.

The mixed oversized paragraph contains 1792 repeats, so its scalar length ends
exactly on a 256-scalar checkpoint. Probe both sides of the 256/512/768 boundaries
as well as the existing offsets; compare all 125 wrapped/unwrapped full-profile
or 100 logical results against stock. Retain the text index through native state callbacks and
let returned bytes own only their immutable paragraph payload.

The complete granularity profile must retain unsupported results before failing.
Wait for oversized logical analysis in both long-paragraph profiles, then mark
an absent callback result as unqueried and continue recording the matrix. The
final all-results comparison still fails for every absent or mismatched result;
this separates readiness from missing visual-line support without accepting it.
Advance the stock cursor even when a result is absent so one missing query
cannot shift every later comparison. LINE queries allow a bounded wait for the
independently requested row capability. Check all 50 results against stock before
intentional edits. Then verify indent invalidation, reversion before the obsolete
worker can be admitted, conservative tag refusal, and prefix edit/Undo ranges.
The current cached rows must survive obsolete style delivery; a changed source
must refuse those rows until current paragraph analysis and layout arrive.
The live-cache profile accepts a large input file and publishes its X11 window
before starting a prefix edit. Its external driver waits for the second logical
worker to begin, then sends a real `x` key. Require the native readable prefix,
source length and selection to reflect that key while analysis is Busy. Wait
for the next native after-paint and retain its image before the same worker
finishes. After preparation, require exact current source/text and unchanged selection. The
external trace audit must place the observed key, paint and exact current
GetText and unwrapped LINE results inside the obsolete logical worker's begin/end interval, then
see its source rejection followed by current logical admission. The exact text
must be available while logical analysis remains Busy.
The logical-close profile holds exact current display bytes while analysis is
Busy. Its driver waits for worker begin before requesting detach, then requires
both native weak roots to expire before that worker ends. The callback must
discard delivery and release every queued request. Only then does the driver
signal the verifier to recheck held bytes. A strong native-view control must
fail this lifetime check; a fixed pause alone cannot establish task cleanup.

Independent 5 ms heartbeats include the final interval. These are scoped
single-key observations, not sustained-input or IME latency guarantees.

Finally queue fresh layout without iterating GTK, detach the root, and require
both native weak roots to expire while held row bytes stay exact. Diagnostic
traces must independently show one release per queued request and a late result
that is not cached: either the view/owner is gone, or source/style/state admission
fails after detach. A fast unwrapped completion can see an unmapped but still
living owner; require `cached=0` within the recorded close/release interval.
A weak-root check alone does not prove the callback executed.

<gtkhost:copy id="editor-gtk-accessibility">
void await_document_coordinates(GtkWidget *editor) {
    if (!editor) return;
    DocumentCoordinates index(nullptr, hick_editor_projection_close);
    const auto deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    do {
        index = editor_capture_document_coordinates(editor);
        if (!index) { while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000); }
    } while (!index && g_get_monotonic_time() < deadline);
    require(index && hick_editor_projection_matches(index.get(), editor_snapshot(editor)), "Accessible source coordinates did not become ready");
}

void check_accessible_granularity(GtkWindow *window, const std::filesystem::path &directory, bool short_corpus = false, bool logical_only = false, bool unwrapped = false, bool separator_rows = false, int cursor_gaps = 0) {
#if GTK_CHECK_VERSION(4, 22, 0)
    require(gtk_check_version(4, 22, 0) == nullptr, "Accessible granularity replay needs GTK 4.22");
    std::string source = "lead café 🐝\r\n";
    for (int n = 0; n < 1792; ++n) source += "Word e\u0301 🐝. אבג 日本語! ";
    source += "\r\nafter\r\n";
    if (separator_rows) {
        source = logical_only ? "lead café 🐝\r\n\u2029" : "lead café 🐝\r\n";
        for (int n = 0; n < 1792; ++n) source += "Word e\u0301 🐝. אבג 日本語! \u2028next\u2029end \u2028\u2029";
        source += "\r\nafter\r\n";
    }
    if (cursor_gaps) {
        source = "lead café 🐝\r\n";
        for (int n = 0; n < 64; ++n) {
            if (cursor_gaps == 1) source += std::string(128, 'x') + " ";
            source += "A";
            for (int mark = 0; mark < 1025; ++mark) source += "\u0301";
            source += " ";
        }
        source += "\r\nafter\r\n";
    }
    if (short_corpus) source = "  word,, next. Two!?\r\n"
        "e\u0301 A\u030a 🐝 👩\u200d💻 🇺🇸.\r\n"
        "مرحبا 12-34 (אבג) 日本語 中文。\r\n"
        "ภาษาไทย — quoted!?\r\n"
        "one\u2028two\u2029three\r\n\r\n";
    const PointerText fixture(source);
    const auto length = size_t(g_utf8_strlen(fixture.display.c_str(), fixture.display.size()));
    std::vector<unsigned int> probes{0, 5, 10, 11, 12, 16, 18, unsigned(length / 2), unsigned(length - 3), unsigned(length)};
    const auto paragraph_base = unsigned(g_utf8_strlen(fixture.display.data(), fixture.display.find('\n') + 1));
    for (unsigned local : {253, 254, 255, 256, 257, 258, 509, 510, 511, 512, 513, 514, 767, 768, 769})
        probes.push_back(paragraph_base + local);
    if (cursor_gaps) {
        for (unsigned local : {0, 1, 62, 63, 64, 65, 126, 127, 128, 129, 510, 511, 512, 513, 1023, 1024, 1025, 1026, 1027})
            probes.push_back(paragraph_base + local);
    }
    if (separator_rows) {
        for (unsigned point = paragraph_base; point < paragraph_base + 160; ++point) probes.push_back(point);
        for (unsigned point = unsigned(length / 2) - 40; point <= unsigned(length / 2) + 40; ++point) probes.push_back(point);
        for (unsigned point = unsigned(length) - 80; point <= length; ++point) probes.push_back(point);
    }
    std::sort(probes.begin(), probes.end()); probes.erase(std::unique(probes.begin(), probes.end()), probes.end());
    if (short_corpus) { probes.clear(); for (size_t at = 0; at <= length; ++at) probes.push_back(unsigned(at)); }
    struct Result { bool queried; unsigned int start, end; std::string text; bool operator==(const Result &) const = default; };
    std::vector<Result> stock;
    bool passed = true;
    for (bool embedded : {false, true}) {
        auto *editor = embedded ? mount(window, source) : nullptr;
        const auto wrap = unwrapped ? GTK_WRAP_NONE : GTK_WRAP_WORD_CHAR;
        auto *view = editor ? editor_text_view(editor) : mount_stock_view(window, fixture.display, wrap);
        if (editor) editor_set_native_wrap(editor, wrap);
        await_document_coordinates(editor);
        auto *accessible = GTK_ACCESSIBLE_TEXT(view); auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
        require(api->get_contents && api->get_contents_at && api->set_caret_position, "Granularity API is incomplete");
        if (editor) require(editor_reveal(editor, fixture.native_source.back()), "Could not reveal granularity source tail");
        else require(api->set_caret_position(accessible, length), "Stock granularity tail was refused");
        const auto deadline = g_get_monotonic_time() + 300 * G_TIME_SPAN_MILLISECOND;
        do { settle_viewport(); } while (g_get_monotonic_time() < deadline);
        const auto stem = std::string(embedded ? "embedded" : "stock");
        capture_ready_frame(window, GTK_WIDGET(view), directory / (stem + ".png"));
        if (editor) {
            if (auto *activate = api->get_contents(accessible, 0, 0)) g_bytes_unref(activate);
            const auto until = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
            bool ready = false;
            do {
                while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
                auto *failure = gtk_test_accessible_check_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, FALSE);
                ready = failure == nullptr; g_free(failure);
            } while (!ready && g_get_monotonic_time() < until);
            require(ready, "Whole-source display cache did not become ready");
        }
        if (!short_corpus && !separator_rows && editor) {
            const auto ready_deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
            bool ready = false;
            do {
                unsigned first = 0, last = 0;
                const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> bytes(api->get_contents_at(accessible,
                    unsigned(length / 2), GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD, &first, &last), g_bytes_unref);
                ready = bool(bytes);
                if (!ready) { while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000); }
            } while (!ready && g_get_monotonic_time() < ready_deadline);
            require(ready, "Oversized logical boundaries did not become ready");
        }
        const auto before = editor ? editor_source_selection(editor).value() : SourceSelection{length, length};
        auto *horizontal = gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view));
        auto *vertical = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
        const auto before_x = gtk_adjustment_get_value(horizontal), before_y = gtk_adjustment_get_value(vertical);
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> contents(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
        require(bool(contents), "Granularity interface returned no text");
        gsize size = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(contents.get(), &size));
        if (size && data[size - 1] == '\0') --size;
        const auto advertised = size_t(g_utf8_strlen(data, size));
        if (editor) {
            for (const auto &[begin, end] : std::vector<std::pair<unsigned, unsigned>>{
                {0, 0}, {0, 1}, {255, 257}, {256, 256}, {511, 513},
                {unsigned(length - 1), G_MAXUINT}, {G_MAXUINT, G_MAXUINT}, {257, 255}}) {
                const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> slice(api->get_contents(accessible, begin, end), g_bytes_unref);
                require(bool(slice), "Prepared text slice was unavailable");
                gsize count = 0; const auto *observed = static_cast<const char *>(g_bytes_get_data(slice.get(), &count));
                const auto first = std::min<size_t>(begin, length), last = std::min<size_t>(end, length);
                const auto *a = g_utf8_offset_to_pointer(fixture.display.data(), first);
                const auto *b = g_utf8_offset_to_pointer(fixture.display.data(), std::max(first, last));
                require(count == size_t(b - a) && std::string_view(observed, count) == std::string_view(a, b - a),
                    "Prepared text sparse-boundary slice differed from source");
                if (count) require(observed == data + (a - fixture.display.data()), "Prepared text slice copied the requested bytes");
            }
        }
        const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
        size_t index = 0;
        for (const auto &[name, granularity] : std::vector<std::pair<const char *, GtkAccessibleTextGranularity>>{
            {"character", GTK_ACCESSIBLE_TEXT_GRANULARITY_CHARACTER}, {"word", GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD},
            {"sentence", GTK_ACCESSIBLE_TEXT_GRANULARITY_SENTENCE}, {"line", GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE},
            {"paragraph", GTK_ACCESSIBLE_TEXT_GRANULARITY_PARAGRAPH}})
            if ((!logical_only || granularity != GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE)
                && (!separator_rows || logical_only || granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE)) for (auto probe : probes) {
            Result result{probe <= advertised, 0, 0, {}};
            const auto began = g_get_monotonic_time();
            if (result.queried) {
                std::unique_ptr<GBytes, decltype(&g_bytes_unref)> bytes(api->get_contents_at(accessible, probe, granularity, &result.start, &result.end), g_bytes_unref);
                if (!bytes && embedded && !short_corpus && granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE) {
                    const auto until = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
                    do {
                        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
                        bytes.reset(api->get_contents_at(accessible, probe, granularity, &result.start, &result.end));
                    } while (!bytes && g_get_monotonic_time() < until);
                }
                result.queried = bool(bytes);
                if (bytes) {
                    gsize count = 0; const auto *text = static_cast<const char *>(g_bytes_get_data(bytes.get(), &count));
                    if (count && text[count - 1] == '\0') --count;
                    if (count) result.text.assign(text, count);
                }
            }
            const auto elapsed = g_get_monotonic_time() - began;
            if (!embedded) stock.push_back(result);
            const auto &expected = stock.at(index++);
            const bool matches = result.queried && result == expected;
            passed = matches && passed;
            const auto group = std::string(name) + "-" + std::to_string(probe);
            g_key_file_set_boolean(receipt.get(), group.c_str(), "queried", result.queried);
            g_key_file_set_int64(receipt.get(), group.c_str(), "queryUs", elapsed);
            g_key_file_set_boolean(receipt.get(), group.c_str(), "matches", matches);
            g_key_file_set_uint64(receipt.get(), group.c_str(), "start", result.start);
            g_key_file_set_uint64(receipt.get(), group.c_str(), "end", result.end);
            g_key_file_set_string(receipt.get(), group.c_str(), "text", result.text.c_str());
        }
        settle_viewport();
        const auto after_x = gtk_adjustment_get_value(horizontal), after_y = gtk_adjustment_get_value(vertical);
        g_key_file_set_double(receipt.get(), "reading", "beforeX", before_x);
        g_key_file_set_double(receipt.get(), "reading", "beforeY", before_y);
        g_key_file_set_double(receipt.get(), "reading", "afterX", after_x);
        g_key_file_set_double(receipt.get(), "reading", "afterY", after_y);
        require(g_key_file_save_to_file(receipt.get(), (directory / (stem + ".ini")).c_str(), nullptr), "Could not retain granularity results");
        require(std::abs(after_x - before_x) < 0.001 && std::abs(after_y - before_y) < 0.001,
            "Accessible text queries moved the native reading position");
        if (editor) {
            check_text(editor, source);
            const auto after = editor_source_selection(editor).value();
            require(after.anchor == before.anchor && after.caret == before.caret, "Accessible text queries moved the source selection");
            if (!logical_only && !short_corpus) {
                using Bytes = std::unique_ptr<GBytes, decltype(&g_bytes_unref)>;
                const auto point = unsigned(length / 2);
                unsigned first = 0, last = 0;
                const Bytes held(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, &first, &last), g_bytes_unref);
                require(bool(held), "Current visual row cache disappeared");
                const auto indent = gtk_text_view_get_indent(view);
                gtk_text_view_set_indent(view, indent + 13);
                const Bytes stale(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, nullptr, nullptr), g_bytes_unref);
                require(!stale, "Changed indent reused stale visual rows");
                gtk_text_view_set_indent(view, indent);
                const auto check_original = [&] {
                    unsigned begin = 0, end = 0;
                    const Bytes restored(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, &begin, &end), g_bytes_unref);
                    require(restored && begin == first && end == last && g_bytes_equal(restored.get(), held.get()),
                        "Obsolete indent worker displaced the current visual cache");
                };
                check_original();
                const auto until = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
                bool ready = false;
                do {
                    while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
                    auto *failure = gtk_test_accessible_check_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, FALSE);
                    ready = failure == nullptr; g_free(failure);
                } while (!ready && g_get_monotonic_time() < until);
                require(ready, "Obsolete visual-row worker left accessibility busy");
                check_original();
                auto *tag = gtk_text_buffer_create_tag(native(editor), nullptr, "weight", PANGO_WEIGHT_BOLD, nullptr);
                const Bytes tagged(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, nullptr, nullptr), g_bytes_unref);
                require(!tagged, "Tag-bearing buffer claimed base-style visual parity");
                gtk_text_tag_table_remove(gtk_text_buffer_get_tag_table(native(editor)), tag);
                check_original();
                g_signal_emit_by_name(view, "preedit-changed", "候補");
                const Bytes composing_row(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, nullptr, nullptr), g_bytes_unref);
                require(!composing_row, "Provisional composition reused committed visual rows");
                const Bytes composing_text(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
                gsize composing_count = 0;
                const auto *composing_data = static_cast<const char *>(g_bytes_get_data(composing_text.get(), &composing_count));
                require(std::string_view(composing_data, composing_count) == fixture.display,
                    "Provisional row refusal hid committed readable text");
                g_signal_emit_by_name(view, "preedit-changed", "");
                check_text(editor, source); check_original();
                g_key_file_set_boolean(receipt.get(), "visualCache", "preeditRowRefusedTextReadable", TRUE);
                const auto line_at = [&](unsigned point, unsigned &begin, unsigned &end) -> Bytes {
                    const auto until = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
                    do {
                        Bytes bytes(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, &begin, &end), g_bytes_unref);
                        auto *failure = gtk_test_accessible_check_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, FALSE);
                        const bool ready = failure == nullptr; g_free(failure);
                        if (bytes && ready) return bytes;
                        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
                    } while (g_get_monotonic_time() < until);
                    throw std::runtime_error("Current visual rows did not become ready");
                };
                gtk_text_view_set_indent(view, indent + 13);
                const Bytes queued(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, nullptr, nullptr), g_bytes_unref);
                require(!queued, "Could not queue stale-source row request");
                require(editor_reveal(editor, 0), "Could not reveal visual-cache prefix edit");
                g_signal_emit_by_name(view, "insert-at-cursor", "Z"); check_text(editor, "Z" + source);
                gtk_text_view_set_indent(view, indent);
                const Bytes obsolete(api->get_contents_at(accessible, point + 1, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, nullptr, nullptr), g_bytes_unref);
                require(!obsolete, "Changed source exposed obsolete visual rows");
                unsigned shifted_first = 0, shifted_last = 0;
                const Bytes cold_text(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
                require(cold_text && g_bytes_get_size(cold_text.get()) == 0,
                    "Unavailable current text exposed an obsolete whole-source cache");
                const auto shifted = line_at(point + 1, shifted_first, shifted_last);
                const Bytes shifted_text(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
                gsize shifted_size = 0;
                const auto *shifted_data = static_cast<const char *>(g_bytes_get_data(shifted_text.get(), &shifted_size));
                require(std::string(shifted_data, shifted_size) == "Z" + fixture.display,
                    "Edited whole-source display cache was stale or mispatched");
                require(shifted_first == first + 1 && shifted_last == last + 1 && g_bytes_equal(shifted.get(), held.get()),
                    "Prefix edit visual rows were stale or misbased");
                require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Visual-cache prefix Undo unavailable");
                check_text(editor, source);
                const auto undone = line_at(point, shifted_first, shifted_last);
                require(shifted_first == first && shifted_last == last && g_bytes_equal(undone.get(), held.get()),
                    "Visual-cache prefix Undo did not restore row coordinates");
                g_key_file_set_boolean(receipt.get(), "visualCache", "sourceEditUndoRanges", TRUE);
                g_key_file_set_boolean(receipt.get(), "visualCache", "indentInvalidated", TRUE);
                g_key_file_set_boolean(receipt.get(), "visualCache", "obsoleteIndentRejected", TRUE);
                g_key_file_set_boolean(receipt.get(), "visualCache", "taggedBufferRefused", TRUE);
                gtk_text_view_set_indent(view, indent + 13);
                const Bytes closing(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, nullptr, nullptr), g_bytes_unref);
                require(!closing, "Could not queue close-pending visual rows");
                auto *unexpected = gtk_test_accessible_check_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, TRUE);
                const bool pending = unexpected == nullptr; g_free(unexpected);
                require(pending, "Closing visual-row request was not pending");
                gsize retained_count = 0;
                const auto *retained_data = static_cast<const char *>(g_bytes_get_data(held.get(), &retained_count));
                const std::string retained_text(retained_data, retained_count);
                GWeakRef root_weak, view_weak;
                g_weak_ref_init(&root_weak, G_OBJECT(editor)); g_weak_ref_init(&view_weak, G_OBJECT(view));
                const auto close_requested = g_get_monotonic_time();
                g_printerr("ROW_CLOSE request_us=%" G_GINT64_FORMAT "\n", close_requested);
                gtk_window_set_child(window, nullptr);
                const auto alive = [](GWeakRef &weak) {
                    auto *value = g_weak_ref_get(&weak); if (value) g_object_unref(value); return value != nullptr;
                };
                const auto release_until = g_get_monotonic_time() + 2 * G_TIME_SPAN_SECOND;
                while ((alive(root_weak) || alive(view_weak)) && g_get_monotonic_time() < release_until) {
                    while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
                }
                const bool released = !alive(root_weak) && !alive(view_weak);
                const auto native_released = g_get_monotonic_time();
                g_printerr("ROW_CLOSE released_us=%" G_GINT64_FORMAT "\n", native_released);
                g_key_file_set_int64(receipt.get(), "visualCache", "closeRequestedUs", close_requested);
                g_key_file_set_int64(receipt.get(), "visualCache", "nativeReleasedUs", native_released);
                g_weak_ref_clear(&root_weak); g_weak_ref_clear(&view_weak);
                retained_data = static_cast<const char *>(g_bytes_get_data(held.get(), &retained_count));
                require(released && std::string(retained_data, retained_count) == retained_text,
                    "Pending visual rows retained a native widget or invalidated held bytes");
                gsize whole_count = 0;
                const auto *whole_data = static_cast<const char *>(g_bytes_get_data(contents.get(), &whole_count));
                require(std::string(whole_data, whole_count) == fixture.display,
                    "Held whole-source text depended on editor lifetime or later revisions");
                g_key_file_set_boolean(receipt.get(), "displayCache", "sparseSlicesAndRetainedText", TRUE);
                g_key_file_set_boolean(receipt.get(), "displayCache", "editedCurrentText", TRUE);
                // Allow the queued completion to run after both native weak roots expire.
                // The external trace audit must observe discard and balanced task release.
                if (separator_rows) {
                    const auto deliver_until = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
                    do { while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000); }
                    while (!std::filesystem::exists(directory / "release-observed") && g_get_monotonic_time() < deliver_until);
                    require(std::filesystem::exists(directory / "release-observed"),
                        "External driver did not observe close-pending row release");
                } else {
                    const auto deliver_until = g_get_monotonic_time() + 300 * G_TIME_SPAN_MILLISECOND;
                    do { while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000); }
                    while (g_get_monotonic_time() < deliver_until);
                }
                g_key_file_set_boolean(receipt.get(), "visualCache", "closedWhilePending", TRUE);
                g_key_file_set_boolean(receipt.get(), "visualCache", "heldRowsAfterClose", TRUE);
                require(g_key_file_save_to_file(receipt.get(), (directory / "embedded.ini").c_str(), nullptr), "Could not save visual cache checks");
            }
            if (logical_only) {
                using Bytes = std::unique_ptr<GBytes, decltype(&g_bytes_unref)>;
                const auto word_at = [&](unsigned point, unsigned &first, unsigned &last) -> Bytes {
                    const auto until = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
                    do {
                        Bytes bytes(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD, &first, &last), g_bytes_unref);
                        auto *unexpected = gtk_test_accessible_check_state(GTK_ACCESSIBLE(accessible), GTK_ACCESSIBLE_STATE_BUSY, FALSE);
                        const bool ready = unexpected == nullptr; g_free(unexpected);
                        if (bytes && ready) return bytes;
                        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
                    } while (g_get_monotonic_time() < until);
                    throw std::runtime_error("Edited paragraph semantics did not become ready");
                };
                const auto text_of = [](GBytes *bytes) {
                    gsize size = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(bytes, &size));
                    if (size && data[size - 1] == '\0') --size;
                    return std::string(data, size);
                };
                unsigned old_first = 0, old_last = 0, next_first = 0, next_last = 0;
                auto original_word = word_at(unsigned(length / 2), old_first, old_last);
                const auto original_text = text_of(original_word.get());
                const auto *original_pointer = g_bytes_get_data(original_word.get(), nullptr);
                require(editor_reveal(editor, 0), "Could not place prefix edit before cached paragraph");
                g_signal_emit_by_name(view, "insert-at-cursor", "Z"); check_text(editor, "Z" + source);
                auto shifted = word_at(unsigned(length / 2 + 1), next_first, next_last);
                require(next_first == old_first + 1 && next_last == old_last + 1 && text_of(shifted.get()) == original_text
                    && g_bytes_get_data(shifted.get(), nullptr) == original_pointer, "Untouched paragraph payload was rebuilt or misbased after prefix edit");
                require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Prefix cache edit Undo unavailable");
                check_text(editor, source);
                auto restored = word_at(unsigned(length / 2), next_first, next_last);
                require(next_first == old_first && next_last == old_last && text_of(restored.get()) == original_text
                    && g_bytes_get_data(restored.get(), nullptr) == original_pointer, "Prefix Undo did not retain the proven paragraph payload");
                HickEditorRange paragraph;
                require(hick_editor_line_utf16(editor_snapshot(editor), 1, &paragraph) == HICK_EDITOR_OK, "Could not find cached paragraph source");
                size_t paragraph_base = 0;
                auto coordinates = editor_capture_document_coordinates(editor);
                require(coordinates && hick_editor_projection_from_utf16(coordinates.get(), paragraph.start, &paragraph_base) == HICK_EDITOR_OK,
                    "Could not map cached paragraph head");
                unsigned head_first = 0, head_last = 0;
                auto head = word_at(unsigned(paragraph_base), head_first, head_last);
                const auto head_text = text_of(head.get());
                require(editor_reveal(editor, paragraph.start), "Could not place edit inside cached paragraph");
                g_signal_emit_by_name(view, "insert-at-cursor", "Q");
                auto edited = source; edited.insert(edited.find('\n') + 1, "Q"); check_text(editor, edited);
                auto changed = word_at(unsigned(paragraph_base), next_first, next_last);
                require(next_first == head_first && next_last == head_last + 1 && text_of(changed.get()) == "Q" + head_text
                    && g_bytes_get_data(changed.get(), nullptr) != g_bytes_get_data(head.get(), nullptr),
                    "Changed paragraph reused stale logical analysis");
                require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Paragraph cache edit Undo unavailable");
                check_text(editor, source);
                auto original_head = word_at(unsigned(paragraph_base), next_first, next_last);
                require(next_first == head_first && next_last == head_last && text_of(original_head.get()) == head_text,
                    "Changed paragraph Undo did not restore logical ranges");
                g_key_file_set_boolean(receipt.get(), "edits", "prefixSharedPayload", TRUE);
                g_key_file_set_boolean(receipt.get(), "edits", "prefixUndoSharedPayload", TRUE);
                g_key_file_set_boolean(receipt.get(), "edits", "insideEditRebuiltPayload", TRUE);
                const auto split_byte = source.find(cursor_gaps ? "A" : "Word", source.size() / 2);
                size_t split_source = 0, split_scalar = 0;
                require(split_byte != std::string::npos
                    && hick_editor_byte_to_utf16(editor_snapshot(editor), split_byte, &split_source) == HICK_EDITOR_OK,
                    "Could not place paragraph split");
                coordinates = editor_capture_document_coordinates(editor);
                require(coordinates && hick_editor_projection_from_utf16(coordinates.get(), split_source, &split_scalar) == HICK_EDITOR_OK,
                    "Could not map paragraph split");
                unsigned split_first = 0, split_last = 0;
                auto split_word = word_at(unsigned(split_scalar), split_first, split_last);
                const auto split_text = text_of(split_word.get());
                require(editor_reveal(editor, split_source), "Could not reveal paragraph split");
                g_signal_emit_by_name(view, "insert-at-cursor", "\n");
                auto divided = source; divided.insert(split_byte, "\r\n"); check_text(editor, divided);
                auto right_word = word_at(unsigned(split_scalar + 1), next_first, next_last);
                require(next_first == split_first + 1 && next_last == split_last + 1 && text_of(right_word.get()) == split_text,
                    "Split paragraph did not produce correct logical ranges");
                require(editor_reveal(editor, split_source + 2), "Could not reveal paragraph join");
                g_signal_emit_by_name(view, "backspace"); check_text(editor, source);
                auto joined_word = word_at(unsigned(split_scalar), next_first, next_last);
                require(next_first == split_first && next_last == split_last && text_of(joined_word.get()) == split_text,
                    "Joined paragraph did not rebuild correct logical ranges");
                require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Paragraph join Undo unavailable");
                check_text(editor, divided);
                right_word = word_at(unsigned(split_scalar + 1), next_first, next_last);
                require(next_first == split_first + 1 && next_last == split_last + 1 && text_of(right_word.get()) == split_text,
                    "Paragraph join Undo lost its split ranges");
                require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Paragraph split Undo unavailable");
                check_text(editor, source);
                joined_word = word_at(unsigned(split_scalar), next_first, next_last);
                require(next_first == split_first && next_last == split_last && text_of(joined_word.get()) == split_text,
                    "Paragraph split Undo lost its joined ranges");
                g_key_file_set_boolean(receipt.get(), "edits", "splitJoinUndoRanges", TRUE);
                coordinates.reset();
                auto *context = gtk_text_view_get_ltr_context(view);
                auto *original_language = pango_context_get_language(context);
                const std::string original = original_language ? pango_language_to_string(original_language) : "";
                const auto alternate = original == "fr" ? "ja" : "fr";
                const auto revision = editor_capture_source(editor);
                pango_context_set_language(context, pango_language_from_string(alternate));
                unsigned first = 0, last = 0;
                const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> stale(api->get_contents_at(accessible,
                    unsigned(length / 2), GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD, &first, &last), g_bytes_unref);
                require(!stale, "Old language boundaries remained available after a context change");
                auto *unexpected = gtk_test_accessible_check_state(GTK_ACCESSIBLE(accessible), GTK_ACCESSIBLE_STATE_BUSY, TRUE);
                const bool requested = unexpected == nullptr; g_free(unexpected);
                require(requested, "Changed language did not mark semantic preparation busy");
                // Revert before GTK can admit the alternate-language worker.
                // The already-valid original cache must become ready at once.
                pango_context_set_language(context, original_language);
                const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> resumed(api->get_contents_at(accessible,
                    unsigned(length / 2), GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD, &first, &last), g_bytes_unref);
                require(bool(resumed), "Reverted language did not reuse its valid cached boundaries");
                unexpected = gtk_test_accessible_check_state(GTK_ACCESSIBLE(accessible), GTK_ACCESSIBLE_STATE_BUSY, FALSE);
                const bool ready = unexpected == nullptr; g_free(unexpected);
                require(ready, "Cached original language stayed busy behind obsolete work");
                require(hick_editor_snapshot_matches(revision.get(), editor_snapshot(editor)), "Language preparation changed source revision");
                g_key_file_set_string(receipt.get(), "language", "original", original.c_str());
                g_key_file_set_string(receipt.get(), "language", "temporary", alternate);
                g_key_file_set_boolean(receipt.get(), "language", "cachedReversionReady", TRUE);
                const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> held(api->get_contents_at(accessible,
                    unsigned(length / 2), GTK_ACCESSIBLE_TEXT_GRANULARITY_PARAGRAPH, &first, &last), g_bytes_unref);
                require(bool(held), "Cached paragraph returned no retained bytes");
                gsize count = 0;
                const auto *data = static_cast<const char *>(g_bytes_get_data(held.get(), &count));
                const std::string expected(data, count);
                require(paragraph.end - paragraph.start > 32768 && (separator_rows || count > 32768),
                    "Retained paragraph did not exercise an oversized source-line payload");
                g_key_file_set_uint64(receipt.get(), "lifetime", "retainedBytes", count);
                g_key_file_set_uint64(receipt.get(), "lifetime", "sourceLineUtf16", paragraph.end - paragraph.start);
                GWeakRef weak; g_weak_ref_init(&weak, G_OBJECT(editor));
                gtk_window_set_child(window, nullptr);
                const auto alive = [&] { auto *value = g_weak_ref_get(&weak); if (value) g_object_unref(value); return value != nullptr; };
                const auto release_deadline = g_get_monotonic_time() + 2 * G_TIME_SPAN_SECOND;
                while (alive() && g_get_monotonic_time() < release_deadline) {
                    while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
                }
                const bool released = !alive(); g_weak_ref_clear(&weak);
                data = static_cast<const char *>(g_bytes_get_data(held.get(), &count));
                require(released && std::string(data, count) == expected, "Retained paragraph bytes depended on a live editor");
                g_key_file_set_boolean(receipt.get(), "lifetime", "retainedParagraphAfterClose", TRUE);
                require(g_key_file_save_to_file(receipt.get(), (directory / (stem + ".ini")).c_str(), nullptr), "Could not retain paragraph lifetime result");
            }
        } else require(api->get_caret_position(accessible) == length, "Stock queries moved the document caret");
    }
    require(passed, "GTK source character/word/sentence/line/paragraph queries differ from stock");
#else
    throw std::runtime_error("Accessible granularity replay requires GTK 4.22");
#endif
}

void check_accessible_live_cache(GtkWindow *window, const std::filesystem::path &input, const std::filesystem::path &directory) {
#if GTK_CHECK_VERSION(4, 22, 0) && defined(GDK_WINDOWING_X11)
    require(std::filesystem::create_directory(directory), "Supply a new live-cache directory");
    std::ifstream file(input, std::ios::binary); require(bool(file), "Could not read live-cache input");
    const std::string source((std::istreambuf_iterator<char>(file)), {});
    require(source.size() >= 1000000, "Live-cache witness needs a large input");
    std::string expected; expected.reserve(source.size());
    for (size_t n = 0; n < source.size(); ++n) {
        if (source[n] == '\r' && n + 1 < source.size() && source[n + 1] == '\n') { expected += '\n'; ++n; }
        else if (source[n] == '\r') expected += "␍";
        else if (source[n] == 0) expected += "␀";
        else expected += source[n];
    }
    const auto scalar_count = g_utf8_strlen(expected.data(), expected.size());
    require(scalar_count >= 0 && guint64(scalar_count) + 2 < G_MAXUINT, "Live-cache input exceeds native scalar coordinates");
    auto *editor = mount(window, source); auto *view = editor_text_view(editor);
    editor_set_native_wrap(editor, GTK_WRAP_NONE);
    require(GDK_IS_X11_DISPLAY(gtk_widget_get_display(GTK_WIDGET(view))), "Live-cache key replay requires X11");
    gtk_widget_grab_focus(GTK_WIDGET(view));
    auto *accessible = GTK_ACCESSIBLE_TEXT(view); auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
    await_document_coordinates(editor);
    if (auto *activate = api->get_contents(accessible, 0, 0)) g_bytes_unref(activate);
    const auto nonbusy = [&] {
        auto *failure = gtk_test_accessible_check_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, FALSE);
        const bool ready = failure == nullptr; g_free(failure); return ready;
    };
    const auto warm_until = g_get_monotonic_time() + 30 * G_TIME_SPAN_SECOND;
    while (!nonbusy() && g_get_monotonic_time() < warm_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    require(nonbusy(), "Initial accessibility preparation did not finish");
    const auto text_is = [&](const std::string &prefix) {
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> bytes(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
        if (!bytes) return false;
        gsize count = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(bytes.get(), &count));
        return count == prefix.size() + expected.size() && std::string_view(data, prefix.size()) == prefix
            && std::string_view(data + prefix.size(), count - prefix.size()) == expected;
    };
    require(text_is(""), "Initial whole-source cache was not exact");
    require(editor_reveal(editor, 0), "Could not reveal live-cache input position");
    const auto original_units = hick_editor_utf16_length(editor_snapshot(editor));
    {
        auto *surface = gtk_native_get_surface(GTK_NATIVE(window));
        require(GDK_IS_X11_SURFACE(surface), "No native X11 surface");
        std::ofstream ready(directory / "ready.json");
        ready << "{\"window\":" << gdk_x11_surface_get_xid(surface) << ",\"inputBytes\":" << source.size() << "}\n";
        require(bool(ready), "Could not announce live-cache window");
    }
    struct Pulse { gint64 last, maximum = 0; size_t count = 0; } pulse{g_get_monotonic_time()};
    const auto timer = g_timeout_add(5, +[](gpointer value) -> gboolean {
        auto &pulse = *static_cast<Pulse *>(value); const auto now = g_get_monotonic_time();
        pulse.maximum = std::max(pulse.maximum, now - pulse.last); pulse.last = now; ++pulse.count;
        return G_SOURCE_CONTINUE;
    }, &pulse);
    const auto began = g_get_monotonic_time();
    g_signal_emit_by_name(view, "insert-at-cursor", "Z");
    const auto action_done = g_get_monotonic_time();
    const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> cold(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
    require(cold && g_bytes_get_size(cold.get()) == 0, "Pending input exposed obsolete whole-source text");
    const auto key_until = g_get_monotonic_time() + 15 * G_TIME_SPAN_SECOND;
    while (hick_editor_utf16_length(editor_snapshot(editor)) == original_units + 1 && g_get_monotonic_time() < key_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    const auto observed = g_get_monotonic_time();
    require(hick_editor_utf16_length(editor_snapshot(editor)) == original_units + 2, "Real key did not update source exactly once");
    const auto selected = editor_source_selection(editor).value();
    require(selected.anchor == 2 && selected.caret == 2, "Real key left unexpected source selection");
    require(!nonbusy(), "Real key was observed after accessibility preparation finished");
    GtkTextIter first, last; gtk_text_buffer_get_start_iter(native(editor), &first); last = first;
    gtk_text_iter_forward_chars(&last, 2);
    const std::unique_ptr<char, decltype(&g_free)> visible(gtk_text_buffer_get_text(native(editor), &first, &last, TRUE), g_free);
    require(visible && std::string_view(visible.get()) == "Zx", "Native readable content did not show the real key");
    g_printerr("REAL_KEY observed_us=%" G_GINT64_FORMAT " source_units=%zu caret=%zu\n", observed,
        hick_editor_utf16_length(editor_snapshot(editor)), selected.caret);
    auto *clock = gtk_widget_get_frame_clock(GTK_WIDGET(view)); require(clock, "No native frame clock");
    gint64 painted = 0;
    const auto paint_handler = g_signal_connect_after(clock, "after-paint", G_CALLBACK(+[](GdkFrameClock *, gpointer value) {
        *static_cast<gint64 *>(value) = g_get_monotonic_time();
    }), &painted);
    gtk_widget_queue_draw(GTK_WIDGET(view));
    const auto paint_until = g_get_monotonic_time() + 500 * G_TIME_SPAN_MILLISECOND;
    while (!painted && g_get_monotonic_time() < paint_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    g_signal_handler_disconnect(clock, paint_handler);
    require(painted > observed, "No native paint followed the real key");
    capture_ready_frame(window, GTK_WIDGET(view), directory / "during.png");
    const auto captured = g_get_monotonic_time();
    require(!nonbusy(), "Native key capture happened after preparation finished");
    g_printerr("REAL_KEY capture_us=%" G_GINT64_FORMAT " after_paint_us=%" G_GINT64_FORMAT "\n", captured, painted);
    const auto text_until = g_get_monotonic_time() + 15 * G_TIME_SPAN_SECOND;
    while (!text_is("Zx") && g_get_monotonic_time() < text_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    const auto text_ready = g_get_monotonic_time();
    require(text_is("Zx") && !nonbusy(), "Current text waited for logical paragraph analysis");
    g_printerr("REAL_KEY text_ready_us=%" G_GINT64_FORMAT "\n", text_ready);
    const auto row_until = g_get_monotonic_time() + 15 * G_TIME_SPAN_SECOND;
    bool row_ready = false;
    do {
        unsigned first = 0, last = 0;
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> row(api->get_contents_at(accessible,
            unsigned(scalar_count / 2 + 2), GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, &first, &last), g_bytes_unref);
        if (row) {
            gsize count = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(row.get(), &count));
            require(first == 0 && last == unsigned(scalar_count + 2) && count == expected.size() + 2
                && std::string_view(data, 2) == "Zx" && std::string_view(data + 2, count - 2) == expected,
                "Independent unwrapped row differed from the current source");
            row_ready = true;
        }
        if (!row_ready) { while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000); }
    } while (!row_ready && g_get_monotonic_time() < row_until);
    const auto row_ready_at = g_get_monotonic_time();
    require(row_ready && !nonbusy(), "Visual LINE waited for logical paragraph analysis");
    g_printerr("REAL_KEY row_ready_us=%" G_GINT64_FORMAT "\n", row_ready_at);
    const auto final_until = g_get_monotonic_time() + 30 * G_TIME_SPAN_SECOND;
    while (!nonbusy() && g_get_monotonic_time() < final_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    const auto admitted = g_get_monotonic_time(); pulse.maximum = std::max(pulse.maximum, admitted - pulse.last);
    g_source_remove(timer);
    require(nonbusy() && text_is("Zx"), "Latest accessible text was not admitted exactly");
    check_text(editor, "Zx" + source);
    const auto after = editor_source_selection(editor).value();
    require(after.anchor == 2 && after.caret == 2, "Capability admission moved the real-key selection");
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
    g_key_file_set_uint64(receipt.get(), "input", "bytes", source.size());
    char *hash = g_compute_checksum_for_data(G_CHECKSUM_SHA256, reinterpret_cast<const guchar *>(source.data()), source.size());
    g_key_file_set_string(receipt.get(), "input", "sha256", hash); g_free(hash);
    g_key_file_set_int64(receipt.get(), "run", "prefixActionUs", action_done - began);
    g_key_file_set_int64(receipt.get(), "run", "realKeyObservedUs", observed);
    g_key_file_set_int64(receipt.get(), "run", "realKeyCaptureUs", captured);
    g_key_file_set_int64(receipt.get(), "run", "currentTextReadyUs", text_ready);
    g_key_file_set_int64(receipt.get(), "run", "currentRowReadyUs", row_ready_at);
    g_key_file_set_boolean(receipt.get(), "result", "independentUnwrappedRowExact", TRUE);
    g_key_file_set_int64(receipt.get(), "run", "throughCurrentTextUs", text_ready - began);
    g_key_file_set_int64(receipt.get(), "run", "afterPaintUs", painted);
    g_key_file_set_int64(receipt.get(), "run", "throughCurrentAdmissionUs", admitted - began);
    g_key_file_set_int64(receipt.get(), "run", "heartbeatMaxGapUs", pulse.maximum);
    g_key_file_set_uint64(receipt.get(), "run", "heartbeatCount", pulse.count);
    g_key_file_set_boolean(receipt.get(), "result", "nativeAndSourceExact", TRUE);
    g_key_file_set_boolean(receipt.get(), "result", "currentCacheAndSelectionExact", TRUE);
    require(g_key_file_save_to_file(receipt.get(), (directory / "live.ini").c_str(), nullptr), "Could not retain real-key result");
    capture_ready_frame(window, GTK_WIDGET(view), directory / "current.png");
#else
    throw std::runtime_error("Live accessibility input needs GTK 4.22 and X11");
#endif
}

void check_accessible_logical_close(GtkWindow *window, const std::filesystem::path &input, const std::filesystem::path &directory) {
#if GTK_CHECK_VERSION(4, 22, 0)
    require(std::filesystem::create_directory(directory), "Supply a new logical-close directory");
    std::ifstream file(input, std::ios::binary); require(bool(file), "Could not read logical-close input");
    const std::string source((std::istreambuf_iterator<char>(file)), {});
    require(source.size() >= 1000000, "Logical-close witness needs a large input");
    std::string expected; expected.reserve(source.size());
    for (size_t n = 0; n < source.size(); ++n) {
        if (source[n] == '\r' && n + 1 < source.size() && source[n + 1] == '\n') { expected += '\n'; ++n; }
        else if (source[n] == '\r') expected += "␍";
        else if (source[n] == 0) expected += "␀";
        else expected += source[n];
    }
    auto *editor = mount(window, source); auto *view = editor_text_view(editor);
    const auto selection = editor_source_selection(editor).value();
    auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(GTK_ACCESSIBLE_TEXT(view));
    await_document_coordinates(editor);
    std::unique_ptr<GBytes, decltype(&g_bytes_unref)> held(nullptr, g_bytes_unref);
    const auto text_until = g_get_monotonic_time() + 15 * G_TIME_SPAN_SECOND;
    do {
        held.reset(api->get_contents(GTK_ACCESSIBLE_TEXT(view), 0, G_MAXUINT));
        if (held && g_bytes_get_size(held.get()) == expected.size()) break;
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    } while (g_get_monotonic_time() < text_until);
    const auto exact = [&] {
        if (!held) return false;
        gsize count = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(held.get(), &count));
        return count == expected.size() && std::string_view(data, count) == expected;
    };
    require(exact(), "Current text did not become available before close");
    { std::ofstream ready(directory / "ready.json"); ready << "{\"inputBytes\":" << source.size() << "}\n"; }
    const auto request_until = g_get_monotonic_time() + 15 * G_TIME_SPAN_SECOND;
    while (!std::filesystem::exists(directory / "close-request") && g_get_monotonic_time() < request_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    require(std::filesystem::exists(directory / "close-request"), "No external close request during logical work");
    auto *failure = gtk_test_accessible_check_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, TRUE);
    const bool pending = failure == nullptr; g_free(failure);
    require(pending, "Logical analysis completed before the close request");
    check_text(editor, source);
    const auto before_close = editor_source_selection(editor).value();
    require(selection.anchor == before_close.anchor && selection.caret == before_close.caret, "Text preparation moved selection");
    capture_ready_frame(window, GTK_WIDGET(view), directory / "before-close.png");
    GWeakRef root_weak, view_weak; g_weak_ref_init(&root_weak, G_OBJECT(editor)); g_weak_ref_init(&view_weak, G_OBJECT(view));
    const auto alive = [](GWeakRef &weak) { auto *value = g_weak_ref_get(&weak); if (value) g_object_unref(value); return value != nullptr; };
    const auto requested = g_get_monotonic_time(); gtk_window_set_child(window, nullptr);
    const auto close_until = g_get_monotonic_time() + 500 * G_TIME_SPAN_MILLISECOND;
    while ((alive(root_weak) || alive(view_weak)) && g_get_monotonic_time() < close_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    const auto closed = g_get_monotonic_time(); const bool released = !alive(root_weak) && !alive(view_weak);
    g_weak_ref_clear(&root_weak); g_weak_ref_clear(&view_weak);
    require(released && exact(), "Logical work retained a native widget or invalidated held text");
    g_printerr("LOGICAL_CLOSE closed_us=%" G_GINT64_FORMAT " request_us=%" G_GINT64_FORMAT "\n", closed, requested);
    const auto release_until = g_get_monotonic_time() + 15 * G_TIME_SPAN_SECOND;
    while (!std::filesystem::exists(directory / "release-observed") && g_get_monotonic_time() < release_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    require(std::filesystem::exists(directory / "release-observed") && exact(), "No audited logical-task release or held text changed");
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
    g_key_file_set_uint64(receipt.get(), "input", "bytes", source.size());
    char *hash = g_compute_checksum_for_data(G_CHECKSUM_SHA256, reinterpret_cast<const guchar *>(source.data()), source.size());
    g_key_file_set_string(receipt.get(), "input", "sha256", hash); g_free(hash);
    g_key_file_set_int64(receipt.get(), "run", "closeRequestedUs", requested);
    g_key_file_set_int64(receipt.get(), "run", "nativeReleasedUs", closed);
    g_key_file_set_boolean(receipt.get(), "result", "nativeRootsReleased", TRUE);
    g_key_file_set_boolean(receipt.get(), "result", "retainedTextAfterTaskRelease", TRUE);
    require(g_key_file_save_to_file(receipt.get(), (directory / "close.ini").c_str(), nullptr), "Could not retain logical-close result");
#else
    throw std::runtime_error("Logical-close replay needs GTK 4.22");
#endif
}

void check_accessible_attributes(GtkWindow *window, const std::filesystem::path &directory) {
#if GTK_CHECK_VERSION(4, 22, 0)
    std::string source = "head\r\n";
    for (int row = 0; row < 1200; ++row) source += "row café 🐝 e\u0301 0123456789 ";
    const PointerText fixture(source);
    const auto length = size_t(g_utf8_strlen(fixture.display.c_str(), fixture.display.size()));
    std::vector<std::string> stock_defaults;
    std::vector<std::vector<std::string>> stock_runs;
    bool passed = true;
    for (bool embedded : {false, true}) {
        auto *editor = embedded ? mount(window, source) : nullptr;
        auto *view = editor ? editor_text_view(editor) : mount_stock_view(window, fixture.display, GTK_WRAP_WORD_CHAR);
        if (editor) editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
        await_document_coordinates(editor);
        auto *accessible = GTK_ACCESSIBLE_TEXT(view); auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
        require(api->get_attributes && api->get_default_attributes, "Native attribute interface is incomplete");
        if (editor) require(editor_reveal(editor, fixture.native_source.back()), "Could not mount attribute tail");
        else require(api->set_caret_position(accessible, length), "Stock attribute tail was refused");
        auto until = g_get_monotonic_time() + 300 * G_TIME_SPAN_MILLISECOND;
        do { settle_viewport(); } while (g_get_monotonic_time() < until);
        auto *buffer = gtk_text_view_get_buffer(view); const auto count = gtk_text_buffer_get_char_count(buffer);
        require(count >= 24, "Attribute fixture is not mounted");
        GtkTextIter first, last;
        gtk_text_buffer_get_iter_at_offset(buffer, &first, count - 24);
        gtk_text_buffer_get_iter_at_offset(buffer, &last, count - 4);
        auto *bold = gtk_text_buffer_create_tag(buffer, nullptr, "weight", PANGO_WEIGHT_BOLD, nullptr);
        gtk_text_buffer_apply_tag(buffer, bold, &first, &last);
        until = g_get_monotonic_time() + 100 * G_TIME_SPAN_MILLISECOND;
        do { settle_viewport(); } while (g_get_monotonic_time() < until);
        const auto stem = std::string(embedded ? "embedded" : "stock");
        capture_ready_frame(window, GTK_WIDGET(view), directory / (stem + ".png"));
        auto *h = gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)), *v = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
        const auto x = gtk_adjustment_get_value(h), y = gtk_adjustment_get_value(v);
        const auto before = editor ? editor_source_selection(editor).value() : SourceSelection{length, length};
        std::ofstream out(directory / (stem + "-attributes.txt"));
        char **names = nullptr, **values = nullptr;
        api->get_default_attributes(accessible, &names, &values);
        std::vector<std::string> defaults;
        for (size_t i = 0; names && names[i]; ++i) { require(values && values[i], "Attribute defaults are unpaired"); defaults.push_back(std::string(names[i]) + "=" + values[i]); }
        g_strfreev(names); g_strfreev(values); std::sort(defaults.begin(), defaults.end());
        if (!embedded) stock_defaults = defaults;
        passed = defaults == stock_defaults && passed;
        for (const auto &line : defaults) out << "default " << line << '\n';
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> contents(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
        require(bool(contents), "Attribute interface returned no contents");
        gsize bytes = 0; const auto *text = static_cast<const char *>(g_bytes_get_data(contents.get(), &bytes));
        if (bytes && text[bytes - 1] == '\0') --bytes;
        const auto advertised = size_t(g_utf8_strlen(text, bytes));
        size_t index = 0;
        for (unsigned int at : {0u, 4u, 5u, unsigned(length - 18), unsigned(length - 10), unsigned(length)}) {
            gsize count = 0; GtkAccessibleTextRange *ranges = nullptr; names = nullptr; values = nullptr;
            const bool queried = at <= advertised;
            const bool has = queried && api->get_attributes(accessible, at, &count, &ranges, &names, &values);
            std::vector<std::string> runs;
            for (size_t i = 0; i < count; ++i) {
                require(ranges && names && names[i] && values && values[i], "Attribute run arrays are unpaired");
                runs.push_back(std::string(names[i]) + "=" + values[i] + "@" + std::to_string(ranges[i].start) + "+" + std::to_string(ranges[i].length));
            }
            g_free(ranges); g_strfreev(names); g_strfreev(values); std::sort(runs.begin(), runs.end());
            require(has == !runs.empty(), "Attribute flag and payload disagree");
            if (!embedded) { if (at == length - 18 || at == length - 10) require(!runs.empty(), "Stock styled run was not observed"); stock_runs.push_back(runs); }
            const bool matches = queried && runs == stock_runs.at(index++); passed = matches && passed;
            out << "offset=" << at << " queried=" << queried << " matches=" << matches << '\n';
            for (const auto &line : runs) out << "run " << line << '\n';
        }
        settle_viewport();
        const auto after = editor ? editor_source_selection(editor).value() : SourceSelection{api->get_caret_position(accessible), api->get_caret_position(accessible)};
        const bool preserved = before.anchor == after.anchor && before.caret == after.caret
            && std::abs(gtk_adjustment_get_value(h) - x) < 0.001 && std::abs(gtk_adjustment_get_value(v) - y) < 0.001;
        out << "readingPreserved=" << preserved << '\n'; require(bool(out), "Could not retain attribute receipt");
        passed = preserved && passed; if (editor) check_text(editor, source);
    }
    require(passed, "GTK default or source attribute runs differ from stock");
#else
    throw std::runtime_error("Attribute replay requires GTK 4.22");
#endif
}

void check_accessible_window(GtkWindow *window, const std::filesystem::path &directory, bool multiple_paragraphs = false, bool alignment_only = false) {
#if GTK_CHECK_VERSION(4, 22, 0)
    require(gtk_check_version(4, 22, 0) == nullptr, "Accessible window replay needs GTK 4.22 or newer");
    std::string source;
    for (int row = 0; row < 1200; ++row) {
        source += multiple_paragraphs ? "row café 🐝 e\u0301 אבג 日本語 0123456789 " : "row café 🐝 e\u0301 0123456789 ";
        if (multiple_paragraphs && row % 7 == 6) source += "\r\n";
    }
    const PointerText fixture(source);
    const auto expected_caret = size_t(g_utf8_strlen(fixture.display.c_str(), fixture.display.size()));
    bool passed = true;
    std::string stock_word;
    unsigned int stock_word_start = 0, stock_word_end = 0;
    GdkRectangle stock_tail{};
    std::vector<std::pair<bool, unsigned int>> stock_hits;
    std::vector<std::pair<bool, graphene_rect_t>> stock_bounds;
    for (bool embedded : {false, true}) {
        auto *editor = embedded ? mount(window, source) : nullptr;
        auto *view = editor ? editor_text_view(editor) : mount_stock_view(window, fixture.display, GTK_WRAP_WORD_CHAR);
        if (editor) editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
        await_document_coordinates(editor);
        require(GTK_IS_ACCESSIBLE_TEXT(view), "Window replay has no native accessible text");
        auto *accessible = GTK_ACCESSIBLE_TEXT(view); auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
        require(api->get_contents && api->get_contents_at && api->get_caret_position && api->set_caret_position,
            "Window accessibility API is incomplete");
        if (editor) require(editor_reveal(editor, fixture.native_source.back()), "Could not reveal accessible source tail");
        else require(api->set_caret_position(accessible, expected_caret), "Stock accessible tail was refused");
        const auto deadline = g_get_monotonic_time() + 300 * G_TIME_SPAN_MILLISECOND;
        do { settle_viewport(); } while (g_get_monotonic_time() < deadline);
        if (editor) require(editor_reveal(editor, fixture.native_source.back()), "Could not repeat geometry tail reveal");
        else { GtkTextIter tail; gtk_text_buffer_get_end_iter(gtk_text_view_get_buffer(view), &tail);
            gtk_text_view_scroll_to_iter(view, &tail, 0, TRUE, 0, 1); }
        const auto geometry_deadline = g_get_monotonic_time() + 300 * G_TIME_SPAN_MILLISECOND;
        do { settle_viewport(); } while (g_get_monotonic_time() < geometry_deadline);
        const auto stem = std::string(embedded ? "embedded" : "stock");
        capture_ready_frame(window, GTK_WIDGET(view), directory / (stem + ".png"));
        if (alignment_only) {
            GtkTextIter tail;
            auto *native_buffer = gtk_text_view_get_buffer(view);
            const auto local = gtk_text_buffer_get_char_count(native_buffer) - 10;
            require(local >= 0, "Tail alignment fixture was not mounted");
            gtk_text_buffer_get_iter_at_offset(native_buffer, &tail, local);
            GdkRectangle rect; gtk_text_view_get_iter_location(view, &tail, &rect);
            gtk_text_view_buffer_to_window_coords(view, GTK_TEXT_WINDOW_WIDGET, rect.x, rect.y, &rect.x, &rect.y);
            if (!embedded) stock_tail = rect;
            const auto expected_source = fixture.native_source.at(expected_caret - 10);
            const auto actual_source = editor ? editor_source_offset(editor, local) : std::optional<size_t>{expected_source};
            const bool source_matches = actual_source && *actual_source == expected_source;
            const bool matches = rect.x == stock_tail.x && rect.y == stock_tail.y
                && rect.width == stock_tail.width && rect.height == stock_tail.height;
            const bool visible = rect.y >= 0 && rect.y + rect.height <= gtk_widget_get_height(GTK_WIDGET(view));
            std::ofstream receipt(directory / (stem + "-tail.txt"));
            receipt << "xywh=" << rect.x << ',' << rect.y << ',' << rect.width << ',' << rect.height
                << "\nexpected=" << stock_tail.x << ',' << stock_tail.y << ',' << stock_tail.width << ',' << stock_tail.height
                << "\nsourceMatches=" << source_matches << "\nvisible=" << visible << "\nmatches=" << matches << '\n';
            require(bool(receipt), "Could not retain native tail alignment receipt");
            if (editor) {
                check_text(editor, source);
                const auto selection = editor_source_selection(editor).value();
                require(selection.anchor == fixture.native_source.back() && selection.caret == fixture.native_source.back(),
                    "Tail alignment moved source selection");
            }
            passed = matches && source_matches && visible && passed;
            continue;
        }
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> bytes(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
        require(bool(bytes), "Window accessibility returned no contents");
        gsize count = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(bytes.get(), &count));
        if (count && data[count - 1] == '\0') --count;
        const std::string actual(data, count);
        const auto before_geometry = editor ? editor_source_selection(editor).value() : SourceSelection{expected_caret, expected_caret};
        auto *geometry_h = gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view));
        auto *geometry_v = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
        const auto geometry_x = gtk_adjustment_get_value(geometry_h), geometry_y = gtk_adjustment_get_value(geometry_v);
        size_t hit_index = 0, bounds_index = 0;
        const auto advertised = size_t(g_utf8_strlen(actual.c_str(), actual.size()));
        std::ofstream geometry(directory / (stem + "-geometry.txt"));
        std::vector<unsigned int> ranges{0, unsigned(expected_caret / 2), unsigned(expected_caret - 10)};
        for (float y : {32.f, 96.f, 160.f}) for (float x : {32.f, 180.f, 340.f}) {
            const graphene_point_t point{x, y}; unsigned int offset = G_MAXUINT;
            const bool ok = api->get_offset(accessible, &point, &offset);
            if (!embedded) stock_hits.push_back({ok, offset});
            const auto expected = stock_hits.at(hit_index++);
            const bool match = ok == expected.first && (!ok || offset == expected.second);
            geometry << "hit " << x << ' ' << y << " ok=" << ok << " offset=" << offset << " matches=" << match << '\n';
            passed = match && passed;
            if (expected.first && expected.second < expected_caret) ranges.push_back(expected.second);
        }
        for (auto offset : ranges) {
            graphene_rect_t rect{};
            const bool queried = offset + 1 <= advertised;
            const bool ok = queried && api->get_extents(accessible, offset, offset + 1, &rect);
            if (!embedded) stock_bounds.push_back({ok, rect});
            const auto expected = stock_bounds.at(bounds_index++);
            const auto &r = expected.second;
            const bool match = queried && ok && expected.first
                && std::abs(rect.origin.x - r.origin.x) < 0.001
                && std::abs(rect.origin.y - r.origin.y) < 0.001
                && std::abs(rect.size.width - r.size.width) < 0.001
                && std::abs(rect.size.height - r.size.height) < 0.001;
            geometry << "bounds " << offset << " ok=" << ok << " queried=" << queried << " xywh="
                << rect.origin.x << ',' << rect.origin.y << ',' << rect.size.width << ',' << rect.size.height
                << " expected=" << r.origin.x << ',' << r.origin.y << ',' << r.size.width << ',' << r.size.height
                << " matches=" << match << '\n';
            passed = match && passed;
        }
        settle_viewport();
        const auto after_geometry = editor ? editor_source_selection(editor).value() : SourceSelection{api->get_caret_position(accessible), api->get_caret_position(accessible)};
        const bool preserved = before_geometry.anchor == after_geometry.anchor && before_geometry.caret == after_geometry.caret
            && std::abs(gtk_adjustment_get_value(geometry_h) - geometry_x) < 0.001
            && std::abs(gtk_adjustment_get_value(geometry_v) - geometry_y) < 0.001;
        geometry << "readingPreserved=" << preserved << '\n';
        passed = preserved && passed;
        if (editor) check_text(editor, source);
        const auto caret = api->get_caret_position(accessible);
        const auto word_probe = static_cast<unsigned int>(expected_caret - 10);
        unsigned int word_start = 0, word_end = 0;
        const bool word_queried = word_probe <= size_t(g_utf8_strlen(actual.c_str(), actual.size()));
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> word_bytes(word_queried
            ? api->get_contents_at(accessible, word_probe, GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD, &word_start, &word_end) : nullptr, g_bytes_unref);
        require(!word_queried || bool(word_bytes), "Window accessibility returned no word contents");
        gsize word_size = 0;
        const auto *word_data = word_bytes ? static_cast<const char *>(g_bytes_get_data(word_bytes.get(), &word_size)) : nullptr;
        if (word_size && word_data[word_size - 1] == '\0') --word_size;
        const std::string word = word_size ? std::string(word_data, word_size) : std::string{};
        if (!embedded) {
            require(word_start <= word_probe && word_end > word_probe && word_end <= expected_caret,
                "Stock accessible word does not contain its requested document offset");
            stock_word = word; stock_word_start = word_start; stock_word_end = word_end;
        }
        const bool word_matches = word_queried && word == stock_word && word_start == stock_word_start && word_end == stock_word_end;
        std::ofstream(directory / (stem + "-word.txt"), std::ios::binary) << word;
        const auto head = editor ? editor_source_offset(editor, 0).value() : 0;
        int prefix = 0;
        while (editor && prefix < gtk_text_buffer_get_char_count(gtk_text_view_get_buffer(view))
            && editor_source_offset(editor, prefix + 1).value() == head) ++prefix;
        std::ofstream(directory / (stem + "-actual.txt"), std::ios::binary) << actual;
        std::ofstream(directory / (stem + "-expected.txt"), std::ios::binary) << fixture.display;
        const bool accepted = api->set_caret_position(accessible, 0); settle_viewport();
        const auto selected = editor ? editor_source_selection(editor) : std::optional<SourceSelection>{SourceSelection{api->get_caret_position(accessible), api->get_caret_position(accessible)}};
        require(bool(selected), "Window source selection remained busy");
        if (editor) check_text(editor, source);
        const bool contents_match = actual == fixture.display;
        const bool caret_matches = caret == expected_caret;
        const bool head_matches = accepted && selected->anchor == 0 && selected->caret == 0;
        std::ofstream receipt(directory / (stem + ".ini"));
        receipt << "expectedScalars=" << expected_caret << "\nactualScalars=" << g_utf8_strlen(actual.c_str(), actual.size())
                << "\nsourceHead=" << head << "\ncontextScalars=" << prefix << "\naccessibleCaret=" << caret
                << "\ncontentsMatch=" << contents_match << "\ncaretMatches=" << caret_matches
                << "\nheadAccepted=" << accepted << "\nheadSourceAnchor=" << selected->anchor << "\nheadSourceCaret=" << selected->caret
                << "\nheadMatches=" << head_matches << "\nwordProbe=" << word_probe
                << "\nwordQueried=" << word_queried << "\nwordStart=" << word_start << "\nwordEnd=" << word_end << "\nwordMatches=" << word_matches << '\n';
        require(bool(receipt), "Could not retain accessible window receipt");
        passed = contents_match && caret_matches && head_matches && word_matches && passed;
    }
    require(passed, alignment_only ? "GTK source EOF alignment differs from stock"
        : "GTK accessible window does not expose whole source text, word ranges, geometry and source-coordinate caret actions");
#else
    throw std::runtime_error("Accessible window replay requires GTK 4.22 headers and runtime");
#endif
}

void check_accessible_text(GtkWindow *window, const std::filesystem::path &directory) {
#if GTK_CHECK_VERSION(4, 22, 0)
    require(gtk_check_version(4, 22, 0) == nullptr, "GTK accessible selection replay needs runtime 4.22 or newer");
    const std::string source = "one café 🐝 e\u0301 אבג\r\nsecond\r\n";
    const std::string display = "one café 🐝 e\u0301 אבג\nsecond\n";
    struct State {
        std::string text;
        unsigned caret;
        std::vector<std::pair<size_t, size_t>> selections;
        bool operator==(const State &) const = default;
    };
    const auto replay = [&](GtkTextView *view, GtkWidget *editor, const char *profile) {
        require(GTK_IS_ACCESSIBLE_TEXT(view), "GTK view does not expose accessible text");
        auto *accessible = GTK_ACCESSIBLE_TEXT(view);
        auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
        require(api->get_contents && api->get_selection && api->get_caret_position
                && api->set_caret_position && api->set_selection, "GTK accessible text has incomplete query or selection support");
        std::vector<State> states;
        const auto capture = [&] {
            settle_viewport();
            await_document_coordinates(editor);
            const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> bytes(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
            require(bool(bytes), "GTK accessibility returned no text");
            gsize count = 0;
            const auto *text = static_cast<const char *>(g_bytes_get_data(bytes.get(), &count));
            // GTK may include one trailing terminator in its byte container.
            if (count && text[count - 1] == '\0') --count;
            State state{std::string(text, count), api->get_caret_position(accessible), {}};
            GtkAccessibleTextRange *ranges = nullptr;
            gsize n = 0;
            const auto selected = api->get_selection(accessible, &n, &ranges);
            require(selected == (n > 0), "GTK accessibility selection presence disagrees with its ranges");
            for (gsize i = 0; i < n; ++i) state.selections.emplace_back(ranges[i].start, ranges[i].length);
            g_free(ranges);
            const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
            g_key_file_set_string(receipt.get(), "accessible", "text", state.text.c_str());
            g_key_file_set_int64(receipt.get(), "accessible", "caretScalars", state.caret);
            g_key_file_set_int64(receipt.get(), "accessible", "rangeCount", state.selections.size());
            for (size_t i = 0; i < state.selections.size(); ++i) {
                const auto key = "range" + std::to_string(i);
                g_key_file_set_string(receipt.get(), "accessible", key.c_str(),
                    (std::to_string(state.selections[i].first) + ":" + std::to_string(state.selections[i].second)).c_str());
            }
            const auto stem = std::string(profile) + "-" + std::to_string(states.size() + 1);
            require(g_key_file_save_to_file(receipt.get(), (directory / (stem + ".ini")).c_str(), nullptr),
                    "Could not retain GTK accessibility state");
            capture_text_view(window, view, directory / (stem + ".png"));
            states.push_back(std::move(state));
        };
        require(api->set_caret_position(accessible, 0), "GTK accessibility refused the known source head before coordinate readiness");
        await_document_coordinates(editor);
        require(api->set_caret_position(accessible, 0), "GTK accessibility refused the source head");
        capture();
        GtkAccessibleTextRange selection{4, 6};
        require(api->set_selection(accessible, 0, &selection), "GTK accessibility refused a Unicode selection");
        capture();
        require(states.back().selections == std::vector<std::pair<size_t, size_t>>{{4, 6}},
                "GTK accessibility did not retain the requested range");
        g_signal_emit_by_name(view, "backspace");
        g_signal_emit_by_name(view, "insert-at-cursor", "X");
        capture();
        const auto from = g_utf8_offset_to_pointer(source.c_str(), 4) - source.c_str();
        const auto to = g_utf8_offset_to_pointer(source.c_str(), 10) - source.c_str();
        auto replaced = source;
        replaced.replace(from, to - from, "X");
        if (editor) check_text(editor, replaced);
        const auto end = static_cast<unsigned>(g_utf8_strlen(states.back().text.c_str(), -1));
        require(api->set_caret_position(accessible, end), "GTK accessibility refused the source tail");
        g_signal_emit_by_name(view, "insert-at-cursor", "!");
        capture();
        if (editor) check_text(editor, replaced + "!");
        return states;
    };
    auto *stock = GTK_TEXT_VIEW(gtk_text_view_new());
    gtk_text_view_set_monospace(stock, TRUE);
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(stock), display.data(), display.size());
    mount_widget(window, GTK_WIDGET(stock));
    const auto baseline = replay(stock, nullptr, "stock");
    auto *editor = mount(window, source);
    const auto embedded = replay(editor_text_view(editor), editor, "rust");
    require(baseline == embedded, "GTK accessible text, caret or selection differs from the stock control");
    const std::string wide_source = "one café 🐝 " + std::string(180, 'w') + "\r\nsecond\r\n";
    for (const auto horizontal : {0.0, 80.0, -1.0}) {
        const bool edge = horizontal < 0;
        auto *history = mount(window, wide_source);
        auto *view = editor_text_view(history);
        auto *accessible = GTK_ACCESSIBLE_TEXT(view);
        auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
        const unsigned caret = edge ? 180 : horizontal == 0 ? 4 : 20;
        await_document_coordinates(history);
        require(api->set_caret_position(accessible, caret), "Could not place accessible history caret");
        settle_viewport();
        auto *adjustment = gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view));
        if (edge) gtk_text_view_scroll_mark_onscreen(view, gtk_text_buffer_get_insert(gtk_text_view_get_buffer(view)));
        else gtk_adjustment_set_value(adjustment, horizontal);
        settle_viewport();
        require(edge || std::abs(gtk_adjustment_get_value(adjustment) - horizontal) < .5,
                "Could not establish the horizontal history viewport");
        const auto require_visible_caret = [&] {
            GtkTextIter insert;
            GdkRectangle cursor, visible;
            gtk_text_buffer_get_iter_at_mark(gtk_text_view_get_buffer(view), &insert,
                                            gtk_text_buffer_get_insert(gtk_text_view_get_buffer(view)));
            gtk_text_view_get_cursor_locations(view, &insert, &cursor, nullptr);
            gtk_text_view_get_visible_rect(view, &visible);
            require(cursor.x >= visible.x && cursor.x < visible.x + visible.width
                    && cursor.y >= visible.y && cursor.y < visible.y + visible.height,
                    "GTK history left its previously visible caret outside the viewport");
        };
        require_visible_caret();
        auto edited = wide_source;
        edited.insert(g_utf8_offset_to_pointer(wide_source.c_str(), caret) - wide_source.c_str(), "z");
        g_signal_emit_by_name(view, "insert-at-cursor", "z");
        if (edge) gtk_text_view_scroll_mark_onscreen(view, gtk_text_buffer_get_insert(gtk_text_view_get_buffer(view)));
        settle_viewport();
        check_text(history, edited);
        require_visible_caret();
        for (const auto backward : {true, false, true}) {
            require(gtk_widget_activate_action(GTK_WIDGET(view), backward ? "text.undo" : "text.redo", nullptr),
                    "Could not invoke accessible history action");
            settle_viewport();
            check_text(history, backward ? wide_source : edited);
            require(edge || std::abs(gtk_adjustment_get_value(adjustment) - horizontal) < .5,
                    "GTK history moved the horizontal reading position");
            require_visible_caret();
        }
        capture_text_view(window, view, directory / (edge ? "history-edge.png" : horizontal == 0 ? "history-origin.png" : "history-panned.png"));
    }
    std::cout << "Matched four GTK accessible-text states, Unicode range setters and source-mapped edits against GtkTextView\n";
#else
    throw std::runtime_error("This accessible selection replay requires GTK 4.22 headers and runtime");
#endif
}

// A prototype must implement the explicit worker barrier; a missing worker fails.
void check_accessible_index_lifecycle(GtkWindow *window, const std::filesystem::path &directory,
                                      std::string_view scenario) {
    require(scenario == "current" || scenario == "stale" || scenario == "closed" || scenario == "detached", "Unknown index lifecycle scenario");
    require(std::filesystem::create_directory(directory), "Supply a new lifecycle directory");
    const auto barrier = std::filesystem::absolute(directory).string();
    g_setenv("HICKORY_A11Y_INDEX_BARRIER", barrier.c_str(), TRUE);
    const auto wait = [&](auto predicate, const char *message) {
        const auto deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
        while (!predicate() && g_get_monotonic_time() < deadline) {
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
        }
        require(predicate(), message);
    };
    std::string original = "head\r\n🐝e\u0301 body\r\n";
    for (int row = 0; row < 80; ++row) original += "row " + std::to_string(row) + "\r\n";
    auto *editor = mount(window, original);
    auto *view = editor_text_view(editor);
    struct ObservedView {
        GWeakRef value;
        explicit ObservedView(GtkTextView *view) { g_weak_ref_init(&value, view); }
        ~ObservedView() { g_weak_ref_clear(&value); }
    } weak(view);
    require(editor_reveal(editor, 0), "Could not position lifecycle insertion");
    g_signal_emit_by_name(view, "insert-at-cursor", "x");
    wait([&] { return std::filesystem::exists(directory / "started"); }, "Index worker did not reach its barrier");
    std::string expected = "x" + original;
    if (scenario == "stale") {
        g_signal_emit_by_name(view, "insert-at-cursor", "y");
        expected = "xy" + original;
    }
    check_text(editor, expected);
    { std::ofstream source(directory / "source-checked.md", std::ios::binary); source.write(expected.data(), expected.size()); require(bool(source), "Could not save checked source"); }
    settle_viewport();
    auto *horizontal = gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view));
    auto *vertical = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
    gtk_adjustment_set_value(vertical, 80);
    settle_viewport();
    capture_ready_frame(window, GTK_WIDGET(view), directory / "before.png");
    const auto selected = editor_source_selection(editor).value();
    const auto x = gtk_adjustment_get_value(horizontal), y = gtk_adjustment_get_value(vertical);
    require(y >= 40, "Lifecycle replay did not establish an off-caret reading position");
    const bool closing = scenario == "closed" || scenario == "detached";
    std::unique_ptr<GtkTextView, decltype(&g_object_unref)> retained_view(
        scenario == "detached" ? GTK_TEXT_VIEW(g_object_ref(view)) : nullptr, g_object_unref);
    if (closing) {
        gtk_window_set_child(window, nullptr);
        if (scenario == "detached") {
            wait([&] { return !g_object_get_data(G_OBJECT(view), "hick-editor-gtk"); }, "Detached view retained its editor owner");
        } else wait([&] {
            auto *live = g_weak_ref_get(&weak.value);
            if (live) g_object_unref(live);
            return !live;
        }, "Closing the editor retained its native text view");
    }
    { std::ofstream release(directory / "release"); release << "continue\n"; require(bool(release), "Could not release index worker"); }
    wait([&] { return std::filesystem::exists(directory / "completed"); }, "Released index worker did not finish");
    std::ifstream completed(directory / "completed");
    std::string result; completed >> result;
    const auto wanted = scenario == "current" ? "accepted" : scenario == "stale" ? "stale" : scenario == "detached" ? "owner-gone" : "gone";
    bool source_preserved = true, selection_preserved = true, reading_preserved = true, attached_current = false, attached_present = false;
    if (!closing) {
        check_text(editor, expected);
        source_preserved = hick_editor_snapshot_equal_bytes(editor_snapshot(editor),
            reinterpret_cast<const uint8_t *>(expected.data()), expected.size());
        const auto after = editor_source_selection(editor).value();
        selection_preserved = selected.anchor == after.anchor && selected.caret == after.caret;
        reading_preserved = std::abs(gtk_adjustment_get_value(horizontal) - x) < 0.001
            && std::abs(gtk_adjustment_get_value(vertical) - y) < 0.001;
        const auto *attached = static_cast<HickEditorSnapshot *>(g_object_get_data(G_OBJECT(view), "hickory-a11y-index-source"));
        attached_present = attached;
        attached_current = attached && hick_editor_snapshot_matches(attached, editor_snapshot(editor));
        capture_ready_frame(window, GTK_WIDGET(view), directory / "after.png");
    }
    if (scenario == "detached") {
        retained_view.reset();
        wait([&] {
            auto *live = g_weak_ref_get(&weak.value);
            if (live) g_object_unref(live);
            return !live;
        }, "Releasing the detached native view did not expire its weak reference");
    }
    const bool passed = result == wanted && !std::filesystem::exists(directory / "expired")
        && source_preserved && selection_preserved && reading_preserved
        && (scenario != "current" || attached_current) && (scenario != "stale" || !attached_present);
    std::ofstream receipt(directory / "lifecycle.txt");
    receipt << "scenario=" << scenario << "\ncallback=" << result << "\nexpectedCallback=" << wanted
        << "\nattachedPresent=" << attached_present << "\nattachedCurrent=" << attached_current << "\nsourcePreserved=" << source_preserved
        << "\nselectionPreserved=" << selection_preserved << "\nreadingPreserved=" << reading_preserved
        << "\nanchorBefore=" << selected.anchor << "\ncaretBefore=" << selected.caret
        << "\nhorizontalBefore=" << x << "\nverticalBefore=" << y << "\npassed=" << passed << '\n';
    receipt.close();
    require(passed, "GTK accessibility index lifecycle admission failed");
}

</gtkhost:copy>

## Measure a painted GTK operation

The benchmark is separate from functional replay: read the exact input once,
mount without rich parsing, then time twenty seeks, insertions, source-row scrolls
and resizes. Wait for GTK's next `after-paint` and capture that viewport before
ending each sample. Resize first waits for the requested allocation: an old frame
notification can precede the asynchronous X11 size acknowledgement. Frame scheduling and the offscreen texture copy are included;
these are not physical input latency or Qt's synchronous paint timings. Keep raw
samples, nearest-rank summaries, the last viewport and process RSS in a fresh
artifact directory. RSS includes the fixture input, GTK, fonts and allocator.
A failed operation must not leave a success receipt. Byte equality after Undo and
resize plus a bounded native buffer are checked outside the timing interval.
Multiple source rows use the global row adjustment. For a single oversized
line, scroll the mounted native slice horizontally back to its left edge after a
source-tail seek; record that narrower scope explicitly. It does not establish
a global horizontal scrollbar for every source column.

## Observe service-driven GTK composition without synthesizing input

Mount a stock or embedded GtkTextView for the private IBus driver. Observe the
public preedit signal and native buffer insertions separately: buffer insertions
also occur during history/projection repair, so they are not labelled as IME
commit events. Source and selection queries use the real Rust snapshot; stock
scalar offsets are converted to UTF-16 for the shared capture protocol. Count
native display rows to prove wrapping without assuming soft wraps add source
newlines. File commands only select, snapshot or close; all edits arrive through
the server's native input path. Atomic state files keep polling readers honest.

The independent lifecycle safety case emits native context signals explicitly;
it is not real-service evidence. It checks preparation privacy, a permission
change before commit, end-before-commit ordering, one history action, cancellation
without a new source revision, ambiguous-map refusal and disposal with an idle
cancel outstanding. The service replay below remains the proof of actual IBus
transport and rendering.

The oversized IME profiles put the same selected word after 60,000 UTF-16 units
of Greek/emoji text: GTK's native scalar index there is only 45,000. This tests
source-coordinate mapping as well as a bounded native window. During real
preedit, request column 90000 and resize the existing window. The Rust source selection and composing native buffer must remain in place
until cancellation or commit; then the deferred pan must take effect. Numbered
tail blocks let the driver locate the actual mounted text in source coordinates,
rather than trusting a scrollbar thumb which moved before the display did. The
receipt also reports GTK's visible native offset, so the requested source column
must be at the painted reading edge, not merely present in the buffer. Keep the stock control as a comparison,
and require source commit/Undo/Redo to preserve every surrounding Unicode byte.

The same external snapshot client supports native-key history probes. Retain the
strong caret rectangle and visible rectangle in GTK buffer pixels: a newline's
AT-SPI character extent can describe the next row rather than the insertion
caret at the preceding row's end. Source correctness alone cannot show that a
restored caret remains visible at a horizontal reading edge.

The `stock-wide-wrapped` and `rust-wide-wrapped` service profiles retain the
oversized Greek/emoji source and distant UTF-16 selection, but use native word
wrapping. Put the stock view inside a native scroller so its natural long-line
height cannot request an oversized X11 window. Record the source head and
leading source-collapsed context scalar count while those mappings are available;
use JSON null during composition when the authoritative mapping API refuses a
busy query. Diagnostic polling must respect the same busy checks as editing.
A separate resize command exercises allocation without the horizontal pan that
belongs to the unwrapped profile. The driver owns private X11 and IBus services
and sends real server keys; direct preedit signals remain separate evidence.

`--capture-readiness-only` starts with a hidden native view, schedules its reveal
through GTK's main loop and requires a real frame after more than one attempt.
Keeping it hidden must instead fail within the deadline and produce no PNG.
The source text must survive either wait. This checks the readiness boundary
without making a transient absence into a successful empty capture.

<gtkhost:copy id="editor-gtk-service-ime">
void check_capture_readiness(GtkWindow *window, const std::filesystem::path &directory) {
    auto *view = mount_stock_view(window, "capture readiness café 🐝\n", GTK_WRAP_WORD_CHAR);
    gtk_widget_set_visible(GTK_WIDGET(view), FALSE); settle_viewport();
    g_idle_add(+[](gpointer data) -> gboolean {
        gtk_widget_set_visible(GTK_WIDGET(data), TRUE); return G_SOURCE_REMOVE;
    }, view);
    const auto [wait, attempts] = capture_ready_frame(window, GTK_WIDGET(view), directory / "ready.png");
    require(attempts > 1, "Capture readiness did not exercise a pending native frame");
    GtkTextIter first, last; auto *buffer = gtk_text_view_get_buffer(view);
    gtk_text_buffer_get_bounds(buffer, &first, &last);
    const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_buffer_get_text(buffer, &first, &last, TRUE), g_free);
    require(text && std::string_view(text.get()) == "capture readiness café 🐝\n", "Waiting for capture changed native text");
    gtk_widget_set_visible(GTK_WIDGET(view), FALSE); settle_viewport();
    bool refused = false;
    const auto began = g_get_monotonic_time();
    try { capture_ready_frame(window, GTK_WIDGET(view), directory / "unavailable.png"); }
    catch (const std::runtime_error &error) { refused = std::string_view(error.what()) == "GTK frame remained unavailable for 500 ms"; }
    const auto elapsed = g_get_monotonic_time() - began;
    require(refused && elapsed >= 500 * G_TIME_SPAN_MILLISECOND && elapsed < 2 * G_TIME_SPAN_SECOND
        && !std::filesystem::exists(directory / "unavailable.png"), "Unavailable capture did not fail within its bound");
    std::ofstream receipt(directory / "readiness.ini");
    receipt << "readyAttempts=" << attempts << "\nreadyWaitUs=" << wait << "\nunavailableWaitUs=" << elapsed << "\nrefused=1\n";
}

void check_ime_lifecycle(GtkWindow* window) {
    const std::string source = "one café 🐝\r\nlast";
    const auto context_for = [](GtkTextView* view) {
        GtkIMContext* context = nullptr;
        const std::unique_ptr<GListModel, decltype(&g_object_unref)> controllers(gtk_widget_observe_controllers(GTK_WIDGET(view)), g_object_unref);
        for (guint i = 0; i < g_list_model_get_n_items(controllers.get()); ++i) {
            const std::unique_ptr<GObject, decltype(&g_object_unref)> item(G_OBJECT(g_list_model_get_item(controllers.get(), i)), g_object_unref);
            if (GTK_IS_EVENT_CONTROLLER_KEY(item.get())) context = gtk_event_controller_key_get_im_context(GTK_EVENT_CONTROLLER_KEY(item.get()));
            if (context) break;
        }
        require(context, "GTK has no public native IM context");
        return context;
    };
    auto* editor = mount(window, source);
    auto* view = editor_text_view(editor);
    auto* buffer = native(editor);
    auto* context = context_for(view);
    const auto selected = [&] {
        const auto value = editor_source_selection(editor);
        return value && value->anchor == 4 && value->caret == 8;
    };
    unsigned composition_step = 0;
    const auto start = [&] {
        ++composition_step;
        // Finish the previous simulated history/PRIMARY gesture before selecting
        // again; an old server ownership-release notification can clear a newer
        // selection if both gestures are deliberately issued in one C++ stack.
        finish_native_gesture(GTK_WIDGET(view));
        GtkTextIter first, last;
        gtk_text_buffer_get_iter_at_offset(buffer, &first, 4);
        gtk_text_buffer_get_iter_at_offset(buffer, &last, 8);
        gtk_text_buffer_select_range(buffer, &last, &first);
        finish_native_gesture(GTK_WIDGET(view));
        if (!selected()) {
            const auto value = editor_source_selection(editor);
            throw std::runtime_error("Could not select GTK IME source at lifecycle step " + std::to_string(composition_step)
                + " (" + (value ? std::to_string(value->anchor) + ":" + std::to_string(value->caret) : "busy") + ")");
        }
        const auto before = editor_capture_source(editor);
        g_signal_emit_by_name(context, "preedit-start");
        // Exercise GTK's selection preparation, not a synthesized service event.
        gtk_text_buffer_delete_selection(buffer, TRUE, TRUE);
        require(hick_editor_snapshot_matches(before.get(), editor_snapshot(editor)) && selected(),
                "Native composition preparation published a source revision or lost selection");
        require(!editor_source_offset(editor, 0), "Private native draft exposed a stale source offset map");
        return before;
    };
    const auto readonly = start();
    gtk_text_view_set_editable(view, FALSE);
    g_signal_emit_by_name(context, "commit", "🐝");
    settle_viewport();
    require(hick_editor_snapshot_matches(readonly.get(), editor_snapshot(editor)),
            "A pending IME commit bypassed readonly");
    require(selected(), "A refused IME commit changed its source selection");
    gtk_text_view_set_editable(view, TRUE);
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    require(hick_editor_snapshot_matches(readonly.get(), editor_snapshot(editor)), "A refused IME commit added source history");
    require(editor_source_offset(editor, 0) == 0, "IME refusal did not restore source mapping");
    start();
    g_signal_emit_by_name(context, "preedit-end");
    g_signal_emit_by_name(context, "commit", "🐝");
    settle_viewport();
    check_text(editor, "one 🐝 🐝\r\nlast");
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    check_text(editor, source);
    require(selected(), "One IME Undo did not restore its selected source");
    gtk_widget_activate_action(GTK_WIDGET(view), "text.redo", nullptr);
    check_text(editor, "one 🐝 🐝\r\nlast");
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    start();
    g_signal_emit_by_name(context, "commit", "🐝");
    g_signal_emit_by_name(context, "commit", "!");
    settle_viewport();
    check_text(editor, "one 🐝! 🐝\r\nlast");
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    check_text(editor, source);
    const auto cancelled = start();
    g_signal_emit_by_name(context, "preedit-end");
    settle_viewport();
    require(hick_editor_snapshot_matches(cancelled.get(), editor_snapshot(editor)) && selected(),
            "IME cancellation changed source identity or selection");
    const auto retained = start();
    g_signal_emit_by_name(context, "preedit-end");
    gtk_window_set_child(window, nullptr);
    settle_viewport();
    require(hick_editor_snapshot_equal_bytes(retained.get(), reinterpret_cast<const uint8_t*>(source.data()), source.size()),
            "Destroying a pending composition damaged its retained source");
    std::cout << "Verified GTK IME readonly refusal, end-before-commit, single Undo/Redo, cancellation identity, busy mapping and pending-close lifetime\n";
}

std::string ime_json(std::string_view value) {
    std::string result = "\"";
    for (const unsigned char byte : value) {
        if (byte == '"' || byte == '\\') { result += '\\'; result += char(byte); }
        else if (byte < 32) { char escaped[7]; g_snprintf(escaped, sizeof escaped, "\\u%04x", unsigned(byte)); result += escaped; }
        else result += char(byte);
    }
    return result + '"';
}

#ifdef GDK_WINDOWING_X11
int service_ime_client(const std::string& profile, const std::filesystem::path& directory, const char* endpoint = nullptr, uint32_t actor = 0) {
    require(profile == "stock" || profile == "rust" || profile == "rust-prose" || profile == "rust-code" || profile == "stock-wide" || profile == "rust-wide" || profile == "stock-wide-wrapped" || profile == "rust-wide-wrapped" || profile == "stock-lines-wrapped" || profile == "rust-lines-wrapped", "Unknown GTK service IME profile");
    require(std::filesystem::create_directory(directory), "Use a fresh GTK service IME directory");
    require(gtk_init_check() && GDK_IS_X11_DISPLAY(gdk_display_get_default()), "Run GTK service IME on private X11");
    const bool stock_profile = profile.starts_with("stock");
    const bool wide = profile.find("-wide") != std::string::npos;
    const bool wrapped = profile.ends_with("-wrapped");
    require(!wide || !endpoint, "The wide service IME fixture is standalone");
    const std::string prose = "one café 🐝 with alpha, beta, gamma, delta, epsilon, zeta, eta, theta, iota, kappa, lambda.";
    std::string prefix;
    if (wide) for (int repeat = 0; repeat < 15000; ++repeat) prefix += "α🐝 ";
    if (profile.find("-lines") != std::string::npos)
        for (int row = 0; row < 1400; ++row) prefix += "row café 🐝 e\u0301 0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ\r\n";
    std::string suffix;
    if (wide) {
        for (int block = 0; suffix.size() < 60000; ++block) suffix += "block " + std::to_string(block) + " " + std::string(48, 'b') + " ";
        suffix.resize(60000);
    }
    const std::string source = prefix + prose + suffix + "\r\nsecond line\r\n";
    auto display = source;
    for (std::size_t at = 0; (at = display.find("\r\n", at)) != std::string::npos;) display.erase(at, 1);
    auto* window = GTK_WINDOW(gtk_window_new());
    gtk_window_set_default_size(window, 320, 216);
    gtk_window_set_title(window, ("Hickory GTK IME " + profile).c_str());
    require(!endpoint || !stock_profile, "A stock control cannot join a Hickory room");
    GtkWidget* editor = stock_profile ? nullptr
        : endpoint ? create_collaborative_editor(actor) : create_editor(source);
    require(stock_profile || editor, "Could not create GTK IME editor");
    auto* view = editor ? editor_text_view(editor) : GTK_TEXT_VIEW(gtk_text_view_new());
    auto* buffer = gtk_text_view_get_buffer(view);
    if (!editor) {
        gtk_text_buffer_set_text(buffer, display.data(), display.size());
        gtk_text_buffer_set_enable_undo(buffer, TRUE);
        gtk_text_view_set_monospace(view, TRUE);
    }
    if (wrapped && !editor) {
        auto *scroll = gtk_scrolled_window_new();
        gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), GTK_WIDGET(view));
        gtk_window_set_child(window, scroll);
    } else gtk_window_set_child(window, editor ? editor : GTK_WIDGET(view));
    if (profile == "rust-prose") editor_set_prose_wrap(editor, true);
    if (profile == "rust-code") editor_set_code_wrap(editor, true);
    if (wrapped) {
        if (editor) editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
        else gtk_text_view_set_wrap_mode(view, GTK_WRAP_WORD_CHAR);
    }
    gtk_window_present(window);
    gtk_widget_grab_focus(GTK_WIDGET(view));
    settle_viewport();
#ifdef HICK_EDITOR_GTK_ROOMS
    if (endpoint) {
        require(editor_join_room(editor, endpoint), "Could not join IME room");
        await_room(editor, editor);
        await_text(editor, source);
    }
#else
    require(!endpoint, "The IME room replay requires collaboration and rooms");
#endif
    struct State {
        GtkWindow* window; GtkTextView* view; GtkTextBuffer* buffer; GtkWidget* editor;
        std::filesystem::path directory; std::string profile, source;
        GMainLoop* loop; int serial = 0; std::string error;
        std::vector<std::string> events, keys, insertions;
        uint32_t actor = 0;
    } state{window, view, buffer, editor, directory, profile, source, g_main_loop_new(nullptr, FALSE)};
    state.actor = actor;
    const auto save = [](const std::filesystem::path& path, const std::string& text) {
        require(g_file_set_contents_full(path.c_str(), text.data(), text.size(), G_FILE_SET_CONTENTS_CONSISTENT, 0600, nullptr), "Could not save GTK service IME receipt");
    };
    g_signal_connect(view, "preedit-changed", G_CALLBACK(+[](GtkTextView*, const char* text, gpointer data) {
        auto& state = *static_cast<State*>(data);
        state.events.push_back("{\"preedit\":" + ime_json(text ? text : "") + ",\"commit\":\"\"}");
    }), &state);
    g_signal_connect(buffer, "insert-text", G_CALLBACK(+[](GtkTextBuffer*, GtkTextIter*, gchar* text, gint length, gpointer data) {
        static_cast<State*>(data)->insertions.push_back(ime_json(std::string_view(text, length)));
    }), &state);
    auto* keys = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(keys, GTK_PHASE_CAPTURE);
    g_signal_connect(keys, "key-pressed", G_CALLBACK(+[](GtkEventControllerKey* controller, guint key, guint, GdkModifierType, gpointer data) -> gboolean {
        auto* event = gtk_event_controller_get_current_event(GTK_EVENT_CONTROLLER(controller));
        static_cast<State*>(data)->keys.push_back("{\"key\":" + std::to_string(key) + ",\"serverEvent\":" + (event && gdk_event_get_surface(event) ? "true" : "false") + "}");
        return FALSE;
    }), &state);
    gtk_widget_add_controller(GTK_WIDGET(view), keys);
    auto* surface = gtk_native_get_surface(GTK_NATIVE(window));
    save(directory / "ready.json", "{\"window\":" + std::to_string(gdk_x11_surface_get_xid(surface)) + ",\"source\":" + ime_json(source)
        + ",\"selectionStart\":" + (wide ? "60004" : "4") + ",\"selectionEnd\":" + (wide ? "60008" : "8") + "}");
    const auto poll = g_timeout_add(10, +[](gpointer data) -> gboolean {
        auto& state = *static_cast<State*>(data);
        try {
            const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> command(g_key_file_new(), g_key_file_unref);
            if (!g_key_file_load_from_file(command.get(), (state.directory / "command.ini").c_str(), G_KEY_FILE_NONE, nullptr)) return G_SOURCE_CONTINUE;
            const auto serial = g_key_file_get_integer(command.get(), "command", "serial", nullptr);
            if (serial <= state.serial) return G_SOURCE_CONTINUE;
            state.serial = serial;
            const std::unique_ptr<gchar, decltype(&g_free)> action(g_key_file_get_string(command.get(), "command", "action", nullptr), g_free);
            if (action && std::string_view(action.get()) == "quit") { g_main_loop_quit(state.loop); return G_SOURCE_CONTINUE; }
            if (action && std::string_view(action.get()) == "select") {
                GtkTextIter first, last;
                const bool wide = state.profile.find("-wide") != std::string::npos;
                if (wide && state.editor) {
                    require(editor_reveal(state.editor, 60004), "Could not reveal the distant IME selection");
                    g_signal_emit_by_name(state.view, "move-cursor", GTK_MOVEMENT_LOGICAL_POSITIONS, 4, TRUE);
                } else {
                    gtk_text_buffer_get_iter_at_offset(state.buffer, &first, wide ? 45004 : 4);
                    gtk_text_buffer_get_iter_at_offset(state.buffer, &last, wide ? 45008 : 8);
                    gtk_text_buffer_select_range(state.buffer, &last, &first);
                    if (wide) gtk_text_view_scroll_to_mark(state.view, gtk_text_buffer_get_insert(state.buffer), 0, TRUE, .5, 0);
                }
            }
            if (action && std::string_view(action.get()) == "resize") gtk_window_set_default_size(state.window, 640, 280);
            if (action && std::string_view(action.get()) == "pan-resize") {
                if (state.editor) gtk_adjustment_set_value(editor_source_columns(state.editor), 90000);
                gtk_window_set_default_size(state.window, 640, 280);
            }
#ifdef HICK_EDITOR_GTK_ROOMS
            if (action && std::string_view(action.get()) == "peer-edit") {
                require(state.actor && editor_reveal(state.editor, 0), "Could not reveal peer prefix");
                g_signal_emit_by_name(state.view, "insert-at-cursor", "Peer ");
                finish_native_gesture(state.editor);
                require(editor_reveal(state.editor, hick_editor_utf16_length(editor_snapshot(state.editor)) - 2), "Could not reveal peer suffix");
                g_signal_emit_by_name(state.view, "insert-at-cursor", "!");
                finish_native_gesture(state.editor);
            }
            if (action && std::string_view(action.get()) == "offline") editor_suspend_room(state.editor);
            if (action && std::string_view(action.get()) == "online") editor_resume_room(state.editor);
#endif
            settle_viewport();
            const auto [capture_wait, capture_attempts] = capture_ready_frame(state.window, GTK_WIDGET(state.view),
                state.directory / ("frame-" + std::to_string(serial) + ".png"));
            GtkTextIter first, last, caret, anchor;
            gtk_text_buffer_get_bounds(state.buffer, &first, &last);
            const std::unique_ptr<gchar, decltype(&g_free)> text(gtk_text_buffer_get_text(state.buffer, &first, &last, TRUE), g_free);
            const auto utf16 = [](const char* text, glong length = -1) {
                glong units = 0; auto* value = g_utf8_to_utf16(text, length, nullptr, &units, nullptr); g_free(value); return std::size_t(units);
            };
            gtk_text_buffer_get_iter_at_mark(state.buffer, &caret, gtk_text_buffer_get_insert(state.buffer));
            gtk_text_buffer_get_iter_at_mark(state.buffer, &anchor, gtk_text_buffer_get_selection_bound(state.buffer));
            const auto offset = [&](const GtkTextIter& iterator) { return utf16(text.get(), g_utf8_offset_to_pointer(text.get(), gtk_text_iter_get_offset(&iterator)) - text.get()); };
            GdkRectangle visible;
            GtkTextIter visible_native;
            gtk_text_view_get_visible_rect(state.view, &visible);
            gtk_text_view_get_iter_at_location(state.view, &visible_native, visible.x, visible.y);
            GdkRectangle caret_rect;
            gtk_text_view_get_cursor_locations(state.view, &caret, &caret_rect, nullptr);
            GdkRectangle character_buffer, character_window;
            gtk_text_view_get_iter_location(state.view, &caret, &character_buffer);
            character_window = character_buffer;
            gtk_text_view_buffer_to_window_coords(state.view, GTK_TEXT_WINDOW_WIDGET,
                character_buffer.x, character_buffer.y, &character_window.x, &character_window.y);
            const graphene_point_t point{float(character_window.x), float(character_window.y)};
            graphene_point_t window_point;
            require(gtk_widget_compute_point(GTK_WIDGET(state.view), GTK_WIDGET(state.window), &point, &window_point),
                "Could not map native character bounds into the window");
            character_window.x = int(window_point.x); character_window.y = int(window_point.y);
            const bool character_visible = character_buffer.x >= visible.x && character_buffer.y >= visible.y
                && character_buffer.x + character_buffer.width <= visible.x + visible.width
                && character_buffer.y + character_buffer.height <= visible.y + visible.height;

            const auto rectangle_json = [](const GdkRectangle& value) {
                return "[" + std::to_string(value.x) + "," + std::to_string(value.y) + ","
                    + std::to_string(value.width) + "," + std::to_string(value.height) + "]";
            };
            auto selection = SourceSelection{offset(anchor), offset(caret)};
            auto source = std::string(text.get());
            if (state.editor) {
                const auto* snapshot = editor_snapshot(state.editor);
                HickEditorRange range;
                require(hick_editor_utf8_range(snapshot, 0, hick_editor_utf16_length(snapshot), &range) == HICK_EDITOR_OK, "Could not map GTK IME source");
                source.resize(range.end);
                require(hick_editor_read_utf8(snapshot, 0, range.end, reinterpret_cast<uint8_t*>(source.data()), source.size()) == HICK_EDITOR_OK, "Could not read GTK IME source");
                const auto selected = editor_source_selection(state.editor);
                require(selected.has_value(), "GTK IME source selection was unavailable"); selection = *selected;
            }
            int rows = 1; auto row = first;
            while (gtk_text_view_forward_display_line(state.view, &row) && !gtk_text_iter_is_end(&row)) ++rows;
            const auto array = [](const auto& values) { std::string result = "["; for (const auto& value : values) { if (result.size() > 1) result += ','; result += value; } return result + ']'; };
            std::string room = "null", peer = "null";
#ifdef HICK_EDITOR_GTK_ROOMS
            if (state.actor) {
                if (const auto status = editor_room_state(state.editor)) room = std::to_string(static_cast<int>(*status));
                if (const auto selection = editor_peer_selection(state.editor, state.actor == 10001 ? 10002 : 10001))
                    peer = "[" + std::to_string(selection->anchor) + "," + std::to_string(selection->caret) + "]";
            }
#endif
            const auto source_head = state.editor ? editor_source_offset(state.editor, 0) : std::optional<size_t>{0};
            int context_scalars = 0;
            while (state.editor && source_head && context_scalars < gtk_text_buffer_get_char_count(state.buffer)
                && editor_source_offset(state.editor, context_scalars + 1) == source_head) ++context_scalars;
            const auto json = "{\"serial\":" + std::to_string(serial) + ",\"source\":" + ime_json(source) + ",\"nativeText\":" + ime_json(text.get())
                + ",\"sourceHead\":" + (source_head ? std::to_string(*source_head) : "null") + ",\"contextScalars\":" + (source_head ? std::to_string(context_scalars) : "null")
                + ",\"sourceColumn\":" + (state.editor ? std::to_string(gtk_adjustment_get_value(editor_source_columns(state.editor))) : "null")
                + ",\"captureWaitUs\":" + std::to_string(capture_wait) + ",\"captureAttempts\":" + std::to_string(capture_attempts)
                + ",\"width\":" + std::to_string(gtk_widget_get_width(GTK_WIDGET(state.window)))
                + ",\"visibleNativeUtf16\":" + std::to_string(offset(visible_native))
                + ",\"caretBufferRect\":" + rectangle_json(caret_rect)
                + ",\"characterBufferRect\":" + rectangle_json(character_buffer)
                + ",\"characterWindowRect\":" + rectangle_json(character_window)
                + ",\"characterVisible\":" + (character_visible ? "true" : "false")
                + ",\"visibleBufferRect\":" + rectangle_json(visible)
                + ",\"horizontalValue\":" + std::to_string(gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(state.view))))
                + ",\"horizontalUpper\":" + std::to_string(gtk_adjustment_get_upper(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(state.view))))
                + ",\"horizontalPage\":" + std::to_string(gtk_adjustment_get_page_size(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(state.view))))
                + ",\"anchor\":" + std::to_string(selection.anchor) + ",\"caret\":" + std::to_string(selection.caret)
                + ",\"control\":" + ime_json(std::to_string(reinterpret_cast<std::uintptr_t>(state.view))) + ",\"focused\":" + (gtk_widget_has_focus(GTK_WIDGET(state.view)) ? "true" : "false")
                + ",\"visualRows\":" + std::to_string(rows) + ",\"logicalRows\":" + std::to_string(gtk_text_buffer_get_line_count(state.buffer))
                + ",\"roomState\":" + room + ",\"peerSelection\":" + peer
                + ",\"events\":" + array(state.events) + ",\"keys\":" + array(state.keys) + ",\"insertions\":" + array(state.insertions) + '}';
            require(g_file_set_contents_full((state.directory / ("state-" + std::to_string(serial) + ".json")).c_str(), json.data(), json.size(), G_FILE_SET_CONTENTS_CONSISTENT, 0600, nullptr), "Could not save GTK IME state");
        } catch (const std::exception& error) { state.error = error.what(); g_main_loop_quit(state.loop); }
        return G_SOURCE_CONTINUE;
    }, &state);
    g_main_loop_run(state.loop);
    g_source_remove(poll);
    gtk_window_destroy(window);
    g_main_loop_unref(state.loop);
    require(state.error.empty(), state.error.c_str());
    return 0;
}
#else
int service_ime_client(const std::string&, const std::filesystem::path&, const char* = nullptr, uint32_t = 0) {
    throw std::runtime_error("The service IME witness requires the GTK X11 backend");
}
#endif

</gtkhost:copy>

Before measuring latency, use `--horizontal-source-only` to verify the source
coordinate contract through GTK's public widget API. A reversed selection must
survive head/middle/tail panning, and the distant marker must appear at the
painted reading edge. Exercise resize, wrap transitions, readonly navigation,
split-surrogate requests and source Undo. A peer prefix must relocate the
reading address while leaving the same glyph visible. The separate RTL case
ensures LTR head reconciliation never prevents native movement on an RTL row.
The plain build executes these checks without linking Yrs; only the peer case
is conditional on collaboration.

<gtkhost:copy id="editor-gtk-horizontal-replay">
// A distant marker must be at the painted reading edge, not merely somewhere
// in a newly mounted slice. Keep the directed source selection while panning.
void check_horizontal_source(GtkWindow *window, const std::filesystem::path &directory) {
    const std::string head(40000, 'a'), body(55000, 'b');
    const std::string source = head + "😀middle " + body + "GTK tail\r\nShort row\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *columns = editor_source_columns(editor);
    auto *buffer = native(editor);
    require(editor_reveal(editor, 0), "Could not reveal horizontal source start");
    settle_viewport();
    require(gtk_adjustment_get_upper(columns) > 95000 && gtk_adjustment_get_page_size(columns) > 1,
        "The horizontal adjustment does not cover the source row");
    GtkTextIter anchor, caret;
    gtk_text_buffer_get_iter_at_offset(buffer, &anchor, 9);
    gtk_text_buffer_get_iter_at_offset(buffer, &caret, 3);
    gtk_text_buffer_select_range(buffer, &caret, &anchor);
    const auto selected = editor_source_selection(editor);
    for (const auto column : {40000.0, gtk_adjustment_get_upper(columns) - gtk_adjustment_get_page_size(columns), 0.0}) {
        gtk_adjustment_set_value(columns, column);
        settle_viewport();
        const auto after = editor_source_selection(editor);
        require(selected && after && selected->anchor == after->anchor && selected->caret == after->caret,
            "Global GTK pan lost its directed source selection");
        require(gtk_text_buffer_get_char_count(buffer) <= 1024, "Global GTK pan mounted excessive native text");
        GtkTextIter first, last; gtk_text_buffer_get_bounds(buffer, &first, &last);
        const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_buffer_get_text(buffer, &first, &last, TRUE), g_free);
        require(std::string_view(text.get()).find(column == 40000 ? "😀middle" : column == 0 ? "aaaa" : "GTK tail") != std::string_view::npos,
            "Global GTK pan did not mount the requested distant source");
        if (column == 40000) {
            GdkRectangle visible; GtkTextIter first;
            gtk_text_view_get_visible_rect(view, &visible);
            gtk_text_view_get_iter_at_location(view, &first, visible.x, visible.y);
            require(gtk_text_iter_get_char(&first) == 0x1f600, "Global GTK pan did not put the requested glyph at the reading edge");
            gtk_window_set_default_size(window, 560, 360); settle_viewport();
            gtk_text_view_get_visible_rect(view, &visible);
            gtk_text_view_get_iter_at_location(view, &first, visible.x, visible.y);
            require(gtk_text_iter_get_char(&first) == 0x1f600, "Resize displaced the horizontal reading glyph");
        }
        check_text(editor, source);
        capture_text_view(window, view, directory / (column == 40000 ? "middle.png" : column == 0 ? "head.png" : "tail.png"));
        capture_widget(window, editor, directory / (column == 40000 ? "middle-widget.png" : column == 0 ? "head-widget.png" : "tail-widget.png"));
    }
    gtk_adjustment_set_value(columns, 40001); settle_viewport();
    require(gtk_adjustment_get_value(columns) == 40000, "Global pan retained a split-surrogate source column");
    check_text(editor, source);
    require(editor_reveal(editor, 40002), "Could not reveal the source immediately after emoji");
    settle_viewport();
    g_signal_emit_by_name(view, "insert-at-cursor", "x");
    check_text(editor, head + "😀xmiddle " + body + "GTK tail\r\nShort row\r\n");
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    settle_viewport();
    check_text(editor, source);
    require(editor_source_selection(editor)->caret == 40002, "Horizontal source Undo lost its caret");
    gtk_adjustment_set_value(columns, 40000);
    settle_viewport();
    editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    settle_viewport();
    require(gtk_adjustment_get_upper(columns) == 0, "Wrapped GTK source retained its global horizontal rail");
    editor_set_native_wrap(editor, GTK_WRAP_NONE);
    settle_viewport();
    require(gtk_adjustment_get_upper(columns) > 95000, "Unwrapping did not restore global source columns");
    g_printerr("GTK wrap-return source column %.17g\n", gtk_adjustment_get_value(columns));
    capture_text_view(window, view, directory / "wrap-return.png");
    require(gtk_adjustment_get_value(columns) > 39800 && gtk_adjustment_get_value(columns) <= 40000,
        "Wrap switching lost the horizontal source reading region");
    gtk_text_view_set_editable(view, FALSE);
    gtk_adjustment_set_value(columns, 40000); settle_viewport();
    require(!gtk_text_view_get_editable(view), "Panning changed native readonly permission");
    require(editor_reveal(editor, hick_editor_utf16_length(editor_snapshot(editor)) - 2), "Could not reveal the following short row");
    settle_viewport();
    require(gtk_adjustment_get_upper(columns) == 0 && gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view))) == 0,
        "Leaving an oversized row retained its horizontal source range or pixel offset");
    check_text(editor, source);
#ifdef HICK_EDITOR_GTK_COLLABORATION
    using Replica = std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)>;
    using Snap = std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)>;
    using Packet = std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)>;
    const Replica peer(hick_editor_replica_open(99002), hick_editor_replica_close);
    const auto edit = [&](std::string_view text) {
        const Snap base(hick_editor_replica_snapshot(peer.get()), hick_editor_release);
        Packet update(hick_editor_replica_replace(peer.get(), base.get(), 0, 0,
            reinterpret_cast<const uint8_t *>(text.data()), text.size()), hick_editor_blob_close);
        require(bool(update), "Could not author horizontal-source peer edit");
        return update;
    };
    const auto seed = edit(source);
    auto *replica = mount_widget(window, create_collaborative_editor(99001));
    require(editor_apply_update(replica, {hick_editor_blob_data(seed.get()), hick_editor_blob_len(seed.get())}) == ReplicaUpdate::Applied,
        "Could not seed the horizontal source replica");
    require(editor_reveal(replica, 0), "Could not reveal the replica source head");
    settle_viewport();
    auto *replica_columns = editor_source_columns(replica);
    gtk_adjustment_set_value(replica_columns, 40000); settle_viewport();
    const auto prefix = edit("Peer ");
    require(editor_apply_update(replica, {hick_editor_blob_data(prefix.get()), hick_editor_blob_len(prefix.get())}) == ReplicaUpdate::Applied,
        "Could not apply a peer prefix while horizontally panned");
    settle_viewport();
    check_text(replica, "Peer " + source);
    require(gtk_adjustment_get_value(replica_columns) == 40005, "Peer prefix displaced the anchored horizontal reading position");
    GdkRectangle visible; GtkTextIter first;
    gtk_text_view_get_visible_rect(editor_text_view(replica), &visible);
    gtk_text_view_get_iter_at_location(editor_text_view(replica), &first, visible.x, visible.y);
    require(gtk_text_iter_get_char(&first) == 0x1f600, "Peer prefix displaced the painted horizontal reading glyph");
    capture_text_view(window, editor_text_view(replica), directory / "peer-prefix.png");
#endif
    std::string rtl;
    for (int repeat = 0; repeat < 20000; ++repeat) rtl += "אבג ";
    auto *rtl_editor = mount(window, rtl);
    require(editor_reveal(rtl_editor, 0), "Could not reveal the RTL source head");
    settle_viewport();
    auto *rtl_pixels = gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(editor_text_view(rtl_editor)));
    const auto before_rtl = gtk_adjustment_get_value(rtl_pixels);
    require(before_rtl > 100, "The RTL source head was not on the visual right");
    GtkTextIter rtl_head; gtk_text_buffer_get_start_iter(native(rtl_editor), &rtl_head);
    GdkRectangle rtl_glyph; gtk_text_view_get_iter_location(editor_text_view(rtl_editor), &rtl_head, &rtl_glyph);
    g_printerr("RTL head x=%d widget=%d page=%.17g before=%.17g\n", rtl_glyph.x, gtk_widget_get_width(GTK_WIDGET(editor_text_view(rtl_editor))), gtk_adjustment_get_page_size(rtl_pixels), before_rtl);
    gtk_adjustment_set_value(rtl_pixels, before_rtl - 60); settle_viewport();
    g_printerr("RTL after=%.17g source=%.17g\n", gtk_adjustment_get_value(rtl_pixels), gtk_adjustment_get_value(editor_source_columns(rtl_editor)));
    capture_widget(window, rtl_editor, directory / "rtl-native-pan.png");
    require(gtk_adjustment_get_value(rtl_pixels) < before_rtl,
        "Source-head reconciliation prevented native RTL scrolling");
    check_text(rtl_editor, rtl);
    capture_widget(window, rtl_editor, directory / "rtl-native-pan.png");
    std::cout << "GTK global horizontal source traversal retained Unicode, directed selection, source history and wrap policy\n";
}

</gtkhost:copy>

## Reject cancelled logical work when its language returns

The source, index and language can all match again after a language round trip.
A one-way cancellation token must still reject the abandoned job, then let fresh
work finish. `--accessibility-language-cancel INPUT NEW_DIRECTORY` uses the
oversized Unicode fixture and a mounted stock-prefix WORD oracle. An external
Linux driver waits for actual Pango entry before requesting the round trip;
there is no artificial worker pause. Keep committed GetText readable while the
logical query refuses, and preserve source revision, selection and reading origin.
This tests the native Pango context API, not system IME or locale selection.

<gtkhost:copy id="editor-gtk-language-cancel-setup">
void check_accessible_language_cancel(GtkWindow *window, const std::filesystem::path &input,
    const std::filesystem::path &directory) {
#if GTK_CHECK_VERSION(4, 22, 0)
    require(std::filesystem::create_directory(directory), "Supply a new language-cancel directory");
    std::ifstream file(input, std::ios::binary); require(bool(file), "Could not read language-cancel input");
    const std::string source((std::istreambuf_iterator<char>(file)), {});
    require(source.size() >= 1000000 && source.starts_with("café "), "Language-cancel replay needs the oversized Unicode fixture");
    std::string expected; expected.reserve(source.size());
    for (size_t at = 0; at < source.size(); ++at) {
        if (source[at] == '\r' && at + 1 < source.size() && source[at + 1] == '\n') { expected += '\n'; ++at; }
        else if (source[at] == '\r') expected += "␍";
        else if (!source[at]) expected += "␀";
        else expected += source[at];
    }
    using Bytes = std::unique_ptr<GBytes, decltype(&g_bytes_unref)>;
    const auto text_of = [](GBytes *bytes) {
        gsize count = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(bytes, &count));
        if (count && !data[count - 1]) --count;
        return std::string(data, count);
    };
    size_t prefix = 256;
    while ((static_cast<unsigned char>(source[prefix]) & 0xc0) == 0x80) --prefix;
    auto *stock = mount_stock_view(window, source.substr(0, prefix), GTK_WRAP_NONE);
    const auto stock_language = std::string(pango_language_to_string(pango_context_get_language(gtk_text_view_get_ltr_context(stock))));
    auto *stock_api = GTK_ACCESSIBLE_TEXT_GET_IFACE(GTK_ACCESSIBLE_TEXT(stock));
    unsigned stock_first = 0, stock_last = 0;
    const Bytes oracle(stock_api->get_contents_at(GTK_ACCESSIBLE_TEXT(stock), 0, GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD,
        &stock_first, &stock_last), g_bytes_unref);
    require(bool(oracle), "Stock prefix WORD oracle is unavailable");
    const auto stock_word = text_of(oracle.get());
    auto *editor = mount(window, source); auto *view = editor_text_view(editor);
    editor_set_native_wrap(editor, GTK_WRAP_NONE); await_document_coordinates(editor);
    const auto revision = editor_capture_source(editor);
    const auto selection = editor_source_selection(editor).value();
    const auto x = gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)));
    const auto y = gtk_adjustment_get_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view)));
    auto *accessible = GTK_ACCESSIBLE_TEXT(view); auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
    auto *context = gtk_text_view_get_ltr_context(view); auto *original = pango_context_get_language(context);
    const std::string language = pango_language_to_string(original);
    require(language == stock_language, "Stock and embedded language contexts differ");
    const auto exact_text = [&] {
        const Bytes bytes(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
        if (!bytes) return false;
        gsize count = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(bytes.get(), &count));
        return std::string_view(data, count) == expected;
    };
    const auto text_until = g_get_monotonic_time() + 15 * G_TIME_SPAN_SECOND;
    while (!exact_text() && g_get_monotonic_time() < text_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    require(exact_text(), "Committed text did not become readable before language replay");
    { std::ofstream ready(directory / "ready.json"); ready << "{\"inputBytes\":" << source.size() << "}\n"; }
    const auto request_until = g_get_monotonic_time() + 15 * G_TIME_SPAN_SECOND;
    while (!std::filesystem::exists(directory / "language-request") && g_get_monotonic_time() < request_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    require(std::filesystem::exists(directory / "language-request"), "No external language request during Pango");
    capture_ready_frame(window, GTK_WIDGET(view), directory / "before.png");
</gtkhost:copy>

Change and revert without pumping GTK between the two logical queries. The
cancelled job's source/index/language should consequently match again at delivery;
trace each predicate to distinguish that race from ordinary stale-source refusal.
Require fresh analysis to return the same first WORD as the mounted stock prefix.
The external driver audits both task releases before acknowledging completion.

<gtkhost:copy id="editor-gtk-language-cancel-roundtrip">
    const char *alternate = language == "fr" ? "ja" : "fr";
    const auto changed = g_get_monotonic_time();
    pango_context_set_language(context, pango_language_from_string(alternate));
    const Bytes stale(api->get_contents_at(accessible, 0, GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD, nullptr, nullptr), g_bytes_unref);
    require(!stale && exact_text(), "Temporary language exposed old boundaries or hid readable text");
    pango_context_set_language(context, original);
    const Bytes resumed(api->get_contents_at(accessible, 0, GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD, nullptr, nullptr), g_bytes_unref);
    const auto reverted = g_get_monotonic_time();
    require(!resumed && exact_text(), "Unfinished original boundaries became available during round trip");
    g_printerr("LANGUAGE_CANCEL changed_us=%" G_GINT64_FORMAT " reverted_us=%" G_GINT64_FORMAT "\n", changed, reverted);
    unsigned first = 0, last = 0;
    Bytes word(nullptr, g_bytes_unref);
    const auto ready_until = g_get_monotonic_time() + 30 * G_TIME_SPAN_SECOND;
    bool ready = false;
    do {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
        word.reset(api->get_contents_at(accessible, 0, GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD, &first, &last));
        auto *failure = gtk_test_accessible_check_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, FALSE);
        ready = word && failure == nullptr; g_free(failure);
    } while (!ready && g_get_monotonic_time() < ready_until);
    require(ready && first == stock_first && last == stock_last && text_of(word.get()) == stock_word,
        "Current language WORD differs from stock after cancellation");
    check_text(editor, source);
    const auto after = editor_source_selection(editor).value();
    require(hick_editor_snapshot_matches(revision.get(), editor_snapshot(editor)) && selection.anchor == after.anchor
        && selection.caret == after.caret, "Language cancellation changed source revision or selection");
    require(x == gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)))
        && y == gtk_adjustment_get_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view))), "Language cancellation moved reading position");
    capture_ready_frame(window, GTK_WIDGET(view), directory / "after.png");
    const auto released_until = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    while (!std::filesystem::exists(directory / "release-observed") && g_get_monotonic_time() < released_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    require(std::filesystem::exists(directory / "release-observed"), "No audited language-task release");
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
    g_key_file_set_uint64(receipt.get(), "input", "bytes", source.size());
    char *hash = g_compute_checksum_for_data(G_CHECKSUM_SHA256, reinterpret_cast<const guchar *>(source.data()), source.size());
    g_key_file_set_string(receipt.get(), "input", "sha256", hash); g_free(hash);
    g_key_file_set_string(receipt.get(), "language", "original", language.c_str());
    g_key_file_set_string(receipt.get(), "language", "temporary", alternate);
    g_key_file_set_int64(receipt.get(), "run", "changedUs", changed);
    g_key_file_set_int64(receipt.get(), "run", "revertedUs", reverted);
    g_key_file_set_uint64(receipt.get(), "word", "start", first); g_key_file_set_uint64(receipt.get(), "word", "end", last);
    g_key_file_set_string(receipt.get(), "word", "text", stock_word.c_str());
    g_key_file_set_boolean(receipt.get(), "result", "stockWordAndUnchangedSourceSelectionReading", TRUE);
    require(g_key_file_save_to_file(receipt.get(), (directory / "language.ini").c_str(), nullptr), "Could not save language-cancel result");
#else
    throw std::runtime_error("Language cancellation replay needs GTK 4.22");
#endif
}

</gtkhost:copy>

For steady wheel input, `--benchmark-wheel` uses `xdotool` on the mounted X11
window. Count GDK scroll events in a passive controller before trusting a sample;
adjustment writes alone do not prove native wheel delivery. Time each external
input dispatch through GTK after-paint and viewport capture. Keep process-launch
and frame-clock overhead in the reported result. A source-window rebase can
invalidate the cached native subtree after an after-paint notification. In that
case, keep timing the same operation through the next valid frame, under the
existing five-second deadline. A permanently missing scene still fails. Verify source
selection, source bytes and native bounds as scrolling crosses vertical windows.
Oversized rows now use the full-source column adjustment, whose native window
rebases under GTK's wheel processing; shorter single rows keep the native
pixel adjustment. Record which axis was measured. GTK's
native horizontal adjustment is fractional pixels: reversing equal deltas may
leave rounding residue. Require return within one millionth of a pixel there;
source-row/column positions remain exact. Keep the measured returned value in receipts.

Typing explicitly opens an outer native user action, inserts, then closes that
action so the same witness exercises both source publication and history. Retain
the synchronous `typingDispatch` duration separately from the existing complete
`typing` paint/capture duration. Count how many actions keep their original
published revision until end; current atomic publication should count all twenty,
while a pre-change comparison can expose the intermediate revision. This counter
identifies the measured path without silently timing a different callback. These
are synthetic GTK signal/action timings, not physical keyboard latency. Require
collapsed EOF selections after typing/Undo and preserve the retained source
selection, source reading origin and actual native first-glyph source/pixel
inset through each resize. The open sample is one observation rather than a latency distribution.

<gtkhost:copy id="editor-gtk-benchmark">
void benchmark_gtk(const char *input, const char *output, bool wheel_replay = false) {
    const auto directory = std::filesystem::path(output);
    require(std::filesystem::create_directory(directory), "Supply a new GTK benchmark directory");
    const auto now = [] { return g_get_monotonic_time(); };
    const auto read_start = now();
    std::ifstream file(input, std::ios::binary);
    require(bool(file), "Could not read the GTK benchmark input");
    const std::string source((std::istreambuf_iterator<char>(file)), {});
    require(!source.empty(), "GTK benchmark input is empty");
    const auto read_ms = (now() - read_start) / 1000.0;
    const auto rss = [](const char *key) -> gint64 {
        std::ifstream status("/proc/self/status");
        std::string line;
        while (std::getline(status, line))
            if (line.starts_with(key)) return std::stoll(line.substr(std::string(key).size()));
        return -1;
    };
    require(gtk_init_check(), "GTK could not open a display");
    g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
    auto *window = GTK_WINDOW(gtk_window_new());
    gtk_window_set_default_size(window, 800, 500);
    const auto baseline = rss("VmRSS:");
    const auto frame = [&](GtkWidget *editor) {
        auto *clock = gtk_widget_get_frame_clock(editor);
        require(clock, "GTK benchmark has no frame clock");
        const auto deadline = now() + 5 * G_TIME_SPAN_SECOND;
        do {
            bool painted = false;
            const auto handler = g_signal_connect(clock, "after-paint", G_CALLBACK(+[](GdkFrameClock *, gpointer data) {
                *static_cast<bool *>(data) = true;
            }), &painted);
            gtk_widget_queue_draw(editor);
            gdk_frame_clock_request_phase(clock, GDK_FRAME_CLOCK_PHASE_AFTER_PAINT);
            while (!painted && now() < deadline) {
                while (g_main_context_iteration(nullptr, FALSE)) {}
                if (!painted) g_usleep(1000);
            }
            g_signal_handler_disconnect(clock, handler);
            require(painted, "GTK benchmark frame did not finish");
            // A source-window rebase can invalidate the cached subtree after
            // after-paint. Include the next valid frame in this same sample.
            if (!capture_widget(window, GTK_WIDGET(editor_text_view(editor)), {}, true).empty()) return;
        } while (now() < deadline);
        require(false, "GTK benchmark never produced a current native viewport snapshot");
    };
    std::vector<double> open, seek, typing, typing_dispatch, scroll, resize;
    size_t typing_retained_revision = 0;
    const auto measure = [&](std::vector<double> &samples, auto action, GtkWidget *editor) {
        const auto start = now();
        action();
        frame(editor);
        samples.push_back((now() - start) / 1000.0);
    };
    std::cerr << "benchmark open\n";
    const auto open_start = now();
    auto *editor = mount(window, source);
    frame(editor);
    open.push_back((now() - open_start) / 1000.0);
    const auto mounted = rss("VmRSS:");
    const auto length = hick_editor_utf16_length(editor_snapshot(editor));
    const auto lines = hick_editor_line_count(editor_snapshot(editor));
    auto *view = editor_text_view(editor);
    const auto reading_mark = [&] {
        GdkRectangle visible, glyph; GtkTextIter first;
        gtk_text_view_get_visible_rect(view, &visible);
        gtk_text_view_get_iter_at_location(view, &first, visible.x, visible.y);
        gtk_text_view_get_iter_location(view, &first, &glyph);
        const auto source_offset = editor_source_offset(editor, gtk_text_iter_get_offset(&first));
        require(bool(source_offset), "GTK benchmark could not map its native reading glyph");
        return std::pair{*source_offset, std::pair{visible.x - glyph.x, visible.y - glyph.y}};
    };
    for (int sample = 0; sample < 20; ++sample) {
        std::cerr << "benchmark seek " << sample << "\n";
        measure(seek, [&] { require(editor_reveal(editor, sample % 2 ? length : 0), "GTK seek failed"); }, editor);
        require(editor_reveal(editor, length), "GTK tail preparation failed");
        frame(editor);
        std::cerr << "benchmark typing " << sample << "\n";
        const auto before_typing = editor_capture_source(editor);
        require(bool(before_typing), "Could not retain typing baseline");
        measure(typing, [&] {
            const auto dispatch_start = now();
            gtk_text_buffer_begin_user_action(native(editor));
            g_signal_emit_by_name(view, "insert-at-cursor", "x");
            if (hick_editor_snapshot_matches(before_typing.get(), editor_snapshot(editor))) ++typing_retained_revision;
            gtk_text_buffer_end_user_action(native(editor));
            typing_dispatch.push_back((now() - dispatch_start) / 1000.0);
        }, editor);
        check_text(editor, source + "x");
        const auto typed_selection = editor_source_selection(editor);
        require(typed_selection && typed_selection->anchor == length + 1 && typed_selection->caret == length + 1,
                "GTK benchmark typing lost its source selection");
        gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
        frame(editor);
        check_text(editor, source);
        const auto undone_selection = editor_source_selection(editor);
        require(undone_selection && undone_selection->anchor == length && undone_selection->caret == length,
                "GTK benchmark Undo lost its source selection");
        require(editor_reveal(editor, length), "GTK scroll preparation failed");
        frame(editor);
        auto *adjustment = lines > 1 ? editor_source_rows(editor)
            : gtk_adjustment_get_upper(editor_source_columns(editor)) > 0 ? editor_source_columns(editor)
                : gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view));
        require(gtk_adjustment_get_value(adjustment) > 0, "GTK scroll measurement would be a no-op");
        std::cerr << "benchmark scroll " << sample << "\n";
        measure(scroll, [&] { gtk_adjustment_set_value(adjustment, 0); }, editor);
        require(gtk_adjustment_get_value(adjustment) == 0, "GTK scroll adjustment failed");
        std::cerr << "benchmark resize " << sample << "\n";
        const auto before_resize = editor_source_selection(editor);
        require(bool(before_resize), "GTK benchmark has no resize source selection");
        const auto before_reading = reading_mark();
        measure(resize, [&] {
            const auto width = sample % 2 ? 800 : 560, height = sample % 2 ? 500 : 360;
            gtk_window_set_default_size(window, width, height);
            const auto deadline = now() + 5 * G_TIME_SPAN_SECOND;
            while ((gtk_widget_get_width(editor) != width || gtk_widget_get_height(editor) != height) && now() < deadline) {
                while (g_main_context_iteration(nullptr, FALSE)) {}
                g_usleep(1000);
            }
            require(gtk_widget_get_width(editor) == width && gtk_widget_get_height(editor) == height,
                    "GTK benchmark resize allocation timed out");
        }, editor);
        check_text(editor, source);
        require(gtk_widget_get_width(editor) == (sample % 2 ? 800 : 560)
                && gtk_widget_get_height(editor) == (sample % 2 ? 500 : 360), "GTK benchmark resize did not change allocation");
        const auto after_resize = editor_source_selection(editor);
        require(after_resize && after_resize->anchor == before_resize->anchor && after_resize->caret == before_resize->caret,
                "GTK benchmark resize changed source selection");
        require(gtk_adjustment_get_value(adjustment) == 0, "GTK benchmark resize displaced its source reading origin");
        require(reading_mark() == before_reading, "GTK benchmark resize displaced its native reading glyph or pixel inset");
        require(gtk_text_buffer_get_char_count(native(editor)) <= 32768, "GTK benchmark exceeded its native text bound");
    }
    std::vector<double> wheel_forward, wheel_reverse;
    int wheel_events = 0, wheel_clamped = 0, wheel_max_native = 0;
    double wheel_origin = 0, wheel_reached = 0, wheel_returned = 0;
    if (wheel_replay) {
#ifdef GDK_WINDOWING_X11
        require(GDK_IS_X11_DISPLAY(gdk_display_get_default()), "Wheel replay requires an X11 display");
        std::cerr << "benchmark wheel prepare\n";
        require(editor_reveal(editor, 0), "Could not reveal the wheel source origin");
        frame(editor);
        auto *adjustment = lines > 1 ? editor_source_rows(editor)
            : gtk_adjustment_get_upper(editor_source_columns(editor)) > 0 ? editor_source_columns(editor)
                : gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view));
        wheel_origin = gtk_adjustment_get_value(adjustment);
        const auto selection = editor_source_selection(editor);
        require(selection.has_value(), "Wheel replay has no source selection");
        auto *observer = gtk_event_controller_legacy_new();
        gtk_event_controller_set_propagation_phase(observer, GTK_PHASE_CAPTURE);
        g_signal_connect(observer, "event", G_CALLBACK(+[](GtkEventControllerLegacy *, GdkEvent *event, gpointer data) -> gboolean {
            if (gdk_event_get_event_type(event) == GDK_SCROLL) ++*static_cast<int *>(data);
            return FALSE;
        }), &wheel_events);
        gtk_widget_add_controller(editor, observer);
        const auto dispatch = [](std::vector<std::string> arguments) {
            std::vector<char *> argv;
            for (auto &argument : arguments) argv.push_back(argument.data());
            argv.push_back(nullptr);
            gint status = -1;
            require(g_spawn_sync(nullptr, argv.data(), nullptr, G_SPAWN_SEARCH_PATH, nullptr, nullptr,
                nullptr, nullptr, &status, nullptr) && g_spawn_check_wait_status(status, nullptr), "Native wheel input dispatch failed");
        };
        const auto xid = gdk_x11_surface_get_xid(gtk_native_get_surface(GTK_NATIVE(window)));
        dispatch({"xdotool", "windowraise", std::to_string(xid), "windowfocus", std::to_string(xid),
            "mousemove", "--sync", "--window", std::to_string(xid), "20", "20"});
        for (const auto direction : {-1, 1}) {
            for (int tick = 0; tick < 128; ++tick) {
                const auto before = gtk_adjustment_get_value(adjustment);
                const auto events_before = wheel_events;
                const auto button = lines > 1 ? (direction < 0 ? "5" : "4") : (direction < 0 ? "7" : "6");
                measure(direction < 0 ? wheel_forward : wheel_reverse, [&] {
                    dispatch({"xdotool", "mousedown", button, "mouseup", button});
                }, editor);
                require(wheel_events > events_before, "GTK did not observe a real wheel event");
                const auto after = gtk_adjustment_get_value(adjustment);
                const bool clamped = direction > 0 && before == gtk_adjustment_get_lower(adjustment) && after == before;
                if (clamped) ++wheel_clamped;
                require(direction < 0 ? after > before : after < before || clamped, "Native wheel stalled or reversed away from its boundary");
                const auto selected = editor_source_selection(editor);
                require(selected && selected->anchor == selection->anchor && selected->caret == selection->caret,
                    "Native wheel moved the source selection");
                wheel_max_native = std::max(wheel_max_native, gtk_text_buffer_get_char_count(native(editor)));
                require(wheel_max_native <= 32768, "Native wheel exceeded the bounded text slice");
            }
            if (direction < 0) {
                wheel_reached = gtk_adjustment_get_value(adjustment);
                capture_text_view(window, view, directory / "wheel-forward.png");
            }
            check_text(editor, source);
        }
        wheel_returned = gtk_adjustment_get_value(adjustment);
        if (wheel_returned != wheel_origin)
            g_printerr("Wheel origin %.17g returned %.17g difference %.17g\n", wheel_origin, wheel_returned, wheel_returned - wheel_origin);
        capture_text_view(window, view, directory / "wheel-returned.png");
        require(lines > 1 || adjustment == editor_source_columns(editor) ? wheel_returned == wheel_origin : std::abs(wheel_returned - wheel_origin) < 0.000001,
            "Wheel replay did not return to its reading origin");
        gtk_widget_remove_controller(editor, observer);
#else
        require(false, "Wheel replay requires the GTK X11 backend");
#endif
    }
    capture_text_view(window, view, directory / "viewport.png");
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
    const auto integer = [&](const char *key, gint64 value) { g_key_file_set_int64(receipt.get(), "run", key, value); };
    g_key_file_set_string(receipt.get(), "run", "source", input);
    g_key_file_set_string(receipt.get(), "run", "display", G_OBJECT_TYPE_NAME(gdk_display_get_default()));
    g_key_file_set_string(receipt.get(), "run", "timing", "next GTK after-paint plus offscreen viewport capture");
    g_key_file_set_string(receipt.get(), "run", "wrap", "off");
    g_key_file_set_string(receipt.get(), "run", "typingAction", "explicit outer GTK user action: begin, insert-at-cursor, end");
    g_key_file_set_string(receipt.get(), "run", "typingDispatchTiming", "synchronous action and source commit only; excludes after-paint and capture; not physical key latency");
    integer("typingRetainedOriginalRevision", typing_retained_revision);
    integer("typingUndoSelectionChecks", typing.size());
    integer("resizeSelectionReadingChecks", resize.size());
    g_key_file_set_string(receipt.get(), "run", "scrollAxis", lines > 1 ? "source-rows" : gtk_adjustment_get_upper(editor_source_columns(editor)) > 0 ? "source-columns" : "native-slice-horizontal");
    g_key_file_set_double(receipt.get(), "run", "fileReadMs", read_ms);
    integer("sourceBytes", source.size()); integer("sourceUtf16", length);
    integer("gtkMajor", gtk_get_major_version()); integer("gtkMinor", gtk_get_minor_version()); integer("gtkMicro", gtk_get_micro_version());
    integer("baselineRssKiB", baseline); integer("mountedRssKiB", mounted);
    integer("finalRssKiB", rss("VmRSS:")); integer("processPeakRssKiB", rss("VmHWM:"));
    integer("nativeScalars", gtk_text_buffer_get_char_count(native(editor)));
    const auto record = [&](const char *name, std::vector<double> values) {
        g_key_file_set_double_list(receipt.get(), name, "samplesMs", values.data(), values.size());
        std::sort(values.begin(), values.end());
        g_key_file_set_double(receipt.get(), name, "p50Ms", values[(values.size() - 1) / 2]);
        g_key_file_set_double(receipt.get(), name, "p95Ms", values[(values.size() * 95 + 99) / 100 - 1]);
        g_key_file_set_double(receipt.get(), name, "maxMs", values.back());
    };
    record("open", open); record("seek", seek); record("typing", typing); record("typingDispatch", typing_dispatch);
    record("scroll", scroll); record("resize", resize);
    if (wheel_replay) {
        record("wheelForward", wheel_forward); record("wheelReverse", wheel_reverse);
        integer("wheelEvents", wheel_events); integer("wheelEventsPerDirection", 128);
        integer("wheelClampedReverse", wheel_clamped); integer("wheelMaximumNativeScalars", wheel_max_native);
        g_key_file_set_double(receipt.get(), "run", "wheelOrigin", wheel_origin);
        g_key_file_set_double(receipt.get(), "run", "wheelForwardPosition", wheel_reached);
        g_key_file_set_double(receipt.get(), "run", "wheelReturnedPosition", wheel_returned);
        g_key_file_set_string(receipt.get(), "run", "wheelTiming", "xdotool dispatch through next GTK after-paint and offscreen capture");
    }
    require(g_key_file_save_to_file(receipt.get(), (directory / "benchmark.ini").c_str(), nullptr), "Could not save GTK benchmark observations");
    gtk_window_destroy(window);
}

</gtkhost:copy>

## Preserve a selected island across a disjoint peer packet

A direct regression witness delivers one Yrs packet with a prefix and suffix
insertion around café. After GTK has processed ownership notifications, require
the rebased directed selection, unchanged selected text for Copy and a native
reading mark inside that word. Observe native deletions too: the unchanged
interior must never be deleted and recreated. Repeat with fresh replicas to
cover selection-provider disposal as well as the exact source/mark result.

<gtkhost:copy id="editor-gtk-selection-island-replay">
#ifdef HICK_EDITOR_GTK_COLLABORATION
void check_selection_island(GtkWindow* window) {
    const std::string source = "one café 🐝\r\nlast\r\n";
    using Replica = std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)>;
    using Snap = std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)>;
    using Packet = std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)>;
    for (uint32_t trial = 0; trial < 8; ++trial) {
        const Replica peer(hick_editor_replica_open(9000 + trial * 2), hick_editor_replica_close);
        const auto edit = [&](size_t first, size_t last, std::string_view text) {
            const Snap base(hick_editor_replica_snapshot(peer.get()), hick_editor_release);
            const Packet packet(hick_editor_replica_replace(peer.get(), base.get(), first, last,
                reinterpret_cast<const uint8_t*>(text.data()), text.size()), hick_editor_blob_close);
            require(bool(packet), "Could not author selected-island peer update");
        };
        edit(0, 0, source);
        auto* editor = mount_widget(window, create_collaborative_editor(9001 + trial * 2));
        const Packet seed(hick_editor_replica_diff(peer.get(), nullptr, 0), hick_editor_blob_close);
        require(seed && editor_apply_update(editor, {hick_editor_blob_data(seed.get()), hick_editor_blob_len(seed.get())}) == ReplicaUpdate::Applied,
                "Could not seed selected-island editor");
        auto* buffer = native(editor);
        finish_native_gesture(editor);
        GtkTextIter first, last, middle;
        gtk_text_buffer_get_iter_at_offset(buffer, &first, 4);
        gtk_text_buffer_get_iter_at_offset(buffer, &last, 8);
        gtk_text_buffer_select_range(buffer, &last, &first);
        gtk_text_buffer_get_iter_at_offset(buffer, &middle, 6);
        auto* mark = gtk_text_buffer_create_mark(buffer, nullptr, &middle, TRUE);
        settle_viewport();
        struct Observation { GtkTextMark* mark; bool deleted = false; } observation{mark};
        const auto handler = g_signal_connect(buffer, "delete-range", G_CALLBACK(+[](GtkTextBuffer* buffer, GtkTextIter* first, GtkTextIter* last, gpointer data) {
            auto& observation = *static_cast<Observation*>(data);
            GtkTextIter at;
            gtk_text_buffer_get_iter_at_mark(buffer, &at, observation.mark);
            if (gtk_text_iter_compare(first, &at) <= 0 && gtk_text_iter_compare(&at, last) < 0) observation.deleted = true;
        }), &observation);
        const auto vector = editor_state_vector(editor).value();
        edit(0, 0, "Peer ");
        const Snap with_prefix(hick_editor_replica_snapshot(peer.get()), hick_editor_release);
        const auto end = hick_editor_utf16_length(with_prefix.get()) - 2;
        edit(end, end, "!");
        const Packet both(hick_editor_replica_diff(peer.get(), vector.data(), vector.size()), hick_editor_blob_close);
        require(both && editor_apply_update(editor, {hick_editor_blob_data(both.get()), hick_editor_blob_len(both.get())}) == ReplicaUpdate::Applied,
                "Could not deliver both peer edits in one packet");
        settle_viewport();
        check_text(editor, "Peer one café 🐝\r\nlast!\r\n");
        const auto selected = editor_source_selection(editor);
        require(selected && selected->anchor == 9 && selected->caret == 13,
                "Disjoint peer edits collapsed the unchanged selected source");
        gtk_text_buffer_get_iter_at_mark(buffer, &middle, mark);
        require(!observation.deleted && gtk_text_iter_get_offset(&middle) == 11,
                "A disjoint native patch deleted or displaced the selected interior");
        g_signal_emit_by_name(editor_text_view(editor), "copy-clipboard");
        require(clipboard_text(editor) == "café", "Disjoint peer edits changed selected-source Copy");
        g_signal_handler_disconnect(buffer, handler);
        gtk_text_buffer_delete_mark(buffer, mark);
    }
    std::cout << "GTK preserved selected native interiors, PRIMARY, reading marks and Copy across eight disjoint peer packets\n";
}
#endif

</gtkhost:copy>

## Keep a real composition private while a peer edits

The Python transport driver is shared with Qt. GTK reports complete peer
selections; Qt reports peer carets, so their assertions retain those different
public capabilities. Each frontend's fixture uses its own command format and
native text action. The protocol carries observations and control commands;
source and presence still travel only through actual room WebSockets.

A standalone IME pass cannot show whether native preparation leaks a Yrs update
or whether queued room traffic destroys the native draft. Give two processes
distinct actors on the real workspace host. Extend the passive IME fixture with
room admission, observed room/presence state and explicit peer editing/suspension
commands. Candidate entry on the first editor still comes only from real IBus
server keys. The peer's insertions use its native insert-at-cursor action; it is
not a claim of physical keyboard input on that peer.

Start an ephemeral host with exact CRLF source and capture both process logs.
Keep command serials independent, publish complete state files and retain failed
observations. The process helper owns teardown even when mounting fails.

<gtkhost:copy id="editor-gtk-ime-room-processes">
"""Observe real IBus preedit while two native processes exchange real room updates."""
import json
import os
from pathlib import Path
import selectors
import subprocess
import time
import urllib.request

SOURCE = "one café 🐝 with alpha, beta, gamma, delta, epsilon, zeta, eta, theta, iota, kappa, lambda.\r\nsecond line\r\n"


def room_endpoint(host, log, until):
    with selectors.DefaultSelector() as selector:
        selector.register(host.stdout, selectors.EVENT_READ)
        deadline = time.monotonic() + 20
        while time.monotonic() < deadline:
            if not selector.select(0.1):
                if host.poll() is not None:
                    raise RuntimeError("IME workspace host exited before publishing its port")
                continue
            line = host.stdout.readline()
            log.write(line)
            log.flush()
            if line.startswith(b"HICKORY_SIMPLE_PORT "):
                port = int(line.split()[1])
                def registered():
                    try:
                        with urllib.request.urlopen(f"http://127.0.0.1:{port}/api/files", timeout=2) as response:
                            files = json.load(response)
                        return next((item["doc_id"] for item in files["tree"] if item["path"] == "room.md"), None)
                    except OSError:
                        return None
                entry = until(registered, host, "IME room was not registered by the live workspace host", 20)
                return f"ws://127.0.0.1:{port}/api/ws?doc=doc:{entry}"
    raise TimeoutError("IME workspace host did not publish its port")


class Client:
    def __init__(self, args, profile, directory, endpoint, actor, until, stop):
        self.directory, self.until, self.stop, self.serial = directory, until, stop, 0
        self.frontend = args.frontend
        self.log = directory.with_suffix(".log").open("wb")
        self.process = subprocess.Popen([str(args.editor), "--ime-room-client", profile,
            str(directory), endpoint, str(actor)], stdout=self.log, stderr=subprocess.STDOUT, start_new_session=True)
        try:
            until(lambda: (directory / "ready.json").exists(), self.process, "Native IME room client did not mount", 30)
            self.info = json.loads((directory / "ready.json").read_text())
        except BaseException:
            self.close()
            raise

    def command(self, action="snapshot"):
        self.serial += 1
        temporary = self.directory / "command.tmp"
        if self.frontend == "gtk":
            temporary.write_text(f"[command]\nserial={self.serial}\naction={action}\n")
            temporary.replace(self.directory / "command.ini")
        else:
            temporary.write_text(json.dumps({"serial": self.serial, "action": action}))
            temporary.replace(self.directory / "command.json")
        if action == "quit":
            return
        state = self.directory / f"state-{self.serial}.json"
        self.until(state.exists, self.process, "Native IME room did not acknowledge command")
        return json.loads(state.read_text())

    def wait(self, predicate, label):
        def read():
            state = self.command()
            (self.directory / "last-state.json").write_text(json.dumps(state, ensure_ascii=False, indent=2) + "\n")
            return state if predicate(state) else None
        return self.until(read, self.process, label)

    def close(self):
        self.stop(self.process)
        self.log.close()


def key(sequence):
    subprocess.run(["xdotool", "key", "--clearmodifiers", sequence], check=True)


def units(text):
    return len(text.encode("utf-16-le")) // 2

</gtkhost:copy>

Select café in the first editor and wait until the second receives that source
selection. While real Unicode preedit remains mounted, let the peer insert a
prefix and suffix, either online or after explicit suspension. Online cases wait for actual
workspace persistence before asserting the first editor still holds its draft;
offline cases prove the peer sees no hidden candidate before reconnecting.
Finish or cancel composition, converge both sources and relative selections,
then Undo locally: both independent peer insertions must survive and the
restored selection must include the prefix displacement. Redo restores
only the local candidate. For GTK, focus the peer process and Undo its suffix
while preserving its prefix and the committed local candidate; Redo must restore
only that suffix. Require both processes and the persisted source to agree after
each native shortcut. Inspect exact persisted bytes as the final boundary.
This is a room reconnect witness through the public suspend/resume API, not a
network-blackhole or platform-specific candidate-engine witness.

<gtkhost:copy id="editor-gtk-ime-room-replay">
def replay_room(args, bus, until, stop, profile, scenario, disconnected):
    directory = args.output / f"room-{profile}-{scenario}-{'reconnect' if disconnected else 'online'}"
    directory.mkdir()
    workspace = directory / "workspace"
    workspace.mkdir()
    document = workspace / "room.md"
    document.write_bytes(SOURCE.encode())
    clients = []
    with (directory / "host.log").open("wb") as log:
        host = subprocess.Popen([str(args.room_host), "--workspace-host", str(workspace), "0"],
            env={**os.environ, "HICKORY_STATE_DIR": str(directory / "host-state")}, stdin=subprocess.PIPE,
            stdout=subprocess.PIPE, stderr=log, start_new_session=True)
        try:
            endpoint = room_endpoint(host, log, until)
            for actor, name, mode in [(10001, "first", profile), (10002, "second", "rust")]:
                clients.append(Client(args, mode, directory / name, endpoint, actor, until, stop))
            first, second = clients
            def presence(state, selected):
                if args.frontend == "gtk":
                    return state["peerSelection"] == selected
                return state["peerCaret"] == (None if selected is None else selected[1])
            assert first.process.pid != second.process.pid
            subprocess.run(["xdotool", "windowfocus", "--sync", str(first.info["window"])], check=True)
            first.command("select")
            first.wait(lambda state: state["focused"] and [state["anchor"], state["caret"]] == [4, 8], "IME actor did not retain focus and selection")
            second.wait(lambda state: presence(state, [4, 8]), "Peer never received original selected source")
            if profile != "rust":
                first.wait(lambda state: state["visualRows"] > state["logicalRows"], "Collaborative IME profile did not actually wrap")
            context = bus.current_input_context()
            assert context and bus.is_global_engine_enabled()
            raw_before = (args.output / "xinput.log").read_text().count("RawKeyPress") if args.anthy else 0
            candidate = "日本" if args.anthy else "🐝"
            if args.anthy:
                subprocess.run(["xdotool", "type", "--clearmodifiers", "--delay", "60", "nihon"], check=True)
                phonetic = first.wait(lambda state: state["events"] and state["events"][-1]["preedit"] in ["にほn", "にほん"], "Collaborative Japanese phonetic preedit did not arrive")
                assert phonetic["source"] == SOURCE and [phonetic["anchor"], phonetic["caret"]] == [4, 8]
                key("space")
                active_preedit = candidate
            else:
                key("ctrl+shift+u")
                code = "20ac" if scenario == "cancel" else "1f41d"
                subprocess.run(["xdotool", "type", "--clearmodifiers", "--delay", "60", code], check=True)
                active_preedit = "u" + code
            pending = first.wait(lambda state: state["events"] and state["events"][-1]["preedit"] == active_preedit, "Real IBus preedit did not reach collaborative native control")
            assert pending["source"] == SOURCE and [pending["anchor"], pending["caret"]] == [4, 8]
            if not args.anthy:
                assert any(event.get("serverEvent", event.get("spontaneous", False)) for event in pending["keys"]), "No server key reached collaborative native control"
            if disconnected:
                second.command("offline")
                second.wait(lambda state: state["roomState"] == 2, "Peer did not become offline")
            remote = "Peer " + SOURCE[:-2] + "!\r\n"
            second.command("peer-edit")
            second.wait(lambda state: state["source"] == remote, "Peer did not author its independent insertion")
            if not disconnected:
                until(lambda: document.read_bytes() == remote.encode(), host, "Workspace never accepted peer insertion during composition")
            # Poll a fresh observation after the online host has accepted the edit.
            # This proves a queued update does not end or overwrite local preedit.
            for _ in range(3):
                retained = first.command()
                assert retained["source"] == SOURCE and [retained["anchor"], retained["caret"]] == [4, 8]
                assert retained["control"] == pending["control"] and retained["focused"]
                assert retained["events"][-1]["preedit"] == active_preedit and retained["nativeText"] == pending["nativeText"], "Peer activity ended or replaced native preedit"
                peer = second.command()
                assert peer["source"] == remote and presence(peer, None if disconnected else [9, 13]), "Private preedit leaked to peer source/presence"
            key("Escape" if scenario == "cancel" else "Return")
            if args.anthy and scenario == "cancel": key("Escape")
            local = SOURCE if scenario == "cancel" else SOURCE[:4] + candidate + SOURCE[8:]
            if disconnected:
                first.wait(lambda state: state["source"] == local, "Offline peer altered local composition outcome")
                assert second.command()["source"] == remote, "Disconnected peer received a hidden local update"
                second.command("online")
            merged = "Peer " + local[:-2] + "!\r\n"
            first_state = first.wait(lambda state: state["source"] == merged and state["roomState"] == 1, "First IME actor did not converge")
            second_state = second.wait(lambda state: state["source"] == merged and state["roomState"] == 1, "Second IME actor did not converge")
            selected = [9, 13] if scenario == "cancel" else [11, 11]
            assert [first_state["anchor"], first_state["caret"]] == selected
            second.wait(lambda state: presence(state, selected), "Final IME source selection did not reach peer")
            first.wait(lambda state: presence(state, [units(merged) - 2] * 2), "Peer caret did not rebase through composition")
            key("ctrl+z")
            first.wait(lambda state: state["source"] == remote, "Local IME Undo removed or changed the peer insertion")
            second.wait(lambda state: state["source"] == remote, "Peer did not receive local IME Undo")
            if scenario == "commit":
                first.wait(lambda state: [state["anchor"], state["caret"]] == [9, 13], "Local IME Undo did not restore rebased selected source")
                key("ctrl+shift+z")
                first.wait(lambda state: state["source"] == merged, "Local IME Redo did not restore candidate")
                second.wait(lambda state: state["source"] == merged, "Peer did not receive IME Redo")
            until(lambda: document.read_bytes() == merged.encode(), host, "Workspace persistence did not match converged IME source")
            peer_history = None
            if args.frontend == "gtk":
                subprocess.run(["xdotool", "windowfocus", "--sync", str(second.info["window"])], check=True)
                second.wait(lambda state: state["focused"], "Peer actor did not receive native focus")
                without_suffix = "Peer " + local
                key("ctrl+z")
                second.wait(lambda state: state["source"] == without_suffix, "Peer Undo changed the local composition or prefix")
                first.wait(lambda state: state["source"] == without_suffix, "First actor did not receive peer Undo")
                until(lambda: document.read_bytes() == without_suffix.encode(), host, "Workspace did not persist peer Undo")
                key("ctrl+shift+z")
                second.wait(lambda state: state["source"] == merged, "Peer Redo failed to restore only its suffix")
                first.wait(lambda state: state["source"] == merged, "First actor did not receive peer Redo")
                until(lambda: document.read_bytes() == merged.encode(), host, "Workspace did not persist peer Redo")
                peer_history = {"undoSource": without_suffix, "redoSource": merged,
                    "nativeShortcuts": True, "persisted": True}
            raw_keys = (args.output / "xinput.log").read_text().count("RawKeyPress") - raw_before if args.anthy else 0
            if args.anthy: assert raw_keys > 0, "Japanese room replay saw no raw server key event"
            result = {"profile": profile, "scenario": scenario, "disconnected": disconnected,
                "pids": [client.process.pid for client in clients], "endpoint": endpoint, "context": context,
                "source": merged, "sourceSelection": selected, "localUndoPreservedPeer": True, "peerHistory": peer_history, "rawKeyPresses": raw_keys}
            (directory / "result.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n")
            for client in clients:
                client.command("quit")
                assert client.process.wait(timeout=5) == 0
            return result
        finally:
            for client in clients:
                client.close()
            stop(host)


def run(args, bus, until, stop):
    records = [replay_room(args, bus, until, stop, profile, scenario, disconnected)
        for profile in ["rust", "rust-prose", "rust-code"]
        for scenario in ["cancel", "commit"] for disconnected in [False, True]]
    (args.output / "ime-rooms.json").write_text(json.dumps(records, ensure_ascii=False, indent=2) + "\n")
    print("Real IBus native composition retained private source through peer edits, local history and room reconnect in 12 cases.", flush=True)

</gtkhost:copy>

## Measure accessible-cache process memory and edit readiness

Use `--measure-accessible-cache INPUT NEW_DIRECTORY` on Linux GTK 4.22+ to
measure a supplied workload, independently of the broader interaction benchmark.
Retain input size/hash, actual process RSS and cumulative process high-water RSS
from `/proc/self/status`. These are whole-probe observations: source/expected
strings, GTK/Pango, captures, source checks and allocator retention all contribute.
They are not net editor allocations or a per-phase peak. The command uses native
wrap off, admits the requested accessibility work, and never constructs a full
native reference control for a large workload.

<gtkhost:copy id="editor-gtk-cache-measure-setup">
void measure_accessible_cache(GtkWindow *window, const std::filesystem::path &input,
    const std::filesystem::path &directory) {
#if GTK_CHECK_VERSION(4, 22, 0) && defined(__linux__)
    require(std::filesystem::create_directory(directory), "Supply a new cache measurement directory");
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
    const auto persist = [&] {
        require(g_key_file_save_to_file(receipt.get(), (directory / "measure.ini").c_str(), nullptr),
            "Could not save accessible-cache measurements");
    };
    const auto memory = [&](const char *group) {
        std::ifstream status("/proc/self/status");
        require(bool(status), "Linux process memory is unavailable");
        unsigned found = 0;
        for (std::string row; std::getline(status, row);) {
            if (row.starts_with("VmRSS:")) {
                g_key_file_set_uint64(receipt.get(), group, "rssKiB", std::stoull(row.substr(6))); ++found;
            } else if (row.starts_with("VmHWM:")) {
                g_key_file_set_uint64(receipt.get(), group, "processPeakRssKiB", std::stoull(row.substr(6))); ++found;
            }
        }
        require(found == 2, "Linux process memory fields are incomplete");
        persist();
    };
    memory("beforeInput");
    std::ifstream file(input, std::ios::binary); require(bool(file), "Could not read cache measurement input");
    const std::string source((std::istreambuf_iterator<char>(file)), {});
    require(!source.empty(), "Cache measurement input is empty");
    std::string expected; expected.reserve(source.size());
    for (size_t at = 0; at < source.size(); ++at) {
        if (source[at] == '\r' && at + 1 < source.size() && source[at + 1] == '\n') { expected += '\n'; ++at; }
        else if (source[at] == '\r') expected += "␍";
        else if (!source[at]) expected += "␀";
        else expected += source[at];
    }
    g_key_file_set_uint64(receipt.get(), "input", "bytes", source.size());
    char *hash = g_compute_checksum_for_data(G_CHECKSUM_SHA256, reinterpret_cast<const guchar *>(source.data()), source.size());
    g_key_file_set_string(receipt.get(), "input", "sha256", hash); g_free(hash);
    g_key_file_set_string(receipt.get(), "scope", "memory", "whole Linux probe; cumulative process high-water RSS, not per-phase peak or net editor memory");
    g_key_file_set_string(receipt.get(), "scope", "action", "native insert-at-cursor and Undo API dispatch, not physical key latency");
    g_key_file_set_string(receipt.get(), "scope", "wrap", "off");
    memory("inputAndOracle");
    auto *editor = mount(window, source); auto *view = editor_text_view(editor);
    editor_set_native_wrap(editor, GTK_WRAP_NONE);
    auto *accessible = GTK_ACCESSIBLE_TEXT(view); auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
    require(api->get_contents, "Native accessible text getter is unavailable");
    await_document_coordinates(editor);
    if (auto *activate = api->get_contents(accessible, 0, 0)) g_bytes_unref(activate);
    const auto await_ready = [&] {
        const auto deadline = g_get_monotonic_time() + 30 * G_TIME_SPAN_SECOND;
        bool ready = false;
        do {
            while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
            auto *failure = gtk_test_accessible_check_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, FALSE);
            ready = failure == nullptr; g_free(failure);
        } while (!ready && g_get_monotonic_time() < deadline);
        require(ready, "Accessible-cache work did not become ready");
    };
    await_ready();
    capture_ready_frame(window, GTK_WIDGET(view), directory / "ready.png");
    memory("initialReady");
</gtkhost:copy>

Time three admitted whole-source reads separately from byte comparison and RSS
sampling. Require exact normalized bytes and unchanged source selection/scroll.
The returned byte view is destroyed after each sample. This witnesses cache
reads rather than a native screen-reader interaction or a latency distribution.

<gtkhost:copy id="editor-gtk-cache-measure-reads">
    const auto selection = editor_source_selection(editor).value();
    const auto x = gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)));
    const auto y = gtk_adjustment_get_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view)));
    for (int sample = 0; sample < 3; ++sample) {
        const auto began = g_get_monotonic_time();
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> bytes(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
        const auto elapsed = g_get_monotonic_time() - began;
        require(bool(bytes), "Admitted cache text is unavailable");
        gsize size = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(bytes.get(), &size));
        require(std::string_view(data, size) == expected, "Admitted cache text differs from source");
        const auto group = "sample-" + std::to_string(sample);
        g_key_file_set_int64(receipt.get(), group.c_str(), "getterUs", elapsed);
        g_key_file_set_uint64(receipt.get(), group.c_str(), "returnedBytes", size);
        memory(group.c_str());
    }
    check_text(editor, source);
    const auto after = editor_source_selection(editor).value();
    require(after.anchor == selection.anchor && after.caret == selection.caret, "Cache reads moved source selection");
    require(x == gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)))
        && y == gtk_adjustment_get_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view))), "Cache reads moved reading position");
    g_key_file_set_boolean(receipt.get(), "result", "exactBytesAndReading", TRUE); persist();
</gtkhost:copy>

After a prefix edit and Undo, the cold getter must refuse obsolete text, then
return the exact current revision after preparation. Record synchronous native
API dispatch, through-ready time and the largest gap in a requested 5 ms GTK
heartbeat separately. Timer callbacks are removed by scope cleanup on failure.
RSS includes test verification allocations and cumulative earlier work. The
heartbeat does not prove a frame budget or real-key/IME responsiveness.

<gtkhost:copy id="editor-gtk-cache-measure-updates">
    struct Pulse { gint64 last = 0, maximum = 0; size_t count = 0; } pulse;
    struct Timer { guint id; ~Timer() { g_source_remove(id); } } timer{
        g_timeout_add(5, +[](gpointer value) -> gboolean {
            auto &pulse = *static_cast<Pulse *>(value); const auto now = g_get_monotonic_time();
            pulse.maximum = std::max(pulse.maximum, now - pulse.last); pulse.last = now; ++pulse.count;
            return G_SOURCE_CONTINUE;
        }, &pulse)};
    require(editor_reveal(editor, 0), "Could not place cache prefix edit");
    for (bool undo : {false, true}) {
        const char *group = undo ? "undo" : "prefixEdit";
        pulse = {g_get_monotonic_time(), 0, 0};
        const auto began = g_get_monotonic_time();
        if (undo) require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Cache prefix Undo is unavailable");
        else g_signal_emit_by_name(view, "insert-at-cursor", "Z");
        const auto action = g_get_monotonic_time() - began;
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> cold(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
        require(cold && g_bytes_get_size(cold.get()) == 0, "Cold getter exposed obsolete cached text");
        await_ready();
        const auto admitted = g_get_monotonic_time(); pulse.maximum = std::max(pulse.maximum, admitted - pulse.last);
        const auto getter = g_get_monotonic_time();
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> bytes(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
        const auto elapsed = g_get_monotonic_time() - getter;
        require(bool(bytes), "Edited cache text is unavailable");
        gsize size = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(bytes.get(), &size));
        require(undo ? std::string_view(data, size) == expected
            : size == expected.size() + 1 && data[0] == 'Z' && std::string_view(data + 1, size - 1) == expected,
            "Edited cache text differs from committed source");
        g_key_file_set_int64(receipt.get(), group, "nativeActionUs", action);
        g_key_file_set_int64(receipt.get(), group, "throughReadyUs", admitted - began);
        g_key_file_set_int64(receipt.get(), group, "getterUs", elapsed);
        g_key_file_set_int64(receipt.get(), group, "heartbeatMaxGapUs", pulse.maximum);
        g_key_file_set_uint64(receipt.get(), group, "heartbeatCount", pulse.count);
        memory(group);
        check_text(editor, undo ? source : "Z" + source);
    }
    capture_ready_frame(window, GTK_WIDGET(view), directory / "undone.png");
    g_key_file_set_boolean(receipt.get(), "result", "prefixEditUndoExact", TRUE); persist();
#else
    throw std::runtime_error("Accessible-cache memory measurement requires Linux GTK 4.22+");
#endif
}

</gtkhost:copy>

## Compare a wrapped window before the paragraph ends

EOF agreement can hide a phase error caused by slicing an oversized paragraph.
This focused diagnostic gives stock GTK the complete authored paragraph and
Hickory an independently revealed interior source position. The fixture keeps a
matching bracket beyond the mounted tail. `HICKORY_TEST_MIDDLE_PERCENT` selects
10 through 90 percent; the default is 50. `HICKORY_TEST_MIDDLE_YALIGN` selects
native vertical alignment from 0 through 1 (default 0, the viewport top).
Source coordinates come from the
fixture's independent Unicode/CRLF map. Set `HICKORY_TEST_MIDDLE_INPUT` to an
oversized single-paragraph UTF-8 file to replace the built-in fixture; the input
must satisfy the same no-NUL and paired-CRLF rules. Each native receipt retains
its path, byte length and SHA-256 so a custom replay identifies the actual input.
Allow native work to settle before
finding the requested source position, without requiring a particular hidden
prefix or layout-cache implementation.

<gtkhost:copy id="editor-gtk-middle-mount">
void check_wrapped_middle(GtkWindow *window, const std::filesystem::path &directory) {
    require(std::filesystem::create_directory(directory), "Supply a new middle receipt directory");
    std::string source = "مرحبا A(";
    for (int n = 0; n < 6000; ++n) source += "alpha beta gamma delta epsilon ";
    source += ") אב\r\n";
    const char *input_path=g_getenv("HICKORY_TEST_MIDDLE_INPUT");
    if(input_path) {
        std::ifstream file(input_path,std::ios::binary);require(bool(file),"Could not read middle probe input");
        source.assign(std::istreambuf_iterator<char>(file),{});require(!source.empty(),"Middle probe input is empty");
    }
    auto *hash=g_compute_checksum_for_data(G_CHECKSUM_SHA256,reinterpret_cast<const guchar *>(source.data()),source.size());
    const std::string input_sha256(hash);g_free(hash);
    PointerText fixture(source);
    const char *percent_text = g_getenv("HICKORY_TEST_MIDDLE_PERCENT");
    const auto percent = percent_text ? std::stoi(percent_text) : 50;
    require(percent >= 10 && percent <= 90, "Middle percentage outside focused fixture bounds");
    const auto target = fixture.native_source[(fixture.native_source.size()/100)*size_t(percent)];
    const char *align_text = g_getenv("HICKORY_TEST_MIDDLE_YALIGN");
    const double yalign = align_text ? std::stod(align_text) : 0.0;
    require(yalign >= 0.0 && yalign <= 1.0, "Middle alignment outside native bounds");
    std::vector<int> stock_cursors;
    std::vector<size_t> stock_hits;
    std::vector<uint8_t> stock_pixels;
    for (bool embedded : {false, true}) {
        GtkWidget *editor = embedded ? mount(window, source) : nullptr;
        auto *view = embedded ? editor_text_view(editor) : mount_stock_view(window, fixture.display, GTK_WRAP_WORD_CHAR);
        if (editor) { editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR); require(editor_reveal(editor, target), "Middle reveal failed"); }
        for (int turn = 0; turn < 8; ++turn) settle_viewport();
        const auto deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
        GtkTextIter point; auto *buffer = gtk_text_view_get_buffer(view); int offset = -1;
        while (g_get_monotonic_time() < deadline) {
            settle_viewport();
            if (editor) {
                for (int n = 0; n <= gtk_text_buffer_get_char_count(buffer); ++n)
                    if (editor_source_offset(editor, n) == std::optional<size_t>(target)) { offset = n; break; }
            } else offset = int(std::lower_bound(fixture.native_source.begin(), fixture.native_source.end(), target) - fixture.native_source.begin());
            if (offset >= 0) break;
        }
        require(offset >= 0, "Middle caret was not admitted");
</gtkhost:copy>

Place the same authored caret at the top of each native viewport, then collect
sixteen widget-local source hits and a physical parent-viewport raster. Wait for a
painted frame, and allow background row preparation up to five seconds to reach
the independently observed stock hit grid. Record the number of polls; do not
reissue the scroll or move the caret while waiting. A timeout still leaves the
final comparison and failing assertion. This is a readiness observation, not
proof of raster or selection parity. Record the native strong and weak cursor
rectangles relative to the viewport and compare them independently. A two-pixel
caret displacement can survive a coarse source hit grid. Keep the
full window scene and source bounds so an incorrect crop or an accidentally
mounted EOF cannot masquerade as interior parity. This setup measures settled
native geometry; it is not a responsiveness or physical-pointer-input test.

<gtkhost:copy id="editor-gtk-middle-capture">
        gtk_text_buffer_get_iter_at_offset(buffer, &point, offset); gtk_text_buffer_place_cursor(buffer, &point);
        gtk_widget_grab_focus(GTK_WIDGET(view));
        gtk_text_view_scroll_to_iter(view, &point, 0, TRUE, 0, yalign); settle_viewport();
        const auto stem = directory/(embedded ? "middle-rust" : "middle-stock");
        capture_ready_frame(window, GTK_WIDGET(window), stem.string()+"-ready-window.png");
        GdkRectangle visible;
        const auto read_hits = [&] {
            gtk_text_view_get_visible_rect(view, &visible);
            std::vector<size_t> hits;
            for (int y : {24, 72, 120, 168}) for (int x : {40, 160, 320, 480}) {
                GtkTextIter hit; gtk_text_view_get_iter_at_location(view, &hit, visible.x + x, visible.y + y);
                const auto n = gtk_text_iter_get_offset(&hit);
                hits.push_back(editor ? editor_source_offset(editor,n).value() : fixture.native_source.at(n));
            }
            return hits;
        };
        auto hits = read_hits();
        const auto ready_deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
        size_t readiness_polls = 0;
        while (editor && hits != stock_hits && g_get_monotonic_time() < ready_deadline) {
            settle_viewport();
            capture_ready_frame(window, GTK_WIDGET(window), {});
            hits = read_hits(); ++readiness_polls;
        }
        GtkTextIter insert; gtk_text_buffer_get_iter_at_mark(buffer, &insert, gtk_text_buffer_get_insert(buffer));
        GdkRectangle strong, weak; gtk_text_view_get_cursor_locations(view, &insert, &strong, &weak);
        std::vector<int> cursors;
        for (const auto &cursor : {strong, weak}) {
            cursors.push_back(cursor.x-visible.x); cursors.push_back(cursor.y-visible.y);
            cursors.push_back(cursor.width); cursors.push_back(cursor.height);
        }
        const auto pixels = capture_physical_text_view(window, view, stem.string()+".png", stem.string()+".node");
        std::ofstream receipt(stem.string()+".txt"); receipt << "target=" << target << "\nhead=" << (editor ? editor_source_offset(editor,0).value() : 0)
            << "\ntail=" << (editor ? editor_source_offset(editor,gtk_text_buffer_get_char_count(buffer)).value() : fixture.native_source.back())
            << "\nvisibleY=" << visible.y << "\nyalign=" << yalign << "\nreadinessPolls=" << readiness_polls << "\n";
        receipt << "input=" << (input_path ? input_path : "built-in-rtl") << "\ninputBytes=" << source.size()
            << "\ninputSha256=" << input_sha256 << "\n";
        for (auto hit : hits) receipt << "hit=" << hit << "\n";
        for (auto cursor : cursors) receipt << "cursor=" << cursor << "\n";
</gtkhost:copy>

Write the comparison before asserting it so a failing diagnostic leaves useful
evidence. Exact source bytes must survive the reveal, and the embedded window
must end before whole-source EOF. Check hit mapping and every RGBA byte
independently: equal hit tests cannot establish equal text placement. This is an
opt-in diagnostic and currently exposes a shipping GTK layout gap; it is not a
claim that the private rendering candidate is integrated.

<gtkhost:copy id="editor-gtk-middle-compare">
        if (!embedded) { stock_hits=hits; stock_pixels=pixels; stock_cursors=cursors; }
        else {
            check_text(editor, source);
            require(editor_source_offset(editor,gtk_text_buffer_get_char_count(buffer)).value() < fixture.native_source.back(), "Middle test retained whole-source EOF");
            size_t different = 0; for (size_t n=0;n<std::min(pixels.size(),stock_pixels.size());n+=4)
                if (!std::equal(pixels.begin()+n,pixels.begin()+n+4,stock_pixels.begin()+n)) ++different;
            std::ofstream result(directory/"comparison.txt"); result << "hitGridMatches=" << (hits==stock_hits) << "\ncursorRectanglesMatch=" << (cursors==stock_cursors) << "\nrasterDimensionsMatch=" << (pixels.size()==stock_pixels.size()) << "\nrasterDifferentPixels=" << different << "\n"; result.close();
            const auto selection = editor_source_selection(editor);
            require(selection && selection->anchor == target && selection->caret == target, "Middle row arrival changed the authored caret");
            require(cursors==stock_cursors, "Middle native cursor rectangles differ from stock");
            require(hits==stock_hits, "Middle source hit grid differs from stock");
            require(pixels==stock_pixels, "Middle physical raster differs from stock");
        }
    }
}
</gtkhost:copy>

## Compare every accessible row with an independent native paragraph

For an oversized paragraph, collect the reference in a separate process so its
whole native layout does not inflate the measured editor's peak memory. These
focused commands accept one nonempty normalized UTF-8 paragraph without NUL or
paragraph/line separators. Record its SHA-256 and the geometry-relevant stock
style; object serial numbers are not comparable between processes.

<gtkhost:copy id="editor-gtk-line-oracle-input">
#if GTK_CHECK_VERSION(4, 22, 0) && defined(__linux__)
struct NativeLineOracleRow { unsigned first, last; size_t byte_first, byte_last; };

std::string native_line_input(const std::filesystem::path &input) {
    std::ifstream file(input,std::ios::binary);require(bool(file),"Could not read native LINE input");
    std::string source((std::istreambuf_iterator<char>(file)),{});
    require(!source.empty() && source.size()<=G_MAXINT && source.find_first_of(std::string("\0\r\n",3))==std::string::npos
        && g_utf8_validate(source.data(),source.size(),nullptr),"LINE measurement needs one nonempty UTF-8 paragraph without NUL/CR/LF");
    require(source.find("\xc2\x85")==std::string::npos && source.find("\xe2\x80\xa8")==std::string::npos
        && source.find("\xe2\x80\xa9")==std::string::npos,"LINE measurement input contains a paragraph/line separator");
    require(g_utf8_strlen(source.data(),source.size())>65536,"LINE measurement needs an oversized paragraph");
    return source;
}

std::string native_line_sha256(std::string_view source) {
    auto *hash=g_compute_checksum_for_data(G_CHECKSUM_SHA256,reinterpret_cast<const guchar *>(source.data()),source.size());
    std::string result(hash);g_free(hash);return result;
}

int native_line_width(GtkTextView *view) {
    GdkRectangle visible;gtk_text_view_get_visible_rect(view,&visible);
    return visible.width-1-gtk_text_view_get_left_margin(view)-gtk_text_view_get_right_margin(view);
}

std::string native_line_style(GtkTextView *view) {
    auto *context=gtk_text_view_get_ltr_context(view);auto *map=pango_context_get_font_map(context);
    require(PANGO_IS_CAIRO_FONT_MAP(map),"LINE oracle needs a native PangoCairo map");
    auto *font=pango_font_description_to_string(pango_context_get_font_description(context));
    std::ostringstream out;
    out << native_line_width(view) << ';' << gtk_text_view_get_indent(view) << ';' << gtk_text_view_get_wrap_mode(view)
        << ';' << std::quoted(font) << ';' << std::quoted(pango_language_to_string(pango_context_get_language(context)))
        << ';' << pango_context_get_base_dir(context) << ';' << pango_context_get_base_gravity(context)
        << ';' << pango_context_get_gravity_hint(context) << ';' << pango_context_get_round_glyph_positions(context)
        << ';' << pango_cairo_font_map_get_font_type(PANGO_CAIRO_FONT_MAP(map)) << ';' << std::hexfloat
        << pango_cairo_font_map_get_resolution(PANGO_CAIRO_FONT_MAP(map)) << ';' << pango_cairo_context_get_resolution(context);
    g_free(font);
    if (const auto *matrix=pango_context_get_matrix(context)) out << ";matrix;" << matrix->xx << ';' << matrix->xy << ';' << matrix->yx << ';' << matrix->yy << ';' << matrix->x0 << ';' << matrix->y0;
    else out << ";no-matrix";
    if (const auto *options=pango_cairo_context_get_font_options(context)) out << ";options;" << cairo_font_options_get_antialias(options)
        << ';' << cairo_font_options_get_subpixel_order(options) << ';' << cairo_font_options_get_hint_style(options) << ';' << cairo_font_options_get_hint_metrics(options);
    else out << ";no-options";
    if (auto *tabs=gtk_text_view_get_tabs(view)) { auto *text=pango_tab_array_to_string(tabs);out << ";tabs;" << std::quoted(text);g_free(text);pango_tab_array_free(tabs); }
    else out << ";no-tabs";
    return out.str();
}

</gtkhost:copy>

The oracle uses the stock view's actual LTR Pango context and one complete native
layout. It never calls the chunked producer. Store both scalar ranges and byte
ranges: the measured getter must return the same boundaries and exact UTF-8,
including combining sequences and supplementary characters. Keep the reference
row file and metadata together for the measured process.

<gtkhost:copy id="editor-gtk-line-oracle-build">
void write_native_line_oracle(GtkWindow *window, const std::filesystem::path &input, const std::filesystem::path &directory) {
    require(std::filesystem::create_directory(directory),"Supply a new native LINE oracle directory");
    const auto source=native_line_input(input);
    auto *stock=mount_stock_view(window,"native row oracle",GTK_WRAP_WORD_CHAR);settle_viewport();
    const auto style=native_line_style(stock);const auto width=native_line_width(stock);
    require(width>0 && width<=G_MAXINT/PANGO_SCALE,"Native LINE oracle width is invalid");
    const std::unique_ptr<PangoLayout,decltype(&g_object_unref)> layout(pango_layout_new(gtk_text_view_get_ltr_context(stock)),g_object_unref);
    pango_layout_set_text(layout.get(),source.data(),int(source.size()));pango_layout_set_width(layout.get(),width*PANGO_SCALE);
    pango_layout_set_indent(layout.get(),gtk_text_view_get_indent(stock)*PANGO_SCALE);pango_layout_set_wrap(layout.get(),PANGO_WRAP_WORD_CHAR);
    if (auto *tabs=gtk_text_view_get_tabs(stock)) { pango_layout_set_tabs(layout.get(),tabs);pango_tab_array_free(tabs); }
    std::ofstream rows(directory/"rows.tsv",std::ios::binary);require(bool(rows),"Could not create native LINE oracle rows");
    rows << "HICKORY_NATIVE_LINE_RANGES_V1\n";
    size_t byte=0,count=0;unsigned scalar=0;
    const auto advance=[&](size_t target) { require(target>=byte && target<=source.size(),"Native LINE oracle byte range is invalid");while(byte<target) { byte=size_t(g_utf8_next_char(source.data()+byte)-source.data());++scalar; }return scalar; };
    for (auto *node=pango_layout_get_lines_readonly(layout.get());node;node=node->next) {
        const auto *line=static_cast<const PangoLayoutLine *>(node->data);
        require(line->start_index>=0 && line->length>=0,"Native LINE oracle returned a negative byte range");
        const auto first=advance(size_t(line->start_index));const auto last=advance(size_t(line->start_index)+size_t(line->length));
        rows << first << '\t' << last << '\t' << line->start_index << '\t' << size_t(line->start_index)+size_t(line->length) << '\n';++count;
    }
    rows.close();require(bool(rows),"Native LINE oracle row write failed");
    const std::unique_ptr<GKeyFile,decltype(&g_key_file_unref)> receipt(g_key_file_new(),g_key_file_unref);
    g_key_file_set_string(receipt.get(),"oracle","kind","whole native Pango paragraph; separate process from measured editor");
    g_key_file_set_string(receipt.get(),"input","sha256",native_line_sha256(source).c_str());g_key_file_set_uint64(receipt.get(),"input","bytes",source.size());
    g_key_file_set_string(receipt.get(),"native","style",style.c_str());g_key_file_set_uint64(receipt.get(),"native","rows",count);
    require(g_key_file_save_to_file(receipt.get(),(directory/"oracle.ini").c_str(),nullptr),"Could not save native LINE oracle metadata");
}

</gtkhost:copy>

Load and validate the oracle before timing the editor. Include the input and
reference records in whole-process memory figures, while excluding the separate
reference process. Retain the source revision, selection and scroll values to
prove that requesting accessible rows does not remount or edit readable content.
The heartbeat covers open and readiness, not the deliberate all-rows verification
loop that follows.

<gtkhost:copy id="editor-gtk-line-measure-setup">
void measure_accessible_rows(GtkWindow *window, const std::filesystem::path &input,
    const std::filesystem::path &oracle_directory, const std::filesystem::path &directory) {
    require(std::filesystem::create_directory(directory),"Supply a new accessible LINE measurement directory");
    const std::unique_ptr<GKeyFile,decltype(&g_key_file_unref)> receipt(g_key_file_new(),g_key_file_unref),oracle(g_key_file_new(),g_key_file_unref);
    const auto persist=[&] { require(g_key_file_save_to_file(receipt.get(),(directory/"measure.ini").c_str(),nullptr),"Could not save accessible LINE measurements"); };
    const auto memory=[&](const char *phase) {
        std::ifstream status("/proc/self/status");unsigned found=0;
        for (std::string line;std::getline(status,line);) {
            if(line.starts_with("VmRSS:")) { g_key_file_set_uint64(receipt.get(),phase,"rssKiB",std::stoull(line.substr(6)));++found; }
            if(line.starts_with("VmHWM:")) { g_key_file_set_uint64(receipt.get(),phase,"processPeakRssKiB",std::stoull(line.substr(6)));++found; }
        }
        require(found==2,"Linux LINE measurement memory fields are incomplete");persist();
    };
    memory("beforeInput");const auto source=native_line_input(input);const auto input_hash=native_line_sha256(source);
    require(g_key_file_load_from_file(oracle.get(),(oracle_directory/"oracle.ini").c_str(),G_KEY_FILE_NONE,nullptr),"Could not read native LINE oracle metadata");
    auto *expected_hash=g_key_file_get_string(oracle.get(),"input","sha256",nullptr);require(expected_hash,"Native LINE oracle input hash is missing");
    const bool same_input=input_hash==expected_hash;g_free(expected_hash);require(same_input,"Native LINE oracle input differs from measured source");
    const auto scalar_count=unsigned(g_utf8_strlen(source.data(),source.size()));
    const auto row_count=g_key_file_get_uint64(oracle.get(),"native","rows",nullptr);
    require(row_count && row_count<=size_t(scalar_count)+1,"Native LINE oracle row count is invalid");
    std::ifstream table(oracle_directory/"rows.tsv",std::ios::binary);std::string header;std::getline(table,header);
    require(header=="HICKORY_NATIVE_LINE_RANGES_V1","Native LINE oracle format is unsupported");
    std::vector<NativeLineOracleRow> expected;expected.reserve(row_count);
    for (size_t n=0;n<row_count;++n) {
        NativeLineOracleRow row;require(bool(table>>row.first>>row.last>>row.byte_first>>row.byte_last),"Native LINE oracle row is missing");
        require(row.first<=row.last && row.last<=scalar_count && row.byte_first<=row.byte_last && row.byte_last<=source.size(),"Native LINE oracle range is invalid");expected.push_back(row);
    }
    std::string trailing;require(!(table>>trailing),"Native LINE oracle has extra records");
    g_key_file_set_string(receipt.get(),"input","sha256",input_hash.c_str());g_key_file_set_uint64(receipt.get(),"input","bytes",source.size());
    g_key_file_set_string(receipt.get(),"scope","memory","whole Linux probe including input and oracle records; excludes the separate native oracle process");
    g_key_file_set_string(receipt.get(),"scope","query","direct GTKAccessibleText LINE API, not a screen-reader client");memory("inputAndOracle");
    struct Pulse {
        gint64 last=g_get_monotonic_time(),maximum=0;size_t count=0;guint timer=0;
        Pulse() { timer=g_timeout_add(5,+[](gpointer value)->gboolean { auto &p=*static_cast<Pulse *>(value);const auto now=g_get_monotonic_time();p.maximum=std::max(p.maximum,now-p.last);p.last=now;++p.count;return G_SOURCE_CONTINUE; },this); }
        void stop() { if(timer) g_source_remove(std::exchange(timer,0)); }
        ~Pulse() { stop(); }
    } pulse;
    const auto began=g_get_monotonic_time();auto *editor=mount(window,source);auto *view=editor_text_view(editor);editor_set_native_wrap(editor,GTK_WRAP_WORD_CHAR);
    capture_ready_frame(window,GTK_WIDGET(view),directory/"initial.png");g_key_file_set_int64(receipt.get(),"timing","openToPaintUs",g_get_monotonic_time()-began);
    auto *expected_style=g_key_file_get_string(oracle.get(),"native","style",nullptr);require(expected_style,"Native LINE oracle style is missing");
    const auto style=native_line_style(view);const bool same_style=style==expected_style;g_free(expected_style);
    g_key_file_set_string(receipt.get(),"native","style",style.c_str());persist();require(same_style,"Native LINE oracle style differs from measured view");
    const std::unique_ptr<HickEditorSnapshot,decltype(&hick_editor_release)> revision(hick_editor_preview_replace(editor_snapshot(editor),0,0,nullptr,0),hick_editor_release);
    require(bool(revision),"Could not retain LINE measurement source");const auto selected=editor_source_selection(editor).value();
    const auto x=gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view))),y=gtk_adjustment_get_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view)));
    auto *accessible=GTK_ACCESSIBLE_TEXT(view);auto *api=GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);require(api->get_contents && api->get_contents_at,"Native accessible LINE API is unavailable");
    memory("firstPaint");
</gtkhost:copy>

Request LINE near EOF without revealing it in the editor. While layout is
pending, read a small current-source prefix and dispatch a native cursor round
trip. Stop waiting as soon as LINE is available; unrelated logical work must not
become a readiness prerequisite. Record Busy rather than using it as that gate.
This directly exercises the GTKAccessibleText class API, not a screen-reader
client or physical-key latency.

<gtkhost:copy id="editor-gtk-line-measure-wait">
    if(auto *activate=api->get_contents(accessible,0,0)) g_bytes_unref(activate);
    const auto requested=g_get_monotonic_time();const auto deadline=requested+60*G_TIME_SPAN_SECOND;
    const unsigned prefix_length=32;const auto prefix_bytes=size_t(g_utf8_offset_to_pointer(source.data(),prefix_length)-source.data());
    size_t readable_checks=0;bool moved=false,ready=false;unsigned first=0,last=0;
    do {
        while(g_main_context_iteration(nullptr,FALSE)) {}g_usleep(1000);
        if(auto *bytes=api->get_contents_at(accessible,scalar_count-1,GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE,&first,&last)) { g_bytes_unref(bytes);ready=true;break; }
        if(auto *bytes=api->get_contents(accessible,0,prefix_length)) {
            gsize length=0;const auto *text=g_bytes_get_data(bytes,&length);const bool matches=length==prefix_bytes && std::memcmp(text,source.data(),length)==0;g_bytes_unref(bytes);
            require(matches,"Readable source prefix changed during LINE preparation");++readable_checks;
            if(!moved) {
                g_printerr("LINE_WAIT_NATIVE_INPUT time_us=%" G_GINT64_FORMAT "\n",g_get_monotonic_time());
                const auto action=g_get_monotonic_time();g_signal_emit_by_name(view,"move-cursor",GTK_MOVEMENT_LOGICAL_POSITIONS,1,FALSE);
                const auto forward=editor_source_selection(editor).value();require(forward.caret>selected.caret,"Native cursor did not move while LINE was pending");
                g_signal_emit_by_name(view,"move-cursor",GTK_MOVEMENT_LOGICAL_POSITIONS,-1,FALSE);
                g_key_file_set_int64(receipt.get(),"inputAction","rightLeftDispatchUs",g_get_monotonic_time()-action);moved=true;
            }
        }
    } while(g_get_monotonic_time()<deadline);
    pulse.stop();g_key_file_set_boolean(receipt.get(),"rows","ready",ready);g_key_file_set_uint64(receipt.get(),"rows","readablePrefixChecks",readable_checks);
    g_key_file_set_int64(receipt.get(),"timing","lineWaitUs",g_get_monotonic_time()-requested);g_key_file_set_uint64(receipt.get(),"heartbeat","count",pulse.count);g_key_file_set_int64(receipt.get(),"heartbeat","maximumGapUs",pulse.maximum);
    auto *busy=gtk_test_accessible_check_state(GTK_ACCESSIBLE(view),GTK_ACCESSIBLE_STATE_BUSY,TRUE);g_key_file_set_boolean(receipt.get(),"rows","busyAtReturn",busy==nullptr);g_free(busy);
    memory("lineReady");require(ready,"Accessible LINE did not become ready within its deadline");require(readable_checks && moved,"No readable source/native input was observed while LINE was pending");
</gtkhost:copy>

Compare every cached row with the oracle, including bytes, before checking that
source revision, directed selection and reading position survived. Record getter
latency separately from this validation loop. Close the native view and report
its weak-pointer release along with observed RSS. No allocator trim belongs in
the measured application path.

<gtkhost:copy id="editor-gtk-line-measure-verify">
    const auto verify_began=g_get_monotonic_time();gint64 maximum_getter=0;size_t verified=0;
    for(const auto &row:expected) {
        first=last=G_MAXUINT;const auto query=g_get_monotonic_time();auto *bytes=api->get_contents_at(accessible,row.first,GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE,&first,&last);
        maximum_getter=std::max(maximum_getter,g_get_monotonic_time()-query);
        gsize size=0;const auto *text=bytes ? g_bytes_get_data(bytes,&size) : nullptr;
        const bool matches=bytes && first==row.first && last==row.last && size==row.byte_last-row.byte_first && std::memcmp(text,source.data()+row.byte_first,size)==0;
        if(bytes) g_bytes_unref(bytes);
        if(!matches) {
            g_key_file_set_uint64(receipt.get(),"mismatch","row",verified);g_key_file_set_uint64(receipt.get(),"mismatch","expectedFirst",row.first);g_key_file_set_uint64(receipt.get(),"mismatch","expectedLast",row.last);
            g_key_file_set_uint64(receipt.get(),"mismatch","actualFirst",first);g_key_file_set_uint64(receipt.get(),"mismatch","actualLast",last);persist();require(false,"Accessible LINE differs from whole native oracle");
        }
        ++verified;
    }
    g_key_file_set_uint64(receipt.get(),"rows","verified",verified);g_key_file_set_int64(receipt.get(),"timing","verifyAllRowsUs",g_get_monotonic_time()-verify_began);g_key_file_set_int64(receipt.get(),"timing","maximumCachedGetterUs",maximum_getter);
    check_text(editor,source);const auto after=editor_source_selection(editor).value();
    require(hick_editor_snapshot_matches(revision.get(),editor_snapshot(editor)) && after.anchor==selected.anchor && after.caret==selected.caret,"LINE preparation changed source revision or selection");
    require(x==gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view))) && y==gtk_adjustment_get_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view))),"LINE preparation moved the reading position");
    capture_ready_frame(window,GTK_WIDGET(view),directory/"ready.png");memory("verified");
    GtkWidget *weak=GTK_WIDGET(view);g_object_add_weak_pointer(G_OBJECT(view),reinterpret_cast<gpointer *>(&weak));gtk_window_set_child(window,nullptr);settle_viewport();
    g_key_file_set_boolean(receipt.get(),"lifetime","nativeViewReleased",weak==nullptr);if(weak) g_object_remove_weak_pointer(G_OBJECT(weak),reinterpret_cast<gpointer *>(&weak));memory("afterClose");
}
#endif

</gtkhost:copy>

## Select one focused GTK replay

Keep benchmark dispatch explicit so normal behavior checks do not accidentally
run a workload measurement, and measurement does not claim native parity.

<gtkhost:copy id="editor-gtk-verifier-main">
int main(int argc, char **argv) {
    g_set_prgname(argv[0]);
    if (argc == 4 && std::string_view(argv[1]) == "--measure-accessible-cache") {
        try {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            measure_accessible_cache(window, argv[2], argv[3]);
            gtk_window_destroy(window); return 0;
        } catch (const std::exception &error) { std::cerr << error.what() << "\n"; return 1; }
    }
    try {
        if ((argc==4 && std::string_view(argv[1])=="--accessible-row-oracle")
            || (argc==5 && std::string_view(argv[1])=="--measure-accessible-rows")) {
#if GTK_CHECK_VERSION(4, 22, 0) && defined(__linux__)
            require(gtk_init_check(),"GTK could not open a display");auto *window=GTK_WINDOW(gtk_window_new());gtk_window_set_default_size(window,560,216);
            if(argc==4) write_native_line_oracle(window,argv[2],argv[3]);else measure_accessible_rows(window,argv[2],argv[3],argv[4]);
            gtk_window_destroy(window);return 0;
#else
            throw std::runtime_error("Accessible LINE measurement requires Linux GTK 4.22+");
#endif
        }
        if (argc == 3 && std::string_view(argv[1]) == "--wrapped-middle-only") {
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_wrapped_middle(window, argv[2]); gtk_window_destroy(window); return 0;
        }
        if (argc == 6 && std::string_view(argv[1]) == "--ime-room-client")
            return service_ime_client(argv[2], argv[3], argv[4], static_cast<uint32_t>(std::stoul(argv[5])));
        if (argc == 4 && std::string_view(argv[1]) == "--accessibility-language-cancel") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_accessible_language_cancel(window, argv[2], argv[3]);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 4 && std::string_view(argv[1]) == "--accessibility-logical-close") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_accessible_logical_close(window, argv[2], argv[3]);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 4 && std::string_view(argv[1]) == "--accessibility-live-cache") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_accessible_live_cache(window, argv[2], argv[3]);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 4 && std::string_view(argv[1]) == "--ime-client")
            return service_ime_client(argv[2], argv[3]);
        if (argc == 4 && std::string_view(argv[1]) == "--accessibility-index-lifecycle") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 320, 216);
            check_accessible_index_lifecycle(window, argv[2], argv[3]);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--capture-readiness-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new capture readiness directory");
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 320, 216);
            check_capture_readiness(window, directory); gtk_window_destroy(window); return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "--ime-lifecycle-only") {
            require(gtk_init_check(), "GTK could not open a display");
            auto* window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 320, 216);
            check_ime_lifecycle(window);
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "--document-coordinates-only") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 800, 500);
            check_document_coordinates(window); check_document_coordinate_notifications(window);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--plain-atomic-actions") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 320, 216);
            check_plain_atomic_actions(window, argv[2]); gtk_window_destroy(window); return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "--plain-only") {
#if !defined(HICK_EDITOR_GTK_MARKDOWN) && !defined(HICK_EDITOR_GTK_COLLABORATION)
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 640, 360);
            check_plain_editor(window);
            gtk_window_destroy(window);
            return 0;
#else
            throw std::runtime_error("The plain replay requires Markdown and collaboration disabled");
#endif
        }
        if (argc == 3 && std::string_view(argv[1]) == "--primary-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK PRIMARY capture directory");
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 500, 200);
            check_primary_gestures(window, directory);
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--paragraph-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK paragraph capture directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 300, 500);
            check_prose_paragraphs(window, directory);
            gtk_window_set_default_size(window, 560, 216);
            check_paragraph_reading(window, directory);
#ifdef HICK_EDITOR_GTK_COLLABORATION
            gtk_window_set_default_size(window, 560, 216);
            const auto replicas = directory / "replicas";
            require(std::filesystem::create_directory(replicas), "Could not create paragraph peer captures");
            check_paragraph_reading(window, replicas, true);
#endif
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--prose-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK prose capture directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 190, 700);
            check_balanced_prose(window, directory);
            gtk_window_set_default_size(window, 560, 216);
            check_wrap_reading_position(window, true);
            check_composition(window, true);
#ifdef HICK_EDITOR_GTK_COLLABORATION
            check_balanced_prose_replicas(window);
#endif
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 3 && (std::string_view(argv[1]) == "--accessibility-granularity-only"
            || std::string_view(argv[1]) == "--accessibility-boundary-corpus-only"
            || std::string_view(argv[1]) == "--accessibility-logical-only"
            || std::string_view(argv[1]) == "--accessibility-unwrapped-only"
            || std::string_view(argv[1]) == "--accessibility-cursor-gaps-only"
            || std::string_view(argv[1]) == "--accessibility-cursor-sparse-only"
            || std::string_view(argv[1]) == "--accessibility-separator-logical-only"
            || std::string_view(argv[1]) == "--accessibility-separator-rows-only"
            || std::string_view(argv[1]) == "--accessibility-separator-rows-unwrapped-only")) {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new granularity directory");
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_accessible_granularity(window, directory, std::string_view(argv[1]) == "--accessibility-boundary-corpus-only",
                std::string_view(argv[1]) == "--accessibility-logical-only"
                    || std::string_view(argv[1]) == "--accessibility-cursor-gaps-only"
                    || std::string_view(argv[1]) == "--accessibility-cursor-sparse-only"
                    || std::string_view(argv[1]) == "--accessibility-separator-logical-only",
                std::string_view(argv[1]) == "--accessibility-unwrapped-only"
                    || std::string_view(argv[1]) == "--accessibility-separator-rows-unwrapped-only",
                std::string_view(argv[1]) == "--accessibility-separator-logical-only"
                    || std::string_view(argv[1]) == "--accessibility-separator-rows-only"
                    || std::string_view(argv[1]) == "--accessibility-separator-rows-unwrapped-only",
                std::string_view(argv[1]) == "--accessibility-cursor-sparse-only" ? 2
                    : std::string_view(argv[1]) == "--accessibility-cursor-gaps-only" ? 1 : 0);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--accessibility-attributes-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new attribute directory");
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_accessible_attributes(window, directory); gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && (std::string_view(argv[1]) == "--accessibility-window-only"
            || std::string_view(argv[1]) == "--accessibility-multiline-only"
            || std::string_view(argv[1]) == "--eof-alignment-only")) {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new accessible window directory");
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_accessible_window(window, directory, std::string_view(argv[1]) != "--accessibility-window-only",
                std::string_view(argv[1]) == "--eof-alignment-only");
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--accessibility-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK accessibility directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 560, 216);
            check_accessible_text(window, directory);
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--horizontal-source-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK horizontal-source directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 800, 500);
            check_horizontal_source(window, directory); gtk_window_destroy(window); return 0;
        }
        if (argc == 4 && (std::string_view(argv[1]) == "--benchmark" || std::string_view(argv[1]) == "--benchmark-wheel")) {
            benchmark_gtk(argv[2], argv[3], std::string_view(argv[1]) == "--benchmark-wheel");
            return 0;
        }
#ifdef HICK_EDITOR_GTK_COLLABORATION
        if (argc == 3 && std::string_view(argv[1]) == "--composing-replicas-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new composing-replicas directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_composing_replicas(window, directory); gtk_window_destroy(window); return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "--replicas-only") {
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 800, 500);
            check_collaboration(window);
            check_selection_island(window);
            gtk_window_destroy(window);
            return 0;
        }
#endif
        if (argc == 2 && std::string_view(argv[1]) == "--code-wrap-only") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 360, 216);
            check_code_wrap(window);
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "--wrap-only") {
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 560, 216);
            check_native_wrap(window);
            check_wrapped_window_edges(window);
            check_wrap_reading_position(window);
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 4 && (std::string_view(argv[1]) == "--wrapped-eof-context-only"
            || std::string_view(argv[1]) == "--wrapped-eof-raster-only"
            || std::string_view(argv[1]) == "--wrapped-eof-physical-raster-only")) {
            const bool physical_raster = std::string_view(argv[1]) == "--wrapped-eof-physical-raster-only";
            const bool raster_required = physical_raster || std::string_view(argv[1]) == "--wrapped-eof-raster-only";
            const std::string_view context = argv[2];
            require(context == "ltr" || context == "rtl" || context == "override" || context == "override-pop"
                || context == "override-nested" || context == "override-rtl" || context == "override-isolate"
                || context == "isolate-rtl" || context == "isolate-nested" || context == "isolate-pop" || context == "fsi-ltr"
                || context == "fsi-rtl" || context == "fsi-skip" || context == "overflow" || context == "overflow-pop"
                || context == "overflow-isolate-pop" || context == "overflow-neutral-isolate-pop" || context == "overflow-isolate-post" || context == "overflow-unwind" || context == "overflow-budget" || context == "implicit-digits"
                || context == "implicit-aligned" || context == "implicit-isolate" || context == "implicit-latin" || context == "implicit-bracket" || context == "implicit-bracket-nested" || context == "implicit-bracket-unicode" || context == "implicit-bracket-closed" || context == "implicit-bracket-numbers" || context == "implicit-bracket-preceding-number", "Unknown EOF context case");
            const auto directory = std::filesystem::path(argv[3]);
            require(std::filesystem::create_directory(directory), "Supply a new EOF context directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_pointer_vertical(window, directory, true, true, false, false, false, false, true, true, context, raster_required, physical_raster);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--wrapped-eof-geometry-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new EOF geometry directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_pointer_vertical(window, directory, true, true, false, false, false, false, true, true);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && (std::string_view(argv[1]) == "--pointer-word-backward-only"
            || std::string_view(argv[1]) == "--pointer-word-oversized-backward-only")) {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new backward-word directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_pointer_vertical(window, directory, std::string_view(argv[1]) == "--pointer-word-oversized-backward-only",
                true, false, false, false, false, true);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--primary-reader") {
            require(gtk_init_check(), "PRIMARY reader could not open a display");
            auto *window = gtk_window_new();
            const auto text = clipboard_text(window, true);
            require(g_file_set_contents(argv[2], text.data(), text.size(), nullptr), "Could not retain independent PRIMARY bytes");
            gtk_window_destroy(GTK_WINDOW(window)); return 0;
        }
        if (argc == 4 && std::string_view(argv[1]) == "--primary-export-case") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new PRIMARY profile directory");
            require(gtk_init_check(), "PRIMARY profile could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_primary_export(window, directory, argv[3]); gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--primary-export-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new PRIMARY export directory");
            require(gtk_init_check(), "GTK could not open a display");
            bool passed = true;
            for (bool wide : {false, true}) for (bool embedded : {false, true}) for (bool read_only : {false, true}) {
                const auto profile = std::string(wide ? "wide-" : "rows-") + (embedded ? "embedded" : "stock") + (read_only ? "-readonly" : "-editable");
                passed = read_primary_process(directory / profile, profile) && passed;
            }
            require(passed, "A PRIMARY export profile failed; inspect its retained receipts");
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--whole-selection-ime-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new whole-selection IME directory");
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_whole_selection_ime(window, directory); gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--buffer-ends-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new buffer-end directory");
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_buffer_ends(window, directory); gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && (std::string_view(argv[1]) == "--pointer-vertical-only" || std::string_view(argv[1]) == "--pointer-wrapped-line-only"
            || std::string_view(argv[1]) == "--pointer-vertical-fast-only" || std::string_view(argv[1]) == "--pointer-wrapped-line-fast-only"
            || std::string_view(argv[1]) == "--pointer-code-fast-only" || std::string_view(argv[1]) == "--pointer-prose-fast-only" || (std::string_view(argv[1]) == "--pointer-prose-late-only" || std::string_view(argv[1]) == "--pointer-prose-continuous-only"))) {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK vertical-pointer directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, (std::string_view(argv[1]) == "--pointer-prose-fast-only" || (std::string_view(argv[1]) == "--pointer-prose-late-only" || std::string_view(argv[1]) == "--pointer-prose-continuous-only")) ? 150 : 560, 216);
            const std::string_view mode(argv[1]);
            check_pointer_vertical(window, directory, mode == "--pointer-wrapped-line-only" || mode == "--pointer-wrapped-line-fast-only",
                mode == "--pointer-vertical-fast-only" || mode == "--pointer-wrapped-line-fast-only" || mode == "--pointer-code-fast-only"
                    || mode == "--pointer-prose-fast-only" || (mode == "--pointer-prose-late-only" || mode == "--pointer-prose-continuous-only"),
                mode == "--pointer-code-fast-only", mode == "--pointer-prose-fast-only" || (mode == "--pointer-prose-late-only" || mode == "--pointer-prose-continuous-only"),
                (mode == "--pointer-prose-late-only" || mode == "--pointer-prose-continuous-only"), mode == "--pointer-prose-continuous-only");
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && (std::string_view(argv[1]) == "--pointer-window-only" || std::string_view(argv[1]) == "--pointer-window-rounded-only")) {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK pointer-window directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 560, 216);
            check_pointer_windows(window, directory, std::string_view(argv[1]) == "--pointer-window-rounded-only");
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && (std::string_view(argv[1]) == "--pointer-only" || std::string_view(argv[1]) == "--pointer-word-only")) {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK pointer directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 560, 216);
            check_pointer_parity(window, directory, std::string_view(argv[1]) == "--pointer-word-only"); gtk_window_destroy(window); return 0;
        }
        if ((argc == 2 || argc == 3) && std::string_view(argv[1]) == "--native-parity-only") {
            const auto directory = argc == 3 ? std::filesystem::path(argv[2]) : std::filesystem::path{};
            if (!directory.empty())
                require(std::filesystem::create_directory(directory), "Supply a new GTK capture directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 560, 216);
            check_native_action_parity(window, directory);
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--find-only") {
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 800, 500);
            check_find(window, argv[2]);
#ifdef HICK_EDITOR_GTK_COLLABORATION
            check_replica_find(window);
#endif
            gtk_window_destroy(window);
            return 0;
        }
#ifdef HICK_EDITOR_GTK_MARKDOWN
        if ((argc == 3 || argc == 5) && std::string_view(argv[1]) == "--rich-prose-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK rich prose capture directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 300, 280);
            check_rich_prose(window, directory, argc == 5 ? argv[3] : nullptr, argc == 5 ? argv[4] : nullptr);
            gtk_window_destroy(window);
            return 0;
        }
        const bool opening_rich = (argc == 3 || argc == 4) && std::string_view(argv[1]) == "--opening-markdown-only";
        const bool opening_x11 = argc == 6 && std::string_view(argv[1]) == "--opening-markdown-x11";
        const bool opening_math = argc == 6 && (std::string_view(argv[1]) == "--opening-markdown-mathjax" || opening_x11);
        if (opening_rich || opening_math || (argc == 2 && std::string_view(argv[1]) == "--rich-only")) {
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 800, 500);
            if (opening_rich || opening_math) {
                const auto directory = argc >= 4 ? std::filesystem::path(argv[3]) : std::filesystem::path{};
                require(directory.empty() || std::filesystem::create_directory(directory), "Supply a new staged GTK opening directory");
                check_opening_rich(window, argv[2], directory, opening_math ? argv[4] : nullptr, opening_math ? argv[5] : nullptr, opening_x11);
            } else {
                check_tables(window);
                check_equations(window);
                check_dense_wrapped_equations(window);
            }
            gtk_window_destroy(window);
            return 0;
        }
#endif
        if (argc == 2 && std::string_view(argv[1]) == "--composition-only") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 640, 360);
            check_composition(window);
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "--large-input-only") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 800, 500);
            check_large_input(window);
            gtk_window_destroy(window);
            return 0;
        }
#ifdef HICK_EDITOR_GTK_ROOMS
        if (argc == 5 && std::string_view(argv[1]) == "--room-process") {
            require(std::string_view(argv[2]) == "first" || std::string_view(argv[2]) == "second",
                    "Supply first or second as the independent room actor");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            check_room_process(std::string_view(argv[2]) == "first", argv[3], argv[4]);
            return 0;
        }
        if (argc == 5 && std::string_view(argv[1]) == "--whole-composing-room-only") {
            const auto directory = std::filesystem::path(argv[3]);
            require(std::filesystem::create_directory(directory), "Supply a new whole-composition room directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            check_whole_composing_room(argv[2], directory, argv[4]); return 0;
        }
        const bool direct_room = argc == 3 && std::string_view(argv[1]) == "--room-only";
        const bool dropped_room = argc == 5 && std::string_view(argv[1]) == "--room-drop-only";
        if (direct_room || dropped_room) {
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            if (dropped_room)
                check_live_room(argv[2], argv[3], argv[4]);
            else
                check_live_room(argv[2]);
            return 0;
        }
#endif
        require(argc == 2 || argc == 4, "Supply the .NET demo README, optionally followed by Node and MathJax helper paths");
        require(gtk_init_check(), "GTK could not open a display");
        g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
        auto *window = GTK_WINDOW(gtk_window_new());
        gtk_window_set_default_size(window, 800, 500);

        check_scrolling(window, false);
        check_scrolling(window, true);
        check_native_wrap(window);
#ifdef HICK_EDITOR_GTK_COLLABORATION
        check_collaboration(window);
#endif
#ifdef HICK_EDITOR_GTK_MARKDOWN
        check_tables(window);
        check_equations(window);
        check_dense_wrapped_equations(window);
        if (argc == 4)
            check_mathjax(window, argv[2], argv[3]);
#endif
        auto *small = mount(window, "😀a\r\nbbbb\r\n");
        require(!editor_reveal(small, 1), "Accepted the middle of a surrogate pair");
        require(!editor_reveal(small, 4), "Accepted the middle of CRLF");
        require(editor_reveal(small, 6), "Could not reveal a repeated character");
        g_signal_emit_by_name(editor_text_view(small), "insert-at-cursor", "X\n");
        check_text(small, "😀a\r\nbX\r\nbbb\r\n");
        GtkTextIter first, end;
        gtk_text_buffer_get_iter_at_offset(native(small), &first, 2);
        gtk_text_buffer_get_iter_at_offset(native(small), &end, 3);
        gtk_text_buffer_delete(native(small), &first, &end);
        check_text(small, "😀abX\r\nbbb\r\n");
        auto *view = GTK_WIDGET(editor_text_view(small));
        require(gtk_widget_activate_action(view, "text.undo", nullptr), "Native undo was unavailable");
        check_text(small, "😀a\r\nbX\r\nbbb\r\n");
        require(gtk_widget_activate_action(view, "text.redo", nullptr), "Native redo was unavailable");
        check_text(small, "😀abX\r\nbbb\r\n");

        gtk_text_buffer_get_iter_at_offset(native(small), &first, 3);
        gtk_text_buffer_get_iter_at_offset(native(small), &end, 2);
        gtk_text_buffer_select_range(native(small), &end, &first);
        gtk_text_buffer_begin_user_action(native(small));
        gtk_text_buffer_delete_selection(native(small), TRUE, TRUE);
        gtk_text_buffer_insert_at_cursor(native(small), "qr", 2);
        gtk_text_buffer_end_user_action(native(small));
        check_text(small, "😀aqrX\r\nbbb\r\n");
        gtk_widget_activate_action(view, "text.undo", nullptr);
        check_text(small, "😀abX\r\nbbb\r\n");
        gtk_text_buffer_get_iter_at_mark(native(small), &first, gtk_text_buffer_get_insert(native(small)));
        gtk_text_buffer_get_iter_at_mark(native(small), &end, gtk_text_buffer_get_selection_bound(native(small)));
        require(gtk_text_iter_get_offset(&first) == 2 && gtk_text_iter_get_offset(&end) == 3,
                "Undo did not restore the directed selection");
        gtk_text_buffer_begin_user_action(native(small));
        gtk_text_buffer_delete_selection(native(small), TRUE, TRUE);
        const std::string oversized(32769, 'x');
        gtk_text_buffer_insert_at_cursor(native(small), oversized.data(), oversized.size());
        gtk_text_buffer_end_user_action(native(small));
        check_text(small, "😀abX\r\nbbb\r\n");
        gtk_widget_activate_action(view, "text.redo", nullptr);
        check_text(small, "😀aqrX\r\nbbb\r\n");
        gtk_text_view_set_editable(editor_text_view(small), FALSE);
        gtk_widget_activate_action(view, "text.undo", nullptr);
        check_text(small, "😀aqrX\r\nbbb\r\n");
        gtk_text_view_set_editable(editor_text_view(small), TRUE);
        gtk_widget_activate_action(view, "text.undo", nullptr);
        check_text(small, "😀abX\r\nbbb\r\n");
        g_signal_emit_by_name(editor_text_view(small), "select-all", TRUE);
        g_signal_emit_by_name(editor_text_view(small), "copy-clipboard");
        require(clipboard_text(small) == "😀abX\r\nbbb\r\n", "Clipboard lost authored CRLF");
        g_signal_emit_by_name(editor_text_view(small), "select-all", FALSE);
        g_signal_emit_by_name(editor_text_view(small), "paste-clipboard");
        gtk_text_buffer_get_iter_at_offset(native(small), &first, 1);
        gtk_text_buffer_place_cursor(native(small), &first);
        require(clipboard_text(small) == "😀abX\r\nbbb\r\n", "Could not drain the clipboard read");
        check_text(small, "😀abX\r\nbbb\r\n");
        g_signal_emit_by_name(editor_text_view(small), "paste-clipboard");

        const std::string with_nul("a\0b\n", 4);
        auto *nul = mount(window, with_nul);
        g_signal_emit_by_name(editor_text_view(nul), "select-all", TRUE);
        g_signal_emit_by_name(editor_text_view(nul), "cut-clipboard");
        check_text(nul, with_nul);
        require(clipboard_text(nul) == "😀abX\r\nbbb\r\n", "Refused cut replaced the clipboard");

        const std::string long_line(70000, 'a');
        auto *long_editor = mount(window, long_line);
        require(editor_reveal(long_editor, long_line.size()), "Could not reveal the end of a long logical line");
        require(gtk_text_buffer_get_char_count(native(long_editor)) > 0 &&
                gtk_text_buffer_get_char_count(native(long_editor)) <= 32768,
                "Long-line navigation did not keep bounded context around the caret");
        g_signal_emit_by_name(editor_text_view(long_editor), "select-all", TRUE);
        g_signal_emit_by_name(editor_text_view(long_editor), "backspace");
        check_text(long_editor, "");

        std::ifstream fixture(argv[1], std::ios::binary);
        std::string document((std::istreambuf_iterator<char>(fixture)), {});
        require(!document.empty(), "The .NET fixture was empty");
        std::string large;
        for (int index = 0; index < 128; ++index) {
            large += document;
            large += '\n';
        }
        large += "GTK workload end";
        auto *editor = mount(window, large);
        auto *buffer = native(editor);
        require(gtk_text_buffer_get_char_count(buffer) <= 32768, "Initial window exceeded its budget");
        const auto length = hick_editor_utf16_length(editor_snapshot(editor));
        gtk_adjustment_set_value(editor_source_rows(editor),
                                 hick_editor_line_count(editor_snapshot(editor)) - 1);
        require(gtk_text_buffer_get_char_count(buffer) <= 32768, "Tail window exceeded its budget");
        require(editor_reveal(editor, length), "Could not navigate to the end of the large source");
        g_signal_emit_by_name(editor_text_view(editor), "insert-at-cursor", "!");
        check_text(editor, large + "!");
        auto *large_view = GTK_WIDGET(editor_text_view(editor));
        require(editor_reveal(editor, 0), "Could not return to the head of the large source");
        gtk_widget_activate_action(large_view, "text.undo", nullptr);
        check_text(editor, large);
        require(gtk_adjustment_get_value(editor_source_rows(editor)) ==
                    hick_editor_line_count(editor_snapshot(editor)) - 1,
                "Undo did not remount the source row where the edit happened");
        gtk_widget_activate_action(large_view, "text.redo", nullptr);
        check_text(editor, large + "!");
        gtk_widget_activate_action(large_view, "text.undo", nullptr);
        g_signal_emit_by_name(editor_text_view(editor), "insert-at-cursor", "?");
        gtk_widget_activate_action(large_view, "text.redo", nullptr);
        check_text(editor, large + "?");
        require(editor_reveal(editor, 0), "Could not return to the head for Select All");
        gtk_widget_activate_action(large_view, "selection.select-all", nullptr);
        gtk_adjustment_set_value(editor_source_rows(editor),
                                 hick_editor_line_count(editor_snapshot(editor)) - 1);
        const auto selected_row = gtk_adjustment_get_value(editor_source_rows(editor));
        require(gtk_text_buffer_get_char_count(buffer) <= 32768, "Select All mounted too much source");
        g_signal_emit_by_name(editor_text_view(editor), "cut-clipboard");
        check_text(editor, "");
        require(clipboard_text(editor) == large + "?", "Cut copied only the mounted source window");
        g_signal_emit_by_name(editor_text_view(editor), "paste-clipboard");
        await_text(editor, large + "?");
        require(gtk_text_buffer_get_char_count(buffer) <= 32768, "Paste mounted too much source");
        gtk_widget_activate_action(large_view, "text.undo", nullptr);
        check_text(editor, "");
        gtk_widget_activate_action(large_view, "text.undo", nullptr);
        check_text(editor, large + "?");
        require(gtk_adjustment_get_value(editor_source_rows(editor)) == selected_row,
                "Undo moved away from the selected source row");
        g_signal_emit_by_name(editor_text_view(editor), "backspace");
        check_text(editor, "");
        gtk_widget_activate_action(large_view, "text.undo", nullptr);
        check_text(editor, large + "?");
        std::cout << "Edited and replayed history on " << large.size() << " source bytes with "
                  << gtk_text_buffer_get_char_count(buffer) << " GTK characters mounted at the tail\n";
        gtk_window_destroy(window);
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
</gtkhost:copy>

## Observe source text events through external AT-SPI

Use `--fixture lines` to compare 1,400 short Unicode CRLF lines across mounted
windows; the default oversized paragraph remains a separate required check.
Wait for whole-source accessibility readiness while requiring the initial native
source text to be present. `--text-case` selects ASCII, astral replacement,
combining input or Return. Do not treat a short-line pass as oversized semantic
or native row-layout admission.

Run `/usr/bin/python3 crates/hick-editor/examples/gtk/verify_atspi_events.py VERIFIER NEWDIR --xvfb PATH` on Linux with GTK 4.22+, Python GI/Atspi 2.0,
`xdotool`, `dbus-run-session`, and Xvfb. It drives the verifier's existing
`--ime-client` protocol; no user desktop or shared D-Bus session is reused.
The new receipt directory records process IDs, terminal status, logs, source
snapshots, screenshots and the external event stream. A timeout fails the run.

Own a fresh X server and session bus, clear inherited accessibility/Wayland bus
addresses, and always reap owned processes. Launch both stock and embedded
clients inside that same isolated environment so keyboard and AT-SPI observations
refer to actual native controls. Keep the GI-dependent driver in a child mode
using the same Python executable; invoke this script with the interpreter that
has the platform GI packages.

<gtkhost:copy id="editor-gtk-atspi-event-processes">
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import time

def run_private(binary, out, xvfb, timeout, text_case, fixture):
    out.mkdir(exist_ok=False)
    receipt = {'binary': str(binary), 'binarySha256': hashlib.sha256(binary.read_bytes()).hexdigest(), 'timeoutSeconds': timeout, 'backend': 'X11', 'renderer': 'cairo', 'accessibility': 'AT-SPI', 'textCase': text_case, 'fixture': fixture}
    began = time.monotonic()
    code = 1

    def save():
        receipt['elapsedSeconds'] = time.monotonic() - began
        (out / 'run.json').write_text(json.dumps(receipt, indent=2) + '\n')
    with (out / 'xvfb.log').open('wb') as log:
        display = subprocess.Popen([xvfb, '-displayfd', '1', '-screen', '0', '1280x900x24', '-nolisten', 'tcp'], stdout=subprocess.PIPE, stderr=log, text=True, start_new_session=True)
        try:
            number = display.stdout.readline().strip()
            assert number.isdecimal(), 'Xvfb did not publish a display'
            receipt.update(display=':' + number, xvfbPid=display.pid)
            env = dict(os.environ, DISPLAY=':' + number, GDK_BACKEND='x11', GTK_A11Y='atspi', GTK_IM_MODULE='simple', GSK_RENDERER='cairo', GTK_USE_PORTAL='0', GIO_USE_PORTALS='0', XDG_SESSION_TYPE='x11')
            for name in ('WAYLAND_DISPLAY', 'DBUS_SESSION_BUS_ADDRESS', 'AT_SPI_BUS_ADDRESS'):
                env.pop(name, None)
            with (out / 'driver.log').open('wb') as driver_log:
                driver = subprocess.Popen(['dbus-run-session', '--', sys.executable, str(Path(__file__).resolve()), str(binary), str(out), '--driver', '--text-case', text_case, '--fixture', fixture], env=env, stdout=driver_log, stderr=subprocess.STDOUT, start_new_session=True)
                receipt.update(driverPid=driver.pid, status='running')
                save()
                try:
                    code = driver.wait(timeout=timeout)
                    receipt['timedOut'] = False
                except subprocess.TimeoutExpired:
                    receipt['timedOut'] = True
                    os.killpg(driver.pid, signal.SIGTERM)
                    try:
                        code = driver.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        os.killpg(driver.pid, signal.SIGKILL)
                        code = driver.wait(timeout=5)
                receipt['terminalExit'] = code
        finally:
            if display.poll() is None:
                display.terminate()
            try:
                display.wait(timeout=5)
            except subprocess.TimeoutExpired:
                display.kill()
                display.wait(timeout=5)
            receipt.update(xvfbExit=display.returncode, status='complete' if 'terminalExit' in receipt else 'setup-failed')
            save()
    print('External GTK native exit', code, 'timedOut', receipt.get('timedOut', False))
    return code
</gtkhost:copy>

Register an external AT-SPI listener before launching either client. Mount the
wide wrapped fixture, verify whole accessible text, then move its caret from
the middle to the final logical line. A source-preserving remount must emit no
text-change event. The default `--text-case ascii` types `x` through real X11
keyboard input, then Undo and Redo;
require one matching insert/delete event with the document scalar position,
length and actual payload each time. Every action also checks whole accessible
text, authored source, directed authored UTF-16 selection and accessible caret,
with native source snapshots and screenshots. Compare selections with stock in
the common projected scalar space, rejecting split surrogates, CRLF interiors
and out-of-source positions. Also compare AT-SPI ranges with the native source
selection; direction comes from the source snapshot because AT-SPI ranges are
unordered endpoints. Stock must satisfy the same assertions so a disconnected listener
cannot silently pass. Attribute/geometry getter checks alone cannot establish
that an assistive client receives correct changes.

Use `--text-case astral` to insert 🐝 with a real Unicode X11 keysym, then
select it backward with Shift+Left and replace it with 👝. Their UTF-8 encodings
share leading and trailing bytes; replacement and its Undo/Redo must still announce
complete one-scalar payloads. Require the stock delete/insert pair, precise
source positions, selection direction and Undo/Redo states. Use
`--text-case combining` for U+0301 insertion beside existing text. Scalar event
lengths and source UTF-16 units differ for astral input, while a combining mark
joins an existing visual grapheme without becoming an astral pair. Use
`--text-case newline` for Return, Undo and Redo inside the tail word. This shifts
later CRLF positions and exercises a coordinate-cache miss in receipt-based
notification prototypes; require the same source and external changes as stock.
Hickory preserves the fixture’s CRLF convention when Return inserts a source
line ending; stock GtkTextView stores LF. Require those exact source bytes
separately and the same one-scalar LF notification externally. A passing
fallback does not establish bounded work for that miss.

Every action also queries external character count, plain document-head
attributes and the caret character's window rectangle. Compare the latter with
the native GtkTextView iterator rectangle transformed into the same window
space, independently of the accessible implementation. For fully visible
characters, query the source offset at an interior point from that native
rectangle. Initial stock caret movement can leave its glyph offscreen; retain
that exact offscreen rectangle and do not claim it is an onscreen hit test.
Retain failed query values alongside state/events before failing the final gate.
Plain-head agreement does not establish arbitrary offscreen rich attributes.
Query word text and scalar endpoints at the source head, both sides of the
caret, the final newline and EOF after every action. Compare each answer with stock
GTK, including empty end ranges and combining/astral edits. This exercises
external word navigation independently of whole-text and geometry getters;
it does not establish sentence, visual-line or arbitrary-language boundaries.

This gate compares text-change events and final caret state. It retains caret
and selection notifications but does not claim their complete ordering, real
screenreader acceptance, IME/peer-event coverage or large-file responsiveness.
A prototype that creates correct payloads by copying full text still needs a
bounded source-change mechanism before production admission.

<gtkhost:copy id="editor-gtk-atspi-event-driver">
def drive(binary, out, text_case, fixture):
    import gi
    gi.require_version('Atspi', '2.0')
    from gi.repository import Atspi, GLib
    Atspi.set_timeout(2000, 2000)
    payload, input_key = {'ascii': ('x', 'x'), 'astral': ('🐝', 'U1f41d'), 'combining': ('\u0301', 'U0301'), 'newline': ('\n', 'Return')}[text_case]
    stock_selections = {}
    stock_head_attributes = {}
    stock_word_ranges = {}
    context = GLib.MainContext.default()
    events = []
    active_pid = None

    def pump():
        while context.pending():
            context.iteration(False)

    def drain(seconds=0.2):
        until = time.monotonic() + seconds
        while time.monotonic() < until:
            pump()
            time.sleep(0.005)

    def until(fn, description):
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline:
            pump()
            result = fn()
            if result:
                return result
            time.sleep(0.02)
        raise RuntimeError(description)

    def walk(node):
        yield node
        for i in range(node.get_child_count()):
            child = node.get_child_at_index(i)
            if child:
                yield from walk(child)

    def event_callback(event, *unused):
        if active_pid is None:
            return
        try:
            if event.source.get_process_id() == active_pid:
                events.append({'type': event.type, 'detail1': event.detail1, 'detail2': event.detail2, 'data': str(event.any_data)})
        except Exception as error:
            events.append({'callbackError': str(error)})
    listener = Atspi.EventListener.new(event_callback)
    for kind in ['object:text-changed', 'object:text-selection-changed', 'object:text-caret-moved']:
        assert listener.register(kind), kind
    results = {}
    passed = True
    profiles = ['stock-lines-wrapped', 'rust-lines-wrapped'] if fixture == 'lines' else ['stock-wide-wrapped', 'rust-wide-wrapped']
    for profile in profiles:
        directory = out / profile
        log = (out / (profile + '.log')).open('wb')
        proc = subprocess.Popen([str(binary), '--ime-client', profile, str(directory)], stdout=log, stderr=log)
        serial = 0
        try:
            until(lambda: (directory / 'ready.json').exists() or proc.poll() is not None, 'client startup')
            assert proc.poll() is None, (profile, proc.returncode)

            def find():
                for node in walk(Atspi.get_desktop(0)):
                    if node.get_process_id() == proc.pid and node.get_role() == Atspi.Role.TEXT:
                        return node
            node = until(find, 'external native text interface unavailable')
            active_pid = proc.pid

            def analysis_ready():
                node.clear_cache()
                return not node.get_state_set().contains(Atspi.StateType.BUSY)

            def snapshot():
                nonlocal serial
                serial += 1
                temp = directory / 'command.tmp'
                temp.write_text(f'[command]\nserial={serial}\naction=snapshot\n')
                temp.replace(directory / 'command.ini')
                path = directory / f'state-{serial}.json'
                until(path.exists, 'native source snapshot')
                return json.loads(path.read_text())
            initial = snapshot()
            source = initial['source']
            display = source.replace('\r\n', '\n')
            q = display.rfind('second line') + 6
            raw = source.rfind('second line') + 6
            window = json.loads((directory / 'ready.json').read_text())['window']
            subprocess.run(['xdotool', 'windowfocus', '--sync', str(window)], check=True)
            drain(0.4)
            assert initial['nativeText'], (profile, 'native source hidden while capability loads')
            until(lambda: Atspi.Text.get_text(node, 0, -1) == display and analysis_ready(), 'whole-source accessibility did not become ready')
            actions = []
            query_pass = True

            def record(name, begin, expected, expected_caret=None, expected_anchor=None):
                nonlocal query_pass
                drain(0.25)
                until(analysis_ready, 'source analysis remained busy')
                state = snapshot()
                observed = Atspi.Text.get_text(node, 0, -1)
                caret = Atspi.Text.get_caret_offset(node)
                assert state['source'] == expected, (profile, name, 'authored source mismatch')
                assert observed == expected.replace('\r\n', '\n'), (profile, name, 'accessible whole text mismatch')
                def source_scalar(units):
                    encoded = expected.encode('utf-16-le')
                    assert 0 <= units <= len(encoded) // 2, 'Native selection is outside source'
                    prefix = encoded[:units * 2].decode('utf-16-le')
                    assert not (prefix.endswith('\r') and expected[len(prefix):].startswith('\n')), 'Native selection splits CRLF'
                    return len(prefix) - prefix.count('\r\n')
                selected = (source_scalar(state['anchor']), source_scalar(state['caret']))
                assert caret == selected[1], (profile, name, 'accessible/source caret disagreement')
                if expected_caret is not None:
                    desired = (expected_caret if expected_anchor is None else expected_anchor, expected_caret)
                    assert selected == desired, (profile, name, 'authored UTF-16 selection mismatch', selected, desired)
                if profile.startswith('stock'):
                    stock_selections[name] = selected
                else:
                    assert selected == stock_selections[name], (profile, name, 'directed selection differs from stock', selected, stock_selections[name])
                ranges = []
                for index in range(Atspi.Text.get_n_selections(node)):
                    span = Atspi.Text.get_selection(node, index)
                    ranges.append([span.start_offset, span.end_offset])
                assert ranges == ([list(sorted(selected))] if selected[0] != selected[1] else []), (profile, name, 'accessible/source selection disagreement')
                reported_count = Atspi.Text.get_character_count(node)
                attrs, attr_start, attr_end = Atspi.Text.get_attribute_run(node, 0, False)
                head_attributes = (dict(attrs), attr_start, attr_end)
                if profile.startswith('stock'):
                    stock_head_attributes[name] = head_attributes
                word_ranges = []
                for position in sorted({0, 1, max(0, caret - 1), caret, len(observed) - 1, len(observed)}):
                    span = Atspi.Text.get_string_at_offset(node, position, Atspi.TextGranularity.WORD)
                    word_ranges.append({'offset': position, 'text': span.content,
                        'start': span.start_offset, 'end': span.end_offset,
                        'sourceMatches': 0 <= span.start_offset <= span.end_offset <= len(observed)
                            and span.content == observed[span.start_offset:span.end_offset]})
                if profile.startswith('stock'):
                    stock_word_ranges[name] = word_ranges
                rect = Atspi.Text.get_character_extents(node, caret, Atspi.CoordType.WINDOW)
                extents = [rect.x, rect.y, rect.width, rect.height]
                native_extents = state['characterWindowRect']
                hit = None
                if state['characterVisible'] and native_extents[2] > 1 and native_extents[3] > 1:
                    hit = Atspi.Text.get_offset_at_point(node, native_extents[0] + 1,
                        native_extents[1] + native_extents[3] // 2, Atspi.CoordType.WINDOW)
                query_matches = reported_count == len(observed) and head_attributes == stock_head_attributes[name]
                query_matches = query_matches and word_ranges == stock_word_ranges[name] and all(
                    span['sourceMatches'] for span in word_ranges)
                query_matches = query_matches and extents == native_extents and (hit is None or hit == caret)
                query = {'characterCount': reported_count, 'headAttributes': head_attributes, 'wordRanges': word_ranges,
                    'characterWindowRect': extents, 'nativeCharacterWindowRect': native_extents,
                    'hitTestQueried': hit is not None, 'hitOffset': hit, 'matches': query_matches}
                query_pass = query_matches and query_pass
                batch = events[begin:]
                changes = [e for e in batch if e.get('type', '').startswith('object:text-changed')]
                entry = {'action': name, 'events': batch, 'changes': changes, 'sourceState': state, 'accessibleCaret': caret, 'accessibleScalars': len(observed), 'directedSelectionScalars': selected, 'accessibleSelections': ranges, 'externalQueries': query}
                actions.append(entry)
                return changes
            begin = len(events)
            assert Atspi.Text.set_caret_offset(node, q), (profile, 'tail caret refused')
            until(lambda: Atspi.Text.get_caret_offset(node) == q, 'tail caret did not settle')
            remount = record('tail-remount', begin, source, q)
            profile_pass = not remount
            source_payload = '\r\n' if text_case == 'newline' and '\r\n' in source else payload
            expected = source[:raw] + source_payload + source[raw:]
            for key, name, after, caret, kind in [(input_key, 'insert', expected, q + 1, 'insert'), ('ctrl+z', 'undo', source, q, 'delete'), ('ctrl+shift+z', 'redo', expected, q + 1, 'insert')]:
                begin = len(events)
                subprocess.run(['xdotool', 'key', '--clearmodifiers', key], check=True)
                batch = record(name, begin, after, caret)
                correct = len(batch) == 1 and batch[0]['type'].endswith(':' + kind) and (batch[0]['detail1'] == q) and (batch[0]['detail2'] == 1) and (batch[0]['data'] == payload)
                actions[-1]['eventMatchesStockEdit'] = correct
                profile_pass = correct and profile_pass
            if text_case == 'astral':
                begin = len(events)
                subprocess.run(['xdotool', 'key', '--clearmodifiers', 'shift+Left'], check=True)
                selected_changes = record('select-astral', begin, expected, q, q + 1)
                profile_pass = not selected_changes and profile_pass
                replacement = '👝'
                replaced = source[:raw] + replacement + source[raw:]
                for key, name, after, changes_expected, caret in [
                    ('U1f45d', 'replace-astral', replaced, [('delete', payload), ('insert', replacement)], q + 1),
                    ('ctrl+z', 'undo-replacement', expected, [('delete', replacement), ('insert', payload)], None),
                    ('ctrl+shift+z', 'redo-replacement', replaced, [('delete', payload), ('insert', replacement)], None),
                ]:
                    begin = len(events)
                    subprocess.run(['xdotool', 'key', '--clearmodifiers', key], check=True)
                    batch = record(name, begin, after, caret)
                    actual = [(event['type'].rsplit(':', 1)[-1], event['data']) for event in batch]
                    correct = actual == changes_expected and all(event['detail1'] == q and event['detail2'] == 1 for event in batch)
                    actions[-1]['eventMatchesStockEdit'] = correct
                    profile_pass = correct and profile_pass
            profile_pass = query_pass and profile_pass
            results[profile] = {'pid': proc.pid, 'role': node.get_role_name(), 'targetScalar': q, 'textCase': text_case, 'payload': payload, 'actions': actions, 'matches': profile_pass}
            passed = profile_pass and passed
            (out / 'result.json').write_text(json.dumps(results, ensure_ascii=False, indent=2) + '\n')
        finally:
            active_pid = None
            if proc.poll() is None:
                serial += 1
                temp = directory / 'command.tmp'
                temp.write_text(f'[command]\nserial={serial}\naction=quit\n')
                temp.replace(directory / 'command.ini')
                try:
                    proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    proc.terminate()
                    try:
                        proc.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        proc.kill()
                        proc.wait(timeout=5)
            log.close()
            if profile in results:
                results[profile]['terminalExit'] = proc.returncode
            (out / 'result.json').write_text(json.dumps(results, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps({k: {'matches': v['matches'], 'changesPerAction': [len(a['changes']) for a in v['actions']]} for k, v in results.items()}))
    return 0 if passed and all((v['terminalExit'] == 0 for v in results.values())) else 1

def main():
    parser = argparse.ArgumentParser(description='Compare stock and embedded GTK text events through external AT-SPI')
    parser.add_argument('binary', type=Path, help='GTK verifier built against GTK 4.22 or newer')
    parser.add_argument('directory', type=Path, help='new receipt directory')
    parser.add_argument('--xvfb', default=shutil.which('Xvfb'), help='Xvfb executable, including a pinned SDK path')
    parser.add_argument('--timeout', type=int, default=90)
    parser.add_argument('--text-case', choices=['ascii', 'astral', 'combining', 'newline'], default='ascii', help='single Unicode scalar keyboard input; astral also replaces a selected emoji, newline uses Return')
    parser.add_argument('--fixture', choices=['wide', 'lines'], default='wide', help='oversized paragraph or many short Unicode CRLF lines')
    parser.add_argument('--driver', action='store_true', help=argparse.SUPPRESS)
    args = parser.parse_args()
    binary, out = (args.binary.resolve(), args.directory.resolve())
    if args.driver:
        return drive(binary, out, args.text_case, args.fixture)
    if not args.xvfb:
        parser.error('Xvfb is unavailable; supply --xvfb PATH')
    if args.timeout <= 0:
        parser.error('--timeout must be positive')
    return run_private(binary, out, args.xvfb, args.timeout, args.text_case, args.fixture)
if __name__ == '__main__':
    raise SystemExit(main())
</gtkhost:copy>

<gtkhost:file path="crates/hick-editor/examples/gtk/verify_atspi_events.py"><gtkhost:paste select="#editor-gtk-atspi-event-processes"/><gtkhost:paste select="#editor-gtk-atspi-event-driver"/></gtkhost:file>

<gtkhost:file path="crates/hick-editor/examples/gtk/rust_editor.hpp"><gtkhost:paste select="#editor-gtk-interface"/></gtkhost:file>
<gtkhost:file path="crates/hick-editor/examples/gtk/rust_editor.cpp"><gtkhost:paste select="#editor-gtk-window"/><gtkhost:paste select="#editor-gtk-native-text"/><gtkhost:paste select="#editor-gtk-editor"/><gtkhost:paste select="#editor-gtk-document-coordinates"/><gtkhost:paste select="#editor-gtk-edits"/><gtkhost:paste select="#editor-gtk-scroll"/><gtkhost:paste select="#editor-gtk-paragraph-projection"/><gtkhost:paste select="#editor-gtk-native-wrap"/><gtkhost:paste select="#editor-gtk-balanced-prose"/><gtkhost:paste select="#editor-gtk-prose-measurements"/><gtkhost:paste select="#editor-gtk-prose-restrictions"/><gtkhost:paste select="#editor-gtk-wrap-reading"/><gtkhost:paste select="#editor-gtk-history"/><gtkhost:paste select="#editor-gtk-accessible-semantics"/><gtkhost:paste select="#editor-gtk-accessible-semantic-edits"/><gtkhost:paste select="#editor-gtk-accessible-logical-worker"/><gtkhost:paste select="#editor-gtk-native-row-boundaries"/><gtkhost:paste select="#editor-gtk-native-row-visitor"/><gtkhost:paste select="#editor-gtk-native-row-chunks"/><gtkhost:paste select="#editor-gtk-accessible-visual-rows"/><gtkhost:paste select="#editor-gtk-accessible-semantic-queries"/><gtkhost:paste select="#editor-gtk-accessible-source"/><gtkhost:paste select="#editor-gtk-accessible-queries"/><gtkhost:paste select="#editor-gtk-accessible-attributes"/><gtkhost:paste select="#editor-gtk-accessible-actions"/><gtkhost:paste select="#editor-gtk-ime"/><gtkhost:paste select="#editor-gtk-clipboard"/><gtkhost:paste select="#editor-gtk-find"/><gtkhost:paste select="#editor-gtk-tables"/><gtkhost:paste select="#editor-gtk-equations"/><gtkhost:paste select="#editor-gtk-mathjax"/><gtkhost:paste select="#editor-gtk-collaboration"/><gtkhost:paste select="#editor-gtk-presence"/><gtkhost:paste select="#editor-gtk-mount"/><gtkhost:paste select="#editor-gtk-paragraph-api"/><gtkhost:paste select="#editor-gtk-wrap-api"/></gtkhost:file>
<gtkhost:file path="crates/hick-editor/examples/gtk/mathjax_equation.cjs"><gtkhost:paste select="#editor-gtk-mathjax-helper"/></gtkhost:file>
<gtkhost:file path="crates/hick-editor/examples/gtk/editor_room.hpp"><gtkhost:paste select="#editor-gtk-room-interface"/></gtkhost:file>
<gtkhost:file path="crates/hick-editor/examples/gtk/editor_room.cpp"><gtkhost:paste select="#editor-gtk-room-transport"/></gtkhost:file>
<gtkhost:file path="crates/hick-editor/examples/gtk/verify_ime_room.py"><gtkhost:paste select="#editor-gtk-ime-room-processes"/><gtkhost:paste select="#editor-gtk-ime-room-replay"/></gtkhost:file>

<gtkhost:file path="crates/hick-editor/examples/gtk/verify_room.py"><gtkhost:paste select="#editor-gtk-room-driver"/></gtkhost:file>
<gtkhost:file path="crates/hick-editor/examples/gtk/CMakeLists.txt"><gtkhost:paste select="#editor-gtk-cmake"/></gtkhost:file>
<gtkhost:file path="crates/hick-editor/examples/gtk/verify.cpp"><gtkhost:paste select="#editor-gtk-replay"/><gtkhost:paste select="#editor-gtk-pointer-replay"/><gtkhost:paste select="#editor-gtk-pointer-window-replay"/><gtkhost:paste select="#editor-gtk-prose-arrival-replay"/><gtkhost:paste select="#editor-gtk-whole-selection-ime"/><gtkhost:paste select="#editor-gtk-buffer-ends-replay"/><gtkhost:paste select="#editor-gtk-wrapped-eof-geometry"/><gtkhost:paste select="#editor-gtk-pointer-vertical-replay"/><gtkhost:paste select="#editor-gtk-rich-opening-replay"/><gtkhost:paste select="#editor-gtk-plain-replay"/><gtkhost:paste select="#editor-gtk-room-process-replay"/><gtkhost:paste select="#editor-gtk-primary-replay"/><gtkhost:paste select="#editor-gtk-prose-replay"/><gtkhost:paste select="#editor-gtk-prose-replicas"/><gtkhost:paste select="#editor-gtk-paragraph-replay"/><gtkhost:paste select="#editor-gtk-rich-prose-replay"/><gtkhost:paste select="#editor-gtk-accessibility"/><gtkhost:paste select="#editor-gtk-service-ime"/><gtkhost:paste select="#editor-gtk-selection-island-replay"/><gtkhost:paste select="#editor-gtk-horizontal-replay"/><gtkhost:paste select="#editor-gtk-language-cancel-setup"/><gtkhost:paste select="#editor-gtk-language-cancel-roundtrip"/><gtkhost:paste select="#editor-gtk-benchmark"/><gtkhost:paste select="#editor-gtk-cache-measure-setup"/><gtkhost:paste select="#editor-gtk-cache-measure-reads"/><gtkhost:paste select="#editor-gtk-cache-measure-updates"/><gtkhost:paste select="#editor-gtk-middle-mount"/><gtkhost:paste select="#editor-gtk-middle-capture"/><gtkhost:paste select="#editor-gtk-middle-compare"/><gtkhost:paste select="#editor-gtk-line-oracle-input"/><gtkhost:paste select="#editor-gtk-line-oracle-build"/><gtkhost:paste select="#editor-gtk-line-measure-setup"/><gtkhost:paste select="#editor-gtk-line-measure-wait"/><gtkhost:paste select="#editor-gtk-line-measure-verify"/><gtkhost:paste select="#editor-gtk-verifier-main"/></gtkhost:file>
</gtkhost:doc>
