#ifndef HICK_EDITOR_H
#define HICK_EDITOR_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct HickEditorBuffer HickEditorBuffer;
typedef struct HickEditorSnapshot HickEditorSnapshot;
typedef struct HickEditorProjection HickEditorProjection;

typedef struct HickEditorRange {
    size_t start;
    size_t end;
} HickEditorRange;

enum { HICK_EDITOR_OK = 0, HICK_EDITOR_INVALID = 1, HICK_EDITOR_STALE = 2 };

/* Own each returned handle once. A snapshot remains readable after closing the
 * buffer and may be read concurrently. Serialize calls on the mutable buffer.
 * Keep every handle and its input/output memory live until its call returns.
 * Open and replace copy their UTF-8 input. NULL is valid for empty input. */
HickEditorBuffer *hick_editor_open(const uint8_t *bytes, size_t len);
void hick_editor_close(HickEditorBuffer *buffer);
HickEditorSnapshot *hick_editor_snapshot(const HickEditorBuffer *buffer);
void hick_editor_release(HickEditorSnapshot *snapshot);
/* Compare retained revision identity without reading either buffer. */
bool hick_editor_snapshot_matches(const HickEditorSnapshot *a, const HickEditorSnapshot *b);
bool hick_editor_snapshot_equal(const HickEditorSnapshot *a, const HickEditorSnapshot *b);
bool hick_editor_snapshot_equal_bytes(const HickEditorSnapshot *snapshot, const uint8_t *bytes, size_t len);

/* Exact replacement or proven adjacent-restore receipt in authored UTF-8 bytes,
 * without scanning text. Restores retain fresh source revision identity.
 * OK writes removed (before) and inserted (after) ranges. Output ranges must be
 * distinct. INVALID (nulls, same/unrelated/skipped revision, unproven restore or batch)
 * leaves both unchanged; it does not imply equal text. Keep both snapshots live.
 * No implicit fallback, minimal diff, history chain or display normalization. */
int32_t hick_editor_snapshot_change(const HickEditorSnapshot *after, const HickEditorSnapshot *before,
                                  HickEditorRange *removed, HickEditorRange *inserted);

size_t hick_editor_utf16_length(const HickEditorSnapshot *snapshot);
/* Authored Unicode scalars: CR/LF and combining marks remain separate; no display normalization.
 * Null snapshots have length zero. Conversions accept EOF, reject out-of-range or
 * split-surrogate positions, and leave out unchanged on HICK_EDITOR_INVALID. */
size_t hick_editor_scalar_length(const HickEditorSnapshot *snapshot);
int32_t hick_editor_scalar_to_utf16(const HickEditorSnapshot *snapshot, size_t scalar, size_t *out);
int32_t hick_editor_utf16_to_scalar(const HickEditorSnapshot *snapshot, size_t utf16, size_t *out);
/* Indexed authored-byte conversion for receipt endpoints. Accept EOF; refuse
 * UTF-8 interiors, out-of-range/null input and null output without modifying out. */
int32_t hick_editor_byte_to_utf16(const HickEditorSnapshot *snapshot, size_t byte, size_t *out);
/* Explicit CRLF-to-one-scalar index, retaining its immutable source. A cache miss
 * scans source once; call on a worker before publishing this optional capability.
 * Close each returned handle once. Null open returns null; null close is allowed.
 * Other scalars keep their count. No prose/layout/rendering markers are inserted.
 * Check exact source revision identity before attaching a worker result.
 * Mapping accepts EOF, refuses surrogate/CRLF interiors and invalid/null outputs,
 * and leaves out unchanged on failure. Null projection length is zero. */
HickEditorProjection *hick_editor_projection_open(const HickEditorSnapshot *snapshot);
/* No source scan or cache-lock wait. NULL means a cold, expired, busy or unproven
 * cache: queue projection_open on a worker. Keep the old projection alive while
 * editing and trying the new snapshot; snapshots alone do not retain its vector.
 * A returned handle owns its source, and still needs exact-revision admission. */
HickEditorProjection *hick_editor_projection_try_open(const HickEditorSnapshot *snapshot);
void hick_editor_projection_close(HickEditorProjection *projection);
bool hick_editor_projection_matches(const HickEditorProjection *projection, const HickEditorSnapshot *snapshot);
size_t hick_editor_projection_length(const HickEditorProjection *projection);
int32_t hick_editor_projection_to_utf16(const HickEditorProjection *projection, size_t scalar, size_t *out);
int32_t hick_editor_projection_from_utf16(const HickEditorProjection *projection, size_t utf16, size_t *out);
size_t hick_editor_line_count(const HickEditorSnapshot *snapshot);
int32_t hick_editor_line_utf16(const HickEditorSnapshot *snapshot, size_t line,
                               HickEditorRange *out);
int32_t hick_editor_line_at(const HickEditorSnapshot *snapshot, size_t utf16,
                            size_t *out);

/* Ranges are zero-based and half-open, and their endpoints must be scalar
 * boundaries. The output of read_utf8 is exactly end-start bytes with no NUL.
 * Output memory belongs to the caller and must not alias other arguments. */
int32_t hick_editor_utf8_range(const HickEditorSnapshot *snapshot, size_t utf16_start,
                               size_t utf16_end, HickEditorRange *out);
int32_t hick_editor_read_utf8(const HickEditorSnapshot *snapshot, size_t start, size_t end,
                              uint8_t *output, size_t capacity);
/* Visit nonoverlapping literal matches in a UTF-16 window. The needle is
 * nonempty UTF-8. The visitor is synchronous and can return false to stop. */
typedef bool (*HickEditorMatchObserver)(void *context, HickEditorRange range);
int32_t hick_editor_visit_literal_utf16(const HickEditorSnapshot *snapshot, size_t start, size_t end,
                                      const uint8_t *needle, size_t len,
                                      void *context, HickEditorMatchObserver visit);
/* Start, end and capacity are UTF-16 units. Scalar-splitting ranges are invalid. */
int32_t hick_editor_read_utf16(const HickEditorSnapshot *snapshot, size_t start, size_t end,
                               uint16_t *output, size_t capacity);
/* Derive a private revision with the replacement. Release it like any snapshot. */
HickEditorSnapshot *hick_editor_preview_replace(const HickEditorSnapshot *base, size_t start, size_t end,
                                                const uint8_t *data, size_t len);
int32_t hick_editor_replace(HickEditorBuffer *buffer, const HickEditorSnapshot *base,
                            size_t utf16_start, size_t utf16_end, const uint8_t *input,
                            size_t len);
/* Publish saved text with a new revision identity against the current base. */
int32_t hick_editor_restore(HickEditorBuffer *buffer, const HickEditorSnapshot *base,
                            const HickEditorSnapshot *saved);
/* Apply one batch against a retained snapshot. Each 16-byte record contains
 * UTF-16 start and end, then the offset and length in the UTF-8 payload
 * immediately after the table. Record fields are little-endian uint32_t. */
int32_t hick_editor_replace_utf16_many(HickEditorBuffer *buffer, const HickEditorSnapshot *base,
                                       const uint8_t *input, size_t len, size_t count);
/* Prepare the same packed batch privately. The caller owns the result and can
 * publish it with restore after validating every base in a reviewed group. */
HickEditorSnapshot *hick_editor_preview_replace_utf16_many(const HickEditorSnapshot *base,
                                                           const uint8_t *input, size_t len, size_t count);

typedef struct HickEditorSourcePair {
    size_t open, close;
    uint32_t opening, closing;
} HickEditorSourcePair;

enum { HICK_EDITOR_PAIR_INSERT = 1, HICK_EDITOR_PAIR_SKIP = 2, HICK_EDITOR_PAIR_DELETE = 3 };

typedef struct HickEditorSourcePairPlan {
    uint32_t kind, closing;
    HickEditorRange edit, selection;
} HickEditorSourcePairPlan;

/* Decide a typed delimiter or Backspace (key zero) against immutable source.
 * Optional known supplies one editor-tracked pair with authored offsets and
 * ASCII character values. For insert, wrap the exact edit range between key
 * and closing. For skip, change only the selection. Delete clears edit.
 * Ranges use UTF-16; selection holds anchor then caret and may run backward.
 * INVALID leaves out unchanged. Inputs must not alias the exclusive output.
 * Apply only against the same current snapshot and native selection. */
int32_t hick_editor_plan_source_pair(const HickEditorSnapshot *source, const uint8_t *path,
    size_t path_len, size_t anchor, size_t caret, uint32_t key,
    const HickEditorSourcePair *known, HickEditorSourcePairPlan *out);

/* Validate flat fields against the private result of a packed edit. A zero
 * count checks the base itself. Tab order index 0 is the single exit point. */
typedef struct HickEditorLinkedField { size_t from, to, index; } HickEditorLinkedField;
typedef struct HickEditorLinkedReplacement { size_t from, to, copies; } HickEditorLinkedReplacement;
bool hick_editor_validate_linked_fields(const HickEditorSnapshot *base, const uint8_t *input,
    size_t len, size_t count, const HickEditorLinkedField *fields, size_t field_count);
/* Plan the same edit in each mirror. The result is the number of replacements
 * or zero on refusal. next and edits each hold field_count records and are
 * separate from the inputs. All ranges and the returned caret use UTF-16. */
size_t hick_editor_plan_linked_edit(const HickEditorSnapshot *base, const HickEditorLinkedField *fields,
    size_t field_count, size_t active, HickEditorRange range, const uint8_t *input, size_t len,
    HickEditorLinkedField *next, HickEditorLinkedReplacement *edits, size_t *caret);

/* Nested fields use nonzero occurrence IDs. A parent of zero denotes a root
 * field. Every parent ID must refer to a containing field. Siblings are in
 * source order, with empty siblings in declaration order. A successful plan
 * writes next_count because replacing a parent can retire descendants. */
typedef struct HickEditorLinkedFieldV2 { size_t from, to, index, id, parent; } HickEditorLinkedFieldV2;
bool hick_editor_validate_linked_fields_v2(const HickEditorSnapshot *base, const uint8_t *input,
    size_t len, size_t count, const HickEditorLinkedFieldV2 *fields, size_t field_count);
size_t hick_editor_plan_linked_edit_v2(const HickEditorSnapshot *base, const HickEditorLinkedFieldV2 *fields,
    size_t field_count, size_t active, HickEditorRange range, const uint8_t *input, size_t len,
    HickEditorLinkedFieldV2 *next, size_t *next_count, HickEditorLinkedReplacement *edits, size_t *caret);

/* Computed mirrors use the same field coordinates and carry a validated
 * transform object in the JSON field row. The returned plan owns the bytes
 * containing ordered edits, retained fields and a UTF-16 caret. */
typedef struct HickEditorTransformedPlan HickEditorTransformedPlan;
/* Use direction zero with no source to validate a prospective state. Use
 * -1 or +1 with the current snapshot for scoped Shift+Tab and Tab. */
HickEditorTransformedPlan *hick_editor_step_linked_fields(const HickEditorSnapshot *base,
    const uint8_t *state, size_t len, HickEditorRange range, int direction);
bool hick_editor_validate_transformed_fields(const HickEditorSnapshot *base, const uint8_t *input,
    size_t len, size_t count, const uint8_t *fields, size_t fields_len);
HickEditorTransformedPlan *hick_editor_plan_transformed_edit(const HickEditorSnapshot *base,
    const uint8_t *fields, size_t fields_len, size_t active, HickEditorRange range, const uint8_t *input, size_t len);
const uint8_t *hick_editor_transformed_edit_json(const HickEditorTransformedPlan *plan, size_t *len);
void hick_editor_transformed_edit_release(HickEditorTransformedPlan *plan);

/* These exports require Cargo features ffi and markdown. The UTF-8 JSON
 * byte slice belongs to the returned table index until it is closed. */
typedef struct HickEditorMarkdownTables HickEditorMarkdownTables;
/* JSON pairs of half-open UTF-16 source ranges drawn in the code font. */
HickEditorMarkdownTables *hick_editor_markdown_literals(const HickEditorSnapshot *source);
HickEditorMarkdownTables *hick_editor_markdown_tables(const HickEditorSnapshot *source);
HickEditorMarkdownTables *hick_editor_markdown_blocks(const HickEditorSnapshot *source);
HickEditorMarkdownTables *hick_editor_markdown_rich(const HickEditorSnapshot *source);
/* Prose joins as JSON [following line, ASCII prefix length] pairs. Uses the
 * same data and close functions as the other Markdown JSON entry points. */
HickEditorMarkdownTables *hick_editor_markdown_prose(const uint8_t *data, size_t len);
/* Bounded opening preview. Provisional cells carry no write ranges. */
HickEditorMarkdownTables *hick_editor_markdown_opening(const HickEditorSnapshot *source,
                                                       bool equations, bool inline_math);
bool hick_editor_markdown_cell_is_literal(const uint8_t *data, size_t length);
const uint8_t *hick_editor_markdown_tables_data(const HickEditorMarkdownTables *tables, size_t *len);
void hick_editor_markdown_tables_close(HickEditorMarkdownTables *tables);

/* Typed access to the shared Markdown table index, also requiring markdown. */
typedef struct HickEditorTableIndex HickEditorTableIndex;
typedef struct HickEditorTableInfo {
    size_t first_line, end_line, rows, columns;
} HickEditorTableInfo;
HickEditorTableIndex *hick_editor_table_index(const HickEditorSnapshot *source);
/* Optional bounded reading. A miss returns NULL and cells have no write ranges. */
HickEditorTableIndex *hick_editor_table_index_opening(const HickEditorSnapshot *source, bool math);
/* Index tables and equations in a single pass. The table getters still address only tables. */
HickEditorTableIndex *hick_editor_table_index_with_math(const HickEditorSnapshot *source);
size_t hick_editor_table_index_count(const HickEditorTableIndex *index);
bool hick_editor_table_index_info(const HickEditorTableIndex *index, size_t item, HickEditorTableInfo *out);
/* Cell text is counted UTF-8 borrowed until the index is closed. */
const uint8_t *hick_editor_table_index_cell(const HickEditorTableIndex *index, size_t item,
                                           size_t row, size_t column, size_t *len);
/* Only literal cells have a writable half-open UTF-16 range. */
bool hick_editor_table_index_cell_range(const HickEditorTableIndex *index, size_t item,
                                        size_t row, size_t column, HickEditorRange *out);
void hick_editor_table_index_close(HickEditorTableIndex *index);
/* Borrow the equation at a logical row and UTF-16 caret. Outputs are untouched on a miss. */
const uint8_t *hick_editor_equation_at(const HickEditorTableIndex *index, size_t row,
                                      size_t caret_utf16, size_t *len, bool *inline_math);

/* These exports require Cargo features ffi and collaboration. The replica starts
 * empty. Seed once by sending updates from the room's authoritative replica.
 * Serialize accesses to each replica. Keep snapshots and input buffers live
 * during calls. Blob data is borrowed until its matching blob is closed. */
typedef struct HickEditorReplica HickEditorReplica;
typedef struct HickEditorBlob HickEditorBlob;

HickEditorReplica *hick_editor_replica_open(uint32_t client_id);
HickEditorReplica *hick_editor_replica_open_with_history(uint32_t client_id);
bool hick_editor_replica_can_replay_history(const HickEditorReplica *replica, bool backward);
// Opaque identities scoped to one replica; zero means no action. They are not wire IDs.
uint64_t hick_editor_replica_history_token(const HickEditorReplica *replica, bool backward);
uint64_t hick_editor_replica_replayed_history_token(const HickEditorReplica *replica);
HickEditorBlob *hick_editor_replica_replay_history(HickEditorReplica *replica, bool backward);
/* Changes arrive only after a successful transaction, in application order.
 * Each UTF-16 range addresses the source left by the preceding callback.
 * Borrow replacement bytes only for the callback. Do not reenter the replica. */
typedef void (*HickEditorReplicaObserver)(void *context, HickEditorRange range,
                                          const uint8_t *replacement, size_t len);
HickEditorBlob *hick_editor_replica_replay_history_observed(HickEditorReplica *replica, bool backward,
                                                           void *context, HickEditorReplicaObserver observe);
void hick_editor_replica_close(HickEditorReplica *replica);
HickEditorSnapshot *hick_editor_replica_snapshot(const HickEditorReplica *replica);
HickEditorBlob *hick_editor_replica_replace(HickEditorReplica *replica, const HickEditorSnapshot *base,
                                            size_t start, size_t end, const uint8_t *data, size_t len);
/* Native history can join this edit to the preceding local undo step.
 * The returned update still contains this edit alone. */
HickEditorBlob *hick_editor_replica_replace_joining_history(HickEditorReplica *replica,
        const HickEditorSnapshot *base, size_t start, size_t end, const uint8_t *data, size_t len);
/* The packed batch uses the same layout as hick_editor_replace_utf16_many.
 * Returns one owned update blob, including an empty blob for a no-op.
 * A null result means the whole batch was refused. */
HickEditorBlob *hick_editor_replica_replace_utf16_many(HickEditorReplica *replica,
        const HickEditorSnapshot *base, const uint8_t *input, size_t len, size_t count);
/* Apply returns one for changed text, zero for no visible change and minus one on failure. */
int32_t hick_editor_replica_apply(HickEditorReplica *replica, const uint8_t *data, size_t len);
int32_t hick_editor_replica_apply_observed(HickEditorReplica *replica, const uint8_t *data, size_t len,
                                          void *context, HickEditorReplicaObserver observe);
HickEditorBlob *hick_editor_replica_vector(const HickEditorReplica *replica);
HickEditorBlob *hick_editor_replica_diff(const HickEditorReplica *replica, const uint8_t *vector, size_t len);
bool hick_editor_replica_history_confirmed(const HickEditorReplica *replica, const uint8_t *data, size_t len);
HickEditorBlob *hick_editor_replica_anchor(const HickEditorReplica *replica, const HickEditorSnapshot *base,
                                           size_t offset, bool right);
/* Resolve returns zero on success and leaves offset untouched otherwise. */
int32_t hick_editor_replica_resolve(const HickEditorReplica *replica, const uint8_t *data, size_t len, size_t *offset);
const uint8_t *hick_editor_blob_data(const HickEditorBlob *result);
size_t hick_editor_blob_len(const HickEditorBlob *result);
void hick_editor_blob_close(HickEditorBlob *result);

/* Wrap coordinates are UTF-8 bytes relative to this source slice. Measurements
 * are nondecreasing logical prefix advances in the same units as width. The
 * prose callback is synchronous and may reject a measurement by returning false.
 * An overflowing prose row may request additional advances at grapheme
 * boundaries. If those are unavailable, the overflowing row is retained.
 * A null result indicates invalid input or a missing ordinary measurement. */
typedef struct HickEditorWrap HickEditorWrap;
typedef struct HickEditorCodeWrapIndex HickEditorCodeWrapIndex;
typedef struct HickEditorWrapBreak {
    size_t end, next;
    uint32_t end_width, next_width, penalty;
    bool mandatory;
} HickEditorWrapBreak;
typedef struct HickEditorWrapRow {
    size_t start, end, next;
    uint32_t indent;
} HickEditorWrapRow;
typedef bool (*HickEditorMeasurePrefix)(void *context, size_t offset, uint32_t *width);
/* The index owns the authored line. Window bounds are UTF-16 offsets in it.
 * The callback and row offsets still use UTF-8 bytes local to the window. */
HickEditorCodeWrapIndex *hick_editor_code_wrap_index_open(const uint8_t *data, size_t len);
/* Own a lexical index over one valid UTF-16 range of this snapshot. Retain the
 * snapshot for the call. The returned index owns its text and can outlive it. */
HickEditorCodeWrapIndex *hick_editor_code_wrap_index_snapshot(const HickEditorSnapshot *source,
                                                           size_t start, size_t end);
/* Visit authored UTF-16 ranges whose interiors contain no legal code break.
 * The visited intervals are clipped to the supplied UTF-16 window. */
typedef bool (*HickEditorCodeRunVisitor)(void *context, size_t start, size_t end);
bool hick_editor_code_wrap_visit_runs(const HickEditorCodeWrapIndex *index, size_t start, size_t end,
                                     void *context, HickEditorCodeRunVisitor visit);
void hick_editor_code_wrap_index_close(HickEditorCodeWrapIndex *index);
size_t hick_editor_code_wrap_window_end(const HickEditorCodeWrapIndex *index, size_t maximum);
HickEditorWrap *hick_editor_code_wrap_window(const HickEditorCodeWrapIndex *index, size_t start, size_t end,
                                            uint32_t width, uint32_t indent, void *context, HickEditorMeasurePrefix measure);
HickEditorWrap *hick_editor_wrap_measured(const uint8_t *data, size_t len,
                                         const HickEditorWrapBreak *candidates, size_t count,
                                         uint32_t width, uint32_t indent, bool balanced);
HickEditorWrap *hick_editor_wrap_prose(const uint8_t *data, size_t len, uint32_t width, bool balanced,
                                      void *context, HickEditorMeasurePrefix measure);
HickEditorWrap *hick_editor_wrap_code(const uint8_t *data, size_t len, uint32_t width, uint32_t indent,
                                     void *context, HickEditorMeasurePrefix measure);
size_t hick_editor_wrap_count(const HickEditorWrap *result);
bool hick_editor_wrap_row(const HickEditorWrap *result, size_t index, HickEditorWrapRow *output);
void hick_editor_wrap_close(HickEditorWrap *result);

/* Fold selected source LF, CRLF or CR endings into one display space each.
 * soft_endings lists byte positions in increasing order. The returned text is
 * borrowed from the projection and can be measured and passed to wrap_prose.
 * The offset functions return false for invalid boundaries and leave out unchanged. */
typedef struct HickEditorParagraph HickEditorParagraph;
HickEditorParagraph *hick_editor_paragraph_open(const uint8_t *data, size_t len,
                                               const size_t *soft_endings, size_t count);
const uint8_t *hick_editor_paragraph_text(const HickEditorParagraph *paragraph, size_t *len);
bool hick_editor_paragraph_source_offset(const HickEditorParagraph *paragraph, size_t display, size_t *out);
bool hick_editor_paragraph_display_offset(const HickEditorParagraph *paragraph, size_t source, size_t *out);
void hick_editor_paragraph_close(HickEditorParagraph *paragraph);

/* A projection replaces whole logical source lines with measured blocks.
 * Coordinates use the caller's positive fixed layout unit. Blocks are sorted
 * by source line. The projection shares its source snapshot and owns its
 * copied geometry. Keep the layout live across reads. */
typedef struct HickEditorLayout HickEditorLayout;
typedef struct HickEditorBlock {
    size_t first_line;
    size_t end_line;
    uint64_t height;
} HickEditorBlock;
typedef struct HickEditorLayoutRow {
    size_t first_line;
    size_t end_line;
    uint64_t top;
    uint64_t height;
    size_t block_index;
    int32_t is_block;
} HickEditorLayoutRow;

HickEditorLayout *hick_editor_layout_open(const HickEditorSnapshot *source,
                                         uint64_t line_height,
                                         const HickEditorBlock *blocks, size_t count);
void hick_editor_layout_close(HickEditorLayout *layout);
/* Match and row queries return 1 on success and leave the output untouched
 * when there is no match. */
int32_t hick_editor_layout_matches(const HickEditorLayout *layout,
                                  const HickEditorSnapshot *source);
uint64_t hick_editor_layout_height(const HickEditorLayout *layout);
int32_t hick_editor_layout_row_at(const HickEditorLayout *layout, uint64_t y,
                                 HickEditorLayoutRow *out);
int32_t hick_editor_layout_row_for_line(const HickEditorLayout *layout, size_t line,
                                       HickEditorLayoutRow *out);

/* Keep the mutable projection on one host thread. Set and remove return 1
 * on success. The source is retained and a block index equals its first line. */
typedef struct HickEditorLiveLayout HickEditorLiveLayout;
HickEditorLiveLayout *hick_editor_live_layout_open(const HickEditorSnapshot *source, uint64_t line_height);
void hick_editor_live_layout_close(HickEditorLiveLayout *layout);
int32_t hick_editor_live_layout_matches(const HickEditorLiveLayout *layout, const HickEditorSnapshot *source);
uint64_t hick_editor_live_layout_height(const HickEditorLiveLayout *layout);
int32_t hick_editor_live_layout_set(HickEditorLiveLayout *layout, size_t first_line, size_t end_line, uint64_t height);
int32_t hick_editor_live_layout_remove(HickEditorLiveLayout *layout, size_t first_line);
int32_t hick_editor_live_layout_row_at(const HickEditorLiveLayout *layout, uint64_t y, HickEditorLayoutRow *out);
int32_t hick_editor_live_layout_row_for_line(const HickEditorLiveLayout *layout, size_t line, HickEditorLayoutRow *out);

#ifdef __cplusplus
}
#endif
#endif
