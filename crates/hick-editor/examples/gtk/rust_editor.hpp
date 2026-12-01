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
